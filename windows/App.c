#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0a00
#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <shellapi.h>
#include <shlobj.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include "../Engine.h"
#include "../MusicMode.h"
#include "../ShoalClock.h"
#include "Raster.h"
#include "../LetterMask.h"
#include "growth.h"

static const WCHAR className[]=L"SeaWindow.Ocean";
static const WCHAR key[]=L"Software\\SeaWindow";
static const GUID displayState={0x6fe69556,0x704a,0x47a0,{0x8f,0x24,0xc2,0x8d,0x93,0x6f,0xda,0x47}};
enum { TRAY=WM_APP+1, REOPEN, ANIMATE=1, CLOCK_TIMER=2 };
enum { GIVE=1, NAP, HORSE, PIN, GLASS, PASS, CORNER, NEXT, PAUSE, TOGGLE, QUIT,
       GUIDE, HOURLY, PREVIEW, LETTERS, MUSIC, MUSIC_TEST, MUSIC_RETRY, KELP_PANEL, REMINDER, FX=60, WIDTH=100, HEIGHT=200, LOOK=300, ENTRY=400 };
static const int ratios[]={1,2,3,5,0},heights[]={144,180,240,320,434,560};
typedef struct { int x,y,w,h; } Box;
typedef struct { Box box; DWORD top,glass,pass,progress; } Settings;
static Settings prefs;
static HWND window,kelpPanel;
static DWORD kelpRange;
static void showKelp(void);
static void kelpMode(HWND panel);
static HBITMAP portraits[CRAB_LOOKS];
static NOTIFYICONDATAW tray;
static UINT taskbarCreated;
static BOOL hasTray,hidden,paused,asleep,testing;
static HPOWERNOTIFY power;
static ULONGLONG lastTick;
static struct { POINT point; Box box; int edge; BOOL moving,active; } drag;
static struct { HDC dc; HBITMAP bitmap; HGDIOBJ previous; uint32_t *pixels; int w,h; } surface;

