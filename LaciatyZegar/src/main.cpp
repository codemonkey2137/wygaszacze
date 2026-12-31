#define NOMINMAX
#include <windows.h>
#include <objidl.h>
#include <windowsx.h>
#include <gdiplus.h>
#include <shellapi.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cwchar>
#include <memory>
#include <random>
#include <string>
#include <vector>

#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "shell32.lib")

using namespace Gdiplus;

namespace {
constexpr wchar_t kAppName[] = L"Łaciaty Zegar";
constexpr wchar_t kWindowClass[] = L"LaciatyZegarScreenSaver";
constexpr wchar_t kConfigClass[] = L"LaciatyZegarConfig";
constexpr wchar_t kRegPath[] = L"Software\\LaciatyZegar";
constexpr UINT_PTR kRenderTimer = 1;
constexpr UINT kFrameMs = 33;
constexpr int kIdCoat = 1001;
constexpr int kIdQuality = 1002;
constexpr int kIdSeconds = 1003;
constexpr int kId24h = 1004;
constexpr int kIdMotion = 1005;
constexpr int kIdCalm = 1006;
constexpr float kPi = 3.14159265358979323846f;

struct Settings {
    int coat = 0;
    int quality = 1;
    bool showSeconds = true;
    bool use24h = true;
    bool motion = true;
    bool calm = false;
};

struct Coat {
    Color baseTop;
    Color baseBottom;
    Color patch;
    Color patchEdge;
    Color digitBase;
    Color digitSpot;
    Color outline;
};

struct Spot {
    float x{};
    float y{};
    float rx{};
    float ry{};
    float phase{};
    float speed{};
    float rot{};
    int points{};
    std::array<float, 14> radius{};
};

struct MonitorRectF {
    RectF rect;
};

Settings gSettings;
HINSTANCE gInstance{};
ULONG_PTR gGdiToken{};
bool gPreview = false;
bool gScreenSaver = false;
POINT gInitialMouse{};
bool gMouseArmed = false;
std::chrono::steady_clock::time_point gStarted;
std::vector<MonitorRectF> gMonitors;

DWORD ReadDword(HKEY key, const wchar_t* name, DWORD fallback) {
    DWORD value = fallback;
    DWORD size = sizeof(value);
    DWORD type = REG_DWORD;
    if (RegQueryValueExW(key, name, nullptr, &type, reinterpret_cast<BYTE*>(&value), &size) != ERROR_SUCCESS || type != REG_DWORD) {
        return fallback;
    }
    return value;
}

Settings LoadSettings() {
    Settings s;
    HKEY key{};
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kRegPath, 0, KEY_READ, &key) == ERROR_SUCCESS) {
        s.coat = static_cast<int>(ReadDword(key, L"Coat", 0));
        s.quality = static_cast<int>(ReadDword(key, L"Quality", 1));
        s.showSeconds = ReadDword(key, L"ShowSeconds", 1) != 0;
        s.use24h = ReadDword(key, L"Use24h", 1) != 0;
        s.motion = ReadDword(key, L"Motion", 1) != 0;
        s.calm = ReadDword(key, L"Calm", 0) != 0;
        RegCloseKey(key);
    }
    s.coat = std::clamp(s.coat, 0, 3);
    s.quality = std::clamp(s.quality, 0, 3);
    return s;
}

void WriteDword(HKEY key, const wchar_t* name, DWORD value) {
    RegSetValueExW(key, name, 0, REG_DWORD, reinterpret_cast<const BYTE*>(&value), sizeof(value));
}

void SaveSettings(const Settings& s) {
    HKEY key{};
    DWORD disp{};
    if (RegCreateKeyExW(HKEY_CURRENT_USER, kRegPath, 0, nullptr, 0, KEY_WRITE, nullptr, &key, &disp) == ERROR_SUCCESS) {
        WriteDword(key, L"Coat", static_cast<DWORD>(s.coat));
        WriteDword(key, L"Quality", static_cast<DWORD>(s.quality));
        WriteDword(key, L"ShowSeconds", s.showSeconds ? 1u : 0u);
        WriteDword(key, L"Use24h", s.use24h ? 1u : 0u);
        WriteDword(key, L"Motion", s.motion ? 1u : 0u);
        WriteDword(key, L"Calm", s.calm ? 1u : 0u);
        RegCloseKey(key);
    }
}

