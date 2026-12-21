#include <windows.h>
#include <shellapi.h>
#include <d3d11.h>
#include <dxgi.h>
#include <wrl/client.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cwchar>
#include <cwctype>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>

#include "generated_shaders.h"

using Microsoft::WRL::ComPtr;

namespace {
constexpr wchar_t kAppName[] = L"MateriumClock";
constexpr wchar_t kWindowClass[] = L"MateriumClock.RenderWindow";
constexpr wchar_t kConfigClass[] = L"MateriumClock.ConfigWindow";
constexpr wchar_t kRegistryPath[] = L"Software\\MateriumClock";
constexpr int kAutoMaterial = 12;
constexpr UINT ID_MATERIAL = 1101;
constexpr UINT ID_QUALITY = 1102;
constexpr UINT ID_CALM = 1103;

constexpr std::array<const wchar_t*, 13> kMaterialNames = {
    L"Ferrofluid",
    L"Gal / ciekły metal",
    L"Miód / smoła",
    L"Piasek kinetyczny / śnieg",
    L"Żel / galareta",
    L"Topione szkło",
    L"Piana mydlana",
    L"Oobleck",
    L"Lawa z skorupą",
    L"Płatki śniegu / kryształy",
    L"Wyładowania elektryczne",
    L"Tkanina / jedwab",
    L"Auto — zmiana co 30 s"
};
constexpr std::array<const wchar_t*, 4> kQualityNames = {
    L"Niska — 192²", L"Średnia — 256²", L"Wysoka — 384²", L"Ultra — 512²"
};
constexpr std::array<UINT, 4> kSimRes = {192, 256, 384, 512};

struct Settings {
    DWORD material = kAutoMaterial;
    DWORD quality = 1;
    DWORD calm = 0;
};

struct alignas(16) SimConstants {
    float resolution[2]{};
    float time{};
    float dt{};
    std::uint32_t mode{};
    std::uint32_t hour{};
    std::uint32_t minute{};
    std::uint32_t second{};
    float calm{};
    float quality{};
    float secondPulse{};
    float pad0{};
};
static_assert(sizeof(SimConstants) % 16 == 0);

std::wstring HrText(HRESULT hr) {
    wchar_t* msg = nullptr;
    FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
                   nullptr, static_cast<DWORD>(hr), 0, reinterpret_cast<LPWSTR>(&msg), 0, nullptr);
    std::wstring out = msg ? msg : L"Nieznany błąd";
    if (msg) LocalFree(msg);
    return out;
}

[[noreturn]] void ThrowHr(HRESULT hr, const char* where) {
    std::string text(where);
    text += " failed (HRESULT 0x";
    char hex[16]{};
    sprintf_s(hex, "%08X", static_cast<unsigned>(hr));
    text += hex;
    text += ")";
    throw std::runtime_error(text);
}

void CheckHr(HRESULT hr, const char* where) {
    if (FAILED(hr)) ThrowHr(hr, where);
}

Settings LoadSettings() {
    Settings s;
    HKEY key{};
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kRegistryPath, 0, KEY_QUERY_VALUE, &key) != ERROR_SUCCESS) return s;
    auto read = [key](const wchar_t* name, DWORD fallback) {
        DWORD type = 0, value = fallback, size = sizeof(value);
        if (RegQueryValueExW(key, name, nullptr, &type, reinterpret_cast<BYTE*>(&value), &size) != ERROR_SUCCESS || type != REG_DWORD)
            return fallback;
        return value;
    };
    s.material = std::min<DWORD>(read(L"Material", s.material), kAutoMaterial);
    s.quality = std::min<DWORD>(read(L"Quality", s.quality), 3);
    s.calm = read(L"Calm", s.calm) ? 1u : 0u;
    RegCloseKey(key);
    return s;
}

bool SaveSettings(const Settings& s) {
    HKEY key{};
    DWORD disposition{};
    if (RegCreateKeyExW(HKEY_CURRENT_USER, kRegistryPath, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &key, &disposition) != ERROR_SUCCESS)
        return false;
    auto write = [key](const wchar_t* name, DWORD value) {
        return RegSetValueExW(key, name, 0, REG_DWORD, reinterpret_cast<const BYTE*>(&value), sizeof(value)) == ERROR_SUCCESS;
    };
    const bool ok = write(L"Material", s.material) && write(L"Quality", s.quality) && write(L"Calm", s.calm);
    RegCloseKey(key);
    return ok;
}