static int clamp(int n,int low,int high){return n>high?high:n<low?low:n;}
static RECT workArea(HMONITOR m){
    MONITORINFO info={.cbSize=sizeof(info)};
    if(!GetMonitorInfoW(m,&info))SystemParametersInfoW(SPI_GETWORKAREA,0,&info.rcWork,0);
    RECT r=info.rcWork;
    InflateRect(&r,-4,-4);
    return r;
}
static HMONITOR nearest(Box b){
    POINT center={b.x+b.w/2,b.y+b.h/2};
    return MonitorFromPoint(center,MONITOR_DEFAULTTONEAREST);
}
// Render in a separate mouse-transparent band so the aquarium can keep its
// own position, opacity and hit testing even during the crossing.
static void action(UINT cmd);
#include "ClockReminder.inc"
static BOOL hourly=TRUE;
static HourWatch watch;
static ShoalVisit visit;
static struct {
    HWND hwnd;
    ShoalClock *shoal;
    HDC dc;
    HBITMAP bitmap;
    HGDIOBJ previous;
    uint32_t *pixels;
    ULONGLONG lastFrame;
    double elapsed;
    POINT pos;
    SIZE size;
} band;
// Keep the full monitor rectangle (including negative coordinates) and the
// original time. The display-change handler cancels this snapshot on hotplug.
static struct {
    RECT *screens;
    int count,next,hour,minute;
    BOOL letter;
    LetterPages pages;
} tour;
static BOOL CALLBACK collectScreen(HMONITOR monitor,HDC dc,LPRECT bounds,LPARAM unused){
    MONITORINFO info={.cbSize=sizeof(info)};
    if(!GetMonitorInfoW(monitor,&info) || IsRectEmpty(&info.rcMonitor))return TRUE;
    for(int i=0;i<tour.count;i++)if(EqualRect(&info.rcMonitor,&tour.screens[i]))return TRUE;
    RECT *screens=realloc(tour.screens,(tour.count+1)*sizeof(*screens));
    if(!screens)return FALSE;
    tour.screens=screens;
    int at=tour.count;
    if(info.dwFlags&MONITORINFOF_PRIMARY){
        memmove(screens+1,screens,tour.count*sizeof(*screens));
        at=0;
    }
    screens[at]=info.rcMonitor;tour.count++;
    return TRUE;
}
static void closeBand(void){
    if(!band.hwnd)return;
    DestroyWindow(band.hwnd);
    if(band.previous)SelectObject(band.dc,band.previous);
    if(band.bitmap)DeleteObject(band.bitmap);
    if(band.dc)DeleteDC(band.dc);
    freeShoal(band.shoal);
    ZeroMemory(&band,sizeof(band));
}
static void endClock(void){
    KillTimer(window,CLOCK_TIMER);
    closeBand();
    free(tour.screens);
    ZeroMemory(&tour,sizeof(tour));
}
static BOOL paintBand(double t){
    drawShoal(band.shoal,t,band.pixels);
    POINT origin={0,0};
    BLENDFUNCTION blend={AC_SRC_OVER,0,255,AC_SRC_ALPHA};
    return UpdateLayeredWindow(band.hwnd,NULL,&band.pos,&band.size,band.dc,&origin,0,&blend,ULW_ALPHA);
}
static BOOL openBand(RECT r,const unsigned char *mask){
    int w=r.right-r.left;
    ShoalClock *s;
    if(mask){
        s=newLetterShoal(w,r.bottom-r.top,mask,(ShoalVisit){GetTickCount(),CLOCK_FUSILIER,0});
    }else{
        const unsigned char *masks[LETTER_PAGES]={0};
        for(int i=0;i<tour.pages.count;i++)masks[i]=letterMask(tour.pages.lines[i]);
        s=newClockSequence(w,r.bottom-r.top,tour.hour,tour.minute,visit,masks,tour.pages.count);
        for(int i=0;i<tour.pages.count;i++)free((void*)masks[i]);
    }
    if(!s)return FALSE;
    int h=shoalHeight(s);
    band.pos=(POINT){r.left,r.top+(r.bottom-r.top-h)/2};
    band.size=(SIZE){w,h};
    band.hwnd=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_LAYERED|WS_EX_NOACTIVATE|WS_EX_TRANSPARENT|WS_EX_TOPMOST,
        L"STATIC",L"",WS_POPUP,band.pos.x,band.pos.y,w,h,NULL,NULL,GetModuleHandleW(NULL),NULL);
    if(!band.hwnd){freeShoal(s);return FALSE;}
    band.shoal=s;
    BITMAPINFO info={.bmiHeader={.biSize=sizeof(BITMAPINFOHEADER),.biWidth=w,
        .biHeight=-h,.biPlanes=1,.biBitCount=32,.biCompression=BI_RGB}};
    band.dc=CreateCompatibleDC(NULL);
    band.bitmap=CreateDIBSection(band.dc,&info,DIB_RGB_COLORS,(void**)&band.pixels,NULL,0);
    if(!band.dc || !band.bitmap || !(band.previous=SelectObject(band.dc,band.bitmap))){
        closeBand();return FALSE;
    }
    band.lastFrame=GetTickCount64();
    if(!paintBand(0)){closeBand();return FALSE;}
    if(!testing)ShowWindow(band.hwnd,SW_SHOWNOACTIVATE);
    return TRUE;
}
static BOOL nextPage(void){
    if(tour.pages.next>=tour.pages.count)return FALSE;
    unsigned char *mask=letterMask(tour.pages.lines[tour.pages.next++]);
    if(!mask)return FALSE;
    RECT primary={0,0,GetSystemMetrics(SM_CXSCREEN),GetSystemMetrics(SM_CYSCREEN)};
    BOOL ok=openBand(primary,mask);
    free(mask);
    return ok;
}
static void nextClockScreen(void){
    closeBand();
    // Each monitor gets the captured time and then all reminder pages.
    if(tour.letter && nextPage())return;
    while(tour.next<tour.count){
        tour.pages.next=0;
        if(openBand(tour.screens[tour.next++],NULL))return;
    }
    endClock();
}
static void clockFrame(void){
    if(!band.hwnd)return;
    ULONGLONG now=GetTickCount64();
    double t=shoalStep(band.elapsed,(now-band.lastFrame)*.001,tour.letter);
    band.elapsed=t;band.lastFrame=now;
    if(t>=shoalDuration(band.shoal) || !paintBand(t))nextClockScreen();
}
static void startClock(int hour,int minute){
    endClock();
    if(asleep)return;
    tour.hour=hour;tour.minute=minute;
    splitLetter(&tour.pages,reminder,(int)wcslen(reminder));
    if(!EnumDisplayMonitors(NULL,NULL,collectScreen,0)){endClock();return;}
    DWORD last=0,bytes=sizeof(last);
    if(!testing)RegGetValueW(HKEY_CURRENT_USER,key,L"LastShoal",RRF_RT_REG_DWORD,NULL,&last,&bytes);
    LARGE_INTEGER ticks;
    QueryPerformanceCounter(&ticks);
    visit=nextVisit(ticks.LowPart,(int)last);
    nextClockScreen();
    if(band.hwnd && !testing){
        DWORD kind=visit.species;
        RegSetKeyValueW(HKEY_CURRENT_USER,key,L"LastShoal",REG_DWORD,&kind,sizeof(kind));
    }
    if(band.hwnd && !testing && !SetTimer(window,CLOCK_TIMER,33,NULL))endClock();
}
static BOOL playLetter(const WCHAR *text){
    if(band.hwnd||hidden||paused||asleep)return FALSE;
    if(!splitLetter(&tour.pages,text,(int)wcslen(text)))return FALSE;
    tour.letter=TRUE;
    if(!nextPage()||(!testing&&!SetTimer(window,CLOCK_TIMER,33,NULL))){endClock();return FALSE;}
    return TRUE;
}
#include "Letters.inc"
static Box fit(Box b){
    RECT r=workArea(nearest(b));
    b.h=clamp(b.h,128,min(780,min(r.bottom-r.top,r.right-r.left)));
    b.w=clamp(b.w,b.h,r.right-r.left);
    b.x=clamp(b.x,r.left,r.right-b.w);
    b.y=clamp(b.y,r.top,r.bottom-b.h);
    return b;
}
static Box corner(void){
    RECT r=workArea(MonitorFromPoint((POINT){0,0},MONITOR_DEFAULTTOPRIMARY));
    return fit((Box){r.right-736,r.bottom-256,720,240});
}
static void loadSettings(void){
    loadReminder();
    DWORD setting=1,length=sizeof(setting);
    if(!testing && RegGetValueW(HKEY_CURRENT_USER,key,L"HourlyShoal",RRF_RT_REG_DWORD,NULL,
                               &setting,&length)==ERROR_SUCCESS)hourly=!!setting;
    DWORD fx=0;length=sizeof(fx);
    if(!testing && RegGetValueW(HKEY_CURRENT_USER,key,L"MusicStyle",RRF_RT_REG_DWORD,NULL,
                               &fx,&length)==ERROR_SUCCESS)musicSelectStyle((int)fx);
    length=sizeof(kelpRange);
    if(!testing)RegGetValueW(HKEY_CURRENT_USER,key,L"KelpRange",RRF_RT_REG_DWORD,NULL,&kelpRange,&length);
    kelpRange=kelpChecked(kelpRange);sceneSetKelp(kelpRange);
    Settings saved;
    DWORD bytes=sizeof(saved);
    prefs=(Settings){.box=corner(),.top=1,.progress=ORIGINAL_GROWTH};
    if(testing || RegGetValueW(HKEY_CURRENT_USER,key,L"State1",RRF_RT_REG_BINARY,NULL,&saved,&bytes)
            !=ERROR_SUCCESS || bytes!=sizeof(saved))return;
    if((saved.progress>>24)<=10)prefs.progress=saved.progress;
    prefs.top=!!saved.top; prefs.glass=!!saved.glass; prefs.pass=!!saved.pass;
    Box b=saved.box;
    if(b.w>=128 && b.w<=65536 && b.h>=128 && b.h<=780 &&
       b.x>=-100000 && b.x<=100000 && b.y>=-100000 && b.y<=100000)prefs.box=fit(b);
}
static void saveSettings(void){
    prefs.progress=growth();
    if(!testing)RegSetKeyValueW(HKEY_CURRENT_USER,key,L"State1",REG_BINARY,&prefs,sizeof(prefs));
}