Coat GetCoat(int mode) {
    switch (mode) {
        case 1:
            return {Color(255, 246, 239, 218), Color(255, 220, 207, 183), Color(255, 73, 42, 24), Color(255, 40, 23, 14), Color(255, 58, 31, 16), Color(255, 245, 231, 205), Color(235, 255, 247, 224)};
        case 2:
            return {Color(255, 250, 241, 220), Color(255, 225, 209, 179), Color(255, 151, 59, 31), Color(255, 87, 30, 18), Color(255, 122, 42, 23), Color(255, 252, 235, 206), Color(235, 255, 246, 223)};
        case 3:
            return {Color(255, 37, 39, 43), Color(255, 17, 18, 21), Color(255, 221, 223, 215), Color(255, 155, 158, 153), Color(255, 226, 228, 219), Color(255, 33, 35, 38), Color(240, 14, 15, 17)};
        default:
            return {Color(255, 249, 246, 232), Color(255, 226, 221, 203), Color(255, 20, 20, 18), Color(255, 4, 4, 4), Color(255, 15, 15, 14), Color(255, 246, 242, 226), Color(235, 255, 251, 235)};
    }
}

std::vector<Spot> MakeSpots(std::uint32_t seed, int count, float minR, float maxR) {
    std::mt19937 rng(seed);
    std::uniform_real_distribution<float> d01(0.0f, 1.0f);
    std::uniform_real_distribution<float> dx(-0.08f, 1.08f);
    std::uniform_real_distribution<float> dr(minR, maxR);
    std::uniform_real_distribution<float> aspect(0.55f, 1.15f);
    std::uniform_real_distribution<float> jag(0.72f, 1.28f);
    std::uniform_int_distribution<int> pc(8, 13);
    std::vector<Spot> out;
    out.reserve(static_cast<size_t>(count));
    for (int i = 0; i < count; ++i) {
        Spot s;
        s.x = dx(rng);
        s.y = dx(rng);
        s.rx = dr(rng);
        s.ry = s.rx * aspect(rng);
        s.phase = d01(rng) * 2.0f * kPi;
        s.speed = 0.055f + d01(rng) * 0.095f;
        s.rot = d01(rng) * 2.0f * kPi;
        s.points = pc(rng);
        for (int p = 0; p < s.points; ++p) s.radius[static_cast<size_t>(p)] = jag(rng);
        out.push_back(s);
    }
    return out;
}

class Renderer {
public:
    Renderer() : bgSpots_(MakeSpots(0xC0FFEEu, 46, 0.055f, 0.17f)), clockSpots_(MakeSpots(0xB00B1Eu, 32, 0.035f, 0.095f)) {}

    void Resize(int w, int h, const Settings& settings) {
        if (w <= 0 || h <= 0) return;
        if (w == windowW_ && h == windowH_ && settings.quality == quality_) return;
        windowW_ = w;
        windowH_ = h;
        quality_ = settings.quality;
        float capW = 2560.0f;
        float capH = 1440.0f;
        if (quality_ == 0) { capW = 10000.0f; capH = 10000.0f; }
        if (quality_ == 2) { capW = 1600.0f; capH = 900.0f; }
        if (quality_ == 3) { capW = 960.0f; capH = 540.0f; }
        const float scale = std::min({1.0f, capW / static_cast<float>(w), capH / static_cast<float>(h)});
        renderW_ = std::max(320, static_cast<int>(std::lround(w * scale)));
        renderH_ = std::max(180, static_cast<int>(std::lround(h * scale)));
        frame_ = std::make_unique<Bitmap>(renderW_, renderH_, PixelFormat32bppPARGB);
        fur_ = std::make_unique<Bitmap>(renderW_, renderH_, PixelFormat32bppPARGB);
        BuildFur(settings);
    }

