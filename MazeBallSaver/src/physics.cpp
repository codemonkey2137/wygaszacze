#include "physics.hpp"
#include <algorithm>
#include <cmath>
#include <limits>

namespace mb {

static constexpr float EPS=1e-7f;

static Vec3 gravityBoard(const PhysicsParams& p,const BoardState& b){
    const float cp=std::cos(b.pitch),sp=std::sin(b.pitch),cr=std::cos(b.roll),sr=std::sin(b.roll);
    // World gravity rotated into the board frame (z is board normal).
    return {p.gravity*sp, -p.gravity*sr*cp, -p.gravity*cr*cp};
}

static bool sweptPointAabb(Vec3 p,Vec3 d,const Aabb& b,float& tHit,Vec3& nHit){
    float t0=0.f,t1=1.f; Vec3 normal{};
    for(int axis=0;axis<3;++axis){
        const float P=axis==0?p.x:(axis==1?p.y:p.z);
        const float D=axis==0?d.x:(axis==1?d.y:d.z);
        const float mn=axis==0?b.min.x:(axis==1?b.min.y:b.min.z);
        const float mx=axis==0?b.max.x:(axis==1?b.max.y:b.max.z);
        if(std::abs(D)<1e-9f){ if(P<mn||P>mx)return false; continue; }
        float ta=(mn-P)/D,tb=(mx-P)/D; float sign=-1.f;
        if(ta>tb){std::swap(ta,tb);sign=1.f;}
        if(ta>t0){t0=ta;normal={0,0,0}; if(axis==0)normal.x=sign;else if(axis==1)normal.y=sign;else normal.z=sign;}
        t1=std::min(t1,tb); if(t0>t1)return false;
    }
    if(t0<0.f||t0>1.f)return false; tHit=t0;nHit=normal;return true;
}

void PhysicsWorld::reset(const Maze& maze,ControlMode control){
    mode=control; simTime=0; activeTime=0; goalReached=false; trapdoorArmed=false; trapdoorConsumed=false; falling_=false; pathCursor=std::min(1,int(maze.solution.size())-1);
    board={};events={};stats={};warmImpulse_.assign(maze.walls.size(),Vec3{});
    const float r=params.ballRadius,m=params.ballMass;
    inverseMass_=1.f/m; inverseInertia_=1.f/((2.f/5.f)*m*r*r);
    const Vec2 s=maze.cellCenter(maze.start);
    const float h=terrainHeight(maze,s.x,s.y,0.f,false);
    ball={};ball.p={s.x,s.y,h+r+0.006f};ball.q={};ball.checkpointPathIndex=0;checkpoint_=ball.p;
    pendulumCell_=-1;
    for(int i=0;i<int(maze.cells.size());++i) if(maze.cells[i].feature==TileFeature::Pendulum){pendulumCell_=i;break;}
    stats.energyInitial=kineticEnergy()+potentialEnergy(maze);
}

float PhysicsWorld::kineticEnergy() const{
    const float I=(2.f/5.f)*params.ballMass*params.ballRadius*params.ballRadius;
    return 0.5f*params.ballMass*lengthSq(ball.v)+0.5f*I*lengthSq(ball.omega);
}

float PhysicsWorld::potentialEnergy(const Maze&) const{return params.ballMass*params.gravity*ball.p.z;}

void PhysicsWorld::step(const Maze& maze,float dt,bool activeMotion){
    dt=clampf(dt,params.fixedDt*0.5f,params.fixedDt*1.5f);
    simTime+=dt;if(activeMotion)activeTime+=dt; ball.impactVisual*=std::exp(-7.5f*dt);
    updateDynamicEvents(maze,dt,activeMotion);
    updateAutopilot(maze,dt,activeMotion);
    applyExternalForces(maze,dt,activeMotion);
    if(activeMotion){
        integrateWithCCD(maze,dt);
        solveGround(maze,dt);
        solvePendulum(maze,dt);
        handleTileEvents(maze,dt);
        ball.q=qnormalize(qmul(qfromAngularVelocity(ball.omega,dt),ball.q));
    }else{
        ball.v*=std::exp(-8.f*dt);ball.omega*=std::exp(-8.f*dt);
    }
    ball.v=clampLength(ball.v,params.maxSpeed); ball.omega=clampLength(ball.omega,params.maxOmega);
    guardFinite(maze);
    ++stats.steps;stats.maxSpeed=std::max(stats.maxSpeed,length(ball.v));
    stats.energyCurrent=kineticEnergy()+potentialEnergy(maze);
}

void PhysicsWorld::updateAutopilot(const Maze& maze,float dt,bool activeMotion){
    if(!activeMotion||maze.solution.empty()){board.pitchVel+=(-board.pitch*params.tiltKp-board.pitchVel*params.tiltKd)*dt;board.rollVel+=(-board.roll*params.tiltKp-board.rollVel*params.tiltKd)*dt;board.pitch+=board.pitchVel*dt;board.roll+=board.rollVel*dt;return;}
    pathCursor=std::clamp(pathCursor,1,int(maze.solution.size())-1);
    Vec2 target=maze.cellCenter(maze.solution[pathCursor]);
    Vec2 d={target.x-ball.p.x,target.y-ball.p.y};
    if(lengthSq(d)<0.18f*0.18f && pathCursor<int(maze.solution.size())-1){++pathCursor;target=maze.cellCenter(maze.solution[pathCursor]);d={target.x-ball.p.x,target.y-ball.p.y};}
    if(pathCursor>ball.checkpointPathIndex+2 && !isHoleAt(maze,ball.p.x,ball.p.y,activeTime)){
        ball.checkpointPathIndex=pathCursor-1;const Vec2 c=maze.cellCenter(maze.solution[ball.checkpointPathIndex]);checkpoint_={c.x,c.y,terrainHeight(maze,c.x,c.y,activeTime,trapdoorOpen())+params.ballRadius+0.01f};
    }
    const Vec2 dir=normalize(d);
    if(mode==ControlMode::TiltPD){
        const float ax=dir.x*params.desiredPlanarAccel, ay=dir.y*params.desiredPlanarAccel;
        const float pitchT=clampf(std::asin(clampf(ax/params.gravity,-0.95f,0.95f)),-params.maxTiltRad,params.maxTiltRad);
        const float rollT=clampf(-std::asin(clampf(ay/params.gravity,-0.95f,0.95f)),-params.maxTiltRad,params.maxTiltRad);
        board.pitchVel+=(params.tiltKp*(pitchT-board.pitch)-params.tiltKd*board.pitchVel)*dt;
        board.rollVel+=(params.tiltKp*(rollT-board.roll)-params.tiltKd*board.rollVel)*dt;
        board.pitch+=board.pitchVel*dt;board.roll+=board.rollVel*dt;
        board.pitch=clampf(board.pitch,-params.maxTiltRad,params.maxTiltRad);board.roll=clampf(board.roll,-params.maxTiltRad,params.maxTiltRad);
    }else{
        board.pitchVel+=(-params.tiltKp*board.pitch-params.tiltKd*board.pitchVel)*dt;
        board.rollVel+=(-params.tiltKp*board.roll-params.tiltKd*board.rollVel)*dt;
        board.pitch+=board.pitchVel*dt;board.roll+=board.rollVel*dt;
        const Vec3 vxy{ball.v.x,ball.v.y,0};
        const Vec3 desired{dir.x*2.7f,dir.y*2.7f,0};
        const Vec3 dv=clampLength(desired-vxy,4.0f*dt);
        ball.v+=dv;
    }
    if(pathCursor>=int(maze.solution.size())-1 && length(d)<0.36f)goalReached=true;
}

void PhysicsWorld::updateDynamicEvents(const Maze& maze,float dt,bool activeMotion){
    events.trampolineCooldown=std::max(0.f,events.trampolineCooldown-dt);
    events.teleportFlash=std::max(0.f,events.teleportFlash-dt*1.4f);
    if(activeMotion && !trapdoorConsumed){ int cell=-1; terrainFeatureAt(maze,ball.p.x,ball.p.y,&cell); int next=(pathCursor>=0&&pathCursor<int(maze.solution.size()))?maze.solution[pathCursor]:-1; if(cell==maze.showcaseTrap||next==maze.showcaseTrap) trapdoorArmed=true; }
    events.trapTarget=trapdoorArmed?1.32f:0.f;
    // Hinge: theta'' = kp(target-theta)-kd theta'.
    const float kp=24.f,kd=8.5f;
    events.trapOmega+=(kp*(events.trapTarget-events.trapAngle)-kd*events.trapOmega)*dt;
    events.trapAngle+=events.trapOmega*dt;events.trapAngle=clampf(events.trapAngle,0.f,1.42f);
    // Pendulum: theta'' = -(g/L)sin(theta)-c theta'.
    const float L=1.05f;
    events.pendulumOmega+=(-(params.gravity/L)*std::sin(events.pendulumAngle)-0.16f*events.pendulumOmega)*dt;
    events.pendulumAngle+=events.pendulumOmega*dt;
    if(!std::isfinite(events.pendulumAngle)||!std::isfinite(events.pendulumOmega)){events.pendulumAngle=.65f;events.pendulumOmega=0;}
}

void PhysicsWorld::applyExternalForces(const Maze& maze,float dt,bool activeMotion){
    if(!activeMotion)return;
    Vec3 a=gravityBoard(params,board);
    const float speed=length(ball.v);
    Vec3 drag=ball.v*(-params.linearDrag*inverseMass_); if(speed>EPS)drag+=ball.v*(-params.quadraticDrag*speed*inverseMass_);
    a+=drag;
    int cell=-1;const auto feature=terrainFeatureAt(maze,ball.p.x,ball.p.y,&cell);
    if(feature==TileFeature::Magnet&&cell>=0){
        const Vec2 c=maze.cellCenter(cell);Vec3 d{c.x-ball.p.x,c.y-ball.p.y,0.22f};const float r2=std::max(0.06f,lengthSq(d));
        const float accel=std::min(7.f,1.7f/r2);a+=normalize(d)*accel;
    }
    ball.v+=a*dt;
}

void PhysicsWorld::integrateWithCCD(const Maze& maze,float dt){
    // Warm start persistent wall contacts. Cached impulses are decayed and applied only
    // when the sphere is still inside a 4 mm contact shell of that same wall.
    for(const auto& w:maze.walls){
        if(w.id<0||w.id>=int(warmImpulse_.size()))continue;Vec3 imp=warmImpulse_[w.id];warmImpulse_[w.id]*=0.72f;if(lengthSq(imp)<1e-8f)continue;
        Vec3 q{clampf(ball.p.x,w.box.min.x,w.box.max.x),clampf(ball.p.y,w.box.min.y,w.box.max.y),clampf(ball.p.z,w.box.min.z,w.box.max.z)};Vec3 d=ball.p-q;float dist=length(d);
        if(dist<=params.ballRadius+0.004f&&dist>1e-6f){Vec3 n=d/dist;Vec3 wi=n*std::max(0.f,dot(imp,n))*0.22f;ball.v+=wi*inverseMass_;Vec3 r=-n*params.ballRadius;ball.omega+=cross(r,wi)*inverseInertia_;}
    }
    float remain=dt;int iter=0;
    while(remain>1e-6f && iter<6){
        const Vec3 delta=ball.v*remain;
        float best=1.0001f;Vec3 bestN{};int bestId=-1;
        const float reach=params.ballRadius+length(delta)+0.15f;
        for(const auto& w:maze.walls){
            if(ball.p.x<w.box.min.x-reach||ball.p.x>w.box.max.x+reach||ball.p.y<w.box.min.y-reach||ball.p.y>w.box.max.y+reach)continue;
            Aabb e=w.box;e.min=e.min-Vec3{params.ballRadius,params.ballRadius,params.ballRadius};e.max=e.max+Vec3{params.ballRadius,params.ballRadius,params.ballRadius};
            float th;Vec3 n;if(sweptPointAabb(ball.p,delta,e,th,n)&&th<best){best=th;bestN=n;bestId=w.id;}
        }
        if(bestId<0){ball.p+=delta;break;}
        const float advance=std::max(0.f,best-1e-4f);ball.p+=delta*advance;
        Vec3 n=bestN;const float vn=dot(ball.v,n);
        if(vn<0.f){
            const float jn=-(1.f+params.restitution)*vn/inverseMass_;
            const Vec3 impulse=n*jn;ball.v+=impulse*inverseMass_;
            // Tangential impulse with rotational inertia of a sphere.
            const Vec3 r=-n*params.ballRadius;Vec3 rel=ball.v+cross(ball.omega,r);Vec3 vt=rel-n*dot(rel,n);const float vtLen=length(vt);
            if(vtLen>1e-6f){
                const Vec3 t=vt/vtLen;const Vec3 rx=cross(r,t);const float denom=inverseMass_+lengthSq(rx)*inverseInertia_;
                float jt=-vtLen/std::max(denom,1e-6f);jt=clampf(jt,-params.kineticFriction*jn,params.kineticFriction*jn);
                const Vec3 imp=t*jt;ball.v+=imp*inverseMass_;ball.omega+=cross(r,imp)*inverseInertia_;
            }
            ball.impactVisual=std::max(ball.impactVisual,jn); ++stats.wallImpacts;if(bestId<int(warmImpulse_.size()))warmImpulse_[bestId]=warmImpulse_[bestId]*0.55f+impulse*0.45f;
        }
        ball.p+=n*0.0008f;
        remain*=std::max(0.f,1.f-best);++iter;++stats.ccdIterations;
    }
}

void PhysicsWorld::solveGround(const Maze& maze,float dt){
    const bool open=trapdoorOpen();const float h=terrainHeight(maze,ball.p.x,ball.p.y,activeTime,open);
    if(h<-4.f){falling_=true;ball.grounded=false;return;}
    if(falling_){ball.grounded=false;return;}
    const Vec3 n=terrainNormal(maze,ball.p.x,ball.p.y,activeTime,open);
    const Vec3 surf{ball.p.x,ball.p.y,h};
    const float dist=dot(ball.p-surf,n)-params.ballRadius;
    stats.maxPenetration=std::max(stats.maxPenetration,std::max(0.f,-dist));
    if(dist>0.012f){ball.grounded=false;return;}
    ball.grounded=true;++stats.groundContacts;
    if(dist<0.f){ball.p+=n*std::min(0.035f,-dist*params.baumgarte+params.contactSlop);}
    const Vec3 r=-n*params.ballRadius;Vec3 rel=ball.v+cross(ball.omega,r);const float vn=dot(rel,n);
    float jn=0.f;
    if(vn<0.f){jn=-(1.f+params.restitution*0.25f)*vn/inverseMass_;ball.v+=n*(jn*inverseMass_);ball.impactVisual=std::max(ball.impactVisual,jn);}
    rel=ball.v+cross(ball.omega,r);Vec3 vt=rel-n*dot(rel,n);const float slip=length(vt);stats.maxSlip=std::max(stats.maxSlip,slip);
    if(slip>1e-6f){
        const Vec3 t=vt/slip;const Vec3 rx=cross(r,t);const float denom=inverseMass_+lengthSq(rx)*inverseInertia_;
        float jt=-slip/std::max(denom,1e-6f);
        const float normalSupport=params.ballMass*params.gravity*std::max(0.2f,n.z)*dt+jn;
        const float mu=slip<0.035f?params.staticFriction:params.kineticFriction;
        jt=clampf(jt,-mu*normalSupport,mu*normalSupport);
        const Vec3 imp=t*jt;ball.v+=imp*inverseMass_;ball.omega+=cross(r,imp)*inverseInertia_;
        stats.energyDissipatedEstimate+=std::abs(jt)*slip;
    }
    ball.rolling=slip<0.035f;
    // Rolling resistance torque τ≈μ_r N r against tangential angular velocity.
    Vec3 omegaTan=ball.omega-n*dot(ball.omega,n);const float ow=length(omegaTan);
    if(ow>1e-5f){
        const float N=params.ballMass*params.gravity*std::max(0.2f,n.z);
        const float torque=params.rollingFriction*N*params.ballRadius;
        const float domega=torque*inverseInertia_*dt;
        ball.omega-=omegaTan*(std::min(ow,domega)/ow);
        stats.energyDissipatedEstimate+=torque*ow*dt;
    }
}

Vec3 PhysicsWorld::pendulumBob(const Maze& maze) const{
    if(pendulumCell_<0)return {999,999,999};
    const Vec2 c=maze.cellCenter(pendulumCell_);const float ground=maze.cells[pendulumCell_].baseHeight;
    const float L=1.05f;return {c.x+L*std::sin(events.pendulumAngle),c.y,ground+1.25f-L*std::cos(events.pendulumAngle)};
}

void PhysicsWorld::solvePendulum(const Maze& maze,float){
    if(pendulumCell_<0)return;const Vec3 bob=pendulumBob(maze);Vec3 d=ball.p-bob;const float minD=params.ballRadius+0.16f;const float ds=lengthSq(d);
    if(ds>=minD*minD||ds<1e-10f)return;const float dist=std::sqrt(ds);const Vec3 n=d/dist;
    const float L=1.05f;const Vec3 bobVel{L*std::cos(events.pendulumAngle)*events.pendulumOmega,0,L*std::sin(events.pendulumAngle)*events.pendulumOmega};
    const float vn=dot(ball.v-bobVel,n);ball.p+=n*(minD-dist+0.001f);
    if(vn<0){const float j=-(1.f+0.35f)*vn/(inverseMass_+1.f/1.2f);ball.v+=n*(j*inverseMass_);events.pendulumOmega-=j*dot(n,Vec3{std::cos(events.pendulumAngle),0,std::sin(events.pendulumAngle)})*L/(1.2f*L*L);++stats.wallImpacts;}
}

void PhysicsWorld::handleTileEvents(const Maze& maze,float dt){
    int cell=-1;const auto f=terrainFeatureAt(maze,ball.p.x,ball.p.y,&cell);
    if(f==TileFeature::Trampoline&&ball.grounded&&events.trampolineCooldown<=0.f){ball.v.z+=3.15f;events.trampolineCooldown=0.8f;}
    if(f==TileFeature::Trapdoor&&trapdoorOpen()&&ball.p.z<maze.cells[cell].baseHeight+0.05f){ball.grounded=false;}
    if(ball.p.z<-1.8f){if(trapdoorArmed)trapdoorConsumed=true;teleportToCheckpoint(maze);return;}
    // If trapped or path overshot badly, checkpoint reset is a deterministic watchdog, not a gameplay shortcut.
    if(length(ball.v)<0.025f&&activeTime>2.f){
        // tiny nudge only; keeps static friction from pinning the autonomous demo forever
        const Vec2 target=maze.cellCenter(maze.solution[std::clamp(pathCursor,0,int(maze.solution.size())-1)]);Vec2 d{target.x-ball.p.x,target.y-ball.p.y};
        if(lengthSq(d)>0.20f)ball.v+=Vec3{normalize(d).x,normalize(d).y,0}*(0.12f*dt);
    }
}

void PhysicsWorld::teleportToCheckpoint(const Maze& maze){
    falling_=false;ball.p=checkpoint_;ball.v={0,0,0.25f};ball.omega={};ball.q={};events.teleportFlash=1.f;events.trapTarget=0.f;events.trapAngle=0.f;events.trapOmega=0.f;trapdoorArmed=false;activeTime=std::max(0.f,activeTime-4.f);++stats.teleports;
    if(ball.checkpointPathIndex>=0&&ball.checkpointPathIndex<int(maze.solution.size()))pathCursor=std::min(ball.checkpointPathIndex+1,int(maze.solution.size())-1);
}

void PhysicsWorld::guardFinite(const Maze& maze){
    if(finite(ball.p)&&finite(ball.v)&&finite(ball.omega)&&std::isfinite(ball.q.w)&&std::isfinite(ball.q.x)&&std::isfinite(ball.q.y)&&std::isfinite(ball.q.z)&&std::isfinite(board.pitch)&&std::isfinite(board.roll))return;
    stats.finite=false;teleportToCheckpoint(maze);board={};ball.q={};
}

}
