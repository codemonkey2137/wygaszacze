#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <commctrl.h>
#include <wtsapi32.h>
#include <powrprof.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cwchar>
#include <cwctype>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "audio.hpp"
#include "maze.hpp"
#include "physics.hpp"
#include "renderer.hpp"

#pragma comment(lib,"comctl32.lib")
#pragma comment(lib,"wtsapi32.lib")
#pragma comment(lib,"powrprof.lib")

namespace mb {

static constexpr wchar_t kRegPath[]=L"Software\\MazeBallSaver";
static constexpr wchar_t kWindowClass[]=L"MazeBallSaverWindow";
static constexpr wchar_t kConfigClass[]=L"MazeBallSaverConfig";

struct Settings {
    int palette{0};
    int tempoPct{100};
    int quality{0}; // 0 auto, 1..4 fixed
    int controlMode{0};
    int ballMaterial{0};
    bool sound{true};
    bool calm{false};
    bool clock24{true}; // compatibility UI; ignored because saver has no clock
    bool seconds{false};
    uint32_t baseSeed{1337};
};

static DWORD regReadDword(const wchar_t* name,DWORD def){
    DWORD v=def,size=sizeof(v);if(RegGetValueW(HKEY_CURRENT_USER,kRegPath,name,RRF_RT_REG_DWORD,nullptr,&v,&size)!=ERROR_SUCCESS)return def;return v;
}
static void regWriteDword(const wchar_t* name,DWORD v){HKEY k{};if(RegCreateKeyExW(HKEY_CURRENT_USER,kRegPath,0,nullptr,0,KEY_SET_VALUE,nullptr,&k,nullptr)==ERROR_SUCCESS){RegSetValueExW(k,name,0,REG_DWORD,reinterpret_cast<const BYTE*>(&v),sizeof(v));RegCloseKey(k);}}
static Settings loadSettings(){Settings s;s.palette=int(regReadDword(L"Palette",0));s.tempoPct=int(regReadDword(L"Tempo",100));s.quality=int(regReadDword(L"Quality",0));s.controlMode=int(regReadDword(L"ControlMode",0));s.ballMaterial=int(regReadDword(L"BallMaterial",0));s.sound=regReadDword(L"Sound",1)!=0;s.calm=regReadDword(L"Calm",0)!=0;s.clock24=regReadDword(L"Clock24",1)!=0;s.seconds=regReadDword(L"Seconds",0)!=0;s.baseSeed=regReadDword(L"Seed",1337);s.palette=std::clamp(s.palette,0,3);s.tempoPct=std::clamp(s.tempoPct,60,160);s.quality=std::clamp(s.quality,0,4);s.controlMode=std::clamp(s.controlMode,0,1);s.ballMaterial=std::clamp(s.ballMaterial,0,1);return s;}
static void saveSettings(const Settings&s){regWriteDword(L"Palette",s.palette);regWriteDword(L"Tempo",s.tempoPct);regWriteDword(L"Quality",s.quality);regWriteDword(L"ControlMode",s.controlMode);regWriteDword(L"BallMaterial",s.ballMaterial);regWriteDword(L"Sound",s.sound);regWriteDword(L"Calm",s.calm);regWriteDword(L"Clock24",s.clock24);regWriteDword(L"Seconds",s.seconds);regWriteDword(L"Seed",s.baseSeed);}

struct ConfigCtx { Settings* s{}; bool done{}; bool accepted{}; };
enum : int { IDC_PALETTE=100,IDC_TEMPO=101,IDC_QUALITY=102,IDC_CONTROL=103,IDC_BALL=104,IDC_SOUND=105,IDC_CALM=106,IDC_CLOCK24=107,IDC_SECONDS=108,IDC_SEED=109 };
static HWND addLabel(HWND p,int x,int y,int w,const wchar_t* t){return CreateWindowExW(0,L"STATIC",t,WS_CHILD|WS_VISIBLE,x,y,w,22,p,nullptr,GetModuleHandleW(nullptr),nullptr);}
static HWND addCombo(HWND p,int id,int x,int y,int w,const std::vector<std::wstring>& items,int sel){HWND h=CreateWindowExW(0,L"COMBOBOX",L"",WS_CHILD|WS_VISIBLE|CBS_DROPDOWNLIST|WS_TABSTOP,x,y,w,220,p,reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);for(auto& it:items)SendMessageW(h,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(it.c_str()));SendMessageW(h,CB_SETCURSEL,sel,0);return h;}

static LRESULT CALLBACK ConfigProc(HWND h,UINT m,WPARAM w,LPARAM l){
    auto* c=reinterpret_cast<ConfigCtx*>(GetWindowLongPtrW(h,GWLP_USERDATA));
    if(m==WM_NCCREATE){auto* cs=reinterpret_cast<CREATESTRUCTW*>(l);c=reinterpret_cast<ConfigCtx*>(cs->lpCreateParams);SetWindowLongPtrW(h,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(c));}
    switch(m){
        case WM_CREATE:{
            const HFONT f=(HFONT)GetStockObject(DEFAULT_GUI_FONT);auto setf=[&](HWND x){SendMessageW(x,WM_SETFONT,reinterpret_cast<WPARAM>(f),TRUE);};
            setf(addLabel(h,22,18,420,L"MazeBallSaver — autonomiczny labirynt 2D → 3D"));
            addLabel(h,22,55,120,L"Paleta:");setf(addCombo(h,IDC_PALETTE,155,52,280,{L"Pastel chłodny",L"Candy",L"Drewno i miedź",L"Kontrast nocny"},c->s->palette));
            addLabel(h,22,91,120,L"Tempo:");HWND tr=CreateWindowExW(0,TRACKBAR_CLASSW,L"",WS_CHILD|WS_VISIBLE|TBS_AUTOTICKS|WS_TABSTOP,155,86,280,32,h,reinterpret_cast<HMENU>(IDC_TEMPO),GetModuleHandleW(nullptr),nullptr);SendMessageW(tr,TBM_SETRANGE,TRUE,MAKELPARAM(60,160));SendMessageW(tr,TBM_SETTICFREQ,20,0);SendMessageW(tr,TBM_SETPOS,TRUE,c->s->tempoPct);
            addLabel(h,22,130,120,L"Jakość:");setf(addCombo(h,IDC_QUALITY,155,127,280,{L"Auto",L"Niska",L"Średnia",L"Wysoka",L"Ultra"},c->s->quality));
            addLabel(h,22,166,120,L"Sterowanie:");setf(addCombo(h,IDC_CONTROL,155,163,280,{L"Przechylana plansza — PD",L"Impulsy autopilota"},c->s->controlMode));
            addLabel(h,22,202,120,L"Kulka:");setf(addCombo(h,IDC_BALL,155,199,280,{L"Metaliczna",L"Szklista"},c->s->ballMaterial));
            HWND snd=CreateWindowExW(0,L"BUTTON",L"Syntezowane odgłosy uderzeń",WS_CHILD|WS_VISIBLE|BS_AUTOCHECKBOX|WS_TABSTOP,22,239,250,26,h,reinterpret_cast<HMENU>(IDC_SOUND),GetModuleHandleW(nullptr),nullptr);setf(snd);SendMessageW(snd,BM_SETCHECK,c->s->sound?BST_CHECKED:BST_UNCHECKED,0);
            HWND calm=CreateWindowExW(0,L"BUTTON",L"Tryb spokojny",WS_CHILD|WS_VISIBLE|BS_AUTOCHECKBOX|WS_TABSTOP,290,239,145,26,h,reinterpret_cast<HMENU>(IDC_CALM),GetModuleHandleW(nullptr),nullptr);setf(calm);SendMessageW(calm,BM_SETCHECK,c->s->calm?BST_CHECKED:BST_UNCHECKED,0);
            HWND ck=CreateWindowExW(0,L"BUTTON",L"24 h (nieaktywne — brak zegara)",WS_CHILD|WS_VISIBLE|WS_DISABLED|BS_AUTOCHECKBOX,22,273,250,24,h,reinterpret_cast<HMENU>(IDC_CLOCK24),GetModuleHandleW(nullptr),nullptr);setf(ck);SendMessageW(ck,BM_SETCHECK,c->s->clock24?BST_CHECKED:BST_UNCHECKED,0);
            HWND sc=CreateWindowExW(0,L"BUTTON",L"Sekundy (nieaktywne — brak zegara)",WS_CHILD|WS_VISIBLE|WS_DISABLED|BS_AUTOCHECKBOX,290,273,250,24,h,reinterpret_cast<HMENU>(IDC_SECONDS),GetModuleHandleW(nullptr),nullptr);setf(sc);
            addLabel(h,22,311,120,L"Seed bazowy:");HWND ed=CreateWindowExW(WS_EX_CLIENTEDGE,L"EDIT",std::to_wstring(c->s->baseSeed).c_str(),WS_CHILD|WS_VISIBLE|ES_NUMBER|WS_TABSTOP,155,307,160,26,h,reinterpret_cast<HMENU>(IDC_SEED),GetModuleHandleW(nullptr),nullptr);setf(ed);
            setf(addLabel(h,22,346,430,L"Ustawienia zapisują się w HKCU\\Software\\MazeBallSaver. Bez praw administratora."));
            HWND ok=CreateWindowExW(0,L"BUTTON",L"OK",WS_CHILD|WS_VISIBLE|BS_DEFPUSHBUTTON|WS_TABSTOP,267,382,80,30,h,reinterpret_cast<HMENU>(IDOK),GetModuleHandleW(nullptr),nullptr);setf(ok);HWND ca=CreateWindowExW(0,L"BUTTON",L"Anuluj",WS_CHILD|WS_VISIBLE|WS_TABSTOP,355,382,80,30,h,reinterpret_cast<HMENU>(IDCANCEL),GetModuleHandleW(nullptr),nullptr);setf(ca);return 0;}
        case WM_COMMAND: if(c){const int id=LOWORD(w);if(id==IDOK){c->s->palette=int(SendDlgItemMessageW(h,IDC_PALETTE,CB_GETCURSEL,0,0));c->s->tempoPct=int(SendDlgItemMessageW(h,IDC_TEMPO,TBM_GETPOS,0,0));c->s->quality=int(SendDlgItemMessageW(h,IDC_QUALITY,CB_GETCURSEL,0,0));c->s->controlMode=int(SendDlgItemMessageW(h,IDC_CONTROL,CB_GETCURSEL,0,0));c->s->ballMaterial=int(SendDlgItemMessageW(h,IDC_BALL,CB_GETCURSEL,0,0));c->s->sound=SendDlgItemMessageW(h,IDC_SOUND,BM_GETCHECK,0,0)==BST_CHECKED;c->s->calm=SendDlgItemMessageW(h,IDC_CALM,BM_GETCHECK,0,0)==BST_CHECKED;wchar_t b[32]{};GetDlgItemTextW(h,IDC_SEED,b,32);wchar_t* end=nullptr;unsigned long z=wcstoul(b,&end,10);if(end!=b)c->s->baseSeed=uint32_t(z);c->accepted=true;c->done=true;DestroyWindow(h);return 0;}if(id==IDCANCEL){c->done=true;DestroyWindow(h);return 0;}}break;
        case WM_CLOSE: if(c)c->done=true;DestroyWindow(h);return 0;
    }
    return DefWindowProcW(h,m,w,l);
}

static bool showConfig(Settings& s,HWND owner){
    WNDCLASSEXW wc{sizeof(wc)};wc.hInstance=GetModuleHandleW(nullptr);wc.lpfnWndProc=ConfigProc;wc.lpszClassName=kConfigClass;wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.hbrBackground=reinterpret_cast<HBRUSH>(COLOR_WINDOW+1);RegisterClassExW(&wc);
    ConfigCtx ctx{&s,false,false};HWND h=CreateWindowExW(WS_EX_DLGMODALFRAME,kConfigClass,L"MazeBallSaver — konfiguracja",WS_CAPTION|WS_SYSMENU|WS_VISIBLE,0,0,470,462,owner,nullptr,wc.hInstance,&ctx);if(!h)return false;RECT r{};GetWindowRect(h,&r);const int sw=GetSystemMetrics(SM_CXSCREEN),sh=GetSystemMetrics(SM_CYSCREEN);SetWindowPos(h,nullptr,(sw-(r.right-r.left))/2,(sh-(r.bottom-r.top))/2,0,0,SWP_NOSIZE|SWP_NOZORDER);if(owner)EnableWindow(owner,FALSE);MSG msg{};while(!ctx.done&&GetMessageW(&msg,nullptr,0,0)>0){if(!IsDialogMessageW(h,&msg)){TranslateMessage(&msg);DispatchMessageW(&msg);}}if(owner)EnableWindow(owner,TRUE);if(ctx.accepted)saveSettings(s);return ctx.accepted;
}

enum class Phase { Blueprint,Transition,Play,Finish };
struct ScalarSpring{float x{},v{};void snap(float a){x=a;v=0;}void step(float target,float omega,float dt){const float a=omega*omega*(target-x)-2*omega*v;v+=a*dt;x+=v*dt;if(!std::isfinite(x)||!std::isfinite(v)){x=target;v=0;}}};
struct CameraSpring{Vec3 p{},v{},a{};void snap(Vec3 x){p=x;v={};a={};}void step(Vec3 target,float omega,float maxAccel,float maxJerk,float dt){Vec3 want=(target-p)*(omega*omega)-v*(2*omega);Vec3 da=clampLength(want-a,maxJerk*dt);a=clampLength(a+da,maxAccel);v+=a*dt;v=clampLength(v,18.f);p+=v*dt;if(!finite(p)||!finite(v)||!finite(a))snap(target);}};
static Vec3 catmull(Vec3 p0,Vec3 p1,Vec3 p2,Vec3 p3,float t){float t2=t*t,t3=t2*t;return (p1*2.f+(p2-p0)*t+(p0*2.f-p1*5.f+p2*4.f-p3)*t2+(-p0+p1*3.f-p2*3.f+p3)*t3)*0.5f;}

class SaverApp;
struct WindowCtx { SaverApp* app{};HWND hwnd{};RECT rect{};bool preview{};std::unique_ptr<Renderer> renderer; };

class SaverApp {
public:
    Settings settings{};Maze maze{};PhysicsWorld physics{};CameraState camera{};RenderSettings renderSettings{};std::vector<std::unique_ptr<WindowCtx>> windows;AudioSynth audio{};
    bool fullscreen{};bool preview{};bool running{true};bool focusActive{true};bool sessionLocked{false};POINT initialMouse{};double startSeconds{};
    Phase phase{Phase::Blueprint};float phaseTime{};uint64_t cycleIndex{};float revealProgress{};float railS{};float lastFrameSeconds{};double accumulator{};uint64_t lastImpactCount{};
    ScalarSpring projection{},growth{},blueprint{};CameraSpring camPos{},camTarget{};
    std::array<float,60> frameMs{};int frameCount{};int frameHead{};float qualityCooldown{};int autoQuality{3};