    void Render(HDC hdc, int w, int h, const Settings& settings) {
        Resize(w, h, settings);
        if (!frame_ || frame_->GetLastStatus() != Ok) return;
        const auto now = std::chrono::steady_clock::now();
        const float t = std::chrono::duration<float>(now - gStarted).count();
        Graphics g(frame_.get());
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetCompositingMode(CompositingModeSourceOver);
        g.SetCompositingQuality(CompositingQualityHighQuality);
        g.SetPixelOffsetMode(PixelOffsetModeHighQuality);
        g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);

        DrawHide(g, settings, t);
        DrawClocks(g, settings, t);

        Graphics out(hdc);
        out.SetCompositingMode(CompositingModeSourceCopy);
        out.SetInterpolationMode(InterpolationModeHighQualityBicubic);
        out.SetPixelOffsetMode(PixelOffsetModeHighQuality);
        out.DrawImage(frame_.get(), Rect(0, 0, w, h), 0, 0, renderW_, renderH_, UnitPixel);
    }

private:
    int windowW_{};
    int windowH_{};
    int renderW_{};
    int renderH_{};
    int quality_ = -1;
    std::unique_ptr<Bitmap> frame_;
    std::unique_ptr<Bitmap> fur_;
    std::vector<Spot> bgSpots_;
    std::vector<Spot> clockSpots_;

    void BuildFur(const Settings& settings) {
        if (!fur_) return;
        Graphics g(fur_.get());
        g.SetCompositingMode(CompositingModeSourceCopy);
        g.Clear(Color(0, 0, 0, 0));
        g.SetCompositingMode(CompositingModeSourceOver);
        std::mt19937 rng(0xA11CEu + static_cast<std::uint32_t>(settings.coat) * 97u + static_cast<std::uint32_t>(quality_) * 313u);
        std::uniform_real_distribution<float> x(0.0f, static_cast<float>(renderW_));
        std::uniform_real_distribution<float> y(0.0f, static_cast<float>(renderH_));
        std::uniform_real_distribution<float> len(1.0f, 4.5f);
        std::uniform_real_distribution<float> alpha(4.0f, 15.0f);
        const int n = quality_ == 3 ? 700 : quality_ == 2 ? 1200 : 2200;
        for (int i = 0; i < n; ++i) {
            const float xx = x(rng), yy = y(rng), ll = len(rng);
            Pen p(Color(static_cast<BYTE>(alpha(rng)), 40, 34, 27), 0.7f);
            g.DrawLine(&p, xx, yy, xx + ll * 0.35f, yy + ll);
        }
    }

    void MakeSpotPath(GraphicsPath& path, const Spot& s, const RectF& area, float t, const Settings& settings, bool local) const {
        const float move = settings.motion ? (settings.calm ? 0.0015f : 0.0040f) : 0.0f;
        const float breathe = settings.motion ? (settings.calm ? 0.008f : 0.022f) : 0.0f;
        const float cx = area.X + s.x * area.Width + std::sin(t * s.speed + s.phase) * area.Width * move;
        const float cy = area.Y + s.y * area.Height + std::cos(t * s.speed * 0.83f + s.phase * 1.7f) * area.Height * move;
        const float br = 1.0f + std::sin(t * (local ? 0.31f : 0.19f) + s.phase) * breathe;
        const float rx = s.rx * area.Width * br;
        const float ry = s.ry * area.Height * br;
        std::vector<PointF> pts(static_cast<size_t>(s.points));
        const float rot = s.rot + (settings.motion ? std::sin(t * 0.07f + s.phase) * 0.07f : 0.0f);
        for (int i = 0; i < s.points; ++i) {
            const float a = rot + 2.0f * kPi * static_cast<float>(i) / static_cast<float>(s.points);
            const float r = s.radius[static_cast<size_t>(i)];
            pts[static_cast<size_t>(i)] = PointF(cx + std::cos(a) * rx * r, cy + std::sin(a) * ry * r);
        }
        path.Reset();
        path.AddClosedCurve(pts.data(), s.points, 0.58f);
    }

    void DrawHide(Graphics& g, const Settings& settings, float t) {
        const Coat coat = GetCoat(settings.coat);
        LinearGradientBrush bg(Point(0, 0), Point(0, renderH_), coat.baseTop, coat.baseBottom);
        g.FillRectangle(&bg, 0, 0, renderW_, renderH_);
        RectF area(0.0f, 0.0f, static_cast<float>(renderW_), static_cast<float>(renderH_));
        SolidBrush patch(coat.patch);
        SolidBrush softShadow(Color(36, 0, 0, 0));
        Pen edge(coat.patchEdge, std::max(0.7f, renderH_ / 1400.0f));
        for (const Spot& s : bgSpots_) {
            GraphicsPath path;
            MakeSpotPath(path, s, area, t, settings, false);
            Matrix shadow;
            shadow.Translate(std::max(1.0f, renderW_ / 1200.0f), std::max(1.0f, renderH_ / 900.0f));
            GraphicsPath shifted;
            shifted.AddPath(&path, FALSE);
            shifted.Transform(&shadow);
            g.FillPath(&softShadow, &shifted);
            g.FillPath(&patch, &path);
            RectF bounds; path.GetBounds(&bounds);
            if (bounds.Width > 1 && bounds.Height > 1) {
                LinearGradientBrush gloss(PointF(bounds.X, bounds.Y), PointF(bounds.X+bounds.Width*.65f, bounds.Y+bounds.Height), Color(95,255,243,216), Color(105,0,0,0));
                g.FillPath(&gloss, &path);
            }
            g.DrawPath(&edge, &path);
        }
        if (fur_) g.DrawImage(fur_.get(), 0, 0, renderW_, renderH_);

        LinearGradientBrush sheen(Point(0, 0), Point(renderW_, renderH_), Color(22, 255, 255, 255), Color(0, 255, 255, 255));
        g.FillRectangle(&sheen, 0, 0, renderW_, renderH_);
    }

    std::wstring TimeString(const Settings& settings) const {
        SYSTEMTIME st{};
        GetLocalTime(&st);
        int hour = st.wHour;
        if (!settings.use24h) {
            hour %= 12;
            if (hour == 0) hour = 12;
        }
        wchar_t buf[32]{};
        if (settings.showSeconds) {
            swprintf_s(buf, L"%02d:%02d:%02d", hour, st.wMinute, st.wSecond);
        } else {
            swprintf_s(buf, L"%02d:%02d", hour, st.wMinute);
        }
        return buf;
    }

    void BuildClockPath(GraphicsPath& path, const std::wstring& text, const RectF& mon) const {
        FontFamily family(L"Arial Black");
        if (family.GetLastStatus() != Ok) {
            FontFamily fallback(L"Segoe UI");
            BuildClockPathWithFamily(path, text, mon, fallback);
            return;
        }
        BuildClockPathWithFamily(path, text, mon, family);
    }

    void BuildClockPathWithFamily(GraphicsPath& path, const std::wstring& text, const RectF& mon, FontFamily& family) const {
        StringFormat fmt;
        fmt.SetAlignment(StringAlignmentCenter);
        fmt.SetLineAlignment(StringAlignmentCenter);
        fmt.SetFormatFlags(StringFormatFlagsNoWrap);
        path.Reset();
        const float em = std::min(mon.Height * 0.285f, mon.Width * (text.size() >= 8 ? 0.153f : 0.215f));
        RectF box(mon.X + mon.Width * 0.035f, mon.Y + mon.Height * 0.315f, mon.Width * 0.93f, mon.Height * 0.37f);
        path.AddString(text.c_str(), -1, &family, FontStyleBold, em, box, &fmt);
    }

    void DrawClocks(Graphics& g, const Settings& settings, float t) {
        const Coat coat = GetCoat(settings.coat);
        const std::wstring time = TimeString(settings);
        const float sx = static_cast<float>(renderW_) / static_cast<float>(std::max(1, windowW_));
        const float sy = static_cast<float>(renderH_) / static_cast<float>(std::max(1, windowH_));
        const std::vector<MonitorRectF>& mons = gPreview ? PreviewMonitor() : gMonitors;
        for (const auto& m : mons) {
            RectF mon(m.rect.X * sx, m.rect.Y * sy, m.rect.Width * sx, m.rect.Height * sy);
            GraphicsPath clockPath;
            BuildClockPath(clockPath, time, mon);
            if (clockPath.GetPointCount() == 0) continue;

            Region oldClip;
            g.GetClip(&oldClip);
            SolidBrush shadow(Color(105, 0, 0, 0));
            Pen shadowStroke(Color(115, 0, 0, 0), std::max(5.0f, mon.Height * 0.012f));
            g.DrawPath(&shadowStroke, &clockPath);

            SolidBrush fill(coat.digitBase);
            g.FillPath(&fill, &clockPath);
            g.SetClip(&clockPath, CombineModeReplace);
            SolidBrush spotBrush(coat.digitSpot);
            for (const Spot& s : clockSpots_) {
                GraphicsPath sp;
                MakeSpotPath(sp, s, mon, t * 1.18f, settings, true);
                g.FillPath(&spotBrush, &sp);
            }
            if (fur_) {
                ColorMatrix cm = {
                    1,0,0,0,0,
                    0,1,0,0,0,
                    0,0,1,0,0,
                    0,0,0,0.28f,0,
                    0,0,0,0,1
                };
                ImageAttributes ia;
                ia.SetColorMatrix(&cm);
                g.DrawImage(fur_.get(), Rect(0, 0, renderW_, renderH_), 0, 0, renderW_, renderH_, UnitPixel, &ia);
            }
            g.SetClip(&oldClip, CombineModeReplace);

            Pen outline(coat.outline, std::max(2.2f, mon.Height * 0.0058f));
            outline.SetLineJoin(LineJoinRound);
            g.DrawPath(&outline, &clockPath);
            Pen inner(Color(105, 255, 244, 224), std::max(0.7f, mon.Height * 0.0014f));
            g.DrawPath(&inner, &clockPath);
        }
    }

    const std::vector<MonitorRectF>& PreviewMonitor() const {
        static std::vector<MonitorRectF> one;
        one.clear();
        one.push_back({RectF(0.0f, 0.0f, static_cast<float>(windowW_), static_cast<float>(windowH_))});
        return one;
    }
};