// Keep the old State1 layout so earlier versions' growth and placement survive.
static void loadLook(void){
    DWORD value=0,bytes=sizeof(value);
    if(!testing && RegGetValueW(HKEY_CURRENT_USER,key,L"CrabLook",RRF_RT_REG_DWORD,NULL,
                               &value,&bytes)==ERROR_SUCCESS && value<CRAB_LOOKS)
        chooseCrab((int)value);
}

static BOOL writeFileAtomically(const WCHAR *dir,const WCHAR *path,const void *data,DWORD size){
    WCHAR temp[MAX_PATH];
    if(!GetTempFileNameW(dir,L"sea",0,temp))return FALSE;
    HANDLE f=CreateFileW(temp,GENERIC_WRITE,0,NULL,TRUNCATE_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if(f!=INVALID_HANDLE_VALUE){
        DWORD written=0;
        BOOL ok=WriteFile(f,data,size,&written,NULL) && written==size;
        if(CloseHandle(f) && ok && MoveFileExW(temp,path,MOVEFILE_REPLACE_EXISTING))return TRUE;
    }
    DeleteFileW(temp);
    return FALSE;
}

// Preserve the exporter's CSP and credits byte for byte. Some HTML handlers
// drop a #fragment on file paths, so open a local redirect for each entry.
static BOOL writeGuide(const WCHAR *dir,int id,WCHAR path[MAX_PATH]){
    HRSRC res=FindResourceW(NULL,MAKEINTRESOURCEW(102),RT_RCDATA);
    if(!res || wcslen(dir)>MAX_PATH-32 || id<0 || id>999)return FALSE;
    DWORD size=SizeofResource(NULL,res);
    HGLOBAL loaded=LoadResource(NULL,res);
    const void *data=loaded?LockResource(loaded):NULL;
    if(!data || !size)return FALSE;
    swprintf(path,MAX_PATH,L"%ls\\SeaWindow-Guide.html",dir);
    if(!writeFileAtomically(dir,path,data,size))return FALSE;
    char link[160];
    int len=snprintf(link,sizeof(link),"<!doctype html><meta http-equiv=\"refresh\" "
                     "content=\"0;url=SeaWindow-Guide.html#%d\">",id);
    swprintf(path,MAX_PATH,L"%ls\\entry-%d.html",dir,id);
    return len>0 && (size_t)len<sizeof(link) && writeFileAtomically(dir,path,link,(DWORD)len);
}
static void openGuide(int id){
    WCHAR dir[MAX_PATH],path[MAX_PATH];
    if(SUCCEEDED(SHGetFolderPathW(NULL,CSIDL_LOCAL_APPDATA,NULL,0,dir)) &&
       wcslen(dir)<MAX_PATH-48){
        wcscat(dir,L"\\SeaWindow");
        if((CreateDirectoryW(dir,NULL) || GetLastError()==ERROR_ALREADY_EXISTS) &&
           writeGuide(dir,id,path) &&
           (INT_PTR)ShellExecuteW(NULL,L"open",path,NULL,NULL,SW_SHOWNORMAL)>32)return;
    }
    MessageBoxW(window,L"无法打开离线图鉴，请检查用户目录和默认浏览器设置。",L"海窗",MB_ICONERROR);
}

static void freeSurface(void){
    if(surface.previous)SelectObject(surface.dc,surface.previous);
    if(surface.bitmap)DeleteObject(surface.bitmap);
    if(surface.dc)DeleteDC(surface.dc);
    ZeroMemory(&surface,sizeof(surface));
}
static BOOL draw(void){
    Box b=prefs.box;
    if(b.w!=surface.w || b.h!=surface.h){
        freeSurface();
        BITMAPINFO info={.bmiHeader={.biSize=sizeof(BITMAPINFOHEADER),.biWidth=b.w,
            .biHeight=-b.h,.biPlanes=1,.biBitCount=32,.biCompression=BI_RGB}};
        surface.dc=CreateCompatibleDC(NULL);
        surface.bitmap=CreateDIBSection(surface.dc,&info,DIB_RGB_COLORS,(void**)&surface.pixels,NULL,0);
        if(!surface.dc || !surface.bitmap){freeSurface();return FALSE;}
        surface.previous=SelectObject(surface.dc,surface.bitmap);
        if(!surface.previous){freeSurface();return FALSE;}
        surface.w=b.w;surface.h=b.h;
        setOceanAspect((double)b.w/b.h);
    }
    renderFrame(surface.pixels,b.w,b.h,prefs.glass,prefs.pass);
    BLENDFUNCTION blend={AC_SRC_OVER,0,255,AC_SRC_ALPHA};
    POINT origin={0,0},pos={b.x,b.y};
    SIZE size={b.w,b.h};
    return UpdateLayeredWindow(window,NULL,&pos,&size,surface.dc,&origin,0,&blend,ULW_ALPHA);
}
static void schedule(void){
    KillTimer(window,ANIMATE);
    musicSuspend(hidden||paused||asleep);
    if(!hidden && !paused && !asleep && !testing){
        int hour;
        hourCrossed(&watch,time(NULL),1,&hour);
        lastTick=GetTickCount64();
        SetTimer(window,ANIMATE,40,NULL);
    }else endClock();
}
static void updateClickThrough(BOOL trayAvailable){
    if(!trayAvailable)prefs.pass=FALSE;
    LONG_PTR ex=GetWindowLongPtrW(window,GWL_EXSTYLE);
    SetWindowLongPtrW(window,GWL_EXSTYLE,prefs.pass?ex|WS_EX_TRANSPARENT:ex&~WS_EX_TRANSPARENT);
}
static void applyOptions(void){
    updateClickThrough(hasTray);
    SetWindowPos(window,prefs.top?HWND_TOPMOST:HWND_NOTOPMOST,0,0,0,0,
                 SWP_NOACTIVATE|SWP_NOSIZE|SWP_NOMOVE|SWP_FRAMECHANGED);
}
static void show(BOOL visible){
    hidden=!visible && hasTray;
    if(!hidden)draw();
    ShowWindow(window,hidden?SW_HIDE:SW_SHOWNOACTIVATE);
    schedule();
}
static void resize(int w,int h){
    Box b=prefs.box;
    RECT r=workArea(nearest(b));
    int right=b.x+b.w,bottom=b.y+b.h;
    if(r.right-right<24)b.x=right-w;
    else if(b.x-r.left>=24)b.x+=(b.w-w)/2;
    b.y+=r.bottom-bottom<24?b.h-h:(b.h-h)/2;
    b.h=h;
    // Clamp to the original monitor before recomputing the nearest one.
    b.w=clamp(w,h,r.right-r.left);
    b.x=clamp(b.x,r.left,r.right-b.w);
    b.y=clamp(b.y,r.top,r.bottom-h);
    prefs.box=fit(b);
}
typedef struct { HMONITOR first,current,next; BOOL found; } Screens;
static BOOL CALLBACK enumerate(HMONITOR m,HDC dc,LPRECT r,LPARAM data){
    Screens *s=(Screens*)data;
    if(!s->first)s->first=m;
    if(s->found){s->next=m;return FALSE;}
    s->found=(m==s->current);
    return TRUE;
}
static void nextScreen(void){
    Box b=prefs.box;
    Screens screens={.current=nearest(b)};
    EnumDisplayMonitors(NULL,NULL,enumerate,(LPARAM)&screens);
    RECT old=workArea(screens.current),r=workArea(screens.next?screens.next:screens.first);
    if(b.w>=old.right-old.left)b.w=r.right-r.left;
    b.w=min(b.w,r.right-r.left); b.h=min(b.h,r.bottom-r.top);
    b.x=max(r.left,r.right-b.w-16); b.y=max(r.top,r.bottom-b.h-16);
    prefs.box=fit(b);
}

// The engine uses a 217-unit-high ocean; zero is reserved for menu feeding.
static unsigned feedPosition(int x,int height){
    return (unsigned)max(1,x*217/height);
}
static void give(unsigned position){
    paused=FALSE;
    if(musicMode()!=MUSIC_OFF && position)musicClick(position);
    feed(position);
    show(TRUE);
}

static void action(UINT cmd){
    Box b=prefs.box;
    if(cmd>=WIDTH && cmd<WIDTH+ARRAYSIZE(ratios)){
        RECT r=workArea(nearest(b));
        int ratio=ratios[cmd-WIDTH];
        resize(ratio?ratio*b.h:r.right-r.left,b.h);
    }else if(cmd>=HEIGHT && cmd<HEIGHT+ARRAYSIZE(heights)){
        int h=heights[cmd-HEIGHT];
        resize(MulDiv(b.w,h,b.h),h);
    }else if(cmd>=LOOK && cmd<LOOK+CRAB_LOOKS){
        DWORD value=cmd-LOOK;
        chooseCrab((int)value);
        if(!testing)RegSetKeyValueW(HKEY_CURRENT_USER,key,L"CrabLook",REG_DWORD,&value,sizeof(value));
        draw();return;
    }else if(cmd>=FX && cmd<FX+MUSIC_STYLES){
        DWORD fx=cmd-FX;
        musicSelectStyle((int)fx);
        if(!testing)RegSetKeyValueW(HKEY_CURRENT_USER,key,L"MusicStyle",REG_DWORD,&fx,sizeof(fx));
        if(musicMode()==MUSIC_OFF){
            paused=FALSE;musicSwitch(MUSIC_DEMO);if(!testing)show(TRUE);
        }else draw();
        if(kelpPanel)kelpMode(kelpPanel);
        return;
    }else if(cmd>=ENTRY && cmd<ENTRY+100){
        openGuide((int)(cmd-ENTRY));return;
    }else switch(cmd){
        case KELP_PANEL:showKelp();return;
        case MUSIC:case MUSIC_TEST:case MUSIC_RETRY:{
            MusicMode next=cmd==MUSIC_TEST?MUSIC_DEMO:MUSIC_LIVE;
            if(next==musicMode() && cmd!=MUSIC_RETRY)next=MUSIC_OFF;
            if(testing && next==MUSIC_LIVE)return;
            musicSwitch(next);
            if(kelpPanel)kelpMode(kelpPanel);
            if(next!=MUSIC_OFF){paused=FALSE;if(!testing)show(TRUE);}else if(!hidden)draw();
            return;
        }
        case HOURLY:{
            hourly=!hourly;watch.pendingUntil=0;
            DWORD value=hourly;
            if(!testing)RegSetKeyValueW(HKEY_CURRENT_USER,key,L"HourlyShoal",REG_DWORD,&value,sizeof(value));
            if(!hourly&&!tour.letter)endClock();
            return;
        }
        case LETTERS:openLetters();return;
        case REMINDER:editReminder();return;
        case PREVIEW:{
            if(tour.letter)return;
            SYSTEMTIME now;GetLocalTime(&now);
            startClock(now.wHour,now.wMinute);return;
        }
        case GUIDE: openGuide(crabLook());return;
        case GIVE: give(0);return;
        case NAP: case HORSE:
            if(cmd==NAP)promptHabit();
            else call_horse();
            paused=FALSE;show(TRUE);return;
        case PAUSE: paused=!paused;schedule();return;
        case TOGGLE: show(hidden);return;
        case PIN: prefs.top=!prefs.top;break;
        case GLASS: prefs.glass=!prefs.glass;break;
        case PASS: prefs.pass=!prefs.pass;break;
        case NEXT: nextScreen();break;
        case CORNER: prefs.box=corner();prefs.pass=FALSE;hidden=FALSE;break;
        case QUIT: DestroyWindow(window);return;
        default:return;
    }
    applyOptions();show(!hidden);saveSettings();
}

static HMENU visitorsMenu(void){
    HMENU visitors=CreatePopupMenu();
    Sighting list[MAX_SIGHTINGS];
    int count=sightings(list);
    for(int i=0;i<count;i++){
        Sighting s=list[i];
        WCHAR name[64],behavior[96],line[180];
        if(!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.name,-1,name,ARRAYSIZE(name)) ||
           !MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.behavior,-1,behavior,ARRAYSIZE(behavior)))continue;
        if(s.count>1)swprintf(line,ARRAYSIZE(line),L"%ls × %d   ·   %ls",name,s.count,behavior);
        else swprintf(line,ARRAYSIZE(line),L"%ls   ·   %ls",name,behavior);
        AppendMenuW(visitors,0,ENTRY+s.guideID,line);
    }
    if(GetMenuItemCount(visitors)==0)AppendMenuW(visitors,MF_GRAYED,0,L"等待下一位访客");
    return visitors;
}

