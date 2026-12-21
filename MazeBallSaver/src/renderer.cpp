#include "renderer.hpp"
#include "shaders.hpp"
#include <d3dcompiler.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstring>
#include <string>

#pragma comment(lib,"d3d11.lib")
#pragma comment(lib,"dxgi.lib")
#pragma comment(lib,"d3dcompiler.lib")

namespace mb {
using namespace DirectX;

struct alignas(16) Renderer::FrameCB {
    XMFLOAT4X4 world,view,projPerspective,projOrtho,lightVP0,lightVP1;
    XMFLOAT4 cameraPosTime,ballPosRadius,sceneParams,renderParams,boardParams,viewportParams,extra;
    int shadowCascade;float shadowSplit;float pad[2];
};
struct alignas(16) Renderer::TrailCB { float ballUV[2],velocityUV[2],dt,intensity,finishBurst,calm; };
struct alignas(16) Renderer::PostCB { float invSize[2],ballUV[2],ballVelocityUV[2],speed,calm,brightness,quality; };

Renderer::~Renderer(){shutdown();}

static XMFLOAT4 colorForFeature(TileFeature f,int palette){
    const std::array<std::array<XMFLOAT4,4>,4> pal{{
        {{{0.78f,0.86f,0.94f,1},{0.96f,0.68f,0.58f,1},{0.56f,0.84f,0.72f,1},{0.96f,0.82f,0.42f,1}}},
        {{{0.91f,0.82f,0.96f,1},{0.65f,0.82f,1.00f,1},{1.00f,0.70f,0.80f,1},{0.74f,0.92f,0.80f,1}}},
        {{{0.82f,0.80f,0.72f,1},{0.90f,0.63f,0.41f,1},{0.55f,0.75f,0.78f,1},{0.88f,0.78f,0.50f,1}}},
        {{{0.62f,0.68f,0.78f,1},{0.90f,0.47f,0.52f,1},{0.42f,0.78f,0.72f,1},{0.95f,0.75f,0.28f,1}}}
    }};
    palette=std::clamp(palette,0,3);
    int k=0;
    switch(f){case TileFeature::Trampoline:k=3;break;case TileFeature::Magnet:k=2;break;case TileFeature::Trapdoor:case TileFeature::Hole:k=1;break;default:k=0;break;}
    return pal[palette][k];
}

bool Renderer::compileShader(const char* src,const char* entry,const char* target,ComPtr<ID3DBlob>& blob){
    UINT flags=D3DCOMPILE_ENABLE_STRICTNESS|D3DCOMPILE_OPTIMIZATION_LEVEL3;
    ComPtr<ID3DBlob> err;
    HRESULT hr=D3DCompile(src,std::strlen(src),nullptr,nullptr,nullptr,entry,target,flags,0,&blob,&err);
    if(FAILED(hr)){if(err)OutputDebugStringA(static_cast<const char*>(err->GetBufferPointer()));return false;}return true;
}

bool Renderer::initialize(HWND hwnd,int width,int height,int qualityLevel){
    hwnd_=hwnd;width_=std::max(1,width);height_=std::max(1,height);qualityLevel_=std::clamp(qualityLevel,1,4);
    if(!createDevice()||!createBackBuffer()||!createShaders()||!createStates()||!createConstantBuffers()||!createSphere()||!createTargets())return false;
    return true;
}

void Renderer::shutdown(){
    if(ctx_){ctx_->ClearState();ctx_->Flush();}
    destroySizeDependent();sceneVb_.Reset();sceneIb_.Reset();sphereVb_.Reset();sphereIb_.Reset();frameCb_.Reset();trailCb_.Reset();postCb_.Reset();layout_.Reset();sceneVs_.Reset();shadowVs_.Reset();postVs_.Reset();scenePs_.Reset();postPs_.Reset();trailCs_.Reset();linearSampler_.Reset();shadowSampler_.Reset();raster_.Reset();shadowRaster_.Reset();depthState_.Reset();depthOff_.Reset();opaqueBlend_.Reset();swap_.Reset();ctx_.Reset();dev_.Reset();
}

bool Renderer::createDevice(){
    DXGI_SWAP_CHAIN_DESC sd{};sd.BufferCount=2;sd.BufferDesc.Width=width_;sd.BufferDesc.Height=height_;sd.BufferDesc.Format=DXGI_FORMAT_R8G8B8A8_UNORM;sd.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;sd.OutputWindow=hwnd_;sd.SampleDesc.Count=1;sd.Windowed=TRUE;sd.SwapEffect=DXGI_SWAP_EFFECT_DISCARD;
    D3D_FEATURE_LEVEL want=D3D_FEATURE_LEVEL_11_0,got{};
    HRESULT hr=D3D11CreateDeviceAndSwapChain(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,0,&want,1,D3D11_SDK_VERSION,&sd,&swap_,&dev_,&got,&ctx_);
    if(FAILED(hr)||got<D3D_FEATURE_LEVEL_11_0){
        hr=D3D11CreateDeviceAndSwapChain(nullptr,D3D_DRIVER_TYPE_WARP,nullptr,0,&want,1,D3D11_SDK_VERSION,&sd,&swap_,&dev_,&got,&ctx_);
    }
    if(FAILED(hr)){lastDeviceError_=hr;return false;}return true;
}

bool Renderer::createBackBuffer(){
    ComPtr<ID3D11Texture2D> bb;HRESULT hr=swap_->GetBuffer(0,IID_PPV_ARGS(&bb));if(FAILED(hr))return false;
    hr=dev_->CreateRenderTargetView(bb.Get(),nullptr,&backRtv_);return SUCCEEDED(hr);
}

void Renderer::destroySizeDependent(){
    backRtv_.Reset();sceneRtv_.Reset();auxRtv_.Reset();sceneSrv_.Reset();auxSrv_.Reset();depthDsv_.Reset();sceneTex_.Reset();auxTex_.Reset();depthTex_.Reset();shadowSrv_.Reset();shadowTex_.Reset();shadowDsv_[0].Reset();shadowDsv_[1].Reset();for(int i=0;i<2;++i){trailTex_[i].Reset();trailSrv_[i].Reset();trailUav_[i].Reset();}
}

bool Renderer::resize(int width,int height){
    width_=std::max(1,width);height_=std::max(1,height);if(!swap_)return false;ctx_->OMSetRenderTargets(0,nullptr,nullptr);destroySizeDependent();
    HRESULT hr=swap_->ResizeBuffers(0,width_,height_,DXGI_FORMAT_UNKNOWN,0);if(FAILED(hr)){lastDeviceError_=hr;deviceLost_=true;return false;}
    return createBackBuffer()&&createTargets();
}

bool Renderer::setQualityLevel(int q){q=std::clamp(q,1,4);if(q==qualityLevel_)return true;qualityLevel_=q;sceneRtv_.Reset();auxRtv_.Reset();sceneSrv_.Reset();auxSrv_.Reset();depthDsv_.Reset();sceneTex_.Reset();auxTex_.Reset();depthTex_.Reset();shadowSrv_.Reset();shadowTex_.Reset();shadowDsv_[0].Reset();shadowDsv_[1].Reset();for(int i=0;i<2;++i){trailTex_[i].Reset();trailSrv_[i].Reset();trailUav_[i].Reset();}return createTargets();}

bool Renderer::createTargets(){
    static constexpr float scales[4]={0.58f,0.72f,0.86f,1.0f};renderScale_=scales[qualityLevel_-1];renderW_=std::max(320,int(width_*renderScale_));renderH_=std::max(180,int(height_*renderScale_));
    D3D11_TEXTURE2D_DESC td{};td.Width=renderW_;td.Height=renderH_;td.MipLevels=1;td.ArraySize=1;td.SampleDesc.Count=1;td.Format=DXGI_FORMAT_R16G16B16A16_FLOAT;td.BindFlags=D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE;
    if(FAILED(dev_->CreateTexture2D(&td,nullptr,&sceneTex_))||FAILED(dev_->CreateRenderTargetView(sceneTex_.Get(),nullptr,&sceneRtv_))||FAILED(dev_->CreateShaderResourceView(sceneTex_.Get(),nullptr,&sceneSrv_)))return false;
    if(FAILED(dev_->CreateTexture2D(&td,nullptr,&auxTex_))||FAILED(dev_->CreateRenderTargetView(auxTex_.Get(),nullptr,&auxRtv_))||FAILED(dev_->CreateShaderResourceView(auxTex_.Get(),nullptr,&auxSrv_)))return false;
    td.Format=DXGI_FORMAT_D24_UNORM_S8_UINT;td.BindFlags=D3D11_BIND_DEPTH_STENCIL;if(FAILED(dev_->CreateTexture2D(&td,nullptr,&depthTex_))||FAILED(dev_->CreateDepthStencilView(depthTex_.Get(),nullptr,&depthDsv_)))return false;
    const int shadowSizes[4]={768,1024,1536,2048};const int ss=shadowSizes[qualityLevel_-1];D3D11_TEXTURE2D_DESC sd{};sd.Width=ss;sd.Height=ss;sd.MipLevels=1;sd.ArraySize=2;sd.Format=DXGI_FORMAT_R32_TYPELESS;sd.SampleDesc.Count=1;sd.BindFlags=D3D11_BIND_DEPTH_STENCIL|D3D11_BIND_SHADER_RESOURCE;if(FAILED(dev_->CreateTexture2D(&sd,nullptr,&shadowTex_)))return false;
    for(int i=0;i<2;++i){D3D11_DEPTH_STENCIL_VIEW_DESC d{};d.Format=DXGI_FORMAT_D32_FLOAT;d.ViewDimension=D3D11_DSV_DIMENSION_TEXTURE2DARRAY;d.Texture2DArray.ArraySize=1;d.Texture2DArray.FirstArraySlice=i;if(FAILED(dev_->CreateDepthStencilView(shadowTex_.Get(),&d,&shadowDsv_[i])))return false;}
    D3D11_SHADER_RESOURCE_VIEW_DESC sr{};sr.Format=DXGI_FORMAT_R32_FLOAT;sr.ViewDimension=D3D11_SRV_DIMENSION_TEXTURE2DARRAY;sr.Texture2DArray.ArraySize=2;sr.Texture2DArray.MipLevels=1;if(FAILED(dev_->CreateShaderResourceView(shadowTex_.Get(),&sr,&shadowSrv_)))return false;
    static constexpr int tw[4]={160,256,384,480},th[4]={90,144,216,270};trailW_=tw[qualityLevel_-1];trailH_=th[qualityLevel_-1];D3D11_TEXTURE2D_DESC tr{};tr.Width=trailW_;tr.Height=trailH_;tr.MipLevels=1;tr.ArraySize=1;tr.Format=DXGI_FORMAT_R16G16B16A16_FLOAT;tr.SampleDesc.Count=1;tr.BindFlags=D3D11_BIND_SHADER_RESOURCE|D3D11_BIND_UNORDERED_ACCESS;
    for(int i=0;i<2;++i){if(FAILED(dev_->CreateTexture2D(&tr,nullptr,&trailTex_[i]))||FAILED(dev_->CreateShaderResourceView(trailTex_[i].Get(),nullptr,&trailSrv_[i]))||FAILED(dev_->CreateUnorderedAccessView(trailTex_[i].Get(),nullptr,&trailUav_[i])))return false;const float z[4]={0,0,0,0};ctx_->ClearUnorderedAccessViewFloat(trailUav_[i].Get(),z);}trailRead_=0;return true;
}

bool Renderer::createShaders(){
    ComPtr<ID3DBlob> vs,ps,svs,pvs,pps,cs;
    if(!compileShader(shader_source::scene,"VSMain","vs_5_0",vs)||!compileShader(shader_source::scene,"PSMain","ps_5_0",ps)||!compileShader(shader_source::scene,"VSShadow","vs_5_0",svs)||!compileShader(shader_source::post,"VSMain","vs_5_0",pvs)||!compileShader(shader_source::post,"PSMain","ps_5_0",pps)||!compileShader(shader_source::trail,"CSMain","cs_5_0",cs))return false;
    if(FAILED(dev_->CreateVertexShader(vs->GetBufferPointer(),vs->GetBufferSize(),nullptr,&sceneVs_))||FAILED(dev_->CreatePixelShader(ps->GetBufferPointer(),ps->GetBufferSize(),nullptr,&scenePs_))||FAILED(dev_->CreateVertexShader(svs->GetBufferPointer(),svs->GetBufferSize(),nullptr,&shadowVs_))||FAILED(dev_->CreateVertexShader(pvs->GetBufferPointer(),pvs->GetBufferSize(),nullptr,&postVs_))||FAILED(dev_->CreatePixelShader(pps->GetBufferPointer(),pps->GetBufferSize(),nullptr,&postPs_))||FAILED(dev_->CreateComputeShader(cs->GetBufferPointer(),cs->GetBufferSize(),nullptr,&trailCs_)))return false;
    D3D11_INPUT_ELEMENT_DESC il[]={{"POSITION",0,DXGI_FORMAT_R32G32B32_FLOAT,0,0,D3D11_INPUT_PER_VERTEX_DATA,0},{"NORMAL",0,DXGI_FORMAT_R32G32B32_FLOAT,0,12,D3D11_INPUT_PER_VERTEX_DATA,0},{"TEXCOORD",0,DXGI_FORMAT_R32G32_FLOAT,0,24,D3D11_INPUT_PER_VERTEX_DATA,0},{"COLOR",0,DXGI_FORMAT_R32G32B32A32_FLOAT,0,32,D3D11_INPUT_PER_VERTEX_DATA,0},{"TEXCOORD",1,DXGI_FORMAT_R32G32B32A32_FLOAT,0,48,D3D11_INPUT_PER_VERTEX_DATA,0}};
    return SUCCEEDED(dev_->CreateInputLayout(il,5,vs->GetBufferPointer(),vs->GetBufferSize(),&layout_));
}

bool Renderer::createStates(){
    D3D11_SAMPLER_DESC s{};s.Filter=D3D11_FILTER_MIN_MAG_MIP_LINEAR;s.AddressU=s.AddressV=s.AddressW=D3D11_TEXTURE_ADDRESS_CLAMP;s.MaxLOD=D3D11_FLOAT32_MAX;if(FAILED(dev_->CreateSamplerState(&s,&linearSampler_)))return false;
    s.Filter=D3D11_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT;s.ComparisonFunc=D3D11_COMPARISON_LESS_EQUAL;s.AddressU=s.AddressV=s.AddressW=D3D11_TEXTURE_ADDRESS_BORDER;s.BorderColor[0]=s.BorderColor[1]=s.BorderColor[2]=s.BorderColor[3]=1;if(FAILED(dev_->CreateSamplerState(&s,&shadowSampler_)))return false;
    D3D11_RASTERIZER_DESC r{};r.FillMode=D3D11_FILL_SOLID;r.CullMode=D3D11_CULL_BACK;r.FrontCounterClockwise=FALSE;r.DepthClipEnable=TRUE;if(FAILED(dev_->CreateRasterizerState(&r,&raster_)))return false;r.DepthBias=1500;r.SlopeScaledDepthBias=1.5f;r.DepthBiasClamp=0.002f;if(FAILED(dev_->CreateRasterizerState(&r,&shadowRaster_)))return false;
    D3D11_DEPTH_STENCIL_DESC d{};d.DepthEnable=TRUE;d.DepthWriteMask=D3D11_DEPTH_WRITE_MASK_ALL;d.DepthFunc=D3D11_COMPARISON_LESS_EQUAL;if(FAILED(dev_->CreateDepthStencilState(&d,&depthState_)))return false;d.DepthEnable=FALSE;d.DepthWriteMask=D3D11_DEPTH_WRITE_MASK_ZERO;if(FAILED(dev_->CreateDepthStencilState(&d,&depthOff_)))return false;
    D3D11_BLEND_DESC b{};b.RenderTarget[0].RenderTargetWriteMask=D3D11_COLOR_WRITE_ENABLE_ALL;if(FAILED(dev_->CreateBlendState(&b,&opaqueBlend_)))return false;return true;
}

bool Renderer::createConstantBuffers(){
    auto mk=[&](UINT size,ComPtr<ID3D11Buffer>& out){D3D11_BUFFER_DESC b{};b.ByteWidth=(size+15u)&~15u;b.Usage=D3D11_USAGE_DEFAULT;b.BindFlags=D3D11_BIND_CONSTANT_BUFFER;return SUCCEEDED(dev_->CreateBuffer(&b,nullptr,&out));};
    return mk(sizeof(FrameCB),frameCb_)&&mk(sizeof(TrailCB),trailCb_)&&mk(sizeof(PostCB),postCb_);
}

bool Renderer::createSphere(){
    std::vector<Vertex> v;std::vector<uint32_t> idx;const int sx=28,sy=18;v.reserve((sx+1)*(sy+1));idx.reserve(sx*sy*6);
    for(int y=0;y<=sy;++y){float vv=float(y)/sy,phi=vv*3.14159265f;for(int x=0;x<=sx;++x){float uu=float(x)/sx,th=uu*6.2831853f;float sp=std::sin(phi),nx=sp*std::cos(th),ny=sp*std::sin(th),nz=std::cos(phi);v.push_back({nx,ny,nz,nx,ny,nz,uu,vv,1,1,1,1,0,0,0,0});}}
    for(int y=0;y<sy;++y)for(int x=0;x<sx;++x){uint32_t a=y*(sx+1)+x,b=a+1,c=a+(sx+1),d=c+1;idx.insert(idx.end(),{a,c,b,b,c,d});}
    D3D11_BUFFER_DESC bd{};bd.ByteWidth=UINT(v.size()*sizeof(Vertex));bd.Usage=D3D11_USAGE_IMMUTABLE;bd.BindFlags=D3D11_BIND_VERTEX_BUFFER;D3D11_SUBRESOURCE_DATA sd{v.data(),0,0};if(FAILED(dev_->CreateBuffer(&bd,&sd,&sphereVb_)))return false;bd.ByteWidth=UINT(idx.size()*sizeof(uint32_t));bd.BindFlags=D3D11_BIND_INDEX_BUFFER;sd.pSysMem=idx.data();if(FAILED(dev_->CreateBuffer(&bd,&sd,&sphereIb_)))return false;sphereIndexCount_=UINT(idx.size());return true;
}

bool Renderer::rebuildMaze(const Maze& maze,int palette){
    std::vector<Vertex> v;std::vector<uint32_t> idx;v.reserve(90000);idx.reserve(140000);
    auto quad=[&](Vec3 a,Vec3 b,Vec3 c,Vec3 d,Vec3 n,XMFLOAT4 col,float material,float reveal,float baseZ,float wall){uint32_t s=uint32_t(v.size());v.push_back({a.x,a.y,a.z,n.x,n.y,n.z,0,0,col.x,col.y,col.z,col.w,material,reveal,baseZ,wall});v.push_back({b.x,b.y,b.z,n.x,n.y,n.z,1,0,col.x,col.y,col.z,col.w,material,reveal,baseZ,wall});v.push_back({c.x,c.y,c.z,n.x,n.y,n.z,1,1,col.x,col.y,col.z,col.w,material,reveal,baseZ,wall});v.push_back({d.x,d.y,d.z,n.x,n.y,n.z,0,1,col.x,col.y,col.z,col.w,material,reveal,baseZ,wall});idx.insert(idx.end(),{s,s+1,s+2,s,s+2,s+3});};
    const float cs=maze.cfg.cellSize,ox=-maze.halfWidth(),oy=-maze.halfHeight();
    for(int y=0;y<maze.cfg.height;++y)for(int x=0;x<maze.cfg.width;++x){const auto& cell=maze.at(x,y);if(cell.feature==TileFeature::Hole)continue;const float x0=ox+x*cs,x1=x0+cs,y0=oy+y*cs,y1=y0+cs;auto H=[&](float X,float Y){return terrainHeight(maze,X,Y,0.f,false);};Vec3 a{x0,y0,H(x0+0.001f,y0+0.001f)},b{x1,y0,H(x1-0.001f,y0+0.001f)},c{x1,y1,H(x1-0.001f,y1-0.001f)},d{x0,y1,H(x0+0.001f,y1-0.001f)};Vec3 n=normalize(cross(b-a,d-a));XMFLOAT4 col=colorForFeature(cell.feature,palette);uint32_t s=uint32_t(v.size());float mat=10.f+float(int(cell.feature));float phase=cell.phase;v.push_back({a.x,a.y,a.z,n.x,n.y,n.z,0,0,col.x,col.y,col.z,1,mat,0,phase,0});v.push_back({b.x,b.y,b.z,n.x,n.y,n.z,1,0,col.x,col.y,col.z,1,mat,0,phase,0});v.push_back({c.x,c.y,c.z,n.x,n.y,n.z,1,1,col.x,col.y,col.z,1,mat,0,phase,0});v.push_back({d.x,d.y,d.z,n.x,n.y,n.z,0,1,col.x,col.y,col.z,1,mat,0,phase,0});idx.insert(idx.end(),{s,s+1,s+2,s,s+2,s+3});}
    const float denom=std::max(1,int(maze.walls.size())-1);XMFLOAT4 wallCol{0.72f,0.80f,0.92f,1};
    for(const auto& w:maze.walls){const float x0=w.box.min.x,x1=w.box.max.x,y0=w.box.min.y,y1=w.box.max.y,z0=w.box.min.z,z1=w.box.max.z,r=float(w.revealOrder)/denom;quad({x0,y0,z0},{x1,y0,z0},{x1,y0,z1},{x0,y0,z1},{0,-1,0},wallCol,1,r,z0,1);quad({x1,y1,z0},{x0,y1,z0},{x0,y1,z1},{x1,y1,z1},{0,1,0},wallCol,1,r,z0,1);quad({x0,y1,z0},{x0,y0,z0},{x0,y0,z1},{x0,y1,z1},{-1,0,0},wallCol,1,r,z0,1);quad({x1,y0,z0},{x1,y1,z0},{x1,y1,z1},{x1,y0,z1},{1,0,0},wallCol,1,r,z0,1);quad({x0,y0,z1},{x1,y0,z1},{x1,y1,z1},{x0,y1,z1},{0,0,1},wallCol,1,r,z0,1);}
    if(v.empty()||idx.empty())return false;D3D11_BUFFER_DESC bd{};bd.ByteWidth=UINT(v.size()*sizeof(Vertex));bd.Usage=D3D11_USAGE_IMMUTABLE;bd.BindFlags=D3D11_BIND_VERTEX_BUFFER;D3D11_SUBRESOURCE_DATA sd{v.data(),0,0};ComPtr<ID3D11Buffer> vb,ib;if(FAILED(dev_->CreateBuffer(&bd,&sd,&vb)))return false;bd.ByteWidth=UINT(idx.size()*sizeof(uint32_t));bd.BindFlags=D3D11_BIND_INDEX_BUFFER;sd.pSysMem=idx.data();if(FAILED(dev_->CreateBuffer(&bd,&sd,&ib)))return false;sceneVb_=vb;sceneIb_=ib;sceneIndexCount_=UINT(idx.size());mazeSeed_=maze.cfg.seed;mazePalette_=palette;return true;
}

void Renderer::updateFrameCB(const Maze& maze,const PhysicsWorld& physics,const CameraState& camera,const RenderSettings& settings,const XMMATRIX& objectWorld,int objectKind,int shadowCascade){
    XMMATRIX board=XMMatrixRotationX(physics.board.roll)*XMMatrixRotationY(-physics.board.pitch);
    auto transformPoint=[&](Vec3 p){XMVECTOR q=XMVector3TransformCoord(XMVectorSet(p.x,p.y,p.z,1),board);XMFLOAT3 o;XMStoreFloat3(&o,q);return o;};
    XMFLOAT3 cp=transformPoint(camera.posLocal),ct=transformPoint(camera.targetLocal);XMVECTOR eye=XMLoadFloat3(&cp),target=XMLoadFloat3(&ct);XMVECTOR fwd=XMVector3Normalize(XMVectorSubtract(target,eye));XMVECTOR upZ=XMVector3TransformNormal(XMVectorSet(0,0,1,0),board);XMVECTOR upY=XMVector3TransformNormal(XMVectorSet(0,1,0,0),board);XMVECTOR up=(std::abs(XMVectorGetX(XMVector3Dot(fwd,upZ)))>0.92f)?upY:upZ;XMMATRIX view=XMMatrixLookAtLH(eye,target,up);float aspect=float(renderW_)/std::max(1,renderH_);XMMATRIX pp=XMMatrixPerspectiveFovLH(camera.fovDeg*kPi/180.f,aspect,0.05f,100.f),po=XMMatrixOrthographicLH(camera.orthoWidth,camera.orthoWidth/aspect,0.05f,100.f);
    XMVECTOR lightDir=XMVector3Normalize(XMVectorSet(-0.45f,-0.65f,0.62f,0));XMVECTOR center=XMLoadFloat3(&ct);XMVECTOR lightEye=XMVectorSubtract(center,XMVectorScale(lightDir,32.f));XMMATRIX lv=XMMatrixLookAtLH(lightEye,center,XMVectorSet(0,0,1,0));float nearSize=std::max(12.f,maze.cfg.width*maze.cfg.cellSize*0.55f),farSize=std::max(28.f,maze.cfg.width*maze.cfg.cellSize*1.10f);XMMATRIX l0=lv*XMMatrixOrthographicLH(nearSize,nearSize,0.1f,80.f),l1=lv*XMMatrixOrthographicLH(farSize,farSize,0.1f,90.f);
    FrameCB cb{};XMStoreFloat4x4(&cb.world,objectWorld);XMStoreFloat4x4(&cb.view,view);XMStoreFloat4x4(&cb.projPerspective,pp);XMStoreFloat4x4(&cb.projOrtho,po);XMStoreFloat4x4(&cb.lightVP0,l0);XMStoreFloat4x4(&cb.lightVP1,l1);cb.cameraPosTime={cp.x,cp.y,cp.z,physics.activeTime};cb.ballPosRadius={physics.ball.p.x,physics.ball.p.y,physics.ball.p.z,physics.params.ballRadius};cb.sceneParams={camera.projectionMix,camera.wallGrowth,camera.reveal,camera.blueprint};cb.renderParams={float(settings.ballMaterial),camera.brightness,settings.calm?1.f:0.f,float(objectKind)};cb.boardParams={physics.board.pitch,physics.board.roll,physics.events.teleportFlash,length(physics.ball.v)};cb.viewportParams={float(renderW_),float(renderH_),1.f/renderW_,1.f/renderH_};cb.extra={physics.events.trapAngle,physics.events.pendulumAngle,physics.ball.impactVisual,camera.finishBurst};cb.shadowCascade=std::max(0,shadowCascade);cb.shadowSplit=18.f;ctx_->UpdateSubresource(frameCb_.Get(),0,nullptr,&cb,0,0);
}

void Renderer::drawSceneGeometry(bool shadowPass){UINT stride=sizeof(Vertex),offset=0;ctx_->IASetVertexBuffers(0,1,sceneVb_.GetAddressOf(),&stride,&offset);ctx_->IASetIndexBuffer(sceneIb_.Get(),DXGI_FORMAT_R32_UINT,0);ctx_->IASetInputLayout(layout_.Get());ctx_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);if(shadowPass){ctx_->VSSetShader(shadowVs_.Get(),nullptr,0);ctx_->PSSetShader(nullptr,nullptr,0);}else{ctx_->VSSetShader(sceneVs_.Get(),nullptr,0);ctx_->PSSetShader(scenePs_.Get(),nullptr,0);}ctx_->VSSetConstantBuffers(0,1,frameCb_.GetAddressOf());ctx_->PSSetConstantBuffers(0,1,frameCb_.GetAddressOf());ctx_->DrawIndexed(sceneIndexCount_,0,0);}