Renderer gRenderer;

BOOL CALLBACK EnumMonitorProc(HMONITOR monitor, HDC, LPRECT, LPARAM param) {
    auto* out = reinterpret_cast<std::vector<MonitorRectF>*>(param);
    MONITORINFO mi{sizeof(mi)};
    if (!GetMonitorInfoW(monitor, &mi)) return TRUE;
    const int vx = GetSystemMetrics(SM_XVIRTUALSCREEN);
    const int vy = GetSystemMetrics(SM_YVIRTUALSCREEN);
    out->push_back({RectF(
        static_cast<REAL>(mi.rcMonitor.left - vx),
        static_cast<REAL>(mi.rcMonitor.top - vy),
        static_cast<REAL>(mi.rcMonitor.right - mi.rcMonitor.left),
        static_cast<REAL>(mi.rcMonitor.bottom - mi.rcMonitor.top))});
    return TRUE;
}

void RefreshMonitors() {
    gMonitors.clear();
    EnumDisplayMonitors(nullptr, nullptr, EnumMonitorProc, reinterpret_cast<LPARAM>(&gMonitors));
    if (gMonitors.empty()) {
        gMonitors.push_back({RectF(0, 0, static_cast<REAL>(GetSystemMetrics(SM_CXSCREEN)), static_cast<REAL>(GetSystemMetrics(SM_CYSCREEN)))});
    }
}