static const WCHAR *moodText(int mood){
    static const WCHAR *moods[]={L"漫步中",L"装睡中",L"偷看小鱼",L"出钳了",L"抓到了",
        L"扑空了",L"躲避中",L"挥钳中",L"海马点头",L"翻沙觅食",L"清理眼柄",L"试探珍珠贝",
        L"被贝壳吓了一跳",L"伸钳接星星",L"谁抢了我的星星",L"盯着猎物",L"玩泡泡",L"探头张望",
        L"拾取红树落叶",L"小螯筛沙",L"挥动大螯",L"划水侧游",L"疾跑与停望",L"摆动海葵觅食",
        L"循迹找贝",L"举起海葵防御",L"退回沙洞"};
    return (unsigned)mood<ARRAYSIZE(moods)?moods[mood]:NULL;
}
static HMENU looksMenu(void){
    static const WCHAR *labels[]={L"红螯蟹 · 拾落叶",L"招潮蟹 · 小螯筛沙",L"蓝泳蟹 · 划水追猎",
        L"幽灵蟹 · 沙滩疾跑",L"拳击蟹 · 海葵防御",L"经典小螃蟹 · 欧洲绿蟹 · 探贝"};
    HMENU looks=CreatePopupMenu();
    for(int k=0;k<CRAB_LOOKS;k++){
        if(k==CLASSIC)AppendMenuW(looks,MF_SEPARATOR,0,NULL);
        if(!portraits[k]){
            uint32_t *pixels=NULL;
            BITMAPINFO info={.bmiHeader={.biSize=sizeof(BITMAPINFOHEADER),.biWidth=PORTRAIT_W,
                .biHeight=-PORTRAIT_H,.biPlanes=1,.biBitCount=32,.biCompression=BI_RGB}};
            portraits[k]=CreateDIBSection(NULL,&info,DIB_RGB_COLORS,(void**)&pixels,NULL,0);
            if(portraits[k])renderPortrait(pixels,k);
        }
        AppendMenuW(looks,crabLook()==k?MF_CHECKED:0,LOOK+k,labels[k]);
        MENUITEMINFOW item={.cbSize=sizeof(item),.fMask=MIIM_BITMAP,.hbmpItem=portraits[k]};
        if(portraits[k])SetMenuItemInfoW(looks,LOOK+k,FALSE,&item);
    }
    return looks;
}
static const WCHAR *musicTitle(void){
    switch(musicStatus()){
    case INPUT_STARTING:return L"正在连接系统声音…";
    case INPUT_UNAVAILABLE:return L"系统声音未接通 · 将自动重连";
    case INPUT_UNSUPPORTED:return L"检查默认播放设备";
    case MUSIC_DEMONSTRATING:return L"无声试跳 · 15 秒后回到鱼缸";
    case MUSIC_PLAYING:return L"正在跟随系统声音";
    case MUSIC_PAUSED:return L"音乐模式已暂停";
    default:return L"等待电脑播放声音";
    }
}
#include "KelpPanel.inc"
static HMENU musicMenu(void){
    HMENU menu=CreatePopupMenu();
    for(int j=0;j<MUSIC_STYLES;j++){
        unsigned i=styleOrder[j];
        AppendMenuW(menu,musicStyle()==i?MF_CHECKED:0,FX+i,styleNames[i]);
    }
    AppendMenuW(menu,MF_SEPARATOR,0,NULL);
    if(musicMode()==MUSIC_LIVE)AppendMenuW(menu,0,MUSIC_RETRY,L"重新连接系统声音");
    else{
        AppendMenuW(menu,0,MUSIC_TEST,musicMode()==MUSIC_DEMO?L"结束试跳":L"无声试跳 15 秒");
        if(musicMode()==MUSIC_OFF)AppendMenuW(menu,MF_GRAYED,0,L"选择效果也能试跳，不读取声音");
    }
    return menu;
}
static void menu(POINT pt){
    HMENU root=CreatePopupMenu(),width=CreatePopupMenu(),height=CreatePopupMenu();
    WCHAR text[96];
    unsigned g=growth();
    Box b=prefs.box;
    RECT r=workArea(nearest(b));
    const WCHAR *mood=moodText(display_mood());
    swprintf(text,96,L"海窗 · %ls   |   %u 顿 · 捕猎经验 %u/10",
             paused||hidden||!mood?L"休息中":mood,g&0xffffff,g>>24);
    BOOL dancing=musicMode()!=MUSIC_OFF;
    if(dancing)swprintf(text,96,L"海窗 · %ls   |   %u 顿 · 捕猎经验 %u/10",musicTitle(),g&0xffffff,g>>24);
    AppendMenuW(root,MF_GRAYED,0,text);
    AppendMenuW(root,MF_SEPARATOR,0,NULL);
    AppendMenuW(root,musicMode()==MUSIC_LIVE?MF_CHECKED:0,MUSIC,L"音乐模式");
    AppendMenuW(root,MF_POPUP,(UINT_PTR)musicMenu(),L"音乐效果");
    AppendMenuW(root,0,KELP_PANEL,L"海草电平…");
    if(musicMode()==MUSIC_DEMO)AppendMenuW(root,0,MUSIC_TEST,L"结束试跳");
    AppendMenuW(root,MF_SEPARATOR,0,NULL);
    AppendMenuW(root,0,GUIDE,L"生物对照图鉴");
    AppendMenuW(root,MF_POPUP,(UINT_PTR)visitorsMenu(),L"此刻的海窗");
    AppendMenuW(root,MF_POPUP,(UINT_PTR)looksMenu(),L"螃蟹品种");
    AppendMenuW(root,0,GIVE,L"投喂一颗星");
    static const WCHAR *actions[]={L"漂来一片落叶",L"挥动大螯",L"装睡伏击",L"沙地疾跑",L"摆动海葵",L"装睡伏击"};
    AppendMenuW(root,0,NAP,actions[crabLook()]);
    AppendMenuW(root,0,HORSE,L"唤海马");
    AppendMenuW(root,MF_SEPARATOR,0,NULL);
    HMENU chime=CreatePopupMenu();
    AppendMenuW(chime,hourly?MF_CHECKED:0,HOURLY,L"整点自动报时");
    AppendMenuW(chime,0,PREVIEW,L"立即预览");
    AppendMenuW(chime,0,REMINDER,L"自定义提醒…");
    if(visit.species){
        AppendMenuW(chime,MF_SEPARATOR,0,NULL);
        AppendMenuW(chime,0,ENTRY+visit.species,visit.species==CLOCK_FUSILIER?L"最近报时 · 黄尾乌尾鮗":
                    visit.species==CLOCK_CHROMIS?L"最近报时 · 蓝绿雀鲷":L"最近报时 · 飞鱼");
        if(visit.trevally)AppendMenuW(chime,0,ENTRY+CLOCK_JACK,L"过客 · 蓝鳍鲹");
    }
    AppendMenuW(root,MF_POPUP,(UINT_PTR)chime,L"鱼群报时");
    AppendMenuW(root,0,LETTERS,L"鱼群传信…");
    for(unsigned i=0;i<ARRAYSIZE(ratios);i++){
        int n=ratios[i],w=n?b.h*n:r.right-r.left;
        swprintf(text,96,L"%d : 1",n);
        AppendMenuW(width,b.w==w?MF_CHECKED:0,WIDTH+i,n?text:L"铺满屏宽");
    }
    for(unsigned i=0;i<ARRAYSIZE(heights);i++){
        swprintf(text,96,L"%d px",heights[i]);
        AppendMenuW(height,b.h==heights[i]?MF_CHECKED:0,HEIGHT+i,text);
    }
    AppendMenuW(root,MF_POPUP,(UINT_PTR)width,L"横向视野");
    AppendMenuW(root,MF_POPUP,(UINT_PTR)height,L"浮窗高度");
    if(GetSystemMetrics(SM_CMONITORS)>1)AppendMenuW(root,0,NEXT,L"移到另一块屏幕");
    AppendMenuW(root,prefs.top?MF_CHECKED:0,PIN,L"保持置顶");
    AppendMenuW(root,prefs.glass?MF_CHECKED:0,GLASS,L"透明背景");
    AppendMenuW(root,!hasTray?MF_GRAYED:prefs.pass?MF_CHECKED:0,PASS,L"鼠标穿透");
    AppendMenuW(root,0,CORNER,L"移回右下角");
    AppendMenuW(root,MF_SEPARATOR,0,NULL);
    if(!hidden)AppendMenuW(root,0,PAUSE,dancing?(paused?L"继续律动":L"暂停律动"):(paused?L"继续游动":L"暂停游动"));
    if(hasTray)AppendMenuW(root,0,TOGGLE,hidden?L"显示海窗":L"隐藏海窗");
    AppendMenuW(root,MF_SEPARATOR,0,NULL);
    AppendMenuW(root,0,QUIT,L"退出海窗");
    SetForegroundWindow(window);
    UINT cmd=TrackPopupMenu(root,TPM_RETURNCMD|TPM_RIGHTBUTTON,pt.x,pt.y,0,window,NULL);
    PostMessageW(window,WM_NULL,0,0);
    DestroyMenu(root);
    action(cmd);
}

