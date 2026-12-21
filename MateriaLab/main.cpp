#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <wtsapi32.h>
#include <commctrl.h>
#include <cwctype>
#include <chrono>
#include <memory>
#include <filesystem>
#include <stdexcept>
#include "solver.hpp"

using namespace materia;
using C=std::chrono::steady_clock;
constexpr wchar_t keyName[]=L"Software\\MateriaLabSaver";
const wchar_t* labels[]={L"Ferrofluid",L"Gallium",L"Honey",L"KineticSand",L"Jelly",L"MoltenGlass",L"SoapFoam",L"Oobleck",L"CrustedLava",L"SnowCrystals",L"ElectricDischarge",L"Silk"};
HINSTANCE instance;
struct Settings{DWORD mode=0,speed=100,calm=0;} settings;
int fixedMode=-1;
bool preview=false,locked=false,quitting=false,configuring=false;
std::vector<HWND> windows;
std::unique_ptr<Solver> solver;
C::time_point started,last;
double accumulator=0;
POINT origin{};
HWND modeBox=nullptr,speedBox=nullptr,calmBox=nullptr;
void loadSettings(bool save){
 HKEY key=nullptr;if(RegCreateKeyExW(HKEY_CURRENT_USER,keyName,0,nullptr,0,save?KEY_WRITE:KEY_READ,nullptr,&key,nullptr)!=ERROR_SUCCESS)return;
 auto field=[&](const wchar_t* n,DWORD& v){if(save)RegSetValueExW(key,n,0,REG_DWORD,reinterpret_cast<const BYTE*>(&v),sizeof(v));else{DWORD z=v,t=0,len=sizeof(z);if(RegQueryValueExW(key,n,nullptr,&t,reinterpret_cast<BYTE*>(&z),&len)==ERROR_SUCCESS&&t==REG_DWORD&&len==sizeof(z))v=z;}};
 field(L"Mode",settings.mode);field(L"Speed",settings.speed);field(L"Calm",settings.calm);RegCloseKey(key);settings.mode=std::min(settings.mode,11ul);settings.speed=std::clamp(settings.speed,25ul,150ul);settings.calm=std::min(settings.calm,1ul);
}
int timeNow(){SYSTEMTIME s{};GetLocalTime(&s);return s.wHour*3600+s.wMinute*60+s.wSecond;}
void endSaver(){if(quitting)return;quitting=true;PostQuitMessage(0);}
void draw(HWND h,HDC dc){
 RECT r{};GetClientRect(h,&r);FillRect(dc,&r,static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));if(!solver)return;
 int w=r.right-r.left,hh=r.bottom-r.top;if(w<=0||hh<=0)return;float scale=std::min(float(w)/W,float(hh)/H);int ww=std::max(1,int(W*scale)),wh=std::max(1,int(H*scale));
 BITMAPINFO bi{};bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);bi.bmiHeader.biWidth=W;bi.bmiHeader.biHeight=-H;bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;bi.bmiHeader.biCompression=BI_RGB;
 SetStretchBltMode(dc,HALFTONE);SetBrushOrgEx(dc,0,0,nullptr);StretchDIBits(dc,(w-ww)/2,(hh-wh)/2,ww,wh,0,0,W,H,solver->pixels.data(),&bi,DIB_RGB_COLORS,SRCCOPY);
}
void tick(){
 auto now=C::now();double elapsed=std::chrono::duration<double>(now-last).count();last=now;
 if(locked||!solver){accumulator=0;return;}
 solver->clock(timeNow());accumulator+=std::clamp(elapsed,0.,.10)*settings.speed/100.*(settings.calm?.55:1.);
 int steps=0;while(accumulator>=Solver::dt&&steps<12){solver->step();accumulator-=Solver::dt;++steps;}
 if(steps==12)accumulator=std::min(accumulator,double(Solver::dt));
 if(solver->ticks%120<12&&!solver->finite()){solver->reset(fixedMode>=0?fixedMode:int(settings.mode));solver->clock(timeNow());}
 solver->render();for(auto h:windows)if(IsWindow(h))InvalidateRect(h,nullptr,FALSE);
}
LRESULT CALLBACK screenProc(HWND h,UINT msg,WPARAM wp,LPARAM lp){
 switch(msg){
 case WM_ERASEBKGND:return 1;
 case WM_PAINT:{PAINTSTRUCT ps{};HDC dc=BeginPaint(h,&ps);draw(h,dc);EndPaint(h,&ps);return 0;}
 case WM_TIMER:if(wp==1){if(preview){HWND parent=GetParent(h);if(!IsWindow(parent)){endSaver();return 0;}RECT r{};GetClientRect(parent,&r);RECT mine{};GetClientRect(h,&mine);if(r.right!=mine.right||r.bottom!=mine.bottom)SetWindowPos(h,nullptr,0,0,r.right,r.bottom,SWP_NOZORDER|SWP_NOACTIVATE);}tick();return 0;}break;
 case WM_WTSSESSION_CHANGE:if(wp==WTS_SESSION_LOCK){locked=true;accumulator=0;}if(wp==WTS_SESSION_UNLOCK){locked=false;last=C::now();GetCursorPos(&origin);started=last;}return 0;
 case WM_SETCURSOR:if(!preview){SetCursor(nullptr);return TRUE;}break;
 case WM_MOUSEMOVE:if(!preview&&C::now()-started>std::chrono::milliseconds(1500)){POINT p{};GetCursorPos(&p);long dx=p.x-origin.x,dy=p.y-origin.y;if(dx*dx+dy*dy>64)endSaver();}return 0;
 case WM_KEYDOWN:case WM_SYSKEYDOWN:case WM_LBUTTONDOWN:case WM_RBUTTONDOWN:case WM_MBUTTONDOWN:case WM_XBUTTONDOWN:case WM_MOUSEWHEEL:if(!preview){endSaver();return 0;}break;
 case WM_DISPLAYCHANGE:if(!preview)endSaver();return 0;
 case WM_CLOSE:endSaver();return 0;
 case WM_DESTROY:if(!quitting&&preview)endSaver();return 0;
 }return DefWindowProcW(h,msg,wp,lp);
}
BOOL CALLBACK monitorProc(HMONITOR, HDC, LPRECT r, LPARAM){
 HWND h=CreateWindowExW(WS_EX_TOPMOST|WS_EX_TOOLWINDOW,L"MateriaLab.Screen",L"MateriaLab",WS_POPUP,r->left,r->top,r->right-r->left,r->bottom-r->top,nullptr,nullptr,instance,nullptr);
 if(h)windows.push_back(h);return TRUE;
}
int runSaver(HWND parent){
 preview=parent!=nullptr;quitting=false;locked=false;solver=std::make_unique<Solver>(fixedMode>=0?fixedMode:int(settings.mode));solver->clock(timeNow());solver->render();
 WNDCLASSW cls{};cls.hInstance=instance;cls.lpfnWndProc=screenProc;cls.lpszClassName=L"MateriaLab.Screen";cls.hCursor=LoadCursorW(nullptr,IDC_ARROW);if(!RegisterClassW(&cls)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return 1;
 if(preview){RECT r{};if(!GetClientRect(parent,&r))return 1;HWND h=CreateWindowExW(0,cls.lpszClassName,L"MateriaLab",WS_CHILD|WS_VISIBLE,0,0,r.right,r.bottom,parent,nullptr,instance,nullptr);if(h)windows.push_back(h);}
 else EnumDisplayMonitors(nullptr,nullptr,monitorProc,0);
 if(windows.empty())return 1;
 started=last=C::now();GetCursorPos(&origin);if(!preview){SetThreadExecutionState(ES_CONTINUOUS|ES_DISPLAY_REQUIRED|ES_SYSTEM_REQUIRED);ShowCursor(FALSE);}
 for(HWND h:windows)ShowWindow(h,preview?SW_SHOWNOACTIVATE:SW_SHOW);
 if(!preview){SetForegroundWindow(windows[0]);SetFocus(windows[0]);}
 HWND master=windows[0];WTSRegisterSessionNotification(master,NOTIFY_FOR_THIS_SESSION);
 if(!SetTimer(master,1,16,nullptr))endSaver();
 MSG msg{};while(GetMessageW(&msg,nullptr,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}
 KillTimer(master,1);WTSUnRegisterSessionNotification(master);quitting=true;for(HWND h:windows)if(IsWindow(h))DestroyWindow(h);windows.clear();if(!preview){ShowCursor(TRUE);SetThreadExecutionState(ES_CONTINUOUS);}solver.reset();return 0;
}
HWND control(HWND h,const wchar_t* cls,const wchar_t* text,DWORD style,int x,int y,int w,int hh,int id){
 HWND c=CreateWindowExW(0,cls,text,WS_CHILD|WS_VISIBLE|style,x,y,w,hh,h,reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),instance,nullptr);SendMessageW(c,WM_SETFONT,reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)),TRUE);return c;
}
LRESULT CALLBACK configProc(HWND h,UINT msg,WPARAM w,LPARAM l){
 switch(msg){
 case WM_CREATE:
  control(h,L"STATIC",L"MateriaLab — symulacje fizyczne 2D",0,16,12,370,23,0);
  control(h,L"STATIC",L"Materiał:",0,16,48,100,23,0);modeBox=control(h,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP|WS_VSCROLL,120,44,260,280,101);
  for(auto n:labels)SendMessageW(modeBox,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(n));SendMessageW(modeBox,CB_SETCURSEL,fixedMode>=0?fixedMode:settings.mode,0);if(fixedMode>=0)EnableWindow(modeBox,FALSE);
  control(h,L"STATIC",L"Tempo:",0,16,84,100,23,0);speedBox=control(h,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP,120,80,260,180,102);
  for(auto n:{L"25%",L"50%",L"75%",L"100%",L"125%",L"150%"})SendMessageW(speedBox,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(n));SendMessageW(speedBox,CB_SETCURSEL,std::clamp(int(settings.speed)/25-1,0,5),0);
  calmBox=control(h,L"BUTTON",L"Tryb spokojny",BS_AUTOCHECKBOX|WS_TABSTOP,120,115,230,25,103);SendMessageW(calmBox,BM_SETCHECK,settings.calm?BST_CHECKED:BST_UNCHECKED,0);
  control(h,L"BUTTON",L"Zapisz",BS_DEFPUSHBUTTON|WS_TABSTOP,194,163,90,30,IDOK);control(h,L"BUTTON",L"Anuluj",WS_TABSTOP,290,163,90,30,IDCANCEL);return 0;
 case WM_COMMAND:if(LOWORD(w)==IDOK){int m=int(SendMessageW(modeBox,CB_GETCURSEL,0,0)),s=int(SendMessageW(speedBox,CB_GETCURSEL,0,0));if(m>=0&&fixedMode<0)settings.mode=DWORD(m);if(s>=0)settings.speed=DWORD((s+1)*25);settings.calm=SendMessageW(calmBox,BM_GETCHECK,0,0)==BST_CHECKED;loadSettings(true);DestroyWindow(h);return 0;}if(LOWORD(w)==IDCANCEL){DestroyWindow(h);return 0;}break;
 case WM_CLOSE:DestroyWindow(h);return 0;
 case WM_DESTROY:PostQuitMessage(0);return 0;
 }return DefWindowProcW(h,msg,w,l);
}
int config(HWND parent){
 WNDCLASSW c{};c.hInstance=instance;c.lpfnWndProc=configProc;c.lpszClassName=L"MateriaLab.Config";c.hCursor=LoadCursorW(nullptr,IDC_ARROW);c.hbrBackground=reinterpret_cast<HBRUSH>(COLOR_BTNFACE+1);RegisterClassW(&c);
 RECT r{0,0,400,210};AdjustWindowRectEx(&r,WS_CAPTION|WS_SYSMENU,FALSE,WS_EX_DLGMODALFRAME);HWND h=CreateWindowExW(WS_EX_DLGMODALFRAME,c.lpszClassName,L"MateriaLab — ustawienia",WS_CAPTION|WS_SYSMENU|WS_VISIBLE,CW_USEDEFAULT,CW_USEDEFAULT,r.right-r.left,r.bottom-r.top,parent,nullptr,instance,nullptr);if(!h)return 1;
 MSG msg{};while(GetMessageW(&msg,nullptr,0,0)>0){if(msg.message==WM_KEYDOWN&&msg.wParam==VK_ESCAPE){DestroyWindow(h);continue;}if(!IsDialogMessageW(h,&msg)){TranslateMessage(&msg);DispatchMessageW(&msg);}}return 0;
}
int WINAPI wWinMain(HINSTANCE h,HINSTANCE,PWSTR,int){
 instance=h;SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);loadSettings(false);
 wchar_t exe[32768]{};GetModuleFileNameW(nullptr,exe,32768);auto stem=std::filesystem::path(exe).stem().wstring();for(int i=0;i<12;i++)if(_wcsicmp(stem.c_str(),labels[i])==0)fixedMode=i;
 int argc=0;LPWSTR* argv=CommandLineToArgvW(GetCommandLineW(),&argc);std::wstring arg=argc>1&&argv?argv[1]:L"/c";std::transform(arg.begin(),arg.end(),arg.begin(),[](wchar_t c){return std::towlower(c);});
 if(!arg.empty()&&arg[0]==L'-')arg[0]=L'/';std::wstring val;auto colon=arg.find(L':');if(colon!=std::wstring::npos){val=arg.substr(colon+1);arg.resize(colon);}else if(argc>2&&argv)val=argv[2];if(argv)LocalFree(argv);
 HWND parent=nullptr;if(!val.empty()){wchar_t* end=nullptr;unsigned long long n=wcstoull(val.c_str(),&end,0);if(end&&!*end)parent=reinterpret_cast<HWND>(static_cast<UINT_PTR>(n));if(parent&&!IsWindow(parent))parent=nullptr;}
 try{if(arg==L"/s")return runSaver(nullptr);if(arg==L"/p")return parent?runSaver(parent):1;if(arg==L"/c")return config(parent);return config(nullptr);}catch(const std::exception&){MessageBoxW(parent,L"Nie udało się uruchomić symulacji.",L"MateriaLab",MB_OK|MB_ICONERROR);return 2;}
}
