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
static Rect panel,apps,pager,network,calendar,show,menus[NETWORK+1];
static const int pinned[]={IC_FILES,IC_NOTES,IC_CLOCK,IC_MEMORY,IC_TERMINAL,IC_SETTINGS};
static int tasks[IC_SETTINGS+1],task_count;
static const int catalog[]={IC_FILES,IC_TERMINAL,IC_NOTES,IC_SETTINGS,IC_CLOCK,IC_MEMORY,IC_CALC,IC_CMD,IC_EXPLORER,IC_TASKMGR,IC_REGEDIT};
static const char *const keywords[]={"time","ram performance","text editor notepad","folders","bash linux","cmd console windows",
    "processes taskmgr windows","regedit windows","folders windows","calc math","appearance wallpaper display resolution scale effects"};
static const char *const categories[]={"All applications","Utilities","System","Windows"};
static const SfDisplayInfo modes[]={{800,600},{1024,768},{1280,720},{1280,800},{1360,768},{1440,900},{1600,900},{1920,1080}};
static const char *const wallpapers[]={"Nuvole","Mountain","Coast"};
static char query[32];
static int selected,category,mode,pct,slide;
static bool twelve,bad_mode;

static void layout(void) {
    int w=screen.w,y=screen.h-82,b=y-14;
    memcpy(tasks,pinned,sizeof(pinned)); task_count=COUNT(pinned);
    for (int app=IC_CMD;app<IC_SETTINGS;app++) {
        for (int i=0;i<count;i++) if (local(stack[i]) && stack[i]->app==app) {
            tasks[task_count++]=app; break;
        }
    }
    panel=(Rect){14,y,w-28,66}; apps=(Rect){24,y+8,w>=980?154:50,50};
    pager=(Rect){apps.x+apps.w+16,y+11,86,44};
    network=(Rect){w-270,y+11,42,44}; calendar=(Rect){w-224,y+8,134,50}; show=(Rect){w-80,y+11,42,44};
    menus[LAUNCHER]=(Rect){14,b-432+slide,608,432};
    menus[APPEARANCE]=(Rect){w/2-250,b-406,500,406};
    menus[CALENDAR]=(Rect){w-358,b-361,332,361}; menus[NETWORK]=(Rect){w-358,b-181,332,181};
}