class Renderer {
public:
    Renderer(HWND hwnd, Settings settings) : hwnd_(hwnd), settings_(settings) {
        CreateDevice();
        CreateShaders();
        CreateConstantBuffer();
        CreateSampler();
        Resize();
        CreateSimulationTextures();
        SYSTEMTIME st{};
        GetLocalTime(&st);
        lastSecond_ = st.wSecond;
        effectiveMode_ = ResolveMode(st);
        Reset(st);
        start_ = std::chrono::steady_clock::now();
        lastTick_ = start_;
    }

    void Resize() {
        if (!swap_) return;
        RECT rc{};
        GetClientRect(hwnd_, &rc);
        const UINT w = std::max<LONG>(1, rc.right - rc.left);
        const UINT h = std::max<LONG>(1, rc.bottom - rc.top);
        context_->OMSetRenderTargets(0, nullptr, nullptr);
        rtv_.Reset();
        HRESULT hr = swap_->ResizeBuffers(0, w, h, DXGI_FORMAT_UNKNOWN, 0);
        if (FAILED(hr)) return;
        ComPtr<ID3D11Texture2D> back;
        CheckHr(swap_->GetBuffer(0, IID_PPV_ARGS(&back)), "IDXGISwapChain::GetBuffer");
        CheckHr(device_->CreateRenderTargetView(back.Get(), nullptr, &rtv_), "CreateRenderTargetView");
    }

    void Tick() {
        auto now = std::chrono::steady_clock::now();
        double elapsed = std::chrono::duration<double>(now - start_).count();
        double frame = std::chrono::duration<double>(now - lastTick_).count();
        lastTick_ = now;
        frame = std::clamp(frame, 0.0, 0.10);

        SYSTEMTIME st{};
        GetLocalTime(&st);
        const UINT mode = ResolveMode(st);
        if (mode != effectiveMode_) {
            effectiveMode_ = mode;
            Reset(st);
            accumulator_ = 0.0;
        }
        if (st.wSecond != lastSecond_) {
            lastSecond_ = st.wSecond;
            secondPulse_ = 1.0f;
        }
        secondPulse_ *= std::exp(static_cast<float>(-frame * (settings_.calm ? 4.0 : 7.0)));

        const double fixed = settings_.calm ? (1.0 / 90.0) : (1.0 / 120.0);
        accumulator_ = std::min(accumulator_ + frame, 0.10);
        const int maxSteps = 2 + static_cast<int>(settings_.quality);
        int steps = 0;
        while (accumulator_ >= fixed && steps < maxSteps) {
            Step(static_cast<float>(elapsed), static_cast<float>(fixed), st);
            accumulator_ -= fixed;
            ++steps;
        }
        Render(static_cast<float>(elapsed), st);
    }

private:
    HWND hwnd_{};
    Settings settings_{};
    UINT simRes_{};
    UINT effectiveMode_{};
    UINT current_{};
    WORD lastSecond_{};
    float secondPulse_{};
    double accumulator_{};
    std::chrono::steady_clock::time_point start_{};
    std::chrono::steady_clock::time_point lastTick_{};

    ComPtr<ID3D11Device> device_;
    ComPtr<ID3D11DeviceContext> context_;
    ComPtr<IDXGISwapChain> swap_;
    ComPtr<ID3D11RenderTargetView> rtv_;
    ComPtr<ID3D11ComputeShader> initCS_;
    std::array<ComPtr<ID3D11ComputeShader>,12> simCS_;
    ComPtr<ID3D11VertexShader> vs_;
    ComPtr<ID3D11PixelShader> ps_;
    ComPtr<ID3D11Buffer> cb_;
    ComPtr<ID3D11SamplerState> sampler_;
    std::array<ComPtr<ID3D11Texture2D>,2> simTex_;
    std::array<ComPtr<ID3D11ShaderResourceView>,2> simSrv_;
    std::array<ComPtr<ID3D11UnorderedAccessView>,2> simUav_;