    bool start(bool full,HWND previewParent){
        fullscreen=full;preview=previewParent!=nullptr;settings=loadSettings();renderSettings.palette=settings.palette;renderSettings.ballMaterial=settings.ballMaterial;renderSettings.calm=settings.calm;autoQuality=settings.quality?settings.quality:3;
        regenerate();if(settings.sound&&!preview)audio.initialize();
        if(preview){RECT r{};GetClientRect(previewParent,&r);if(!createRenderWindow(r,true,previewParent))return false;}else{std::vector<RECT> rects;EnumDisplayMonitors(nullptr,nullptr,[](HMONITOR, HDC, LPRECT r, LPARAM p)->BOOL{reinterpret_cast<std::vector<RECT>*>(p)->push_back(*r);return TRUE;},reinterpret_cast<LPARAM>(&rects));for(auto& r:rects)if(!createRenderWindow(r,false,nullptr))return false;}
        for(auto& w:windows){WTSRegisterSessionNotification(w->hwnd,NOTIFY_FOR_THIS_SESSION);ShowWindow(w->hwnd,SW_SHOW);UpdateWindow(w->hwnd);}if(fullscreen){GetCursorPos(&initialMouse);startSeconds=nowSeconds();while(ShowCursor(FALSE)>=0){}SetThreadExecutionState(ES_CONTINUOUS|ES_DISPLAY_REQUIRED|ES_SYSTEM_REQUIRED);}lastFrameSeconds=float(nowSeconds());return runLoop();
    }
    void requestExit(){if(fullscreen&&!preview)running=false;}
    void onResize(WindowCtx* w,int cw,int ch){if(w&&w->renderer&&cw>0&&ch>0)w->renderer->resize(cw,ch);}
    void onActivate(bool a){focusActive=a;}
    void onSession(bool locked){sessionLocked=locked;}

public:
    static double nowSeconds(){static LARGE_INTEGER fq=[](){LARGE_INTEGER x;QueryPerformanceFrequency(&x);return x;}();LARGE_INTEGER q;QueryPerformanceCounter(&q);return double(q.QuadPart)/double(fq.QuadPart);}
    void regenerate(){MazeConfig cfg;cfg.width=25;cfg.height=17;cfg.cellSize=1.f;cfg.loopRemoval=0.13f;uint64_t s=uint64_t(settings.baseSeed)+cycleIndex*0x9E3779B97F4A7C15ull;cfg.seed=s? s:1;maze=MazeGenerator::generate(cfg);physics.reset(maze,settings.controlMode?ControlMode::ImpulseAutopilot:ControlMode::TiltPD);phase=Phase::Blueprint;phaseTime=0;revealProgress=0;railS=0;projection.snap(0);growth.snap(0);blueprint.snap(1);const float span=std::max(maze.cfg.width,maze.cfg.height)*maze.cfg.cellSize;camPos.snap({0,0,span*1.12f});camTarget.snap({0,0,0});camera={};camera.posLocal=camPos.p;camera.targetLocal=camTarget.p;camera.orthoWidth=span*1.12f;for(auto& w:windows)if(w->renderer)w->renderer->rebuildMaze(maze,settings.palette);}
    bool createRenderWindow(const RECT& rr,bool child,HWND parent){
        auto ctx=std::make_unique<WindowCtx>();ctx->app=this;ctx->rect=rr;ctx->preview=child;DWORD style=child?(WS_CHILD|WS_VISIBLE):(WS_POPUP|WS_VISIBLE);DWORD ex=child?0:WS_EX_TOPMOST;int x=child?0:rr.left,y=child?0:rr.top,w=rr.right-rr.left,h=rr.bottom-rr.top;ctx->hwnd=CreateWindowExW(ex,kWindowClass,L"MazeBallSaver",style,x,y,w,h,parent,nullptr,GetModuleHandleW(nullptr),ctx.get());if(!ctx->hwnd)return false;ctx->renderer=std::make_unique<Renderer>();if(!ctx->renderer->initialize(ctx->hwnd,w,h,autoQuality)||!ctx->renderer->rebuildMaze(maze,settings.palette)){DestroyWindow(ctx->hwnd);return false;}windows.push_back(std::move(ctx));return true;
    }
    void updatePhase(float dt){
        const float tempo=settings.tempoPct/100.f;phaseTime+=dt*tempo;const float wallCount=float(std::max<size_t>(1,maze.walls.size()));
        switch(phase){
            case Phase::Blueprint:{revealProgress=std::min(1.f,revealProgress+dt*tempo*std::max(24.f,wallCount/4.5f)/wallCount);if(revealProgress>=1.f&&phaseTime>5.5f){phase=Phase::Transition;phaseTime=0;}break;}
            case Phase::Transition:if(phaseTime>=7.f){phase=Phase::Play;phaseTime=0;}break;
            case Phase::Play:if(physics.goalReached||phaseTime>48.f){phase=Phase::Finish;phaseTime=0;}break;
            case Phase::Finish:if(phaseTime>6.5f){++cycleIndex;regenerate();break;}
        }
        const float projT=(phase==Phase::Blueprint)?0.f:(phase==Phase::Finish&&phaseTime>3.5f?0.f:1.f);const float growthT=(phase==Phase::Blueprint)?0.f:(phase==Phase::Finish?0.f:1.f);const float blueprintT=(phase==Phase::Blueprint||(phase==Phase::Finish&&phaseTime>3.5f))?1.f:0.f;projection.step(projT,1.05f,dt);growth.step(growthT,1.20f,dt);blueprint.step(blueprintT,1.05f,dt);
        camera.projectionMix=saturate(projection.x);camera.wallGrowth=saturate(growth.x);camera.blueprint=saturate(blueprint.x);camera.reveal=revealProgress;camera.finishBurst=(phase==Phase::Finish)?std::exp(-phaseTime*0.42f):0.f;
        const float span=std::max(maze.cfg.width,maze.cfg.height)*maze.cfg.cellSize;Vec3 posT{},targetT{};
        if(phase==Phase::Blueprint){posT={0,0,span*1.12f};targetT={0,0,0};}
        else if(phase==Phase::Transition){posT={0,-span*0.53f,span*0.48f};targetT={0,0,0.25f};}
        else if(phase==Phase::Play){
            static const std::array<Vec3,6> p{{{-7,-9,6.2f},{6,-8,5.3f},{9,0,6.6f},{5,8,5.1f},{-7,8,6.0f},{-9,-1,5.4f}}};railS+=dt*(settings.calm?0.055f:0.085f);float u=std::fmod(railS,float(p.size()));int i=int(std::floor(u));float t=u-i;auto at=[&](int k){int n=int(p.size());return p[(k%n+n)%n];};Vec3 off=catmull(at(i-1),at(i),at(i+1),at(i+2),t);posT=physics.ball.p+off;targetT=physics.ball.p+Vec3{physics.ball.v.x*0.24f,physics.ball.v.y*0.24f,0.25f};
        }else{posT={0,-span*0.30f,span*0.76f+phaseTime*0.20f};targetT={0,0,0};}
        camPos.step(posT,phase==Phase::Play?2.0f:1.2f,settings.calm?14.f:24.f,settings.calm?38.f:72.f,dt);camTarget.step(targetT,2.4f,30.f,90.f,dt);camera.posLocal=camPos.p;camera.targetLocal=camTarget.p;camera.orthoWidth=span*1.12f;camera.fovDeg=50.f;
        // Anti-burn-in: <=20 px Lissajous drift and ±5% brightness over exactly 5 min.
        const float t=float(nowSeconds());const float pxX=20.f*std::sin(2*kPi*t/97.f),pxY=20.f*std::sin(2*kPi*t/131.f);float scale=camera.orthoWidth/std::max<LONG>(640L,windows.empty()?1920L:(windows[0]->rect.right-windows[0]->rect.left));camera.targetLocal.x+=pxX*scale;camera.targetLocal.y+=pxY*scale;camera.brightness=1.f+0.05f*std::sin(2*kPi*t/300.f);
    }
    bool activeMotion()const{return phase==Phase::Play||(phase==Phase::Finish&&phaseTime<1.2f);}
    void updateAdaptiveQuality(float ms,float dt,bool battery){
        frameMs[frameHead]=ms;frameHead=(frameHead+1)%60;frameCount=std::min(frameCount+1,60);qualityCooldown=std::max(0.f,qualityCooldown-dt);if(settings.quality!=0||frameCount<60||qualityCooldown>0)return;float avg=0;for(int i=0;i<60;++i)avg+=frameMs[i];avg/=60.f;float target=battery?33.33f:16.67f;int q=autoQuality;if(avg>target*1.10f&&q>1)--q;else if(avg<target*0.74f&&q<4)++q;if(battery)q=std::min(q,3);if(q!=autoQuality){autoQuality=q;for(auto& w:windows)w->renderer->setQualityLevel(q);qualityCooldown=3.0f;}
    }
    bool runLoop(){
        MSG msg{};double last=nowSeconds();uint64_t prevImpact=physics.stats.wallImpacts;while(running){while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){if(msg.message==WM_QUIT){running=false;break;}TranslateMessage(&msg);DispatchMessageW(&msg);}if(!running)break;const double now=nowSeconds();float dt=float(std::clamp(now-last,0.0,0.10));last=now;if(sessionLocked||(!focusActive&&fullscreen&&!preview)){accumulator=0;Sleep(25);continue;}updatePhase(dt);accumulator+=double(dt*(settings.tempoPct/100.f));int steps=0;while(accumulator>=physics.params.fixedDt&&steps<24){physics.step(maze,physics.params.fixedDt,activeMotion());accumulator-=physics.params.fixedDt;++steps;}if(steps==24&&accumulator>=physics.params.fixedDt)accumulator=0;SYSTEM_POWER_STATUS ps{};GetSystemPowerStatus(&ps);const bool battery=ps.ACLineStatus==0;float renderCost=0;bool ok=true;for(auto& w:windows){renderSettings.qualityLevel=autoQuality;if(!w->renderer->render(maze,physics,camera,renderSettings)||!w->renderer->present(!battery)){ok=false;recoverRenderer(*w);}renderCost=std::max(renderCost,w->renderer?w->renderer->lastGpuProxyMs():0.f);}if(settings.sound&&physics.stats.wallImpacts>prevImpact){audio.triggerImpact(std::max(0.1f,physics.ball.impactVisual),length(physics.ball.v));prevImpact=physics.stats.wallImpacts;}updateAdaptiveQuality(std::max(renderCost,dt*1000.f),dt,battery);if(battery){const double spent=nowSeconds()-now;const double remain=1.0/30.0-spent;if(remain>0)Sleep(DWORD(remain*1000.0));}else if(preview)Sleep(1);}
        for(auto& w:windows){WTSUnRegisterSessionNotification(w->hwnd);if(IsWindow(w->hwnd))DestroyWindow(w->hwnd);}windows.clear();audio.shutdown();if(fullscreen){SetThreadExecutionState(ES_CONTINUOUS);while(ShowCursor(TRUE)<0){}}return true;
    }
    void recoverRenderer(WindowCtx& w){RECT r{};GetClientRect(w.hwnd,&r);auto nr=std::make_unique<Renderer>();if(nr->initialize(w.hwnd,std::max<LONG>(1L,r.right),std::max<LONG>(1L,r.bottom),autoQuality)&&nr->rebuildMaze(maze,settings.palette))w.renderer=std::move(nr);else running=false;}
};