void toggle_menu(enum Popup menu) {
    popup=menu==popup?NONE:menu;
    selected=category=0; query[0]=0; dirty=true;
    slide=popup==LAUNCHER && effects?12:0;
    if (popup==APPEARANCE) {
        pct=scale; bad_mode=false; mode=-1;
        for (unsigned i=0;i<COUNT(modes);i++) if (modes[i].width==output.width && modes[i].height==output.height) mode=i;
    }
    layout();
}
static void surface(Rect r,int radius,bool dark) {
    shadow(r,radius,true);
    rounded(screen,r.x-1,r.y-1,r.w+2,r.h+2,radius+1,0xffffff,dark?65:140);
    rounded(screen,r.x,r.y,r.w,r.h,radius,dark?0x172033:0xf7f9fe,effects?(dark?230:251):256);
}
static Rect task_rect(int i) {
    int start=pager.x+pager.w+6,step=min(58,(network.x-start)/task_count);
    int width=task_count*step,x=clamp((screen.w-width)/2+9,start,network.x-width);
    return (Rect){x+i*step+2,panel.y+6,step-4,54};
}
static bool running(int app) {
    for (int i=0;i<count;i++) if (local(stack[i]) && stack[i]->app==app) return true;
    return false;
}
static void highlight(Rect r,bool on) {
    if (inside(r) || on) rounded(screen,r.x,r.y,r.w,r.h,13,0xffffff,on?46:27);
}
static void tooltip(Rect r,const char *name) {
    if (!inside(r) || popup!=NONE) return;
    int w=measure(name,BOLD)+26,x=clamp(r.x+(r.w-w)/2,8,screen.w-w-8);
    rounded(screen,x,panel.y-42,w,32,8,0x172033,248);
    centered(screen,x+w/2,panel.y-35,name,BOLD,PAPER);
}
static void draw_tasks(void) {
    View *active=focus();
    for (int i=0;i<task_count;i++) {
        int id=tasks[i];
        Rect r=task_rect(i);
        bool on=id==IC_SETTINGS?popup==APPEARANCE:active && active->app==id;
        highlight(r,on);
        int size=r.w>=40?40:20;
        sprite(screen,r.x+(r.w-size)/2,r.y+(50-size)/2-(effects && inside(r)?3:0),id,size);
        if (running(id)) {
            int w=on?22:6;
            rounded(screen,r.x+(r.w-w)/2,r.y+48,w,3,1,on?0xcdc0ff:0xe4ddef,256);
        }
        tooltip(r,names[id]);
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
static Rect setting(int x,int y,int w,int h) {
    Rect r=menus[APPEARANCE]; return (Rect){r.x+x,r.y+y,w,h};
}
static Rect preview(int i) { return setting(22+i*155,235,145,108); }
static void option(Rect r,const char *text,bool on) {
    rounded(screen,r.x,r.y,r.w,r.h,7,on?VIOLET:inside(r)?0xd7e4ff:0xe6ecf7,256);
    centered(screen,r.x+r.w/2,r.y+(r.h-18)/2,text,BOLD,on?PAPER:INK);
}
static Rect adjust(int i) { return setting(i%2?428:204,58+i/2*45,48,34); }
static Rect apply(void) { return setting(360,148,116,34); }
static Rect effects_button(void) { return setting(24,148,156,34); }
static SfDisplayInfo selected_mode(void) { return mode<0?output:modes[mode]; }
static void apply_mode(void) {
    SfDisplayInfo m=selected_mode();
    bad_mode=!configure_display(m.width,m.height,pct);
    if (!bad_mode) { layout(); save_settings(); }
}
static void appearance(void) {
    int x=menus[APPEARANCE].x,y=menus[APPEARANCE].y;
    label(screen,x+24,y+16,"Display & appearance",TITLE,INK,x+470);
    label(screen,x+24,y+65,"Resolution",MEDIUM,INK,x+200);
    label(screen,x+24,y+110,"Global scale",MEDIUM,INK,x+200);
    for (int i=0;i<4;i++) option(adjust(i),i%2?"+":"-",false);
    char text[32];
    SfDisplayInfo m=selected_mode();
    snprintf(text,sizeof(text),"%u x %u",m.width,m.height);
    centered(screen,x+340,y+64,text,MEDIUM,INK);
    snprintf(text,sizeof(text),"%d%%",pct);
    centered(screen,x+340,y+109,text,MEDIUM,INK);
    option(effects_button(),effects?"Effects on":"Effects off",effects);
    option(apply(),"Apply",true);
    if (bad_mode) centered(screen,x+269,y+157,"Try a smaller scale",SMALL,0xb4455d);
    box(screen,x+22,y+194,456,1,RULE);
    label(screen,x+24,y+202,"Wallpaper",HEADING,INK,x+300);
    right(screen,x+476,y+206,"Use arrows to preview",SMALL,SECONDARY);
    for (int i=0;i<WALLPAPERS;i++) {
        Rect r=preview(i);
        bool on=i==wallpaper;
        if (on || inside(r)) rounded(screen,r.x-4,r.y-4,r.w+8,r.h+8,14,on?VIOLET:0xbfb6ef,256);
        for (int y=0;y<r.h;y++) for (int x=0;x<r.w;x++) {
            int dx=max(0,19-2*min(x,r.w-x-1)),dy=max(0,19-2*min(y,r.h-y-1));
            blend(screen,r.x+x,r.y+y,sky[i*FRAME+(y*SF_HEIGHT/r.h)*SF_WIDTH+x*SF_WIDTH/r.w],coverage(dx,dy,10));
        }
        centered(screen,r.x+r.w/2,r.y+125,wallpapers[i],MEDIUM,on?VIOLET:SECONDARY);
    }
}
static int matches(int *results) {
    int n=0;
    for (unsigned i=0;i<COUNT(catalog);i++) {
        int app=catalog[i];
        if (*query) {
            if (!strcasestr(names[app],query) && !strcasestr(keywords[app],query)) continue;
        } else if (category==1 && app!=IC_FILES && app!=IC_CLOCK && app!=IC_NOTES && app!=IC_CALC) continue;
        else if (category==2 && app!=IC_SETTINGS && app!=IC_TERMINAL && app!=IC_MEMORY && app!=IC_TASKMGR) continue;
        else if (category==3 && (app<IC_CMD || app>IC_CALC) && app!=IC_NOTES) continue;
        results[n++]=app;
    }
    return n;
}
static Rect menu_rect(int x,int y,int w,int h) {
    return (Rect){menus[LAUNCHER].x+x,menus[LAUNCHER].y+y,w,h};
}
static Rect item(int i) { return menu_rect(160+i%4*110,83+i/4*96,106,90); }
static Rect tab(int i) { return menu_rect(12,84+i*44,136,40); }
static Rect logout(void) { return menu_rect(459,384,136,38); }
static void choose(int app) {
    if (app==IC_SETTINGS) toggle_menu(APPEARANCE);
    else { toggle_menu(NONE); activate(app,false); }
}
static void launcher(void) {
    int results[COUNT(catalog)],n=matches(results);
    int x=menus[LAUNCHER].x,y=menus[LAUNCHER].y;
    rounded(screen,x+20,y+17,40,40,20,0x39456b,256); sprite(screen,x+30,y+27,IC_MARK,20);
    label(screen,x+70,y+18,"SFOS",HEADING,INK,x+155);
    label(screen,x+70,y+41,"root",SMALL,SECONDARY,x+155);
    rounded(screen,x+162,y+17,426,40,8,0x96b7f7,256);
    rounded(screen,x+163,y+18,424,38,7,0xffffff,256);
    sprite(screen,x+176,y+27,IC_SEARCH,20);
    int end=label(screen,x+210,y+27,*query?query:"Search applications",BODY,*query?INK:SECONDARY,x+575);
    box(screen,*query?end+2:x+206,y+28,1,18,0x3276cf);
    box(screen,x+1,y+72,606,1,RULE); box(screen,x+154,y+73,1,302,RULE);
    for (unsigned i=0;i<COUNT(categories);i++) {
        Rect r=tab(i); bool on=!*query && (int)i==category;
        if (on || inside(r)) rounded(screen,r.x,r.y,r.w,r.h,7,on?0xdcecff:0xe7edf8,256);
        label(screen,r.x+12,r.y+11,categories[i],BOLD,on?0x1c5eaf:INK,r.x+r.w);
    }
    if (!n) centered(screen,x+378,y+190,"No applications found",MEDIUM,SECONDARY);
    for (int i=0;i<n;i++) {
        Rect r=item(i);
        int app=results[i];
        if (i==selected || inside(r)) rounded(screen,r.x,r.y,r.w,r.h,9,i==selected?0xdcecff:0xe7edf8,256);
        sprite(screen,r.x+33,r.y+12-(effects && inside(r)?3:0),app,40);
        centered(screen,r.x+53,r.y+60,app==IC_CMD?"Command":names[app],SMALL,INK);
        if (running(app)) rounded(screen,r.x+80,r.y+12,7,7,3,0x3276cf,256);
    }
    box(screen,x+1,y+375,606,1,RULE);
    label(screen,x+24,y+395,"Alt + Space",BOLD,SECONDARY,x+155);
    label(screen,x+173,y+395,"Ctrl + Alt + T    Terminal",SMALL,SECONDARY,x+450);
    if (inside(logout())) rounded(screen,x+459,y+384,136,38,8,0xffeaef,256);
    sprite(screen,x+469,y+393,IC_EXIT,20);
    label(screen,x+498,y+394,"End session",BOLD,0x9f3552,x+595);
    if (slide) { slide/=2; dirty=true; }
}
void shortcuts(bool click) {
    static const int icons[]={IC_FILES,IC_TERMINAL,IC_CMD,IC_SETTINGS};
    for (unsigned i=0;i<COUNT(icons);i++) {
        int app=icons[i],y=18+88*i;
        Rect r={3,y,66,78};
        if (click) { if (inside(r)) choose(app); continue; }
        if (popup==NONE && inside(r)) rounded(screen,r.x,r.y,r.w,r.h,7,0xa8dcff,80);
        sprite(screen,16,y+6,app,40);
        const char *text=app==IC_CMD?"cmd.exe":names[app];
        centered(screen,37,y+54,text,CAPTION,0x11152b);
        centered(screen,36,y+53,text,CAPTION,PAPER);
    }
}
void draw_panel(void) {
    layout();
    time_t now=time(NULL);
    struct tm tm=*gmtime(&now);
    static time_t last;
    static char ip[INET_ADDRSTRLEN];
    if (now!=last) { last=now; if (!address(ip)) ip[0]=0; }
    int y=panel.y;
    surface(panel,13,true);
    highlight(apps,popup==LAUNCHER);
    sprite(screen,apps.x+5,y+13,IC_APPS,40);
    if (apps.w>50) label(screen,apps.x+56,y+23,"Applications",MEDIUM,PAPER,apps.x+apps.w);
    box(screen,pager.x-8,y+18,1,30,0x536179);
    draw_pager(); draw_tasks();
    highlight(network,popup==NETWORK);
    sprite(screen,network.x+11,y+23,IC_WIFI,20);
    if (!*ip) line(screen,network.x+13,y+25,network.x+29,y+41,0xffb0b0);
    tooltip(network,*ip?ip:"Offline");
    highlight(calendar,popup==CALENDAR);
    char buf[40];
    strftime(buf,sizeof(buf),twelve?"%I:%M %p":"%H:%M",&tm);
    centered(screen,calendar.x+67,y+13,buf,HEADING,PAPER);
    strftime(buf,sizeof(buf),"%a, %b %-d",&tm);
    centered(screen,calendar.x+67,y+37,buf,SMALL,0xe3ddef);
    box(screen,show.x-7,y+18,1,30,0x536179);
    highlight(show,false); sprite(screen,show.x+11,y+23,IC_DESKTOP,20);
    tooltip(show,"Show desktop");
    if (popup==NONE) return;
    surface(menus[popup],13,false);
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
        for (int i=0;i<task_count;i++) if (inside(task_rect(i))) {
            if (tasks[i]==IC_SETTINGS) toggle_menu(APPEARANCE);
            else { toggle_menu(NONE); activate(tasks[i],true); }
            return true;
        }
        toggle_menu(NONE);
    } else if (popup==NONE) return false;
    else if (!inside(menus[popup])) toggle_menu(NONE);
    else if (popup==LAUNCHER) {
        int results[COUNT(catalog)],n=matches(results);
        for (unsigned i=0;i<COUNT(categories);i++) if (inside(tab(i))) {
            category=i; selected=0; query[0]=0; return true;
        }
        for (int i=0;i<n;i++) if (inside(item(i))) { choose(results[i]); return true; }
        if (inside(logout())) end_session();
    } else if (popup==APPEARANCE) {
        for (int i=0;i<WALLPAPERS;i++) if (inside(preview(i))) wallpaper=i;
        if (inside(effects_button())) effects=!effects;
        for (int i=0;i<4;i++) if (inside(adjust(i))) {
            int d=i%2?1:-1; bad_mode=false;
            if (i<2) {
                if (mode<0) {
                    int j=0;
                    while (j<(int)COUNT(modes) && modes[j].width<output.width) j++;
                    mode=j-(d>0);
                }
                mode=clamp(mode+d,0,COUNT(modes)-1);
            }
            else pct=clamp(pct+d*25,100,200);
        }
        if (inside(apply())) apply_mode();
    } else if (popup==CALENDAR && inside((Rect){calendar.x-4,menus[CALENDAR].y+309,186,42})) twelve=!twelve;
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
        int results[COUNT(catalog)],n=matches(results);
        size_t len=strlen(query);
        if (ev.code==28 && n) choose(results[selected]);
        else if (ev.code==200 && n) selected=max(0,selected-4);
        else if (ev.code==208 && n) selected=min(n-1,selected+4);
        else if (ev.code==203 && n) selected=(selected+n-1)%n;
        else if ((ev.code==205 || ev.code==15) && n) selected=(selected+1)%n;
        else if (ev.code==14 && len) { query[len-1]=0; selected=0; }
        else if (ev.x>=32 && ev.x<127 && len+1<sizeof(query)) {
            query[len]=ev.x; query[len+1]=0; selected=0;
        }
    } else if (popup==APPEARANCE) {
        if (ev.code==203) wallpaper=(wallpaper+WALLPAPERS-1)%WALLPAPERS;
        if (ev.code==205) wallpaper=(wallpaper+1)%WALLPAPERS;
        if (ev.code==28) { apply_mode(); if (!bad_mode) toggle_menu(NONE); }
    }
    dirty=true; return true;
}
