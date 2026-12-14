// SPDX-License-Identifier: GPL-2.0-or-later
#define _GNU_SOURCE
#include <arpa/inet.h>
#include <net/if.h>
#include <stdio.h>
#include <sys/ioctl.h>
#include <time.h>
#include <unistd.h>
#include "shell.h"

enum Popup popup;
enum { PANEL_Y=686, PANEL_H=66, TASK_X=347, TASK_W=58, SELECT_Y=338 };
static const Rect panel={26,PANEL_Y,972,PANEL_H};
static const Rect apps={36,694,154,50},pager={202,697,86,44},network={754,697,42,44},
                  calendar={800,694,134,50},show={944,697,42,44};
static const Rect menus[]={
    [LAUNCHER]={26,221,368,451},[APPEARANCE]={262,422,500,250},
    [CALENDAR]={666,311,332,361},[NETWORK]={666,491,332,181}
};
static const int tasks[]={IC_FILES,IC_NOTES,IC_CLOCK,IC_MEMORY,IC_TERMINAL,IC_SETTINGS};
static const char *const descriptions[]={"World time","Physical memory usage","Plain text editor","Browse folders","New Bash session   Ctrl+Alt+T"};
static const char *const wallpapers[]={"Nuvole","Mountain","Coast"};
static char query[32];
static int selected;
static bool twelve;