static LRESULT CALLBACK SaverWndProc(HWND h,UINT m,WPARAM w,LPARAM l){
    auto* c=reinterpret_cast<WindowCtx*>(GetWindowLongPtrW(h,GWLP_USERDATA));if(m==WM_NCCREATE){auto* cs=reinterpret_cast<CREATESTRUCTW*>(l);c=reinterpret_cast<WindowCtx*>(cs->lpCreateParams);SetWindowLongPtrW(h,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(c));if(c)c->hwnd=h;}
    switch(m){
        case WM_ERASEBKGND:return 1;
        case WM_SIZE:if(c&&c->renderer)c->app->onResize(c,LOWORD(l),HIWORD(l));return 0;
        case WM_ACTIVATEAPP:if(c)c->app->onActivate(w!=0);return 0;
        case WM_WTSSESSION_CHANGE:if(c){if(w==WTS_SESSION_LOCK)c->app->onSession(true);else if(w==WTS_SESSION_UNLOCK)c->app->onSession(false);}return 0;
        case WM_KEYDOWN:case WM_SYSKEYDOWN:case WM_LBUTTONDOWN:case WM_RBUTTONDOWN:case WM_MBUTTONDOWN:if(c)c->app->requestExit();return 0;
        case WM_MOUSEMOVE:if(c&&c->app->fullscreen&&!c->preview){double elapsed=SaverApp::nowSeconds()-c->app->startSeconds;if(elapsed>1.5){POINT p{};GetCursorPos(&p);const int dx=p.x-c->app->initialMouse.x,dy=p.y-c->app->initialMouse.y;if(dx*dx+dy*dy>64)c->app->requestExit();}}return 0;
        case WM_DISPLAYCHANGE:if(c&&c->app->fullscreen)c->app->requestExit();return 0;
        case WM_CLOSE:if(c&&c->preview)return 0;if(c)c->app->requestExit();return 0;
    }return DefWindowProcW(h,m,w,l);
}