    UINT ResolveMode(const SYSTEMTIME& st) const {
        if (settings_.material < kAutoMaterial) return settings_.material;
        const unsigned total = static_cast<unsigned>(st.wMinute) * 60u + st.wSecond;
        return (total / 30u) % 12u;
    }

    void CreateDevice() {
        RECT rc{};
        GetClientRect(hwnd_, &rc);
        DXGI_SWAP_CHAIN_DESC sd{};
        sd.BufferDesc.Width = std::max<LONG>(1, rc.right - rc.left);
        sd.BufferDesc.Height = std::max<LONG>(1, rc.bottom - rc.top);
        sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        sd.BufferDesc.RefreshRate.Numerator = 60;
        sd.BufferDesc.RefreshRate.Denominator = 1;
        sd.SampleDesc.Count = 1;
        sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        sd.BufferCount = 2;
        sd.OutputWindow = hwnd_;
        sd.Windowed = TRUE;
        sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

        D3D_FEATURE_LEVEL requested[] = {D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0};
        D3D_FEATURE_LEVEL obtained{};
        UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
#ifdef _DEBUG
        flags |= D3D11_CREATE_DEVICE_DEBUG;
#endif
        HRESULT hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags,
            requested, ARRAYSIZE(requested), D3D11_SDK_VERSION, &sd, &swap_, &device_, &obtained, &context_);
        if (hr == E_INVALIDARG) {
            D3D_FEATURE_LEVEL only11[] = {D3D_FEATURE_LEVEL_11_0};
            hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags,
                only11, ARRAYSIZE(only11), D3D11_SDK_VERSION, &sd, &swap_, &device_, &obtained, &context_);
        }
        if (FAILED(hr)) {
            D3D_FEATURE_LEVEL only11[] = {D3D_FEATURE_LEVEL_11_0};
            hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_WARP, nullptr,
                D3D11_CREATE_DEVICE_BGRA_SUPPORT, only11, ARRAYSIZE(only11), D3D11_SDK_VERSION,
                &sd, &swap_, &device_, &obtained, &context_);
        }
        CheckHr(hr, "D3D11CreateDeviceAndSwapChain");
        if (obtained < D3D_FEATURE_LEVEL_11_0) throw std::runtime_error("Wymagany Direct3D feature level 11_0.");
    }

    void CreateShaders() {
        CheckHr(device_->CreateComputeShader(materium_shaders::init_cs, materium_shaders::init_cs_size, nullptr, &initCS_), "CreateComputeShader InitCS");
        constexpr std::array<const unsigned char*,12> blobs = {
            materium_shaders::sim_cs_0, materium_shaders::sim_cs_1, materium_shaders::sim_cs_2, materium_shaders::sim_cs_3,
            materium_shaders::sim_cs_4, materium_shaders::sim_cs_5, materium_shaders::sim_cs_6, materium_shaders::sim_cs_7,
            materium_shaders::sim_cs_8, materium_shaders::sim_cs_9, materium_shaders::sim_cs_10, materium_shaders::sim_cs_11
        };
        constexpr std::array<std::size_t,12> sizes = {
            materium_shaders::sim_cs_0_size, materium_shaders::sim_cs_1_size, materium_shaders::sim_cs_2_size, materium_shaders::sim_cs_3_size,
            materium_shaders::sim_cs_4_size, materium_shaders::sim_cs_5_size, materium_shaders::sim_cs_6_size, materium_shaders::sim_cs_7_size,
            materium_shaders::sim_cs_8_size, materium_shaders::sim_cs_9_size, materium_shaders::sim_cs_10_size, materium_shaders::sim_cs_11_size
        };
        for (std::size_t i=0; i<simCS_.size(); ++i) {
            CheckHr(device_->CreateComputeShader(blobs[i], sizes[i], nullptr, &simCS_[i]), "CreateComputeShader material");
        }
        CheckHr(device_->CreateVertexShader(materium_shaders::vs_main, materium_shaders::vs_main_size, nullptr, &vs_), "CreateVertexShader");
        CheckHr(device_->CreatePixelShader(materium_shaders::ps_main, materium_shaders::ps_main_size, nullptr, &ps_), "CreatePixelShader");
    }

    void CreateConstantBuffer() {
        D3D11_BUFFER_DESC bd{};
        bd.ByteWidth = sizeof(SimConstants);
        bd.Usage = D3D11_USAGE_DYNAMIC;
        bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        CheckHr(device_->CreateBuffer(&bd, nullptr, &cb_), "CreateBuffer constant");
    }

    void CreateSampler() {
        D3D11_SAMPLER_DESC sd{};
        sd.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
        sd.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
        sd.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
        sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
        sd.MaxLOD = D3D11_FLOAT32_MAX;
        CheckHr(device_->CreateSamplerState(&sd, &sampler_), "CreateSamplerState");
    }

    void CreateSimulationTextures() {
        simRes_ = kSimRes[std::min<DWORD>(settings_.quality, 3)];
        D3D11_TEXTURE2D_DESC td{};
        td.Width = simRes_;
        td.Height = simRes_;
        td.MipLevels = 1;
        td.ArraySize = 1;
        td.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
        td.SampleDesc.Count = 1;
        td.Usage = D3D11_USAGE_DEFAULT;
        td.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_UNORDERED_ACCESS;
        for (int i=0;i<2;i++) {
            CheckHr(device_->CreateTexture2D(&td, nullptr, &simTex_[i]), "CreateTexture2D simulation");
            CheckHr(device_->CreateShaderResourceView(simTex_[i].Get(), nullptr, &simSrv_[i]), "CreateShaderResourceView simulation");
            CheckHr(device_->CreateUnorderedAccessView(simTex_[i].Get(), nullptr, &simUav_[i]), "CreateUnorderedAccessView simulation");
        }
    }

    SimConstants MakeConstants(float time, float dt, const SYSTEMTIME& st) const {
        SimConstants c{};
        c.resolution[0] = static_cast<float>(simRes_);
        c.resolution[1] = static_cast<float>(simRes_);
        c.time = time;
        c.dt = dt;
        c.mode = effectiveMode_;
        c.hour = st.wHour;
        c.minute = st.wMinute;
        c.second = st.wSecond;
        c.calm = settings_.calm ? 1.0f : 0.0f;
        c.quality = static_cast<float>(settings_.quality);
        c.secondPulse = secondPulse_;
        return c;
    }

    void UploadConstants(const SimConstants& data) {
        D3D11_MAPPED_SUBRESOURCE map{};
        CheckHr(context_->Map(cb_.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &map), "Map constants");
        *static_cast<SimConstants*>(map.pData) = data;
        context_->Unmap(cb_.Get(), 0);
    }

    void Reset(const SYSTEMTIME& st) {
        current_ = 0;
        secondPulse_ = 0.0f;
        UploadConstants(MakeConstants(0.0f, 0.0f, st));
        ID3D11Buffer* cb = cb_.Get();
        ID3D11UnorderedAccessView* uav = simUav_[current_].Get();
        context_->CSSetShader(initCS_.Get(), nullptr, 0);
        context_->CSSetConstantBuffers(0, 1, &cb);
        context_->CSSetUnorderedAccessViews(0, 1, &uav, nullptr);
        const UINT groups = (simRes_ + 7) / 8;
        context_->Dispatch(groups, groups, 1);
        ID3D11UnorderedAccessView* nullUav = nullptr;
        context_->CSSetUnorderedAccessViews(0, 1, &nullUav, nullptr);
    }

    void Step(float time, float dt, const SYSTEMTIME& st) {
        const UINT next = current_ ^ 1u;
        UploadConstants(MakeConstants(time, dt, st));
        ID3D11Buffer* cb = cb_.Get();
        ID3D11ShaderResourceView* srv = simSrv_[current_].Get();
        ID3D11UnorderedAccessView* uav = simUav_[next].Get();
        context_->CSSetShader(simCS_[effectiveMode_].Get(), nullptr, 0);
        context_->CSSetConstantBuffers(0, 1, &cb);
        context_->CSSetShaderResources(0, 1, &srv);
        context_->CSSetUnorderedAccessViews(0, 1, &uav, nullptr);
        const UINT groups = (simRes_ + 7) / 8;
        context_->Dispatch(groups, groups, 1);
        ID3D11ShaderResourceView* nullSrv = nullptr;
        ID3D11UnorderedAccessView* nullUav = nullptr;
        context_->CSSetShaderResources(0, 1, &nullSrv);
        context_->CSSetUnorderedAccessViews(0, 1, &nullUav, nullptr);
        current_ = next;
    }

    void Render(float time, const SYSTEMTIME& st) {
        if (!rtv_) return;
        UploadConstants(MakeConstants(time, 0.0f, st));
        RECT rc{};
        GetClientRect(hwnd_, &rc);
        D3D11_VIEWPORT vp{};
        vp.Width = static_cast<float>(std::max<LONG>(1, rc.right - rc.left));
        vp.Height = static_cast<float>(std::max<LONG>(1, rc.bottom - rc.top));
        vp.MinDepth = 0.0f;
        vp.MaxDepth = 1.0f;
        context_->RSSetViewports(1, &vp);
        const float clear[4] = {0,0,0,1};
        context_->ClearRenderTargetView(rtv_.Get(), clear);
        ID3D11RenderTargetView* target = rtv_.Get();
        context_->OMSetRenderTargets(1, &target, nullptr);
        context_->IASetInputLayout(nullptr);
        context_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        context_->VSSetShader(vs_.Get(), nullptr, 0);
        context_->PSSetShader(ps_.Get(), nullptr, 0);
        ID3D11Buffer* cb = cb_.Get();
        context_->VSSetConstantBuffers(0, 1, &cb);
        context_->PSSetConstantBuffers(0, 1, &cb);
        ID3D11ShaderResourceView* srv = simSrv_[current_].Get();
        context_->PSSetShaderResources(0, 1, &srv);
        ID3D11SamplerState* smp = sampler_.Get();
        context_->PSSetSamplers(0, 1, &smp);
        context_->Draw(3, 0);
        ID3D11ShaderResourceView* nullSrv = nullptr;
        context_->PSSetShaderResources(0, 1, &nullSrv);
        HRESULT hr = swap_->Present(1, 0);
        if (hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET) {
            throw std::runtime_error("Sterownik D3D11 zresetował urządzenie.");
        }
    }
};