void Renderer::drawSphereObject(const XMMATRIX&,bool shadowPass,int){UINT stride=sizeof(Vertex),offset=0;ctx_->IASetVertexBuffers(0,1,sphereVb_.GetAddressOf(),&stride,&offset);ctx_->IASetIndexBuffer(sphereIb_.Get(),DXGI_FORMAT_R32_UINT,0);ctx_->IASetInputLayout(layout_.Get());ctx_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);if(shadowPass){ctx_->VSSetShader(shadowVs_.Get(),nullptr,0);ctx_->PSSetShader(nullptr,nullptr,0);}else{ctx_->VSSetShader(sceneVs_.Get(),nullptr,0);ctx_->PSSetShader(scenePs_.Get(),nullptr,0);}ctx_->VSSetConstantBuffers(0,1,frameCb_.GetAddressOf());ctx_->PSSetConstantBuffers(0,1,frameCb_.GetAddressOf());ctx_->DrawIndexed(sphereIndexCount_,0,0);}

static void projectedUV(const XMMATRIX& world,const XMMATRIX& view,const XMMATRIX& po,const XMMATRIX& pp,float mix,Vec3 p,float& u,float& v){XMVECTOR q=XMVectorSet(p.x,p.y,p.z,1);q=XMVector4Transform(q,world);q=XMVector4Transform(q,view);XMVECTOR a=XMVector4Transform(q,po),b=XMVector4Transform(q,pp);XMFLOAT4 A,B;XMStoreFloat4(&A,a);XMStoreFloat4(&B,b);float x=A.x*(1-mix)+B.x*mix,y=A.y*(1-mix)+B.y*mix,w=A.w*(1-mix)+B.w*mix;w=std::abs(w)<1e-5f?1e-5f:w;u=0.5f*(x/w+1);v=0.5f*(1-y/w);}

