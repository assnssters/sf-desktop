/* SPDX-License-Identifier: GPL-2.0-or-later
 * Task cycling and per-desktop minimize/restore adapted from KDE Plasma:
 * TaskTools.js, Eike Hein (2012-2016), Nate Graham (2020)
 * MinimizeAllController.qml, Sebastian Kügler (2015), Anthony Fieroni (2016),
 * David Edmundson (2018), ivan (@ratijas) tkachenko (2022).
 */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include "shell.h"

Canvas screen={NULL,SF_WIDTH,SF_HEIGHT};
uint32_t *sky;
const char *const backend[]={"X11","Wayland","Win32"};
const char *const names[]={"Clock","Memory","Notes","Files","Terminal","Command Prompt","Task Manager",
                          "Registry Editor","Explorer","Calculator","Settings"};
static const char *const apps[]={"/.sfgui/clock","/.sfgui/memory","/.sfgui/notes.exe","/.sfgui/files","/.sfgui/terminal",
                               "/.sfgui/terminal","/Windows/System32/taskmgr.exe","/Windows/System32/regedit.exe",
                               "/Windows/System32/explorer.exe","/Windows/System32/calc.exe"};
View *stack[MAX_VIEWS];
int count,mx=516,my=654,workspace,wallpaper;
static View *drag,*grab;
static pid_t children[MAX_VIEWS];
static pid_t starting[COUNT(apps)];
static unsigned next_order;
static int buttons,grab_x,grab_y;
static volatile sig_atomic_t quit;
bool dirty=true;