void ExitScreenSaver() {
    if (!gScreenSaver) return;
    ShowCursor(TRUE);
    PostQuitMessage(0);
}

LRESULT CALLBACK SaverWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CREATE:
            SetTimer(hwnd, kRenderTimer, kFrameMs, nullptr);
            return 0;
        case WM_TIMER:
            if (wParam == kRenderTimer) InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        case WM_SIZE:
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps{};
            HDC dc = BeginPaint(hwnd, &ps);
            RECT rc{};
            GetClientRect(hwnd, &rc);
            gRenderer.Render(dc, rc.right - rc.left, rc.bottom - rc.top, gSettings);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_MOUSEMOVE:
            if (gScreenSaver) {
                POINT p{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
                ClientToScreen(hwnd, &p);
                const auto elapsed = std::chrono::duration<float>(std::chrono::steady_clock::now() - gStarted).count();
                if (!gMouseArmed) {
                    gInitialMouse = p;
                    gMouseArmed = true;
                } else if (elapsed > 1.0f) {
                    const int dx = p.x - gInitialMouse.x;
                    const int dy = p.y - gInitialMouse.y;
                    if (dx * dx + dy * dy > 36) ExitScreenSaver();
                }
            }
            return 0;
        case WM_KEYDOWN:
        case WM_SYSKEYDOWN:
        case WM_LBUTTONDOWN:
        case WM_RBUTTONDOWN:
        case WM_MBUTTONDOWN:
            if (gScreenSaver) { ExitScreenSaver(); return 0; }
            break;
        case WM_SETCURSOR:
            if (gScreenSaver) { SetCursor(nullptr); return TRUE; }
            break;
        case WM_DESTROY:
            KillTimer(hwnd, kRenderTimer);
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

void ApplyGuiFont(HWND parent) {
    HFONT font = static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));
    EnumChildWindows(parent, [](HWND child, LPARAM lp) -> BOOL {
        SendMessageW(child, WM_SETFONT, static_cast<WPARAM>(lp), TRUE);
        return TRUE;
    }, reinterpret_cast<LPARAM>(font));
}