void Renderer::updateTrail(const PhysicsWorld& physics,const CameraState& camera,const RenderSettings& settings,const XMMATRIX&,const XMMATRIX&,const XMMATRIX&,float ballU,float ballV,float velU,float velV){
    const int write=1-trailRead_;TrailCB cb{};cb.ballUV[0]=ballU;cb.ballUV[1]=ballV;cb.velocityUV[0]=velU;cb.velocityUV[1]=velV;cb.dt=1.f/60.f;cb.intensity=settings.calm?0.35f:0.72f;cb.finishBurst=camera.finishBurst;cb.calm=settings.calm?1.f:0.f;ctx_->UpdateSubresource(trailCb_.Get(),0,nullptr,&cb,0,0);ctx_->CSSetShader(trailCs_.Get(),nullptr,0);ctx_->CSSetConstantBuffers(0,1,trailCb_.GetAddressOf());ID3D11ShaderResourceView* sr=trailSrv_[trailRead_].Get();ID3D11UnorderedAccessView* ua=trailUav_[write].Get();ctx_->CSSetShaderResources(0,1,&sr);ctx_->CSSetUnorderedAccessViews(0,1,&ua,nullptr);ctx_->Dispatch((trailW_+7)/8,(trailH_+7)/8,1);ID3D11ShaderResourceView* ns=nullptr;ID3D11UnorderedAccessView* nu=nullptr;ctx_->CSSetShaderResources(0,1,&ns);ctx_->CSSetUnorderedAccessViews(0,1,&nu,nullptr);trailRead_=write;
}