int listener(const char *path) {
    int fd=socket(AF_UNIX,SOCK_STREAM|SOCK_NONBLOCK|SOCK_CLOEXEC,0);
    if (fd<0) return -1;
    struct sockaddr_un addr={.sun_family=AF_UNIX};
    snprintf(addr.sun_path,sizeof(addr.sun_path),"%s",path);
    if (bind(fd,(void *)&addr,sizeof(addr)) || listen(fd,8)) { close(fd); return -1; }
    return fd;
}
static int index_of(View *v) {
    for (int i=0;i<count;i++) if (stack[i]==v) return i;
    return -1;
}
View *focus(void) {
    for (int i=count-1;i>=0;i--) if (local(stack[i]) && !stack[i]->hidden) return stack[i];
    return NULL;
}
static void raise_view(View *v) {
    int i=index_of(v); if (i<0) return;
    memmove(stack+i,stack+i+1,(count-i-1)*sizeof(View *));
    stack[count-1]=v; v->peeked=v->hidden=false; dirty=true;
}
View *create(enum Backend kind,void *client,void (*send)(View *,SfInput)) {
    if (count==(int)COUNT(stack)) return NULL;
    View *v=calloc(1,sizeof(*v)); if (!v) return NULL;
    v->kind=kind; v->client=client; v->send=send;
    strcpy(v->title,backend[kind]);
    v->workspace=workspace;
    v->order=++next_order;
    v->x=v->y=-1;
    v->app=IC_DOC;
    stack[count++]=v;
    return v;
}
void destroy(View *v) {
    int i=index_of(v); if (i<0) return;
    if (drag==v) drag=NULL;
    if (grab==v) grab=NULL;
    memmove(stack+i,stack+i+1,(count-i-1)*sizeof(View *)); count--;
    free(v->pixels); free(v); dirty=true;
}
void present(View *v) {
    if (!v->mapped) {
        v->mapped=true;
        v->normal_w=v->w; v->normal_h=v->h;
        for (unsigned i=0;i<COUNT(names);i++) if (!strcmp(v->title,names[i])) v->app=i;
        bool bundled=(unsigned)v->app<COUNT(apps);
        if (bundled) starting[v->app]=0;
        if (v->x==-1 && v->y==-1) {
            static const int positions[][2]={{72,60},{72,326},{516,138},{213,116},{44,40}};
            bool preset=(unsigned)v->app<COUNT(positions);
            v->x=preset?positions[v->app][0]:(screen.w-v->w)/2;
            v->y=preset?positions[v->app][1]:(BOTTOM-v->h-BAR)/2;
            if (preset && v->app!=IC_TERMINAL) {
                v->x+=max(0,(screen.w-SF_WIDTH)/2); v->y+=max(0,(screen.h-SF_HEIGHT)/2);
            }
            for (int i=0;i<count;i++) if (stack[i]!=v && stack[i]->workspace==v->workspace && stack[i]->app==v->app) {
                if (v->app==IC_TERMINAL && v->x==44) { v->x=246; v->y=240; }
                else { v->x+=24; v->y+=24; }
            }
        }
        v->x=clamp(v->x,0,max(0,screen.w-v->w));
        v->y=clamp(v->y,TOP,max(TOP,BOTTOM-v->h-BAR));
        printf("[sfscreen] %s mapped %s %dx%d\n",backend[v->kind],v->title,v->w,v->h);
        raise_view(v);
    }
    dirty=true;
}
static void win_event(View *v,SfInput ev) {
    SfMessage m={.id=v->id};
    if (ev.type==CLOSE) m.msg=0x10;
    else if (ev.type==RESIZE) {
        m.msg=5; m.key=v->maximized?2:0; /* WM_SIZE */
        m.param=(ev.y<<16)|ev.x;
    }
    else if (ev.type==SF_KEY) {
        m.msg=ev.y?0x100:0x101;
        int k=ev.x; if (k>='a' && k<='z') k-=32;
        if ((ev.mods&2) && k>='A' && k<='Z') k-='A'-1;
        if (ev.code==203) k=37;
        if (ev.code==200) k=38;
        if (ev.code==205) k=39;
        if (ev.code==208) k=40;
        m.key=k=='\n'?13:k;
        m.param=1|((ev.code&127)<<16)|((ev.code>=128)<<24)|((ev.mods&1)<<25);
    } else {
        m.msg=ev.type==MOTION?0x200:ev.code?0x201:0x202;
        m.key=ev.code; m.param=((uint32_t)ev.y<<16)|(ev.x&65535);
    }
    ioctl(0,SF_DISPLAY_SEND,&m);
}
static void windows(void) {
    SfWindow list[SF_WIN_COUNT];
    int n=ioctl(0,SF_DISPLAY_LIST,list);
    if (n<0) return;
    for (int i=count-1;i>=0;i--) if (stack[i]->kind==WIN32) {
        int j=0; while (j<n && list[j].id!=stack[i]->id) j++;
        if (j==n) destroy(stack[i]);
    }
    for (int i=0;i<n;i++) {
        SfWindow *w=list+i; View *v=NULL;
        for (int j=0;j<count;j++) if (stack[j]->kind==WIN32 && stack[j]->id==w->id) v=stack[j];
        if (!v) {
            v=create(WIN32,NULL,win_event); if (!v) continue;
            v->id=w->id; v->w=clamp(w->w,160,SF_MAX_WIDTH); v->h=clamp(w->h,120,SF_MAX_HEIGHT)-BAR;
            if (w->x<(unsigned)screen.w) v->x=w->x;
            if (w->y<(unsigned)screen.h) v->y=w->y;
        }
        if (v->revision!=w->revision) {
            if (w->revision) {
                int width=w->w,height=w->h-BAR;
                bool replace=!v->pixels || width!=v->w || height!=v->h;
                uint32_t *pixels=replace?malloc(width*height*4):v->pixels;
                SfSurface surface={w->id,w->revision,width,height,(uintptr_t)pixels};
                if (!pixels || ioctl(0,SF_DISPLAY_SURFACE,&surface)<0) {
                    if (replace) free(pixels);
                    continue;
                }
                if (replace) { free(v->pixels); v->pixels=pixels; v->w=width; v->h=height; }
            } else { free(v->pixels); v->pixels=NULL; }
            v->revision=w->revision;
        }
        strcpy(v->title,w->title); strcpy(v->text,w->text); present(v);
    }
}
static void render(void) {
    paint_wallpaper();
    shortcuts(false);
    View *active=focus();
    for (int i=0;i<count;i++) if (local(stack[i]) && !stack[i]->hidden) draw_frame(stack[i],stack[i]==active);
    draw_panel();
    sprite(screen,mx-2,my-1,IC_CURSOR,20);
    if (flip()<0) { perror("display"); quit=1; }
}
static pid_t spawn(char *const args[]) {
    unsigned slot=0;
    while (slot<COUNT(children) && children[slot]) slot++;
    if (slot==COUNT(children)) return 0;
    pid_t child=fork();
    if (!child) {
        if (strchr(args[0],'/')) execv(args[0],args);
        else {
            const char *path=getenv("PATH");
            char *paths=strdup(path?path:"/bin"),*p=paths,*dir;
            while (p && (dir=strsep(&p,":"))) {
                char name[512];
                if (snprintf(name,sizeof(name),"%s/%s",*dir?dir:".",args[0])>=(int)sizeof(name)) continue;
                execv(name,args);
                if (errno!=ENOENT && errno!=ENOTDIR) break;
            }
        }
        perror(args[0]); _exit(127);
    }
    if (child<0) { perror("fork"); return 0; }
    children[slot]=child;
    return child;
}
static bool reap(void) {
    int status,pid;
    while ((pid=waitpid(-1,&status,WNOHANG))>0) {
        for (unsigned i=0;i<COUNT(children);i++) if (children[i]==pid) children[i]=0;
        for (unsigned i=0;i<COUNT(starting);i++) if (starting[i]==pid) starting[i]=0;
        printf("[sfscreen] child %d status=%d\n",pid,status);
    }
    return pid==0;
}
static void launch(int i) {
    if ((unsigned)i>=COUNT(apps) || starting[i]) return;
    char *option=i==IC_CMD?"--cmd":i>=IC_TASKMGR?"/gui":NULL;
    starting[i]=spawn((char *[]){(char *)apps[i],option,NULL});
}
void activate(int app,bool toggle) {
    if ((app==IC_TERMINAL || app==IC_CMD) && !toggle) { launch(app); return; }
    for (int i=count-1;i>=0;i--) {
        View *v=stack[i];
        if (!v->mapped || v->app!=app || (!local(v) && app!=IC_NOTES)) continue;
        if (toggle && focus()==v) v->hidden=true;
        else { workspace=v->workspace; raise_view(v); }
        dirty=true; return;
    }
    launch(app);
}
void switch_workspace(int number,bool move) {
    if (number<0 || number>=WORKSPACES) return;
    View *v=focus();
    if (move && v) { v->workspace=number; raise_view(v); }
    workspace=number; drag=grab=NULL; wayland_leave(); dirty=true;
}
void show_desktop(void) {
    bool restore=false;
    for (int i=0;i<count;i++) if (local(stack[i]) && stack[i]->peeked) restore=true;
    for (int i=0;i<count;i++) {
        View *v=stack[i];
        if (!local(v)) continue;
        if (restore) {
            if (v->peeked) v->peeked=v->hidden=false;
        } else if (!v->hidden) v->peeked=v->hidden=true;
    }
    wayland_leave(); dirty=true;
}
/* Cycle in creation order, independent of the changing stacking order. */
static void cycle(bool reverse) {
    View *active=focus(),*candidate=NULL;
    unsigned best=0;
    for (int i=0;i<count;i++) {
        View *v=stack[i];
        if (!local(v) || v==active) continue;
        unsigned delta=v->order-(active?active->order:0);
        if (reverse) delta=0-delta;
        if (!candidate || delta<best) { candidate=v; best=delta; }
    }
    if (candidate) raise_view(candidate);
}
void set_maximized(View *v,bool enable) {
    if (v->maximized==enable) return;
    v->maximized=enable;
    if (v->mapped) {
        Rect r=bounds(v);
        v->send(v,(SfInput){RESIZE,0,r.w,r.h-BAR,0});
    }
    dirty=true;
}
static void action(View *v,int n) {
    if (!n) v->send(v,(SfInput){.type=CLOSE});
    if (n==1) set_maximized(v,!v->maximized);
    if (n==2) v->hidden=true;
    dirty=true;
}
static void send_pointer(View *v,Rect r,bool button) {
    int x=clamp(mx-r.x,0,r.w-1),y=clamp(my-r.y-BAR,0,r.h-BAR-1);
    v->send(v,(SfInput){button?BUTTON:MOTION,buttons&1,x*v->w/r.w,y*v->h/(r.h-BAR),0});
}
static void pointer(SfInput ev) {
    static int frac_x,frac_y;
    frac_x+=ev.x*100; frac_y+=ev.y*100;
    mx=clamp(mx+frac_x/scale,0,screen.w-1); my=clamp(my+frac_y/scale,0,screen.h-1); dirty=true;
    frac_x%=scale; frac_y%=scale;
    bool down=(ev.code&1) && !(buttons&1),up=!(ev.code&1) && (buttons&1);
    buttons=ev.code;
    if (drag) {
        drag->x=clamp(mx-grab_x,0,max(0,screen.w-bounds(drag).w));
        drag->y=clamp(my-grab_y,TOP,BOTTOM-BAR);
        if (up) drag=NULL;
        return;
    }
    if (grab) {
        send_pointer(grab,bounds(grab),up);
        if (up) grab=NULL;
        return;
    }
    if (panel_pointer(down)) { wayland_leave(); return; }
    if (up) return;
    for (int i=count-1;i>=0;i--) {
        View *v=stack[i]; Rect r=bounds(v);
        if (!local(v) || v->hidden || !inside(r)) continue;
        if (v->kind!=WAYLAND || my<r.y+BAR) wayland_leave();
        if (down) raise_view(v);
        int x=mx-r.x,y=my-r.y;
        if (y<BAR) {
            if (down && x>=r.w-108) action(v,(r.w-1-x)/36);
            else if (down && !v->maximized) { drag=v; grab_x=x; grab_y=y; }
        } else {
            if (down) grab=v;
            send_pointer(v,r,down);
        }
        return;
    }
    if (down) shortcuts(true);
    wayland_leave();
}
static void input(SfInput ev) {
    if (ev.type==SF_REPAINT) { dirty=true; return; }
    if (ev.type==SF_WINDOWS) { windows(); return; }
    if (ev.type==SF_MOUSE) { pointer(ev); return; }
    if (ev.code==42 || ev.code==54 || (ev.code&127)==29 || (ev.code&127)==56) return;
    if (panel_key(ev)) return;
    View *v=focus();
    if (ev.y && ev.code==1 && (!v || (v->app!=IC_TERMINAL && v->app!=IC_CMD) || (ev.mods&4))) { end_session(); return; }
    if (ev.mods&4) {
        if (!ev.y) return;
        if (ev.code==20 && (ev.mods&2)) launch(IC_TERMINAL);
        else if (ev.code==15) cycle(ev.mods&1);
        else if (ev.code==2 || ev.code==3) switch_workspace(ev.code-2,ev.mods&1);
        else if (ev.code==32) show_desktop();
        else if (v && ev.code==62) action(v,0);
        else if (v && ev.code==28) action(v,1);
        else if (v && ev.code==50) action(v,2);
        else if (v) v->send(v,ev);
        return;
    }
    if (v) v->send(v,ev);
}
void end_session(void) { quit=1; }
static void stop(int sig) { (void)sig; quit=1; }
int main(int argc,char **argv) {
    setbuf(stdout,NULL);
    if (ioctl(0,SF_DISPLAY_OPEN,0)<0) { perror("sfscreen: controlling console"); return 1; }
    signal(SIGINT,stop); signal(SIGTERM,stop); signal(SIGPIPE,SIG_IGN);
    setenv("DISPLAY",":0",1); setenv("XDG_RUNTIME_DIR","/tmp",1); setenv("WAYLAND_DISPLAY","wayland-0",1);
    int fd=open("/.sfgui/sky.rgb",O_RDONLY|O_CLOEXEC);
    sky=mmap(NULL,WALLPAPERS*FRAME*4,PROT_READ,MAP_PRIVATE,fd,0); close(fd);
    int first=read_settings(argc,argv);
    if (first<0) {
        fputs("xstart [--resolution WxH] [--scale 100|125|150|175|200] [--no-effects] [--empty|APP ...]\n",stderr);
        ioctl(0,SF_DISPLAY_CLOSE,0); return 2;
    }
    if (sky==MAP_FAILED || x11_start() || wayland_start()) { perror("sfscreen"); return 1; }
    printf("[sfscreen] DISPLAY=:0 WAYLAND_DISPLAY=wayland-0 %dx%d\n",screen.w,screen.h);
    if (argc==first) for (int i=0;i<3;i++) launch(i);
    else if (strcmp(argv[first],"--empty")) spawn(argv+first);
    time_t minute=0;
    while (!quit) {
        SfInput event;
        while (ioctl(0,SF_DISPLAY_INPUT,&event)>0) input(event);
        x11_dispatch();
        if (wayland_dispatch()<0 && errno!=EINTR) { perror("Wayland"); return 1; }
        reap();
        if (minute!=time(NULL)/60) { minute=time(NULL)/60; dirty=true; }
        if (dirty) { dirty=false; wayland_focus(popup==NONE?focus():NULL); render(); }
    }
    for (int i=count-1;i>=0;i--) stack[i]->send(stack[i],(SfInput){.type=CLOSE});
    /* Flush close events before tearing down either socket. Reap programs
     * launched by this session, including commands without windows. */
    for (int i=0;i<50 && reap();i++) { x11_dispatch(); wayland_dispatch(); }
    for (unsigned i=0;i<COUNT(children);i++) if (children[i]) kill(children[i],SIGTERM);
    for (int i=0;i<15 && reap();i++) usleep(10000);
    for (unsigned i=0;i<COUNT(children);i++) if (children[i]) kill(children[i],SIGKILL);
    while (wait(NULL)>0) {}
    wayland_stop();
    ioctl(0,SF_DISPLAY_CLOSE,0);
    puts("[sfscreen] session ended");
    return 0;
}