struct AppWindow {
    Renderer* renderer{};
    bool preview{};
    HWND previewParent{};
    POINT startCursor{};
    ULONGLONG startTick{};
};

LRESULT CALLBACK RenderWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    auto* app = reinterpret_cast<AppWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        app = static_cast<AppWindow*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(app));
    }
    switch (msg) {
    case WM_SIZE:
        if (app && app->renderer && wParam != SIZE_MINIMIZED) app->renderer->Resize();
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_SETCURSOR:
        if (app && !app->preview) { SetCursor(nullptr); return TRUE; }
        break;
    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:
    case WM_LBUTTONDOWN:
    case WM_RBUTTONDOWN:
    case WM_MBUTTONDOWN:
        if (app && !app->preview && GetTickCount64() - app->startTick > 500) DestroyWindow(hwnd);
        return 0;
    case WM_MOUSEMOVE:
        if (app && !app->preview && GetTickCount64() - app->startTick > 500) {
            POINT p{}; GetCursorPos(&p);
            if (std::abs(p.x-app->startCursor.x) > 4 || std::abs(p.y-app->startCursor.y) > 4) DestroyWindow(hwnd);
        }
        return 0;
    case WM_CLOSE:
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

struct ConfigState {
    Settings settings{};
    HFONT font{};
    HWND owner{};
};

void ApplyFont(HWND parent, HFONT font) {
    EnumChildWindows(parent, [](HWND child, LPARAM lp) -> BOOL {
        SendMessageW(child, WM_SETFONT, lp, TRUE);
        return TRUE;
    }, reinterpret_cast<LPARAM>(font));
}

void CenterWindow(HWND hwnd, HWND owner) {
    RECT wr{}; GetWindowRect(hwnd, &wr);
    RECT area{};
    if (owner && IsWindow(owner)) GetWindowRect(owner, &area);
    else SystemParametersInfoW(SPI_GETWORKAREA, 0, &area, 0);
    const int w = wr.right-wr.left, h = wr.bottom-wr.top;
    const int x = area.left + std::max<LONG>(0, (area.right-area.left-w)/2);
    const int y = area.top + std::max<LONG>(0, (area.bottom-area.top-h)/2);
    SetWindowPos(hwnd, nullptr, x, y, 0, 0, SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);
}

LRESULT CALLBACK ConfigWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    auto* state = reinterpret_cast<ConfigState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        state = static_cast<ConfigState*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(state));
    }
    switch (msg) {
    case WM_CREATE: {
        state->font = CreateFontW(-16,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,
                                  CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH|FF_DONTCARE,L"Segoe UI");
        CreateWindowW(L"STATIC", L"Materiał", WS_CHILD|WS_VISIBLE, 18,18,120,22, hwnd,nullptr,nullptr,nullptr);
        HWND mat = CreateWindowW(L"COMBOBOX", nullptr, WS_CHILD|WS_VISIBLE|WS_TABSTOP|CBS_DROPDOWNLIST|WS_VSCROLL,
                                 18,42,364,300, hwnd,reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_MATERIAL)),nullptr,nullptr);
        for (auto* name : kMaterialNames) SendMessageW(mat, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(name));
        SendMessageW(mat, CB_SETCURSEL, state->settings.material, 0);

        CreateWindowW(L"STATIC", L"Jakość symulacji", WS_CHILD|WS_VISIBLE, 18,82,160,22, hwnd,nullptr,nullptr,nullptr);
        HWND qual = CreateWindowW(L"COMBOBOX", nullptr, WS_CHILD|WS_VISIBLE|WS_TABSTOP|CBS_DROPDOWNLIST,
                                  18,106,364,180, hwnd,reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_QUALITY)),nullptr,nullptr);
        for (auto* name : kQualityNames) SendMessageW(qual, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(name));
        SendMessageW(qual, CB_SETCURSEL, state->settings.quality, 0);

        HWND calm = CreateWindowW(L"BUTTON", L"Tryb spokojny — mniej błysków i słabsze impulsy",
                                  WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_AUTOCHECKBOX,18,150,364,28,
                                  hwnd,reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_CALM)),nullptr,nullptr);
        SendMessageW(calm, BM_SETCHECK, state->settings.calm ? BST_CHECKED : BST_UNCHECKED, 0);

        CreateWindowW(L"STATIC", L"Ustawienia zapisują się w HKCU\\Software\\MateriumClock.",
                      WS_CHILD|WS_VISIBLE,18,190,364,38,hwnd,nullptr,nullptr,nullptr);
        CreateWindowW(L"BUTTON", L"Zapisz", WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_DEFPUSHBUTTON,
                      206,236,84,38,hwnd,reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDOK)),nullptr,nullptr);
        CreateWindowW(L"BUTTON", L"Anuluj", WS_CHILD|WS_VISIBLE|WS_TABSTOP,
                      298,236,84,38,hwnd,reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDCANCEL)),nullptr,nullptr);
        ApplyFont(hwnd,state->font);
        CenterWindow(hwnd,state->owner);
        return 0;
    }
    case WM_COMMAND:
        if (LOWORD(wParam) == IDOK) {
            LRESULT mat = SendDlgItemMessageW(hwnd, ID_MATERIAL, CB_GETCURSEL, 0, 0);
            LRESULT qual = SendDlgItemMessageW(hwnd, ID_QUALITY, CB_GETCURSEL, 0, 0);
            if (mat >= 0) state->settings.material = static_cast<DWORD>(mat);
            if (qual >= 0) state->settings.quality = static_cast<DWORD>(qual);
            state->settings.calm = SendDlgItemMessageW(hwnd, ID_CALM, BM_GETCHECK, 0, 0) == BST_CHECKED ? 1u : 0u;
            if (!SaveSettings(state->settings)) {
                MessageBoxW(hwnd,L"Nie udało się zapisać ustawień w rejestrze użytkownika.",kAppName,MB_OK|MB_ICONERROR);
                return 0;
            }
            DestroyWindow(hwnd);
            return 0;
        }
        if (LOWORD(wParam) == IDCANCEL) { DestroyWindow(hwnd); return 0; }
        break;
    case WM_KEYDOWN:
        if (wParam == VK_ESCAPE) { DestroyWindow(hwnd); return 0; }
        break;
    case WM_CLOSE:
        DestroyWindow(hwnd); return 0;
    case WM_DESTROY:
        if (state && state->font) { DeleteObject(state->font); state->font=nullptr; }
        PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(hwnd,msg,wParam,lParam);
}