static bool registerSaverClass(){WNDCLASSEXW wc{sizeof(wc)};wc.hInstance=GetModuleHandleW(nullptr);wc.lpfnWndProc=SaverWndProc;wc.lpszClassName=kWindowClass;wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.style=CS_HREDRAW|CS_VREDRAW|CS_OWNDC;return RegisterClassExW(&wc)!=0||GetLastError()==ERROR_CLASS_ALREADY_EXISTS;}

struct Mode { enum Kind{Config,Full,Preview,Test} kind{Config};HWND parent{}; };
static Mode parseMode(){Mode m;int argc=0;LPWSTR* argv=CommandLineToArgvW(GetCommandLineW(),&argc);if(!argv||argc<2){if(argv)LocalFree(argv);return m;}std::wstring a=argv[1];std::transform(a.begin(),a.end(),a.begin(),::towlower);auto parseH=[&](const std::wstring& s)->HWND{const auto pos=s.find(L':');if(pos!=std::wstring::npos)return reinterpret_cast<HWND>(static_cast<INT_PTR>(_wcstoi64(s.c_str()+pos+1,nullptr,0)));if(argc>=3)return reinterpret_cast<HWND>(static_cast<INT_PTR>(_wcstoi64(argv[2],nullptr,0)));return nullptr;};if(a.rfind(L"/s",0)==0||a.rfind(L"-s",0)==0)m.kind=Mode::Full;else if(a.rfind(L"/p",0)==0||a.rfind(L"-p",0)==0){m.kind=Mode::Preview;m.parent=parseH(a);}else if(a.rfind(L"/c",0)==0||a.rfind(L"-c",0)==0){m.kind=Mode::Config;m.parent=parseH(a);}else if(a==L"/test"||a==L"-test")m.kind=Mode::Test;LocalFree(argv);return m;}