Settings gTempSettings;

LRESULT CALLBACK ConfigWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CREATE: {
            gTempSettings = gSettings;
            CreateWindowW(L"STATIC", L"Umaszczenie:", WS_CHILD | WS_VISIBLE, 22, 24, 120, 22, hwnd, nullptr, gInstance, nullptr);
            HWND coat = CreateWindowW(L"COMBOBOX", nullptr, WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_TABSTOP, 150, 20, 260, 200, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(kIdCoat)), gInstance, nullptr);
            SendMessageW(coat, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Czarno-białe"));
            SendMessageW(coat, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Brązowo-białe"));
            SendMessageW(coat, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Rudo-białe"));
            SendMessageW(coat, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Nocne / odwrócone"));
            SendMessageW(coat, CB_SETCURSEL, gTempSettings.coat, 0);

            CreateWindowW(L"STATIC", L"Jakość:", WS_CHILD | WS_VISIBLE, 22, 66, 120, 22, hwnd, nullptr, gInstance, nullptr);
            HWND qual = CreateWindowW(L"COMBOBOX", nullptr, WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_TABSTOP, 150, 62, 260, 200, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(kIdQuality)), gInstance, nullptr);
            SendMessageW(qual, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Natywna rozdzielczość"));
            SendMessageW(qual, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Wysoka — maks. 2560×1440"));
            SendMessageW(qual, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Średnia — maks. 1600×900"));
            SendMessageW(qual, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Lekka — maks. 960×540"));
            SendMessageW(qual, CB_SETCURSEL, gTempSettings.quality, 0);

            HWND sec = CreateWindowW(L"BUTTON", L"Pokazuj sekundy", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX | WS_TABSTOP, 22, 110, 220, 28, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(kIdSeconds)), gInstance, nullptr);
            HWND h24 = CreateWindowW(L"BUTTON", L"Format 24-godzinny", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX | WS_TABSTOP, 22, 144, 220, 28, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(kId24h)), gInstance, nullptr);
            HWND mot = CreateWindowW(L"BUTTON", L"Powolny ruch łat", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX | WS_TABSTOP, 22, 178, 220, 28, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(kIdMotion)), gInstance, nullptr);
            HWND calm = CreateWindowW(L"BUTTON", L"Tryb spokojny — minimalny ruch", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX | WS_TABSTOP, 22, 212, 310, 28, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(kIdCalm)), gInstance, nullptr);
            SendMessageW(sec, BM_SETCHECK, gTempSettings.showSeconds ? BST_CHECKED : BST_UNCHECKED, 0);
            SendMessageW(h24, BM_SETCHECK, gTempSettings.use24h ? BST_CHECKED : BST_UNCHECKED, 0);
            SendMessageW(mot, BM_SETCHECK, gTempSettings.motion ? BST_CHECKED : BST_UNCHECKED, 0);
            SendMessageW(calm, BM_SETCHECK, gTempSettings.calm ? BST_CHECKED : BST_UNCHECKED, 0);

            CreateWindowW(L"BUTTON", L"OK", WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON | WS_TABSTOP, 220, 270, 90, 34, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDOK)), gInstance, nullptr);
            CreateWindowW(L"BUTTON", L"Anuluj", WS_CHILD | WS_VISIBLE | WS_TABSTOP, 320, 270, 90, 34, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDCANCEL)), gInstance, nullptr);
            ApplyGuiFont(hwnd);
            return 0;
        }
        case WM_COMMAND:
            if (LOWORD(wParam) == IDOK) {
                gTempSettings.coat = static_cast<int>(SendDlgItemMessageW(hwnd, kIdCoat, CB_GETCURSEL, 0, 0));
                gTempSettings.quality = static_cast<int>(SendDlgItemMessageW(hwnd, kIdQuality, CB_GETCURSEL, 0, 0));
                gTempSettings.showSeconds = SendDlgItemMessageW(hwnd, kIdSeconds, BM_GETCHECK, 0, 0) == BST_CHECKED;
                gTempSettings.use24h = SendDlgItemMessageW(hwnd, kId24h, BM_GETCHECK, 0, 0) == BST_CHECKED;
                gTempSettings.motion = SendDlgItemMessageW(hwnd, kIdMotion, BM_GETCHECK, 0, 0) == BST_CHECKED;
                gTempSettings.calm = SendDlgItemMessageW(hwnd, kIdCalm, BM_GETCHECK, 0, 0) == BST_CHECKED;
                gSettings = gTempSettings;
                SaveSettings(gSettings);
                DestroyWindow(hwnd);
                return 0;
            }
            if (LOWORD(wParam) == IDCANCEL) {
                DestroyWindow(hwnd);
                return 0;
            }
            break;
        case WM_CLOSE:
            DestroyWindow(hwnd);
            return 0;
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