void RegisterClasses(HINSTANCE instance) {
    WNDCLASSEXW wc{sizeof(wc)};
    wc.hInstance = instance;
    wc.lpfnWndProc = RenderWndProc;
    wc.lpszClassName = kWindowClass;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
    wc.style = CS_HREDRAW|CS_VREDRAW|CS_OWNDC;
    if (!RegisterClassExW(&wc) && GetLastError()!=ERROR_CLASS_ALREADY_EXISTS) throw std::runtime_error("RegisterClass render failed");

    WNDCLASSEXW cc{sizeof(cc)};
    cc.hInstance=instance;
    cc.lpfnWndProc=ConfigWndProc;
    cc.lpszClassName=kConfigClass;
    cc.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    cc.hbrBackground=reinterpret_cast<HBRUSH>(COLOR_WINDOW+1);
    if (!RegisterClassExW(&cc) && GetLastError()!=ERROR_CLASS_ALREADY_EXISTS) throw std::runtime_error("RegisterClass config failed");
}

int RunConfig(HINSTANCE instance, HWND owner) {
    ConfigState state{};
    state.settings=LoadSettings(); state.owner=owner;
    HWND hwnd=CreateWindowExW(WS_EX_DLGMODALFRAME|WS_EX_CONTROLPARENT,kConfigClass,L"MateriumClock — ustawienia",
                              WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU, CW_USEDEFAULT,CW_USEDEFAULT,418,322,
                              owner,nullptr,instance,&state);
    if (!hwnd) return 1;
    ShowWindow(hwnd,SW_SHOW); UpdateWindow(hwnd);
    MSG msg{};
    while (GetMessageW(&msg,nullptr,0,0)>0) {
        if (!IsDialogMessageW(hwnd,&msg)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    }
    return 0;
}

int RunSaver(HINSTANCE instance, HWND previewParent) {
    Settings settings=LoadSettings();
    AppWindow app{};
    app.preview = previewParent && IsWindow(previewParent);
    app.previewParent = previewParent;
    app.startTick=GetTickCount64();
    GetCursorPos(&app.startCursor);

    DWORD style{}; DWORD exStyle=0; int x=0,y=0,w=640,h=360; HWND parent=nullptr;
    if (app.preview) {
        RECT rc{}; GetClientRect(previewParent,&rc);
        style=WS_CHILD|WS_VISIBLE|WS_CLIPSIBLINGS|WS_CLIPCHILDREN;
        parent=previewParent; w=std::max<LONG>(1,rc.right); h=std::max<LONG>(1,rc.bottom);
    } else {
        HMONITOR mon=MonitorFromPoint(POINT{0,0},MONITOR_DEFAULTTOPRIMARY);
        MONITORINFO mi{sizeof(mi)}; GetMonitorInfoW(mon,&mi);
        x=mi.rcMonitor.left; y=mi.rcMonitor.top; w=mi.rcMonitor.right-mi.rcMonitor.left; h=mi.rcMonitor.bottom-mi.rcMonitor.top;
        style=WS_POPUP|WS_VISIBLE|WS_CLIPSIBLINGS|WS_CLIPCHILDREN;
        exStyle=WS_EX_TOPMOST|WS_EX_TOOLWINDOW;
    }
    HWND hwnd=CreateWindowExW(exStyle,kWindowClass,kAppName,style,x,y,w,h,parent,nullptr,instance,&app);
    if (!hwnd) return 1;
    if (!app.preview) {
        ShowWindow(hwnd,SW_SHOWMAXIMIZED);
        SetForegroundWindow(hwnd);
        SetFocus(hwnd);
        ShowCursor(FALSE);
    }

    try {
        Renderer renderer(hwnd,settings);
        app.renderer=&renderer;
        MSG msg{};
        bool running=true;
        while (running) {
            while (PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)) {
                if (msg.message==WM_QUIT) { running=false; break; }
                TranslateMessage(&msg); DispatchMessageW(&msg);
            }
            if (!running) break;
            if (app.preview && !IsWindow(previewParent)) break;
            renderer.Tick();
            Sleep(1);
        }
        app.renderer=nullptr;
    } catch (const std::exception& e) {
        std::wstring message=L"MateriumClock nie wystartował.\n\n";
        int len=MultiByteToWideChar(CP_UTF8,0,e.what(),-1,nullptr,0);
        std::wstring converted(static_cast<size_t>(std::max(1,len)),L'\0');
        MultiByteToWideChar(CP_UTF8,0,e.what(),-1,converted.data(),len);
        message+=converted.c_str();
        OutputDebugStringW(message.c_str());
        if (!app.preview) MessageBoxW(nullptr,message.c_str(),kAppName,MB_OK|MB_ICONERROR|MB_TOPMOST);
    }
    if (!app.preview) ShowCursor(TRUE);
    if (IsWindow(hwnd)) DestroyWindow(hwnd);
    return 0;
}