static int hit(POINT p){
    Box b=prefs.box;
    if(p.x>=b.w-23 && p.y>=b.h-23)return 2;
    return p.x<12?-1:p.x>=b.w-12?1:0;
}
static void dragTo(POINT pt){
    Box b=drag.box;
    int dx=pt.x-drag.point.x,dy=pt.y-drag.point.y;
    if(!drag.moving && abs(dx)<3 && abs(dy)<3)return;
    drag.moving=TRUE;
    if(drag.edge){
        RECT r=workArea(nearest(b));
        if(drag.edge==2){
            int dh=MulDiv(dx,b.h,b.w);
            int limit=min(780,min(r.bottom-b.y,MulDiv(r.right-b.x,b.h,b.w)));
            int h=clamp(b.h+(abs(dh)>abs(dy)?dh:dy),128,limit);
            b.w=MulDiv(h,b.w,b.h);b.h=h;
        }else{
            int right=b.x+b.w;
            int limit=drag.edge<0?right-r.left:r.right-b.x;
            b.w=clamp(b.w+drag.edge*dx,b.h,limit);
            if(drag.edge<0)b.x=right-b.w;
        }
        prefs.box=fit(b); draw();
    }else{
        b.x+=dx;b.y+=dy;
        prefs.box=b;
        SetWindowPos(window,NULL,b.x,b.y,0,0,SWP_NOZORDER|SWP_NOSIZE|SWP_NOACTIVATE);
    }
}
static void recover(void){
    prefs.pass=FALSE;
    prefs.box=fit(prefs.box);
    applyOptions();show(TRUE);saveSettings();
}
static LRESULT CALLBACK handle(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp){
    if(!window)return DefWindowProcW(hwnd,msg,wp,lp);
    POINT pt;
    switch(msg){
        case WM_TIMER:
            if(wp==CLOCK_TIMER){clockFrame();return 0;}
            if(wp==ANIMATE && !asleep && !hidden && !paused){
                int hour;
                if(clockDue(&watch,time(NULL),0,hourly,band.hwnd!=NULL,&hour))startClock(hour,0);
                ULONGLONG now=GetTickCount64();
                if(musicMode()!=MUSIC_OFF){
                    MusicStatus status=musicStatus();
                    musicTick((now-lastTick)*.001);
                    if(kelpPanel && (status!=musicStatus() || musicMode()==MUSIC_OFF))kelpMode(kelpPanel);
                }
                advanceOcean(1);
                lastTick=now;
                if(prefs.progress!=growth())saveSettings();
                draw();
            }
            return 0;
        case WM_LBUTTONDOWN:
            GetCursorPos(&drag.point);drag.box=prefs.box;
            drag.edge=hit((POINT){GET_X_LPARAM(lp),GET_Y_LPARAM(lp)});
            drag.active=TRUE;drag.moving=FALSE;
            SetCapture(hwnd);return 0;
        case WM_MOUSEMOVE:
            if(drag.active && GetCursorPos(&pt))dragTo(pt);
            return 0;
        case WM_LBUTTONUP:
            if(drag.active){
                drag.active=FALSE;
                ReleaseCapture();
                if(drag.moving){prefs.box=fit(prefs.box);draw();saveSettings();}
                else if(!drag.edge)give(feedPosition(GET_X_LPARAM(lp),prefs.box.h));
            }
            return 0;
        case WM_CAPTURECHANGED:
            if(drag.active){drag.active=FALSE;prefs.box=fit(prefs.box);draw();}
            return 0;
        case WM_SETCURSOR:{
            GetCursorPos(&pt);ScreenToClient(hwnd,&pt);
            int edge=drag.active?drag.edge:hit(pt);
            SetCursor(LoadCursorW(NULL,edge==2?IDC_SIZENWSE:edge?IDC_SIZEWE:IDC_HAND));
            return TRUE;
        }
        case WM_RBUTTONUP:
            GetCursorPos(&pt);menu(pt);return 0;
        case TRAY:
            if(lp==WM_RBUTTONUP || lp==WM_LBUTTONUP){
                GetCursorPos(&pt);menu(pt);
            }
            return 0;
        case REOPEN: recover();return 0;
        case WM_DISPLAYCHANGE: watch.pendingUntil=0;endClock();prefs.box=fit(prefs.box);draw();return 0;
        case WM_DPICHANGED: case WM_SETTINGCHANGE:
            prefs.box=fit(prefs.box);draw();return 0;
        case WM_POWERBROADCAST:
            if(wp==PBT_POWERSETTINGCHANGE){
                POWERBROADCAST_SETTING *s=(POWERBROADCAST_SETTING*)lp;
                if(IsEqualGUID(&s->PowerSetting,&displayState) && s->DataLength==sizeof(DWORD)){
                    asleep=s->Data[0]==0;
                    schedule();
                }
            }
            return TRUE;
        case WM_QUERYENDSESSION: saveSettings();return TRUE;
        case WM_DESTROY:
            musicSwitch(MUSIC_OFF);
            if(reminderWindow)DestroyWindow(reminderWindow);
            if(kelpPanel)DestroyWindow(kelpPanel);
            if(letters)DestroyWindow(letters);
            endClock();
            KillTimer(hwnd,ANIMATE);
            if(power)UnregisterPowerSettingNotification(power);
            if(hasTray)Shell_NotifyIconW(NIM_DELETE,&tray);
            saveSettings();freeSurface();releaseMasks();
            for(int k=0;k<CRAB_LOOKS;k++)if(portraits[k])DeleteObject(portraits[k]);
            PostQuitMessage(0);return 0;
    }
    if(taskbarCreated && msg==taskbarCreated){
        hasTray=Shell_NotifyIconW(NIM_ADD,&tray);
        if(!hasTray)recover();
        return 0;
    }
    return DefWindowProcW(hwnd,msg,wp,lp);
}