void Renderer::drawPost(const PhysicsWorld& physics,const CameraState& camera,const RenderSettings& settings,float ballU,float ballV,float velU,float velV){
    PostCB cb{};cb.invSize[0]=1.f/renderW_;cb.invSize[1]=1.f/renderH_;cb.ballUV[0]=ballU;cb.ballUV[1]=ballV;cb.ballVelocityUV[0]=velU;cb.ballVelocityUV[1]=velV;cb.speed=length(physics.ball.v);cb.calm=settings.calm?1.f:0.f;cb.brightness=camera.brightness;cb.quality=float(qualityLevel_);ctx_->UpdateSubresource(postCb_.Get(),0,nullptr,&cb,0,0);ctx_->OMSetRenderTargets(1,backRtv_.GetAddressOf(),nullptr);D3D11_VIEWPORT vp{0,0,float(width_),float(height_),0,1};ctx_->RSSetViewports(1,&vp);ctx_->OMSetDepthStencilState(depthOff_.Get(),0);ctx_->RSSetState(raster_.Get());ctx_->IASetInputLayout(nullptr);ctx_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);ctx_->VSSetShader(postVs_.Get(),nullptr,0);ctx_->PSSetShader(postPs_.Get(),nullptr,0);ctx_->PSSetConstantBuffers(0,1,postCb_.GetAddressOf());ID3D11ShaderResourceView* s[3]={sceneSrv_.Get(),auxSrv_.Get(),trailSrv_[trailRead_].Get()};ctx_->PSSetShaderResources(0,3,s);ID3D11SamplerState* sm=linearSampler_.Get();ctx_->PSSetSamplers(0,1,&sm);ctx_->Draw(3,0);ID3D11ShaderResourceView* n[3]={};ctx_->PSSetShaderResources(0,3,n);
}

