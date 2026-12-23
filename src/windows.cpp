#define NOMINMAX
#include <windows.h>
#include <shellscalingapi.h>
#include <windowsx.h>
#include <gdiplus.h>

#include <shellapi.h>
#include <mmsystem.h>
#include <wchar.h>
#include "energy.h"

using namespace Gdiplus;
namespace {
constexpr UINT TrayMsg=WM_APP+1, Clock=1;
constexpr wchar_t Settings[]=L"Software\\GokuRunner";
constexpr wchar_t RunKey[]=L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
enum Command { Boost=1, Focus, Exercise, Pause, Sound, Quotes, Breaks, Monitors,
               Small, Medium, Large, AutoIdle, CmdSalute, CmdBox, CmdMeditate, Startup, Quit };
HINSTANCE instance;
HWND window, beamWindow;
bool beamFlip=false, chargeSound=false;
NOTIFYICONDATAW tray{};
UINT taskbarCreated;
Model::LoopCache renderer;
Runner runner;
Travel travel;
bool paused=false, muted=false, across=true, menuOpen=false;
int size=Small;
Time last=0;
RECT work[64];
int screens=0;
Frame current{};
int side=0, labelHeight=0;

BOOL CALLBACK collect(HMONITOR monitor,HDC,LPRECT,LPARAM) {
    MONITORINFO mi{};
    mi.cbSize=sizeof(mi);
    if(!GetMonitorInfo(monitor,&mi) || (!across && !(mi.dwFlags&MONITORINFOF_PRIMARY))) return TRUE;
    RECT r=mi.rcWork;
    int i=screens++;
    while(i && (work[i-1].left>r.left ||
          (work[i-1].left==r.left && work[i-1].top>r.top))) {
        work[i]=work[i-1]; --i;
    }
    work[i]=r;
    return screens<64;
}

void layout(){
    screens=0;
    EnumDisplayMonitors(nullptr,nullptr,collect,0);
    if(!screens) SystemParametersInfo(SPI_GETWORKAREA,0,&work[screens++],0);
    travel={};
    travel.center=(work[0].right-work[0].left)*.3;
}

bool fullscreen(){
    HWND fg=GetForegroundWindow();
    if(!fg || fg==window || fg==GetShellWindow() || fg==GetDesktopWindow() || IsIconic(fg)) return false;
    wchar_t name[96]={};
    GetClassName(fg,name,96);
    if(!wcscmp(name,L"Progman") || !wcscmp(name,L"WorkerW") || !wcscmp(name,L"Shell_TrayWnd")) return false;
    RECT r{};
    MONITORINFO mi{};
    mi.cbSize=sizeof(mi);
    if(!GetClientRect(fg,&r) || !GetMonitorInfo(MonitorFromWindow(fg,MONITOR_DEFAULTTONEAREST),&mi)) return false;
    MapWindowPoints(fg,nullptr,(POINT*)&r,2);
    RECT m=mi.rcMonitor;
    return r.left<=m.left && r.top<=m.top && r.right>=m.right && r.bottom>=m.bottom;
}

struct Surface {
    HDC dc;
    HBITMAP dib;
    HGDIOBJ old;
    BYTE *bits;
    Model::Pixel* staging;
    wchar_t previous[64];
    int w,h;
    void clear(){
        if(dc){SelectObject(dc,old); DeleteObject(dib); DeleteDC(dc);}
        free(staging);
        staging=nullptr;
        previous[0]=0;
        dc=nullptr; w=h=0;
    }
    bool prepare(int width,int height){
        if(width!=w || height!=h){
            clear();
            BITMAPINFO info{};
            info.bmiHeader={sizeof(BITMAPINFOHEADER),width,-height,1,32,BI_RGB,0,0,0,0,0};
            dib=CreateDIBSection(nullptr,&info,DIB_RGB_COLORS,(void**)&bits,nullptr,0);
            if(!dib) return false;
            dc=CreateCompatibleDC(nullptr);
            if(!dc){DeleteObject(dib);return false;}
            old=SelectObject(dc,dib);
            staging=static_cast<Model::Pixel*>(calloc(width*height,sizeof(Model::Pixel)));
            if(!staging){clear();return false;}
            w=width;h=height;
        }

        return true;
    }
} surface{}, beamSurface{};

void present(HWND target,Surface& canvas,POINT to){
    GdiFlush();
    memcpy(canvas.bits,canvas.staging,canvas.w*canvas.h*sizeof(Model::Pixel));
    POINT from={};
    SIZE dims={canvas.w,canvas.h};
    BLENDFUNCTION blend={AC_SRC_OVER,0,255,AC_SRC_ALPHA};
    UpdateLayeredWindow(target,nullptr,&to,&dims,canvas.dc,&from,0,&blend,ULW_ALPHA);
    if(!IsWindowVisible(target)) ShowWindow(target,SW_SHOWNOACTIVATE);
}

void hideBeam(){
    if(IsWindowVisible(beamWindow)) ShowWindow(beamWindow,SW_HIDE);
}
void drawBeam(POINT box,RECT area,bool flip){
    if(!Energy::beamLevel(current)){hideBeam();return;}
    auto palm=Energy::origin(current,side,flip);
    int x=box.x+int(palm.x),y=box.y+int(palm.y);
    int width=flip?x-area.left:area.right-x, height=side*62/100;
    if(width<=0 || !beamSurface.prepare(width,height)){hideBeam();return;}
    memset(beamSurface.staging,0,width*height*sizeof(Model::Pixel));
    Energy::beam(beamSurface.staging,width,height,side,current,flip);
    present(beamWindow,beamSurface,{flip?area.left:x,y-height/2});
}

void sound(int id){
    if(!muted) PlaySound(MAKEINTRESOURCE(id),instance,SND_RESOURCE|SND_ASYNC|SND_NODEFAULT);
}
void interrupt(){
    runner.cancelGesture();
    if(GetCapture()==window) ReleaseCapture();
    hideBeam();
    PlaySound(nullptr,nullptr,0);
}
void finishPress(Time now){
    if(fullscreen()){interrupt();return;}
    Gesture result=runner.release(now);
    if(GetCapture()==window) ReleaseCapture();
    if(result==Gesture::Tap) sound(3);
    else if(result==Gesture::Blast) sound(8);
    else if(result==Gesture::Cancel) PlaySound(nullptr,nullptr,0);
}

void label(Graphics& g,const wchar_t *text){
    if(!text) return;
    float w=(float)surface.w, h=(float)labelHeight;
    SolidBrush bg(Color(233,19,23,41)), fg(Color(255,255,246,223));
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    GraphicsPath pill;
    pill.AddArc(0.f,0.f,h,h,90.f,180.f);
    pill.AddArc(w-h,0.f,h,h,270.f,180.f);
    pill.CloseFigure();
    g.FillPath(&bg,&pill);
    StringFormat fmt;
    fmt.SetAlignment(StringAlignmentCenter);
    fmt.SetLineAlignment(StringAlignmentCenter);
    FontFamily preferred(L"Segoe UI");
    auto* family=preferred.GetLastStatus()==Ok?&preferred:FontFamily::GenericSansSerif();
    Font font(family,h*.5f,FontStyleBold,UnitPixel);
    g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    g.DrawString(text,-1,&font,RectF(0,0,w,h),&fmt,&fg);
}

void render(Time now,Time dt){
    static bool sleeping=false;
    bool hide=paused || fullscreen();
    if(sleeping!=hide){
        sleeping=hide;
        if(hide) interrupt();
        SetTimer(window,Clock,hide?300:16,nullptr);
        dt=0;
    }
    if(hide){
        if(IsWindowVisible(window)) ShowWindow(window,SW_HIDE);
        return;
    }
    // A non-activating window can miss button-up outside its bounds.
    if(runner.holding && !(GetAsyncKeyState(GetSystemMetrics(SM_SWAPBUTTON)?VK_RBUTTON:VK_LBUTTON)&0x8000))
        finishPress(now);
    // Keep the last pose for quick clicks so the charge stance doesn't flash.
    if(runner.holding && now-runner.pressed<130) return;
    if(runner.holding && !chargeSound && now-runner.pressed>=Runner::TapMs){
        chargeSound=true;
        sound(7);
    }
    const int dip=size==Small?122:size==Medium?164:208;
    // Work-area coordinates are physical pixels under per-monitor DPI awareness.
    RECT r=work[travel.screen];
    auto scaleFor=[](RECT area){
        UINT x=96,y=96;
        GetDpiForMonitor(MonitorFromRect(&area,MONITOR_DEFAULTTONEAREST),MDT_EFFECTIVE_DPI,&x,&y);
        return x/96.;
    };
    int previous=travel.screen;
    double scale=scaleFor(r);
    int span=(dip<164 && (runner.quotes || runner.reminders || now<runner.focusEnd || runner.active<runner.pushEnd))?164:dip;
    travel.move(runner.tick(now,dt)*scale*dip/122.,r.right-r.left,int(span*scale*.5),screens);
    r=work[travel.screen];
    if(previous!=travel.screen) scale=scaleFor(r);
    side=int(dip*scale);
    if(side>Model::MaxSide) side=Model::MaxSide;
    int margin=int(span*scale*.5);
    if(travel.center<0) travel.center=r.right-r.left-margin;
    if(travel.center<margin) travel.center=margin;
    if(travel.center>r.right-r.left-margin) travel.center=r.right-r.left-margin;
    labelHeight=int(24*scale);
    int w=side>int(164*scale)?side:int(164*scale);
    if(!surface.prepare(w,side+labelHeight)) return;
    bool flip=(runner.holding || runner.firing)?beamFlip:travel.direction<0;
    if(runner.pose(now)==Pose::Idle && runner.idleClip==Look && runner.active-runner.idleStart<850){
        POINT cursor;
        if(GetCursorPos(&cursor)){
            float dx=float(cursor.x-r.left-travel.center);
            float target=Model::clamp(.5f+(flip?-dx:dx)/(2*side));
            runner.gaze+=.15f*(target-runner.gaze);
        }
    }
    Frame next=runner.frame(now);
    if(next.clip!=current.clip){
        if(next.clip==Look) sound(4);
        if(next.clip==Box) sound(5);
        if(next.clip==Meditate) sound(6);
    }
    current=next;
    const wchar_t *message=nullptr;
    wchar_t countdown[40];
    if(current.clip==Gather && current.phase>=1) message=L"Release!";
    else if(current.clip==Pushup) message=L"Move with me!";
    else if(!runner.holding && runner.quotes && runner.active<runner.messageEnd){
        const wchar_t *lines[]={L"One more rep!",L"Let's go!",L"Keep pushing!",L"You've got this!"};
        message=lines[runner.quote];
    } else if(now<runner.focusEnd){
        int sec=int((runner.focusEnd-now+999)/1000);
        swprintf(countdown,40,L"FOCUS   %02d:%02d",sec/60,sec%60);
        message=countdown;
    }
    // Draw offscreen so the last complete frame stays available during rasterization.
    auto* bits=surface.staging;
    auto* character=bits+w*labelHeight+(w-side)/2;
    renderer.render(current,character,w,side,flip);
    if(current.clip==Meditate) Energy::particles(character,w,side,current);
    if(current.clip==Gather || current.clip==Fire) Energy::ball(character,w,side,current,flip);
    if(!message)message=L"";
    if(wcscmp(surface.previous,message)){
        wcscpy(surface.previous,message);
        memset(bits,0,w*labelHeight*sizeof(Model::Pixel));
        if(*message){
            Bitmap target(w,labelHeight,4*w,PixelFormat32bppPARGB,reinterpret_cast<BYTE*>(bits));
            Graphics g(&target);
            label(g,message);
        }
    }
    POINT to={r.left+int(travel.center)-w/2,r.bottom-labelHeight-side*150/160-int(5*scale)};
    present(window,surface,to);
    drawBeam({to.x+(w-side)/2,to.y+labelHeight},r,flip);
}

void addTray(){
    Shell_NotifyIcon(NIM_ADD,&tray);
}
void settings(bool save){
    DWORD state=0;
    if(save){
        state=(size-Small)|(muted?4:0)|(runner.quotes?8:0)|(runner.reminders?16:0)|(across?32:0)|(runner.idleEnabled?0:64);
        RegSetKeyValue(HKEY_CURRENT_USER,Settings,L"Preferences",REG_DWORD,&state,sizeof(state));
    } else {
        DWORD len=sizeof(state);
        if(RegGetValue(HKEY_CURRENT_USER,Settings,L"Preferences",RRF_RT_REG_DWORD,nullptr,&state,&len)==ERROR_SUCCESS){
            size=Small+(state%4<3?state%4:0);
            muted=state&4;runner.quotes=state&8;runner.reminders=state&16;across=state&32;
            runner.idleEnabled=!(state&64);
        }
    }
}
bool atLogin(bool toggle){
    wchar_t exe[MAX_PATH+3]={},value[MAX_PATH+3]={};
    DWORD n=GetModuleFileName(nullptr,exe+1,MAX_PATH);
    if(!n || n>=MAX_PATH) return false;
    exe[0]=exe[n+1]=L'"';
    DWORD bytes=sizeof(value);
    bool enabled=RegGetValue(HKEY_CURRENT_USER,RunKey,L"GokuRunner",RRF_RT_REG_SZ,nullptr,value,&bytes)==ERROR_SUCCESS && !wcscmp(exe,value);
    if(toggle){
        LONG status=enabled?RegDeleteKeyValue(HKEY_CURRENT_USER,RunKey,L"GokuRunner"):
            RegSetKeyValue(HKEY_CURRENT_USER,RunKey,L"GokuRunner",REG_SZ,exe,(n+3)*sizeof(wchar_t));
        if(status!=ERROR_SUCCESS) MessageBox(window,L"Couldn't update your sign-in setting.",L"Goku",MB_ICONWARNING);
    }
    return enabled;
}
void menu(){
    if(menuOpen) return;
    menuOpen=true;
    interrupt();
    HMENU m=CreatePopupMenu();
    auto option=[&](UINT id,const wchar_t *name,bool checked=false){
        AppendMenu(m,MF_STRING|(checked?MF_CHECKED:0),id,name);
    };
    auto divider=[&](){AppendMenu(m,MF_SEPARATOR,0,nullptr);};
    option(Boost,L"Power up!");
    option(Focus,runner.focusEnd>GetTickCount64()?L"End focus session":L"Focus for 25 minutes");
    option(CmdSalute,L"Look and salute");
    option(CmdBox,L"Shadowbox");
    option(CmdMeditate,L"Meditate");
    option(Exercise,L"Do push-ups");
    divider();
    option(Small,L"Small",size==Small);
    option(Medium,L"Medium",size==Medium);
    option(Large,L"Large",size==Large);
    divider();
    option(AutoIdle,L"Random idles",runner.idleEnabled);
    option(Sound,L"Sound",!muted);
    option(Quotes,L"Motivational quotes",runner.quotes);
    option(Breaks,L"Movement reminders (45 min)",runner.reminders);
    option(Monitors,L"Run across monitors",across);
    option(Startup,L"Launch at sign-in",atLogin(false));
    divider();
    option(Pause,paused?L"Resume":L"Pause and hide");
    option(Quit,L"Exit");
    POINT pt;
    GetCursorPos(&pt);
    SetForegroundWindow(window);
    int id=TrackPopupMenu(m,TPM_RETURNCMD|TPM_RIGHTBUTTON|TPM_NONOTIFY,pt.x,pt.y,0,window,nullptr);
    DestroyMenu(m);
    PostMessage(window,WM_NULL,0,0);
    last=GetTickCount64();
    switch(id){
        case Boost: paused=false;runner.energize(last);sound(3);break;
        case Focus: paused=false;runner.focus(last);if(runner.focusEnd) sound(3);break;
        case CmdSalute: case CmdBox: case CmdMeditate:
            paused=false;
            runner.startIdle(id==CmdSalute?Look:id==CmdBox?Box:Meditate);
            current.clip=Run;
            break;
        case AutoIdle: runner.idleEnabled=!runner.idleEnabled;break;
        case Exercise: paused=false;runner.workout();break;
        case Pause: paused=!paused;break;
        case Small: case Medium: case Large:size=id;break;
        case Sound: muted=!muted;break;
        case Quotes: runner.quotes=!runner.quotes;break;
        case Breaks: runner.reminders=!runner.reminders;runner.nextBreak=runner.active+2700000;break;
        case Monitors: across=!across;layout();break;
        case Startup: atLogin(true);break;
        case Quit: DestroyWindow(window);return;
    }
    if(id>=Sound && id<=AutoIdle) settings(true);
    menuOpen=false;
}
LRESULT CALLBACK events(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp){
    if(taskbarCreated && msg==taskbarCreated){ addTray();return 0; }
    switch(msg){
        case WM_MOUSEACTIVATE:return MA_NOACTIVATE;
        case WM_LBUTTONDOWN:
            if(!menuOpen && !paused && runner.press(GetTickCount64())){
                RECT area=work[travel.screen];
                beamFlip=travel.center>(area.right-area.left)/2;
                chargeSound=false;
                SetCapture(hwnd);
            }
            return 0;
        case WM_LBUTTONUP:
            if(runner.holding) finishPress(GetTickCount64());
            return 0;
        case WM_CANCELMODE: case WM_CAPTURECHANGED:
            if(runner.holding) interrupt();
            break;
        case WM_RBUTTONUP: menu();return 0;
        case TrayMsg:
            if(lp==WM_RBUTTONUP || lp==WM_LBUTTONUP) menu();
            return 0;
        case WM_DISPLAYCHANGE: case WM_SETTINGCHANGE:interrupt();layout();return 0;
        case WM_TIMER:{
            Time now=GetTickCount64(),dt=now-last;
            last=now;
            if(!menuOpen) render(now,dt>100?100:dt);
            return 0;
        }
        case WM_DESTROY:
            KillTimer(hwnd,Clock);
            Shell_NotifyIcon(NIM_DELETE,&tray);
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProc(hwnd,msg,wp,lp);
}
} // namespace

int WINAPI WinMain(HINSTANCE app,HINSTANCE,LPSTR,int){
    instance=app;
    HANDLE guard=CreateMutex(nullptr,FALSE,L"Local\\GokuRunner.Widget");
    if(!guard)return 1;
    if(GetLastError()==ERROR_ALREADY_EXISTS){
        MessageBox(nullptr,L"Goku is already running. Use the tray icon to resume, or exit the previous version first.",L"Goku 3D",MB_ICONINFORMATION);
        CloseHandle(guard);
        return 0;
    }
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    CoInitialize(nullptr);
    ULONG_PTR token;
    GdiplusStartupInput input;
    if(GdiplusStartup(&token,&input,nullptr)!=Ok) return 1;
    HRSRC res=FindResource(app,MAKEINTRESOURCE(2),RT_RCDATA);
    if(!res || !Model::load(LockResource(LoadResource(app,res)),SizeofResource(app,res))){
        MessageBox(nullptr,L"The 3D model couldn't be loaded.",L"Goku",MB_ICONERROR);
        return 1;
    }
    settings(false);
    layout();
    WNDCLASS cls{};
    cls.hInstance=app;
    cls.lpfnWndProc=events;
    cls.hCursor=LoadCursor(nullptr,IDC_HAND);
    cls.lpszClassName=L"GokuRunner";
    cls.hIcon=LoadIcon(app,MAKEINTRESOURCE(1));
    RegisterClass(&cls);
    window=CreateWindowEx(WS_EX_LAYERED|WS_EX_TOPMOST|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,
        cls.lpszClassName,L"Goku",WS_POPUP,0,0,1,1,nullptr,nullptr,app,nullptr);
    if(!window) return 1;
    beamWindow=CreateWindowEx(WS_EX_LAYERED|WS_EX_TOPMOST|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_TRANSPARENT,
        L"STATIC",L"Goku energy",WS_POPUP,0,0,1,1,window,nullptr,app,nullptr);
    if(!beamWindow) return 1;
    runner.seed=unsigned(GetTickCount64());
    tray.cbSize=sizeof(tray);
    tray.hWnd=window;
    tray.uID=1;
    tray.uFlags=NIF_MESSAGE|NIF_ICON|NIF_TIP;
    tray.uCallbackMessage=TrayMsg;
    tray.hIcon=cls.hIcon;
    wcscpy(tray.szTip,L"Goku 3D  •  Click for controls  •  Hold Goku for 3 seconds to charge");
    taskbarCreated=RegisterWindowMessage(L"TaskbarCreated");
    addTray();
    last=GetTickCount64();
    SetTimer(window,Clock,16,nullptr);
    MSG msg;
    while(GetMessage(&msg,nullptr,0,0)>0){
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    beamSurface.clear();
    surface.clear();
    renderer.release();
    GdiplusShutdown(token);
    CoUninitialize();
    CloseHandle(guard);
    return 0;
}
