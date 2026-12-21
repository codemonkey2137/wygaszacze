#include "maze.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <queue>

namespace mb {

Vec2 Maze::cellCenter(int idx) const {
    const int x=idx%cfg.width, y=idx/cfg.width;
    return {(x+0.5f)*cfg.cellSize-halfWidth(), (y+0.5f)*cfg.cellSize-halfHeight()};
}

static constexpr std::array<int,4> DX{0,1,0,-1};
static constexpr std::array<int,4> DY{-1,0,1,0};
static constexpr std::array<uint8_t,4> WB{WN,WE,WS,WW};
static constexpr std::array<uint8_t,4> OPP{WS,WW,WN,WE};


static float routeElevationProfile(float u){
    u=clampf(u,0.f,1.f);
    auto smooth=[](float x){x=clampf(x,0.f,1.f);return x*x*(3.f-2.f*x);};
    if(u<=0.20f)return 0.f;
    if(u<0.32f)return 0.80f*smooth((u-0.20f)/0.12f);
    if(u<0.56f)return 0.80f;
    if(u<0.68f)return 0.80f*(1.f-smooth((u-0.56f)/0.12f));
    return 0.f;
}


Maze MazeGenerator::generate(const MazeConfig& inCfg){
    Maze m; m.cfg=inCfg;
    m.cfg.width=std::clamp(m.cfg.width,9,61);
    m.cfg.height=std::clamp(m.cfg.height,7,41);
    if((m.cfg.width&1)==0) ++m.cfg.width;
    if((m.cfg.height&1)==0) ++m.cfg.height;
    m.cfg.cellSize=clampf(m.cfg.cellSize,0.6f,2.0f);
    m.cfg.loopRemoval=clampf(m.cfg.loopRemoval,0.02f,0.30f);
    m.cells.assign(size_t(m.cfg.width*m.cfg.height),{});
    Rng rng(m.cfg.seed);
    carveBacktracker(m,rng);
    addLoops(m,rng);
    m.start=m.index(0,0);
    m.goal=m.index(m.cfg.width-1,m.cfg.height-1);
    if(!solveAStar(m)){
        // Backtracker guarantees connectivity; this is a hard safety fallback.
        m.cells.assign(size_t(m.cfg.width*m.cfg.height),{});
        carveBacktracker(m,rng);
        m.start=m.index(0,0); m.goal=m.index(m.cfg.width-1,m.cfg.height-1);
        solveAStar(m);
    }
    assignTerrain(m,rng);
    buildWalls(m,rng);
    return m;
}

void MazeGenerator::carveBacktracker(Maze& m,Rng& rng){
    const int n=m.cfg.width*m.cfg.height;
    std::vector<uint8_t> seen(size_t(n),0);
    std::vector<int> stack; stack.reserve(size_t(n));
    int cur=m.index(rng.range(0,m.cfg.width-1),rng.range(0,m.cfg.height-1));
    seen[cur]=1; stack.push_back(cur); m.generationEdges=0;
    while(!stack.empty()){
        cur=stack.back();
        const int cx=cur%m.cfg.width, cy=cur/m.cfg.width;
        std::array<int,4> dirs{0,1,2,3};
        for(int i=3;i>0;--i){int j=rng.range(0,i); std::swap(dirs[i],dirs[j]);}
        int chosen=-1, next=-1;
        for(int d:dirs){
            const int nx=cx+DX[d], ny=cy+DY[d];
            if(!m.inside(nx,ny)) continue;
            const int ni=m.index(nx,ny);
            if(!seen[ni]){chosen=d;next=ni;break;}
        }
        if(chosen<0){stack.pop_back();continue;}
        m.cells[cur].walls &= ~WB[chosen];
        m.cells[next].walls &= ~OPP[chosen];
        seen[next]=1; stack.push_back(next); ++m.generationEdges;
    }
}

void MazeGenerator::addLoops(Maze& m,Rng& rng){
    struct Candidate{int a,d;};
    std::vector<Candidate> c;
    c.reserve(size_t(m.cfg.width*m.cfg.height*2));
    for(int y=0;y<m.cfg.height;++y) for(int x=0;x<m.cfg.width;++x){
        const int a=m.index(x,y);
        for(int d: {1,2}){
            const int nx=x+DX[d],ny=y+DY[d];
            if(!m.inside(nx,ny)) continue;
            if(m.cells[a].walls&WB[d]) c.push_back({a,d});
        }
    }
    for(size_t i=c.size();i>1;--i){const size_t j=size_t(rng.range(0,int(i-1))); std::swap(c[i-1],c[j]);}
    const int removeCount=int(std::round(c.size()*m.cfg.loopRemoval));
    for(int i=0;i<removeCount && i<int(c.size());++i){
        const int a=c[i].a,d=c[i].d;
        const int x=a%m.cfg.width,y=a/m.cfg.width;
        const int b=m.index(x+DX[d],y+DY[d]);
        m.cells[a].walls &= ~WB[d]; m.cells[b].walls &= ~OPP[d];
    }
}

bool MazeGenerator::solveAStar(Maze& m){
    const int n=m.cfg.width*m.cfg.height;
    constexpr float INF=std::numeric_limits<float>::infinity();
    std::vector<float> g(size_t(n),INF);
    std::vector<int> parent(size_t(n),-1);
    struct Node{float f;int i;};
    struct Cmp{bool operator()(const Node&a,const Node&b) const{return a.f>b.f;}};
    std::priority_queue<Node,std::vector<Node>,Cmp> open;
    auto heuristic=[&](int i){const int x=i%m.cfg.width,y=i/m.cfg.width;const int gx=m.goal%m.cfg.width,gy=m.goal/m.cfg.width;return float(std::abs(x-gx)+std::abs(y-gy));};
    g[m.start]=0; open.push({heuristic(m.start),m.start});
    std::vector<uint8_t> closed(size_t(n),0);
    while(!open.empty()){
        const int a=open.top().i; open.pop();
        if(closed[a]) continue; closed[a]=1;
        if(a==m.goal) break;
        const int x=a%m.cfg.width,y=a/m.cfg.width;
        for(int d=0;d<4;++d){
            if(m.cells[a].walls&WB[d]) continue;
            const int nx=x+DX[d],ny=y+DY[d]; if(!m.inside(nx,ny)) continue;
            const int b=m.index(nx,ny); const float ng=g[a]+1.f;
            if(ng<g[b]){g[b]=ng;parent[b]=a;open.push({ng+heuristic(b),b});}
        }
    }
    if(parent[m.goal]<0 && m.goal!=m.start) return false;
    m.solution.clear();
    for(int v=m.goal;v>=0;v=parent[v]){m.solution.push_back(v);if(v==m.start)break;}
    std::reverse(m.solution.begin(),m.solution.end());
    for(auto& c:m.cells)c.pathIndex=-1;
    for(int i=0;i<int(m.solution.size());++i)m.cells[m.solution[i]].pathIndex=i;
    return !m.solution.empty();
}

void MazeGenerator::assignTerrain(Maze& m,Rng& rng){
    const int n=int(m.cells.size());
    for(int i=0;i<n;++i){
        auto& c=m.cells[i]; c.feature=TileFeature::Plain; c.baseHeight=0.f; c.level=0; c.phase=rng.range(0.f,2.f*kPi);
        if(c.pathIndex<0){
            const float q=rng.unit();
            if(q<0.035f)c.feature=TileFeature::Hole;
            else if(q<0.10f)c.feature=TileFeature::Bump;
            else if(q<0.15f)c.feature=TileFeature::Dip;
            else if(q<0.18f)c.feature=TileFeature::Rail;
        }
    }
    const int L=int(m.solution.size());
    if(L<8)return;
    for(int pi=0;pi<L;++pi){
        auto& c=m.cells[m.solution[pi]];
        const float u=float(pi)/float(std::max(1,L-1));
        c.baseHeight=routeElevationProfile(u);
        c.level=uint8_t(c.baseHeight>0.40f);
        if(u>0.20f && u<0.32f){
            c.feature=TileFeature::Ramp;
        }else if(u>=0.32f && u<0.56f){
            c.feature=(pi%5==0)?TileFeature::Bridge:TileFeature::Plain;
        }else if(u>=0.56f && u<0.68f){
            c.feature=TileFeature::Ramp;
        }
    }
    const std::array<TileFeature,7> f{TileFeature::Bump,TileFeature::Trampoline,TileFeature::Magnet,TileFeature::MovingPlatform,TileFeature::Pendulum,TileFeature::Step,TileFeature::Rail};
    for(int k=0;k<int(f.size());++k){
        int pi=(k+1)*L/int(f.size()+2); pi=std::clamp(pi,2,L-3);
        auto& c=m.cells[m.solution[pi]]; if(c.feature==TileFeature::Plain)c.feature=f[k];
    }
    const int trapPi=std::clamp(int(L*0.76f),3,L-3);
    m.showcaseTrap=m.solution[trapPi];
    m.cells[m.showcaseTrap].feature=TileFeature::Trapdoor;
    for(int pi=1;pi<L-1;++pi){
        auto& c=m.cells[m.solution[pi]];
        if(c.feature!=TileFeature::Ramp)continue;
        Vec2 a=m.cellCenter(m.solution[pi-1]),b=m.cellCenter(m.solution[pi+1]);
        c.phase=std::atan2(b.y-a.y,b.x-a.x);
    }
}

void MazeGenerator::buildWalls(Maze& m,Rng& rng){
    m.walls.clear();
    const float cs=m.cfg.cellSize, th=0.085f*cs, hh=0.82f;
    int id=0;
    auto add=[&](float x0,float y0,float x1,float y1,float z,int order){
        WallSegment w; w.id=id++; w.revealOrder=order;
        w.box.min={std::min(x0,x1)-th*0.5f,std::min(y0,y1)-th*0.5f,z};
        w.box.max={std::max(x0,x1)+th*0.5f,std::max(y0,y1)+th*0.5f,z+hh};
        m.walls.push_back(w);
    };
    int order=0;
    const float ox=-m.halfWidth(), oy=-m.halfHeight();
    for(int y=0;y<m.cfg.height;++y)for(int x=0;x<m.cfg.width;++x){
        const auto& c=m.at(x,y); const float z=c.baseHeight;
        const float x0=ox+x*cs,x1=x0+cs,y0=oy+y*cs,y1=y0+cs;
        if(c.walls&WN)add(x0,y0,x1,y0,z,order++);
        if(c.walls&WW)add(x0,y0,x0,y1,z,order++);
        if(y==m.cfg.height-1 && (c.walls&WS))add(x0,y1,x1,y1,z,order++);
        if(x==m.cfg.width-1 && (c.walls&WE))add(x1,y0,x1,y1,z,order++);
    }
    for(int y=0;y<m.cfg.height;++y)for(int x=0;x<m.cfg.width;++x){
        const auto& c=m.at(x,y);if(c.feature!=TileFeature::Step)continue;
        const float cx=ox+(x+0.5f)*cs,y0=oy+y*cs,y1=y0+cs;
        WallSegment w;w.id=id++;w.revealOrder=order++;
        w.box.min={cx-th*0.5f,y0,c.baseHeight};w.box.max={cx+th*0.5f,y1,c.baseHeight+0.10f};
        m.walls.push_back(w);
    }
    std::vector<int> perm(m.walls.size()); for(int i=0;i<int(perm.size());++i)perm[i]=i;
    for(size_t i=perm.size();i>1;--i){size_t j=size_t(rng.range(0,int(i-1)));std::swap(perm[i-1],perm[j]);}
    for(int rank=0;rank<int(perm.size());++rank)m.walls[perm[rank]].revealOrder=rank;
}

static bool locate(const Maze& m,float x,float y,int& cx,int& cy,float& lx,float& ly){
    const float fx=(x+m.halfWidth())/m.cfg.cellSize;
    const float fy=(y+m.halfHeight())/m.cfg.cellSize;
    cx=int(std::floor(fx)); cy=int(std::floor(fy));
    if(!m.inside(cx,cy))return false;
    lx=fx-cx-0.5f;ly=fy-cy-0.5f;return true;
}

TileFeature terrainFeatureAt(const Maze& m,float x,float y,int* outCell){
    int cx,cy;float lx,ly;(void)lx;(void)ly;
    if(!locate(m,x,y,cx,cy,lx,ly)){if(outCell)*outCell=-1;return TileFeature::Hole;}
    const int idx=m.index(cx,cy);if(outCell)*outCell=idx;return m.cells[idx].feature;
}

static float vertexBaseHeight(const Maze& m,int vx,int vy){
    float sum=0.f;int count=0;
    for(int oy=-1;oy<=0;++oy)for(int ox=-1;ox<=0;++ox){
        const int cx=vx+ox,cy=vy+oy;if(!m.inside(cx,cy))continue;
        const auto& c=m.at(cx,cy);if(c.feature==TileFeature::Hole)continue;
        sum+=c.baseHeight;++count;
    }
    return count?sum/float(count):0.f;
}

static float continuousBaseHeight(const Maze& m,int cx,int cy,float lx,float ly){
    const float tx=clampf(lx+0.5f,0.f,1.f),ty=clampf(ly+0.5f,0.f,1.f);
    const float h00=vertexBaseHeight(m,cx,cy),h10=vertexBaseHeight(m,cx+1,cy);
    const float h01=vertexBaseHeight(m,cx,cy+1),h11=vertexBaseHeight(m,cx+1,cy+1);
    const float a=h00+(h10-h00)*tx,b=h01+(h11-h01)*tx;
    return a+(b-a)*ty;
}

float terrainHeight(const Maze& m,float x,float y,float t,bool trapdoorOpen){
    int cx,cy;float lx,ly;
    if(!locate(m,x,y,cx,cy,lx,ly))return -5.f;
    const auto& c=m.at(cx,cy);
    if(c.feature==TileFeature::Hole)return -5.f;
    if(c.feature==TileFeature::Trapdoor && trapdoorOpen)return -5.f;
    float h=continuousBaseHeight(m,cx,cy,lx,ly);
    switch(c.feature){
        case TileFeature::Bump:{const float r2=lx*lx+ly*ly;h+=0.12f*std::max(0.f,1.f-r2/0.18f);break;}
        case TileFeature::Dip:{const float r2=lx*lx+ly*ly;h-=0.09f*std::max(0.f,1.f-r2/0.20f);break;}
        case TileFeature::Step:h+=(lx>0.f?0.10f:0.f);break;
        case TileFeature::Rail:{const float d=std::abs(std::abs(ly)-0.25f);h+=0.055f*std::max(0.f,1.f-d/0.07f);break;}
        case TileFeature::Ramp:break;
        case TileFeature::Bridge:h+=0.025f*(1.f-4.f*ly*ly);break;
        case TileFeature::MovingPlatform:h+=0.085f*std::sin(2.2f*t+c.phase);break;
        default:break;
    }
    return h;
}

Vec3 terrainNormal(const Maze& m,float x,float y,float t,bool trapdoorOpen){
    const float e=0.018f*m.cfg.cellSize;
    const float h0=terrainHeight(m,x,y,t,trapdoorOpen);
    if(h0<-4.f)return {0,0,1};
    float hx0=terrainHeight(m,x-e,y,t,trapdoorOpen),hx1=terrainHeight(m,x+e,y,t,trapdoorOpen);
    float hy0=terrainHeight(m,x,y-e,t,trapdoorOpen),hy1=terrainHeight(m,x,y+e,t,trapdoorOpen);
    const float discontinuity=0.045f*m.cfg.cellSize;
    if(hx0<-4.f||std::abs(hx0-h0)>discontinuity)hx0=h0;
    if(hx1<-4.f||std::abs(hx1-h0)>discontinuity)hx1=h0;
    if(hy0<-4.f||std::abs(hy0-h0)>discontinuity)hy0=h0;
    if(hy1<-4.f||std::abs(hy1-h0)>discontinuity)hy1=h0;
    return normalize(Vec3{-(hx1-hx0)/(2*e),-(hy1-hy0)/(2*e),1.f});
}

bool isHoleAt(const Maze& m,float x,float y,float t){
    int idx=-1; const auto f=terrainFeatureAt(m,x,y,&idx);
    if(f==TileFeature::Hole)return true;
    if(f==TileFeature::Trapdoor){
        // Trapdoor hinge is closed for the first 24 s of a maze, then opens and later resets.
        // This time law only determines actuator command; the native physics integrates the hinge state.
        return std::fmod(std::max(0.f,t),40.f)>24.f;
    }
    return idx<0;
}

}