enum class LaunchMode { Config, Saver, Preview };
struct Launch { LaunchMode mode=LaunchMode::Config; HWND parent=nullptr; };

std::wstring Lower(std::wstring v) {
    std::transform(v.begin(),v.end(),v.begin(),[](wchar_t c){return static_cast<wchar_t>(towlower(c));});
    return v;
}

HWND ParseHwnd(const wchar_t* text) {
    if (!text || !*text) return nullptr;
    wchar_t* end=nullptr;
    unsigned long long value=wcstoull(text,&end,0);
    if (end==text) return nullptr;
    return reinterpret_cast<HWND>(static_cast<ULONG_PTR>(value));
}

Launch ParseLaunch() {
    int argc=0;
    LPWSTR* argv=CommandLineToArgvW(GetCommandLineW(),&argc);
    Launch out{};
    if (!argv || argc<2) { if(argv)LocalFree(argv); return out; }
    std::wstring a=Lower(argv[1]);
    if (!a.empty() && (a[0]=='/' || a[0]=='-')) a.erase(a.begin());
    if (a==L"s") out.mode=LaunchMode::Saver;
    else if (a.rfind(L"p",0)==0) {
        out.mode=LaunchMode::Preview;
        const wchar_t* p=nullptr;
        auto colon=a.find(L':');
        if (colon!=std::wstring::npos && colon+1<a.size()) p=a.c_str()+colon+1;
        else if (argc>=3) p=argv[2];
        out.parent=ParseHwnd(p);
    } else if (a.rfind(L"c",0)==0) {
        out.mode=LaunchMode::Config;
        const wchar_t* p=nullptr;
        auto colon=a.find(L':');
        if (colon!=std::wstring::npos && colon+1<a.size()) p=a.c_str()+colon+1;
        else if (argc>=3) p=argv[2];
        out.parent=ParseHwnd(p);
    }
    LocalFree(argv);
    return out;
}
} // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    try {
        SetProcessDPIAware();
        RegisterClasses(instance);
        Launch launch=ParseLaunch();
        if (launch.mode==LaunchMode::Saver) return RunSaver(instance,nullptr);
        if (launch.mode==LaunchMode::Preview) {
            if (!launch.parent || !IsWindow(launch.parent)) return 0;
            return RunSaver(instance,launch.parent);
        }
        return RunConfig(instance,launch.parent);
    } catch (const std::exception& e) {
        std::string s=e.what();
        int len=MultiByteToWideChar(CP_UTF8,0,s.c_str(),-1,nullptr,0);
        std::wstring w(static_cast<size_t>(std::max(1,len)),L'\0');
        MultiByteToWideChar(CP_UTF8,0,s.c_str(),-1,w.data(),len);
        MessageBoxW(nullptr,w.c_str(),kAppName,MB_OK|MB_ICONERROR);
        return 1;
    }
}