// Exercise a real but hidden layered HWND in Windows CI, without touching
// the user's settings, tray icon or an already running instance.
static int smokeTest(void){
    if(!playLetter(L"你好") || !tour.letter || !paintBand(5) || IsWindowVisible(band.hwnd))return 21;
    endClock();
    if(!CreateDialogParamW(GetModuleHandleW(NULL),MAKEINTRESOURCEW(105),NULL,letterDialog,0))return 22;
    if(!GetDlgItem(letters,LETTER_BOX)||IsWindowEnabled(GetDlgItem(letters,SEND_LETTER)))return 23;
    DestroyWindow(letters);
    if(wcscmp(reminder,L"休息一下"))return 34;
    editReminder();
    if(!reminderWindow || !GetDlgItem(reminderWindow,401))return 35;
    SetDlgItemTextW(reminderWindow,401,L"喝杯水");
    SendDlgItemMessageW(reminderWindow,IDOK,BM_CLICK,0,0);
    if(reminderWindow || wcscmp(reminder,L"喝杯水"))return 36;
    startClock(15,0);
    LONG_PTR flags=WS_EX_NOACTIVATE|WS_EX_TRANSPARENT|WS_EX_LAYERED;
    if(!band.hwnd || (GetWindowLongPtrW(band.hwnd,GWL_EXSTYLE)&flags)!=flags ||
       IsWindowVisible(band.hwnd))return 15;
    int monitorCount=tour.count;
    if(!monitorCount || tour.screens[0].left!=0 || tour.screens[0].top!=0)return 18;
    for(int i=0;i<monitorCount;i++){
        RECT r=tour.screens[i];
        if(!band.hwnd || tour.next!=i+1 || band.pos.x!=r.left || band.size.cx!=r.right-r.left ||
           band.pos.y!=r.top+(r.bottom-r.top-band.size.cy)/2 || tour.hour!=15 || tour.minute!=0)return 19;
        HWND same=band.hwnd;
        if(shoalDuration(band.shoal)<13)return 16;
        for(int j=0;j<10;j++){
            band.elapsed=j+1;clockFrame();
            if(band.hwnd!=same || tour.next!=i+1)return 16;
        }
        if(!band.hwnd || tour.letter || tour.next!=i+1 ||
           wcscmp(tour.pages.lines[0],L"喝杯水") || band.pos.x!=r.left ||
           (GetWindowLongPtrW(band.hwnd,GWL_EXSTYLE)&flags)!=flags ||
           !paintBand(5) || IsWindowVisible(band.hwnd))return 37;
        band.elapsed=shoalDuration(band.shoal);clockFrame();
    }
    if(band.hwnd || tour.screens)return 20;
    startClock(15,0);
    action(HOURLY);
    if(hourly || band.hwnd || tour.screens)return 17;
    action(HOURLY);
    if(!draw() || !surface.pixels)return 2;
    if(feedPosition(0,240)!=1 || feedPosition(600,240)!=542)return 9;
    for(int i=0;i<27;i++)if(!moodText(i))return 10;
    Sighting list[MAX_SIGHTINGS];
    int count=sightings(list);
    HMENU visitors=visitorsMenu();
    WCHAR line[180];
    BOOL menuOK=count>0 && GetMenuItemCount(visitors)==count &&
        GetMenuStringW(visitors,0,line,ARRAYSIZE(line),MF_BYPOSITION)>0 &&
        wcsstr(line,L" · ")!=NULL && GetMenuItemID(visitors,0)==(UINT)(ENTRY+list[0].guideID);
    DestroyMenu(visitors);
    if(!menuOK)return 11;
    unsigned saved=growth();
    for(int k=0;k<CRAB_LOOKS;k++){
        action(LOOK+k);
        HMENU looks=looksMenu();
        BOOL ok=GetMenuItemCount(looks)==CRAB_LOOKS+1 && portraits[k] &&
            (GetMenuState(looks,LOOK+k,MF_BYCOMMAND)&MF_CHECKED);
        DestroyMenu(looks);
        if(!ok || crabLook()!=k || growth()!=saved)return 12;
    }
    WCHAR temp[MAX_PATH],dir[MAX_PATH],path[MAX_PATH];
    DWORD n=GetTempPathW(MAX_PATH,temp);
    if(!n || n>MAX_PATH-64 || !GetTempFileNameW(temp,L"sea",0,dir) ||
       !DeleteFileW(dir) || !CreateDirectoryW(dir,NULL))return 13;
    BOOL guideOK=writeGuide(dir,16,path);
    if(guideOK)DeleteFileW(path);
    swprintf(path,MAX_PATH,L"%ls\\SeaWindow-Guide.html",dir);
    DeleteFileW(path);RemoveDirectoryW(dir);
    if(!guideOK)return 14;
    prefs.glass=TRUE;
    resize(360,180);
    if(!draw() || surface.w!=360 || surface.h!=180)return 3;
    action(KELP_PANEL);
    if(!kelpPanel || !GetDlgItem(kelpPanel,313) || musicStyle()!=KELP_ONLY)return 31;
    SendDlgItemMessageW(kelpPanel,335,BM_CLICK,0,0);
    if(highOf(kelpRange)!=HIGH_DEFAULT+1)return 32;
    SendDlgItemMessageW(kelpPanel,305,BM_CLICK,0,0);
    if(kelpRange!=kelpDefaults())return 33;
    DestroyWindow(kelpPanel);
    action(MUSIC_TEST);
    for(int i=0;i<MUSIC_STYLES;i++){
        action(FX+i);musicTick(.04);advanceOcean(1);musicClick(57);
        HMENU fx=musicMenu();
        BOOL selected=GetMenuState(fx,FX+i,MF_BYCOMMAND)&MF_CHECKED;
        DestroyMenu(fx);
        if(!selected||!draw()||musicMode()!=MUSIC_DEMO||growth()!=saved)return 26;
    }
    action(MUSIC_TEST);
    if(musicMode()!=MUSIC_OFF || !draw() || growth()!=saved)return 27;
    if(hit((POINT){1,20})!=-1 || hit((POINT){359,179})!=2)return 4;
    prefs.pass=TRUE;
    updateClickThrough(TRUE);
    if(!(GetWindowLongPtrW(window,GWL_EXSTYLE)&WS_EX_TRANSPARENT) || !draw())return 5;
    updateClickThrough(FALSE);
    if(prefs.pass || (GetWindowLongPtrW(window,GWL_EXSTYLE)&WS_EX_TRANSPARENT))return 6;
    drag.box=prefs.box;drag.edge=1;
    dragTo((POINT){-80,0});
    if(prefs.box.w!=280 || surface.w!=280)return 7;
    drag.box=prefs.box;drag.edge=2;
    dragTo((POINT){0,-36});
    if(prefs.box.h!=144 || prefs.box.w!=224)return 8;
    return 0;
}

