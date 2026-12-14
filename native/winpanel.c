// SPDX-License-Identifier: GPL-2.0-or-later
/* Shared Win32 views for the bundled Windows utilities. */
#include <windows.h>
#include <tlhelp32.h>
#include <stdio.h>
#include <stdlib.h>
#include "screen.h"
#include "draw.h"

enum { TASKS, REGISTRY, EXPLORER, CALCULATOR } app;
static Canvas page={NULL,624,383};
static const char *const titles[]={"Task Manager","Registry Editor","Explorer","Calculator"};
static const int icons[]={IC_TASKMGR,IC_REGEDIT,IC_EXPLORER,IC_CALC};
static char path[192],input[192],info[192];
static HKEY hive=HKEY_CURRENT_USER;
static int first,selected,total;
typedef struct { char name[260],value[512]; int folder; } Entry;
static Entry rows[36];
static int visible(void) { return min(36,(page.h-109)/29); }
static Entry *row(void) {
    int i=total++-first;
    return i>=0 && i<visible()?rows+i:NULL;
}
static void tasks(void) {
    MEMORYSTATUSEX mem={.dwLength=sizeof(mem)};
    if (GlobalMemoryStatusEx(&mem)) snprintf(info,sizeof(info),"Physical memory    %llu / %llu MiB",
        (mem.ullTotalPhys-mem.ullAvailPhys)>>20,mem.ullTotalPhys>>20);
    HANDLE h=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);
    if (h==INVALID_HANDLE_VALUE) return;
    PROCESSENTRY32 p={.dwSize=sizeof(p)};
    if (Process32First(h,&p)) do {
        Entry *e=row(); if (!e) continue;
        strcpy(e->name,p.szExeFile);
        snprintf(e->value,sizeof(e->value),"PID %lu     Parent %lu     Threads %lu",p.th32ProcessID,p.th32ParentProcessID,p.cntThreads);
    } while (Process32Next(h,&p));
    CloseHandle(h);
}
static void files(void) {
    char pattern[196]; snprintf(pattern,sizeof(pattern),"%s\\*",path);
    WIN32_FIND_DATAA f;
    HANDLE h=FindFirstFileA(pattern,&f);
    if (h==INVALID_HANDLE_VALUE) return;
    do {
        if (!strcmp(f.cFileName,".") || !strcmp(f.cFileName,"..")) continue;
        Entry *e=row(); if (!e) continue;
        strcpy(e->name,f.cFileName);
        e->folder=!!(f.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY);
        if (e->folder) strcpy(e->value,"Folder");
        else snprintf(e->value,sizeof(e->value),"%llu bytes",((unsigned long long)f.nFileSizeHigh<<32)|f.nFileSizeLow);
    } while (FindNextFileA(h,&f));
    FindClose(h);
}
static void registry(void) {
    HKEY key;
    if (RegOpenKeyExA(hive,path,0,KEY_READ,&key)) return;
    for (DWORD i=0;;i++) {
        char name[64]; DWORD n=sizeof(name);
        if (RegEnumKeyExA(key,i,name,&n,NULL,NULL,NULL,NULL)) break;
        Entry *e=row(); if (!e) continue;
        strcpy(e->name,name); strcpy(e->value,"Key"); e->folder=1;
    }
    for (DWORD i=0;;i++) {
        WCHAR name[64]; DWORD n=64,type;
        if (RegEnumValueW(key,i,name,&n,NULL,&type,NULL,NULL)) break;
        Entry *e=row(); if (!e) continue;
        if (!WideCharToMultiByte(CP_UTF8,0,name,-1,e->name,sizeof(e->name),NULL,NULL)) continue;
        n=sizeof(e->value)-1;
        if (type==REG_SZ) RegQueryValueExA(key,e->name,NULL,NULL,(BYTE *)e->value,&n);
        else if (type==REG_DWORD) {
            DWORD d=0; n=4;
            if (!RegQueryValueExA(key,e->name,NULL,NULL,(BYTE *)&d,&n)) snprintf(e->value,sizeof(e->value),"DWORD   %lu",d);
        } else snprintf(e->value,sizeof(e->value),"Type %lu",type);
    }
    RegCloseKey(key);
}
static void refresh(void) {
    do {
        memset(rows,0,sizeof(rows)); total=0;
        if (app==TASKS) tasks();
        if (app==REGISTRY) registry();
        if (app==EXPLORER) files();
        if (first<total || !first) break;
        first=0;
    } while (1);
    selected=clamp(selected,first,max(first,total-1));
}
static void edit(void) {
    char *eq=strchr(input,'=');
    if (!eq || eq==input) { strcpy(info,"Use name=value"); return; }
    *eq=0;
    HKEY key;
    LONG rc=RegOpenKeyExA(hive,path,0,KEY_WRITE,&key);
    if (!rc) {
        rc=RegSetValueExA(key,input,0,REG_SZ,(BYTE *)(eq+1),strlen(eq+1)+1);
        RegCloseKey(key);
    }
    *eq='=';
    if (rc) { strcpy(info,"Could not save value"); return; }
    *input=0; strcpy(info,"Value saved"); refresh();
}
static void open_row(void) {
    if (selected>=total || selected<first || selected>=first+visible()) return;
    Entry *e=rows+selected-first;
    if (!e->folder) {
        if (app==REGISTRY && strlen(e->name)+strlen(e->value)+2<=sizeof(input)) {
            strcpy(input,e->name); strcat(input,"="); strcat(input,e->value);
        }
        return;
    }
    if (strlen(path)+strlen(e->name)+2>sizeof(path)) { strcpy(info,"Path too long"); return; }
    if (*path) strcat(path,"\\");
    strcat(path,e->name); first=selected=0; *input=*info=0; refresh();
}
static void up(void) {
    char *slash=strrchr(path,'\\');
    if (slash) *slash=0;
    else if (app==REGISTRY) *path=0;
    first=selected=0; *input=*info=0; refresh();
}
static void calculate(void) {
    char *end; long long a=strtol(input,&end,10);
    if (end==input || !*end) return;
    char op=*end++,*s=end; long long b=strtol(s,&end,10);
    if (s==end || *end) { strcpy(info,"Enter two integers"); return; }
    if (op=='+') a+=b;
    else if (op=='-') a-=b;
    else if (op=='*') a*=b;
    else if (op=='/' && b) a/=b;
    else { strcpy(info,"Invalid operation"); return; }
    snprintf(input,sizeof(input),"%lld",a);
}
static const char digits[]="789/456*123-0C=+";
static Rect key_rect(int i) { return (Rect){18+i%4*80,90+i/4*62,74,56}; }
static void character(int key) {
    size_t n=strlen(input); *info=0;
    if (key<32 || key>=127) return;
    if (app==CALCULATOR) {
        if (key=='C' || key=='c') { *input=0; return; }
        if (key=='=') { calculate(); return; }
        if (!strchr(digits,key)) return;
    }
    if (n+1<sizeof(input)) { input[n]=key; input[n+1]=0; }
}
static void button(Rect r,const char *text,int on) {
    rounded(page,r.x,r.y,r.w,r.h,7,on?0x286cc7:0xe6effd,256);
    centered(page,r.x+r.w/2,r.y+(r.h-18)/2,text,MEDIUM,on?PAPER:INK);
}
static void paint(HWND h) {
    PAINTSTRUCT ps; HDC dc=BeginPaint(h,&ps);
    int w=page.w,height=page.h;
    box(page,0,0,w,height,PAPER);
    if (app==CALCULATOR) {
        rounded(page,18,14,314,64,12,0x17253e,256);
        right(page,316,31,*input?input:"0",TITLE,PAPER);
        for (int i=0;i<16;i++) { char text[]={digits[i],0}; button(key_rect(i),text,i%4==3 || i==14); }
        centered(page,175,345,info,SMALL,SECONDARY);
    } else {
        sprite(page,16,10,icons[app],40);
        char title[220];
        if (app==REGISTRY) snprintf(title,sizeof(title),"%s\\%s",hive==HKEY_CURRENT_USER?"HKCU":"HKLM",path);
        else snprintf(title,sizeof(title),"%s%s",app==TASKS?info:path,app==EXPLORER && strlen(path)==2?"\\":"");
        label(page,70,20,title,MEDIUM,INK,w-234);
        if (app!=TASKS) {
            button((Rect){w-230,14,67,32},"Up",0);
            button((Rect){w-158,14,62,32},app==REGISTRY?(hive==HKEY_CURRENT_USER?"HKLM":"HKCU"):(*path=='C'?"Z:":"C:"),0);
        }
        button((Rect){w-90,14,74,32},"Reload",1);
        box(page,0,58,w,1,RULE);
        for (int i=0;i<visible() && first+i<total;i++) {
            int y=63+29*i; Entry *e=rows+i;
            if (first+i==selected) rounded(page,10,y,w-20,28,6,0xdcecff,256);
            sprite(page,20,y+4,e->folder?IC_FILES:IC_DOC,20);
            label(page,50,y+5,*e->name?e->name:"(Default)",BOLD,INK,w/2);
            label(page,w/2+12,y+6,e->value,SMALL,SECONDARY,w-24);
        }
        box(page,0,height-44,w,1,RULE);
        const char *hint=app==REGISTRY?(*info?info:*input?input:"Type name=value and press Enter to save a string"):app==TASKS?"Process snapshot":"Open a folder or press Backspace to go up";
        label(page,18,height-31,hint,SMALL,INK,w-186);
        snprintf(title,sizeof(title),"%d / %d",total?selected+1:0,total);
        right(page,w-124,height-31,title,SMALL,SECONDARY);
        button((Rect){w-110,height-38,44,32},"<",0); button((Rect){w-60,height-38,44,32},">",0);
    }
    BITMAPINFO bmi={.bmiHeader={.biSize=sizeof(BITMAPINFOHEADER),.biWidth=w,.biHeight=-height,.biPlanes=1,.biBitCount=32}};
    if (SetDIBitsToDevice(dc,0,0,w,height,0,0,0,height,page.px,&bmi,DIB_RGB_COLORS)!=height) ExitProcess(3);
    EndPaint(h,&ps);
}
static void navigate(int delta) {
    selected=clamp(selected+delta,0,max(0,total-1));
    first=selected/visible()*visible(); refresh();
}
static LRESULT CALLBACK window(HWND h,UINT msg,WPARAM key,LPARAM arg) {
    if (msg==WM_DESTROY) { PostQuitMessage(0); return 0; }
    if (msg==WM_PAINT) { paint(h); return 0; }
    if (msg==WM_SIZE) {
        int w=LOWORD(arg),height=HIWORD(arg);
        if (w<340 || height<150 || w>SF_MAX_WIDTH || height>SF_MAX_HEIGHT) return 0;
        void *p=realloc(page.px,w*height*4); if (!p) return 0;
        page=(Canvas){p,w,height}; navigate(0);
    } else if (msg==WM_LBUTTONDOWN) {
        int x=LOWORD(arg),y=HIWORD(arg),w=page.w;
        if (app==CALCULATOR) {
            for (int i=0;i<16;i++) if (contains(key_rect(i),x,y)) character(digits[i]);
        } else if (y>=14 && y<46) {
            if (x>=w-90) refresh();
            else if (x>=w-158 && app!=TASKS) {
                if (app==REGISTRY) { hive=hive==HKEY_CURRENT_USER?HKEY_LOCAL_MACHINE:HKEY_CURRENT_USER; *path=0; }
                else strcpy(path,*path=='C'?"Z:":"C:");
                first=selected=0; *input=*info=0; refresh();
            } else if (x>=w-230 && app!=TASKS) up();
        } else if (y>=page.h-44 && x>=w-110) navigate(x<w-60?-visible():visible());
        else if (y>=63 && (y-63)/29<visible() && first+(y-63)/29<total) {
            selected=first+(y-63)/29; open_row();
        }
    } else if (msg==WM_CHAR && (app==CALCULATOR || app==REGISTRY)) character(key);
    else if (msg==WM_KEYDOWN) {
        if (key==VK_RETURN) {
            if (app==CALCULATOR) calculate();
            else if (app==REGISTRY && *input) edit();
            else open_row();
        } else if (key==VK_BACK) {
            if (*input) { input[strlen(input)-1]=0; *info=0; } else up();
        } else if ((arg&(1<<24)) && (key==VK_UP || key==VK_DOWN)) navigate(key==VK_UP?-1:1);
        else return 0;
    } else return DefWindowProcA(h,msg,key,arg);
    InvalidateRect(h,NULL,FALSE); return 0;
}
int main(int argc,char **argv) {
    if (argc!=2) return 2;
    if (!_stricmp(argv[1],"regedit.exe")) app=REGISTRY;
    else if (!_stricmp(argv[1],"explorer.exe")) { app=EXPLORER; strcpy(path,"C:"); }
    else if (!_stricmp(argv[1],"calc.exe")) { app=CALCULATOR; page.w=350; page.h=375; }
    else if (_stricmp(argv[1],"taskmgr.exe")) return 2;
    page.px=malloc(page.w*page.h*4);
    WNDCLASSA cls={.lpfnWndProc=window,.lpszClassName="SFUtility"};
    if (!page.px || !RegisterClassA(&cls)) return 1;
    refresh();
    HWND h=CreateWindowA("SFUtility",titles[app],WS_OVERLAPPEDWINDOW,CW_USEDEFAULT,CW_USEDEFAULT,page.w,page.h+SF_TITLE_HEIGHT,NULL,NULL,NULL,NULL);
    if (!h) return 1;
    ShowWindow(h,SW_SHOW); UpdateWindow(h);
    MSG msg;
    while (GetMessageA(&msg,NULL,0,0)>0) { TranslateMessage(&msg); DispatchMessageA(&msg); }
    return 0;
}