void toggle_menu(enum Popup menu) {
    popup=menu==popup?NONE:menu;
    selected=0; query[0]=0; dirty=true;
}
static void surface(Rect r,int radius,bool dark) {
    shadow(r,radius,true);
    rounded(screen,r.x-1,r.y-1,r.w+2,r.h+2,radius+1,0xffffff,dark?65:140);
    rounded(screen,r.x,r.y,r.w,r.h,radius,dark?0x1f1939:0xfbfaff,dark?220:253);
}
static Rect task_rect(int i) { return (Rect){TASK_X+i*TASK_W+3,PANEL_Y+6,TASK_W-6,PANEL_H-12}; }
static bool running(int app) {
    for (int i=0;i<count;i++) if (local(stack[i]) && stack[i]->app==app) return true;
    return false;
}
static void highlight(Rect r,bool on) {
    if (inside(r) || on) rounded(screen,r.x,r.y,r.w,r.h,13,0xffffff,on?46:27);
}
static void tooltip(Rect r,const char *name) {
    if (!inside(r) || popup!=NONE) return;
    int w=measure(name,BOLD)+26,x=clamp(r.x+(r.w-w)/2,8,SF_WIDTH-w-8);
    rounded(screen,x,644,w,32,10,0x221e38,248);
    centered(screen,x+w/2,651,name,BOLD,PAPER);
}
static void draw_tasks(void) {
    View *active=focus();
    for (unsigned i=0;i<COUNT(tasks);i++) {
        int id=tasks[i];
        Rect r=task_rect(i);
        bool on=id==IC_SETTINGS?popup==APPEARANCE:active && active->app==id;
        highlight(r,on);
        sprite(screen,r.x+6,r.y+5,id,40);
        if (running(id)) {
            int w=on?22:6;
            rounded(screen,r.x+(r.w-w)/2,r.y+48,w,3,1,on?0xcdc0ff:0xe4ddef,256);
        }
        tooltip(r,id==IC_SETTINGS?"Appearance":names[id]);
    }
}
static void draw_pager(void) {
    for (int i=0;i<WORKSPACES;i++) {
        int x=pager.x+i*43,y=pager.y+9;
        bool current=i==workspace;
        rounded(screen,x,y,36,26,6,current?0xbdaaff:0xffffff,current?256:inside((Rect){x,y,36,26})?80:45);
        centered(screen,x+18,y+4,i?"2":"1",BOLD,current?0x241844:PAPER);
    }
    tooltip(pager,"Switch desktop");
}
static bool address(char *ip) {
    int fd=socket(AF_INET,SOCK_DGRAM|SOCK_CLOEXEC,0);
    if (fd<0) return false;
    struct ifreq req={.ifr_name="sf0"};
    bool ok=ioctl(fd,SIOCGIFADDR,&req)==0;
    close(fd);
    struct sockaddr_in *a=(void *)&req.ifr_addr;
    return ok && a->sin_addr.s_addr && inet_ntop(AF_INET,&a->sin_addr,ip,INET_ADDRSTRLEN);
}
static void draw_network(const char *ip) {
    Rect r=menus[NETWORK];
    int x=r.x+24,y=r.y+20;
    label(screen,x,y,"Network",TITLE,INK,r.x+r.w);
    rounded(screen,x,y+46,284,46,12,*ip?0xe5f8f3:0xeeeefa,256);
    rounded(screen,x+16,y+64,10,10,5,*ip?MINT:SECONDARY,256);
    label(screen,x+38,y+59,*ip?"sf0 connected":"No IPv4 address on sf0",MEDIUM,INK,x+278);
    label(screen,x,y+115,"IPv4 address",MEDIUM,SECONDARY,x+142);
    right(screen,x+284,y+115,*ip?ip:"Offline",MEDIUM,INK);
}
static void draw_calendar(const struct tm *tm) {
    Rect r=menus[CALENDAR];
    int x=r.x+20,y=r.y+19;
    char text[48]; strftime(text,sizeof(text),"%B %Y",tm);
    label(screen,x+5,y,text,TITLE,INK,x+292);
    static const char *const days[]={"Mo","Tu","We","Th","Fr","Sa","Su"};
    for (int i=0;i<7;i++) centered(screen,x+21+i*42,y+48,days[i],BOLD,SECONDARY);
    int start=(tm->tm_wday-tm->tm_mday+35)%7;
    int year=tm->tm_year+1900;
    int n=(int[]){31,28,31,30,31,30,31,31,30,31,30,31}[tm->tm_mon];
    if (tm->tm_mon==1 && year%4==0 && (year%100!=0 || year%400==0)) n++;
    for (int i=0;i<n;i++) {
        int cx=x+21+((i+start)%7)*42,cy=y+80+((i+start)/7)*34;
        bool today=i+1==tm->tm_mday;
        if (today) rounded(screen,cx-15,cy-6,30,30,15,VIOLET,256);
        snprintf(text,sizeof(text),"%d",i+1);
        centered(screen,cx,cy,text,MEDIUM,today?PAPER:INK);
    }
    box(screen,x,y+286,292,1,RULE);
    label(screen,x+6,y+303,"UTC",MEDIUM,SECONDARY,x+120);
    right(screen,x+286,y+303,twelve?"Use 24-hour time":"Use 12-hour time",BOLD,VIOLET);
}
static Rect preview(int i) { return (Rect){284+i*155,501,145,108}; }
static void appearance(void) {
    label(screen,286,444,"Wallpaper",TITLE,INK,732);
    right(screen,738,451,"Current session",SMALL,SECONDARY);
    for (int i=0;i<WALLPAPERS;i++) {
        Rect r=preview(i);
        bool on=i==wallpaper;
        if (on || inside(r)) rounded(screen,r.x-4,r.y-4,r.w+8,r.h+8,14,on?VIOLET:0xbfb6ef,256);
        for (int y=0;y<r.h;y++) for (int x=0;x<r.w;x++) {
            int dx=max(0,19-2*min(x,r.w-x-1)),dy=max(0,19-2*min(y,r.h-y-1));
            blend(screen,r.x+x,r.y+y,sky[i*FRAME+(y*SF_HEIGHT/r.h)*SF_WIDTH+x*SF_WIDTH/r.w],coverage(dx,dy,10));
        }
        centered(screen,r.x+r.w/2,626,wallpapers[i],MEDIUM,on?VIOLET:SECONDARY);
    }
}
static int matches(int *results) {
    int n=0;
    for (unsigned i=0;i<COUNT(tasks);i++) {
        int app=tasks[i];
        const char *name=app==IC_SETTINGS?"Appearance wallpaper settings":names[app];
        if (strcasestr(name,query) || ((unsigned)app<COUNT(descriptions) && strcasestr(descriptions[app],query))) results[n++]=app;
    }
    return n;
}
static Rect item(int i) { return (Rect){42,SELECT_Y+45*i,336,44}; }
static void choose(int app) {
    if (app==IC_SETTINGS) toggle_menu(APPEARANCE);
    else { toggle_menu(NONE); activate(app,false); }
}
static void launcher(void) {
    int results[COUNT(tasks)],n=matches(results);
    label(screen,51,240,"Applications",TITLE,INK,310);
    right(screen,368,246,"Alt + Space",SMALL,SECONDARY);
    rounded(screen,46,283,328,42,12,0xddd7fc,256);
    rounded(screen,47,284,326,40,11,0xffffff,256);
    sprite(screen,58,294,IC_SEARCH,20);
    int end=label(screen,89,294,*query?query:"Search applications",BODY,*query?INK:SECONDARY,360);
    box(screen,*query?end+2:85,295,1,18,VIOLET);
    if (!n) centered(screen,210,399,"No applications found",MEDIUM,SECONDARY);
    for (int i=0;i<n;i++) {
        Rect r=item(i);
        int app=results[i];
        if (i==selected || inside(r)) rounded(screen,r.x,r.y,r.w,r.h,12,i==selected?0xece9ff:0xf1f1f7,256);
        sprite(screen,r.x+9,r.y+2,app,40);
        label(screen,r.x+63,r.y+3,app==IC_SETTINGS?"Appearance":names[app],MEDIUM,INK,360);
        label(screen,r.x+63,r.y+23,app==IC_SETTINGS?"Change wallpaper":descriptions[app],SMALL,SECONDARY,360);
        if (running(app)) rounded(screen,348,r.y+18,8,8,4,VIOLET,256);
    }
    box(screen,46,617,328,1,RULE);
    label(screen,52,634,"root",MEDIUM,SECONDARY,164);
    if (inside((Rect){226,624,150,38})) rounded(screen,226,624,150,38,9,0xffeaef,256);
    sprite(screen,240,633,IC_EXIT,20);
    label(screen,269,634,"End session",BOLD,0x9f3552,377);
}
void draw_panel(void) {
    time_t now=time(NULL);
    struct tm tm=*gmtime(&now);
    static time_t last;
    static char ip[INET_ADDRSTRLEN];
    if (now!=last) { last=now; if (!address(ip)) ip[0]=0; }
    surface(panel,22,true);
    highlight(apps,popup==LAUNCHER);
    sprite(screen,42,699,IC_APPS,40);
    label(screen,94,709,"Applications",MEDIUM,PAPER,198);
    box(screen,192,704,1,30,0x726384);
    draw_pager(); draw_tasks();
    highlight(network,popup==NETWORK);
    sprite(screen,765,709,IC_WIFI,20);
    if (!*ip) line(screen,767,711,783,727,0xffb0b0);
    tooltip(network,*ip?ip:"Offline");
    highlight(calendar,popup==CALENDAR);
    char buf[40];
    strftime(buf,sizeof(buf),twelve?"%I:%M %p":"%H:%M",&tm);
    centered(screen,867,699,buf,HEADING,PAPER);
    strftime(buf,sizeof(buf),"%a, %b %-d",&tm);
    centered(screen,867,723,buf,SMALL,0xe3ddef);
    box(screen,937,704,1,30,0x726384);
    highlight(show,false); sprite(screen,955,709,IC_DESKTOP,20);
    tooltip(show,"Show desktop");
    if (popup==NONE) return;
    surface(menus[popup],20,false);
    if (popup==LAUNCHER) launcher();
    if (popup==APPEARANCE) appearance();
    if (popup==CALENDAR) draw_calendar(&tm);
    if (popup==NETWORK) draw_network(ip);
}
bool panel_pointer(bool down) {
    if (!down) return popup!=NONE || inside(panel);
    if (inside(apps)) toggle_menu(LAUNCHER);
    else if (inside(network)) toggle_menu(NETWORK);
    else if (inside(calendar)) toggle_menu(CALENDAR);
    else if (inside(show)) { toggle_menu(NONE); show_desktop(); }
    else if (inside(pager)) { toggle_menu(NONE); switch_workspace((mx-pager.x)/43,false); }
    else if (inside(panel)) {
        for (unsigned i=0;i<COUNT(tasks);i++) if (inside(task_rect(i))) {
            if (tasks[i]==IC_SETTINGS) toggle_menu(APPEARANCE);
            else { toggle_menu(NONE); activate(tasks[i],true); }
            return true;
        }
        toggle_menu(NONE);
    } else if (popup==NONE) return false;
    else if (!inside(menus[popup])) toggle_menu(NONE);
    else if (popup==LAUNCHER) {
        int results[COUNT(tasks)],n=matches(results);
        for (int i=0;i<n;i++) if (inside(item(i))) { choose(results[i]); return true; }
        if (inside((Rect){226,624,150,38})) end_session();
    } else if (popup==APPEARANCE) {
        for (int i=0;i<WALLPAPERS;i++) if (inside(preview(i))) wallpaper=i;
    } else if (popup==CALENDAR && inside((Rect){796,620,186,42})) twelve=!twelve;
    return true;
}
bool panel_key(SfInput ev) {
    if ((ev.code==57 && (ev.mods&4)) || ev.code==219 || ev.code==220) {
        if (ev.y) toggle_menu(LAUNCHER);
        return true;
    }
    if (popup==NONE) return false;
    if (!ev.y) return true;
    if (ev.code==1) toggle_menu(NONE);
    else if (popup==LAUNCHER) {
        int results[COUNT(tasks)],n=matches(results);
        size_t len=strlen(query);
        if (ev.code==28 && n) choose(results[selected]);
        else if (ev.code==200 && n) selected=(selected+n-1)%n;
        else if ((ev.code==208 || ev.code==15) && n) selected=(selected+1)%n;
        else if (ev.code==14 && len) { query[len-1]=0; selected=0; }
        else if (ev.x>=32 && ev.x<127 && len+1<sizeof(query)) {
            query[len]=ev.x; query[len+1]=0; selected=0;
        }
    } else if (popup==APPEARANCE) {
        if (ev.code==203) wallpaper=(wallpaper+WALLPAPERS-1)%WALLPAPERS;
        if (ev.code==205) wallpaper=(wallpaper+1)%WALLPAPERS;
        if (ev.code==28) toggle_menu(NONE);
    }
    dirty=true; return true;
}