bool Renderer::render(const Maze& maze,const PhysicsWorld& physics,const CameraState& camera,const RenderSettings& settings){
    auto t0=std::chrono::steady_clock::now();if(!sceneVb_||mazeSeed_!=maze.cfg.seed||mazePalette_!=settings.palette)if(!rebuildMaze(maze,settings.palette))return false;
    XMMATRIX board=XMMatrixRotationX(physics.board.roll)*XMMatrixRotationY(-physics.board.pitch);
    XMVECTOR cq=XMVectorSet(physics.ball.q.x,physics.ball.q.y,physics.ball.q.z,physics.ball.q.w);float squash=std::min(0.18f,physics.ball.impactVisual*0.012f);XMMATRIX ballLocal=XMMatrixScaling(physics.params.ballRadius*(1+squash*0.45f),physics.params.ballRadius*(1+squash*0.45f),physics.params.ballRadius*(1-squash))*XMMatrixRotationQuaternion(cq)*XMMatrixTranslation(physics.ball.p.x,physics.ball.p.y,physics.ball.p.z);XMMATRIX ballWorld=ballLocal*board;Vec3 bob=physics.pendulumBob(maze);XMMATRIX bobWorld=XMMatrixScaling(.16f,.16f,.16f)*XMMatrixTranslation(bob.x,bob.y,bob.z)*board;
    // Matrices also used to locate the ball on screen for field advection/post effects.
    XMVECTOR lp=XMVector3TransformCoord(XMVectorSet(camera.posLocal.x,camera.posLocal.y,camera.posLocal.z,1),board),lt=XMVector3TransformCoord(XMVectorSet(camera.targetLocal.x,camera.targetLocal.y,camera.targetLocal.z,1),board);XMVECTOR fwd=XMVector3Normalize(XMVectorSubtract(lt,lp));XMVECTOR upZ=XMVector3TransformNormal(XMVectorSet(0,0,1,0),board),upY=XMVector3TransformNormal(XMVectorSet(0,1,0,0),board);XMVECTOR up=(std::abs(XMVectorGetX(XMVector3Dot(fwd,upZ)))>0.92f)?upY:upZ;XMMATRIX view=XMMatrixLookAtLH(lp,lt,up);float aspect=float(renderW_)/renderH_;XMMATRIX pp=XMMatrixPerspectiveFovLH(camera.fovDeg*kPi/180.f,aspect,.05f,100.f),po=XMMatrixOrthographicLH(camera.orthoWidth,camera.orthoWidth/aspect,.05f,100.f);float bu,bv;projectedUV(board,view,po,pp,camera.projectionMix,physics.ball.p,bu,bv);float velU=(bu-prevBallU_)*60.f,velV=(bv-prevBallV_)*60.f;
    // Shadow cascades.
    const int shadowSize[4]={768,1024,1536,2048};D3D11_VIEWPORT svp{0,0,float(shadowSize[qualityLevel_-1]),float(shadowSize[qualityLevel_-1]),0,1};ctx_->RSSetViewports(1,&svp);ctx_->RSSetState(shadowRaster_.Get());ctx_->OMSetDepthStencilState(depthState_.Get(),0);for(int c=0;c<2;++c){ctx_->OMSetRenderTargets(0,nullptr,shadowDsv_[c].Get());ctx_->ClearDepthStencilView(shadowDsv_[c].Get(),D3D11_CLEAR_DEPTH,1,0);updateFrameCB(maze,physics,camera,settings,board,0,c);drawSceneGeometry(true);updateFrameCB(maze,physics,camera,settings,ballWorld,1,c);drawSphereObject(ballWorld,true,1);if(bob.x<900){updateFrameCB(maze,physics,camera,settings,bobWorld,2,c);drawSphereObject(bobWorld,true,2);}}
    // Main HDR pass.
    ID3D11RenderTargetView* rt[2]={sceneRtv_.Get(),auxRtv_.Get()};ctx_->OMSetRenderTargets(2,rt,depthDsv_.Get());const float clear[4]={0.018f,0.028f,0.048f,1},auxClear[4]={.5f,.5f,1,1};ctx_->ClearRenderTargetView(sceneRtv_.Get(),clear);ctx_->ClearRenderTargetView(auxRtv_.Get(),auxClear);ctx_->ClearDepthStencilView(depthDsv_.Get(),D3D11_CLEAR_DEPTH|D3D11_CLEAR_STENCIL,1,0);D3D11_VIEWPORT vp{0,0,float(renderW_),float(renderH_),0,1};ctx_->RSSetViewports(1,&vp);ctx_->RSSetState(raster_.Get());ctx_->OMSetDepthStencilState(depthState_.Get(),0);ID3D11ShaderResourceView* sh=shadowSrv_.Get();ctx_->PSSetShaderResources(0,1,&sh);ID3D11SamplerState* samps[2]={shadowSampler_.Get(),linearSampler_.Get()};ctx_->PSSetSamplers(0,2,samps);updateFrameCB(maze,physics,camera,settings,board,0);drawSceneGeometry(false);updateFrameCB(maze,physics,camera,settings,ballWorld,1);drawSphereObject(ballWorld,false,1);if(bob.x<900){updateFrameCB(maze,physics,camera,settings,bobWorld,2);drawSphereObject(bobWorld,false,2);}ID3D11ShaderResourceView* nullSrv=nullptr;ctx_->PSSetShaderResources(0,1,&nullSrv);
    updateTrail(physics,camera,settings,board,view,pp,bu,bv,velU,velV);drawPost(physics,camera,settings,bu,bv,velU,velV);prevBallU_=bu;prevBallV_=bv;
    auto t1=std::chrono::steady_clock::now();lastGpuProxyMs_=std::chrono::duration<float,std::milli>(t1-t0).count();return true;
}

bool Renderer::present(bool vsync){if(!swap_)return false;HRESULT hr=swap_->Present(vsync?1:0,0);if(hr==DXGI_ERROR_DEVICE_REMOVED||hr==DXGI_ERROR_DEVICE_RESET){deviceLost_=true;lastDeviceError_=dev_?dev_->GetDeviceRemovedReason():hr;return false;}if(FAILED(hr)){lastDeviceError_=hr;return false;}return true;}

}