int WINAPI WinMain(HINSTANCE instance,HINSTANCE previous,LPSTR args,int mode){
    testing=!strcmp(args,"--self-test");
    if(!testing){
        HWND existing=FindWindowW(className,NULL);
        if(existing){PostMessageW(existing,REOPEN,0,0);return 0;}
    }
    loadSettings();
    beginOcean((unsigned)GetTickCount64()^GetCurrentProcessId(),prefs.progress);
    loadLook();
    Box b=prefs.box;
    setOceanAspect((double)b.w/b.h);
    advanceOcean(1);
    HICON icon=LoadIconW(instance,MAKEINTRESOURCEW(101));
    WNDCLASSW wc={.lpfnWndProc=handle,.hInstance=instance,.hIcon=icon,
                  .lpszClassName=testing?L"SeaWindow.Test":className};
    if(!icon || !RegisterClassW(&wc))return 1;
    window=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_LAYERED,wc.lpszClassName,L"海窗",
        WS_POPUP,b.x,b.y,b.w,b.h,NULL,NULL,instance,NULL);
    if(!window)return 1;
    if(testing){
        int code=smokeTest();
        DestroyWindow(window);
        return code;
    }
    taskbarCreated=RegisterWindowMessageW(L"TaskbarCreated");
    tray=(NOTIFYICONDATAW){.cbSize=sizeof(tray),.hWnd=window,.uID=1,
        .uFlags=NIF_MESSAGE|NIF_ICON|NIF_TIP,.uCallbackMessage=TRAY,.hIcon=icon,
        .szTip=L"海窗 · 点击管理桌面鱼缸"};
    hasTray=Shell_NotifyIconW(NIM_ADD,&tray);
    power=RegisterPowerSettingNotification(window,&displayState,DEVICE_NOTIFY_WINDOW_HANDLE);
    applyOptions();
    if(!draw()){
        MessageBoxW(NULL,L"无法绘制海窗，请检查显示设置后重试。",L"海窗",MB_ICONERROR);
        DestroyWindow(window);return 1;
    }
    ShowWindow(window,SW_SHOWNOACTIVATE);
    schedule();
    MSG msg;
    while(GetMessageW(&msg,NULL,0,0)>0){
        if(reminderWindow&&IsDialogMessageW(reminderWindow,&msg))continue;
        if(kelpPanel&&IsDialogMessageW(kelpPanel,&msg))continue;
        if(letters&&IsDialogMessageW(letters,&msg))continue;
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return 0;
}