static int runSelfTest(){
    for(uint64_t seed=1;seed<=8;++seed){
        MazeConfig cfg;cfg.width=21;cfg.height=15;cfg.seed=0xA51CE000ull+seed;cfg.loopRemoval=.13f;Maze m=MazeGenerator::generate(cfg);
        if(m.solution.empty()||m.solution.front()!=m.start||m.solution.back()!=m.goal)return 20;
        PhysicsWorld p;p.reset(m,ControlMode::TiltPD);const int steps=int(60.f/p.params.fixedDt);
        for(int i=0;i<steps;++i){p.step(m,p.params.fixedDt,true);if(!p.stats.finite||!finite(p.ball.p)||!finite(p.ball.v))return 21;if(p.stats.maxPenetration>0.035f)return 22;
            if((i%24)==0){for(const auto& w:m.walls){if(p.ball.p.z+p.params.ballRadius<w.box.min.z||p.ball.p.z-p.params.ballRadius>w.box.max.z)continue;float cx=clampf(p.ball.p.x,w.box.min.x,w.box.max.x),cy=clampf(p.ball.p.y,w.box.min.y,w.box.max.y),cz=clampf(p.ball.p.z,w.box.min.z,w.box.max.z);float d=length(p.ball.p-Vec3{cx,cy,cz});if(d<p.params.ballRadius-0.008f)return 23;}}
        }
    }
    return 0;
}

}

int WINAPI wWinMain(HINSTANCE,HINSTANCE,PWSTR,int){
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);INITCOMMONCONTROLSEX ic{sizeof(ic),ICC_BAR_CLASSES|ICC_STANDARD_CLASSES};InitCommonControlsEx(&ic);if(!mb::registerSaverClass())return 2;mb::Mode mode=mb::parseMode();if(mode.kind==mb::Mode::Config){auto s=mb::loadSettings();mb::showConfig(s,mode.parent);return 0;}if(mode.kind==mb::Mode::Test)return mb::runSelfTest();if(mode.kind==mb::Mode::Preview&&!mode.parent)return 3;mb::SaverApp app;return app.start(mode.kind==mb::Mode::Full,mode.kind==mb::Mode::Preview?mode.parent:nullptr)?0:4;
}

