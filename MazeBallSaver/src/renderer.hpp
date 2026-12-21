#pragma once
#include "physics.hpp"
#include <d3d11.h>
#include <wrl/client.h>
#include <DirectXMath.h>
#include <cstdint>
#include <vector>

namespace mb {
using Microsoft::WRL::ComPtr;

struct CameraState {
    Vec3 posLocal{0,-18,18};
    Vec3 targetLocal{0,0,0};
    float projectionMix{0.f};
    float orthoWidth{28.f};
    float fovDeg{50.f};
    float wallGrowth{0.f};
    float reveal{0.f};
    float blueprint{1.f};
    float brightness{1.f};
    float finishBurst{0.f};
};

struct RenderSettings {
    int palette{0};
    int ballMaterial{0};
    bool calm{false};
    int qualityLevel{3}; // 1..4
};

class Renderer {
public:
    Renderer()=default;
    ~Renderer();
    bool initialize(HWND hwnd,int width,int height,int qualityLevel);
    bool resize(int width,int height);
    void shutdown();
    bool rebuildMaze(const Maze& maze,int palette);
    bool render(const Maze& maze,const PhysicsWorld& physics,const CameraState& camera,const RenderSettings& settings);
    bool present(bool vsync);
    bool deviceLost() const{return deviceLost_;}
    HRESULT lastDeviceError() const{return lastDeviceError_;}
    bool setQualityLevel(int q);
    int qualityLevel() const{return qualityLevel_;}
    float lastGpuProxyMs() const{return lastGpuProxyMs_;}

private:
    struct Vertex{float px,py,pz,nx,ny,nz,u,v,r,g,b,a,material,reveal,baseZ,wall;};
    struct FrameCB;
    struct TrailCB;
    struct PostCB;

    HWND hwnd_{};int width_{1},height_{1};int renderW_{1},renderH_{1};int qualityLevel_{3};float renderScale_{0.82f};
    bool deviceLost_{false};HRESULT lastDeviceError_{S_OK};float lastGpuProxyMs_{0};
    uint64_t mazeSeed_{0};int mazePalette_{-1};float prevBallU_{0.5f},prevBallV_{0.5f};

    ComPtr<ID3D11Device> dev_;ComPtr<ID3D11DeviceContext> ctx_;ComPtr<IDXGISwapChain> swap_;
    ComPtr<ID3D11RenderTargetView> backRtv_;
    ComPtr<ID3D11Texture2D> sceneTex_,auxTex_,depthTex_;
    ComPtr<ID3D11RenderTargetView> sceneRtv_,auxRtv_;
    ComPtr<ID3D11ShaderResourceView> sceneSrv_,auxSrv_;
    ComPtr<ID3D11DepthStencilView> depthDsv_;
    ComPtr<ID3D11Texture2D> shadowTex_;ComPtr<ID3D11ShaderResourceView> shadowSrv_;ComPtr<ID3D11DepthStencilView> shadowDsv_[2];
    ComPtr<ID3D11Texture2D> trailTex_[2];ComPtr<ID3D11ShaderResourceView> trailSrv_[2];ComPtr<ID3D11UnorderedAccessView> trailUav_[2];int trailRead_{0};int trailW_{256},trailH_{144};
    ComPtr<ID3D11Buffer> sceneVb_,sceneIb_,sphereVb_,sphereIb_;
    UINT sceneIndexCount_{0},sphereIndexCount_{0};
    ComPtr<ID3D11Buffer> frameCb_,trailCb_,postCb_;
    ComPtr<ID3D11VertexShader> sceneVs_,shadowVs_,postVs_;
    ComPtr<ID3D11PixelShader> scenePs_,postPs_;
    ComPtr<ID3D11ComputeShader> trailCs_;
    ComPtr<ID3D11InputLayout> layout_;
    ComPtr<ID3D11SamplerState> linearSampler_,shadowSampler_;
    ComPtr<ID3D11RasterizerState> raster_,shadowRaster_;
    ComPtr<ID3D11DepthStencilState> depthState_,depthOff_;
    ComPtr<ID3D11BlendState> opaqueBlend_;

    bool createDevice();
    bool createBackBuffer();
    bool createTargets();
    bool createShaders();
    bool createStates();
    bool createConstantBuffers();
    bool createSphere();
    void destroySizeDependent();
    void updateFrameCB(const Maze& maze,const PhysicsWorld& physics,const CameraState& camera,const RenderSettings& settings,const DirectX::XMMATRIX& objectWorld,int objectKind,int shadowCascade=-1);
    void drawSceneGeometry(bool shadowPass);
    void drawSphereObject(const DirectX::XMMATRIX& world,bool shadowPass,int objectKind);
    void updateTrail(const PhysicsWorld& physics,const CameraState& camera,const RenderSettings& settings,const DirectX::XMMATRIX& board,const DirectX::XMMATRIX& view,const DirectX::XMMATRIX& proj,float ballU,float ballV,float velU,float velV);
    void drawPost(const PhysicsWorld& physics,const CameraState& camera,const RenderSettings& settings,float ballU,float ballV,float velU,float velV);
    static bool compileShader(const char* src,const char* entry,const char* target,ComPtr<ID3DBlob>& blob);
};

}