bool RegisterClasses() {
    WNDCLASSEXW wc{sizeof(wc)};
    wc.style = CS_HREDRAW | CS_VREDRAW | CS_OWNDC;
    wc.lpfnWndProc = SaverWndProc;
    wc.hInstance = gInstance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = kWindowClass;
    if (!RegisterClassExW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) return false;

    WNDCLASSEXW cc{sizeof(cc)};
    cc.style = CS_HREDRAW | CS_VREDRAW;
    cc.lpfnWndProc = ConfigWndProc;
    cc.hInstance = gInstance;
    cc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    cc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    cc.lpszClassName = kConfigClass;
    if (!RegisterClassExW(&cc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) return false;
    return true;
}

int RunMessageLoop() {
    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (!IsDialogMessageW(GetActiveWindow(), &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    return static_cast<int>(msg.wParam);
}

int ShowConfig(HWND owner) {
    const int w = 450, h = 355;
    RECT work{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    const int x = work.left + ((work.right - work.left) - w) / 2;
    const int y = work.top + ((work.bottom - work.top) - h) / 2;
    if (owner) EnableWindow(owner, FALSE);
    HWND hwnd = CreateWindowExW(WS_EX_DLGMODALFRAME, kConfigClass, L"Łaciaty Zegar — ustawienia",
                                WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU,
                                x, y, w, h, owner, nullptr, gInstance, nullptr);
    if (!hwnd) {
        if (owner) EnableWindow(owner, TRUE);
        return 1;
    }
    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);
    const int result = RunMessageLoop();
    if (owner) { EnableWindow(owner, TRUE); SetForegroundWindow(owner); }
    return result;
}

HWND ParseParent(const std::wstring& cmd) {
    const size_t pos = cmd.find_first_of(L" :");
    if (pos == std::wstring::npos) return nullptr;
    const wchar_t* p = cmd.c_str() + pos;
    while (*p == L' ' || *p == L':') ++p;
    if (!*p) return nullptr;
    const unsigned long long value = _wcstoui64(p, nullptr, 10);
    return reinterpret_cast<HWND>(static_cast<ULONG_PTR>(value));
}

int RunPreview(HWND parent) {
    if (!parent || !IsWindow(parent)) return 1;
    gPreview = true;
    gScreenSaver = false;
    RECT rc{};
    GetClientRect(parent, &rc);
    HWND hwnd = CreateWindowExW(0, kWindowClass, kAppName, WS_CHILD | WS_VISIBLE,
                                0, 0, rc.right - rc.left, rc.bottom - rc.top,
                                parent, nullptr, gInstance, nullptr);
    if (!hwnd) return 1;
    return RunMessageLoop();
}

int RunSaver() {
    gPreview = false;
    gScreenSaver = true;
    RefreshMonitors();
    const int x = GetSystemMetrics(SM_XVIRTUALSCREEN);
    const int y = GetSystemMetrics(SM_YVIRTUALSCREEN);
    const int w = GetSystemMetrics(SM_CXVIRTUALSCREEN);
    const int h = GetSystemMetrics(SM_CYVIRTUALSCREEN);
    HWND hwnd = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, kWindowClass, kAppName,
                                WS_POPUP | WS_VISIBLE, x, y, w, h,
                                nullptr, nullptr, gInstance, nullptr);
    if (!hwnd) return 1;
    SetWindowPos(hwnd, HWND_TOPMOST, x, y, w, h, SWP_SHOWWINDOW);
    SetForegroundWindow(hwnd);
    SetFocus(hwnd);
    ShowCursor(FALSE);
    int r = RunMessageLoop();
    ShowCursor(TRUE);
    return r;
}

std::wstring Lower(std::wstring s) {
    std::transform(s.begin(), s.end(), s.begin(), [](wchar_t c) { return static_cast<wchar_t>(towlower(c)); });
    return s;
}

} // namespace

int APIENTRY wWinMain(HINSTANCE hInstance, HINSTANCE, LPWSTR cmdLine, int) {
    gInstance = hInstance;
    GdiplusStartupInput input;
    if (GdiplusStartup(&gGdiToken, &input, nullptr) != Ok) return 1;
    gSettings = LoadSettings();
    gStarted = std::chrono::steady_clock::now();
    if (!RegisterClasses()) {
        GdiplusShutdown(gGdiToken);
        return 1;
    }

    std::wstring cmd = cmdLine ? cmdLine : L"";
    std::wstring low = Lower(cmd);
    int result = 0;
    if (low.rfind(L"/p", 0) == 0 || low.rfind(L"-p", 0) == 0) {
        result = RunPreview(ParseParent(cmd));
    } else if (low.rfind(L"/c", 0) == 0 || low.rfind(L"-c", 0) == 0) {
        result = ShowConfig(ParseParent(cmd));
    } else {
        result = RunSaver();
    }

    GdiplusShutdown(gGdiToken);
    return result;
}


