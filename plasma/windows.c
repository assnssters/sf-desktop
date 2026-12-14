// SPDX-License-Identifier: GPL-2.0-or-later
// Export SF user32 surfaces as normal X11 clients. KWin owns their frames.
#include "windows.h"
#include "screen.h"
#include <X11/Xutil.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

typedef struct {
    Window window;
    SfWindow info;
    XImage *image;
} Client;
static Client clients[SF_WIN_COUNT];
static Atom protocols,close_window;

static void set_class(Display *d,Window window,const char *title) {
    static const struct { const char *title; char id[16]; } apps[]={
        {"Notes","sf-notes"},{"Calculator","sf-calc"},{"Task Manager","sf-taskmgr"},
        {"Registry Editor","sf-regedit"},{"Explorer","sf-explorer"}
    };
    char id[16]="sf-win32";
    for (size_t i=0;i<sizeof(apps)/sizeof(apps[0]);i++)
        if (!strcmp(title,apps[i].title)) strcpy(id,apps[i].id);
    XClassHint cls={id,id};
    XSetClassHint(d,window,&cls);
}

void close_windows(void) {
    /* Deliver WM_CLOSE before the display drops the user32 surfaces. */
    SfWindow list[SF_WIN_COUNT];
    int n=ioctl(0,SF_DISPLAY_LIST,list);
    for (int i=0;i<n;i++) {
        SfMessage msg={.id=list[i].id,.msg=0x10};
        ioctl(0,SF_DISPLAY_SEND,&msg);
    }
    for (int i=0;n>0 && i<50;i++) {
        usleep(20000);
        n=ioctl(0,SF_DISPLAY_LIST,list);
    }
}

static void draw(Display *d,Client *c) {
    GC gc=DefaultGC(d,DefaultScreen(d));
    if (c->image) {
        XPutImage(d,c->window,gc,c->image,0,0,0,0,c->image->width,c->image->height);
    } else {
        XClearWindow(d,c->window);
        XDrawString(d,c->window,gc,16,30,c->info.text,strlen(c->info.text));
    }
}

static XImage *surface(Display *d,const SfWindow *w) {
    unsigned width=w->w,height=w->h-SF_TITLE_HEIGHT;
    if (!width || width>SF_MAX_WIDTH || !height || height>SF_MAX_HEIGHT) return NULL;
    char *data=malloc(width*height*4);
    SfSurface request={w->id,w->revision,width,height,(uintptr_t)data};
    if (!data || ioctl(0,SF_DISPLAY_SURFACE,&request)<0) { free(data); return NULL; }
    int screen=DefaultScreen(d);
    XImage *image=XCreateImage(d,DefaultVisual(d,screen),DefaultDepth(d,screen),ZPixmap,0,
                               data,width,height,32,width*4);
    if (!image) free(data);
    return image;
}

void sync_windows(Display *d) {
    SfWindow list[SF_WIN_COUNT];
    int n=ioctl(0,SF_DISPLAY_LIST,list);
    if (n<0) return;
    if (!protocols) {
        protocols=XInternAtom(d,"WM_PROTOCOLS",False);
        close_window=XInternAtom(d,"WM_DELETE_WINDOW",False);
    }
    for (int i=0;i<SF_WIN_COUNT;i++) {
        Client *c=clients+i;
        if (!c->window) continue;
        int j=0;
        while (j<n && list[j].id!=c->info.id) j++;
        if (j==n) {
            XDestroyWindow(d,c->window);
            if (c->image) XDestroyImage(c->image);
            *c=(Client){0};
        }
    }
    for (int j=0;j<n;j++) {
        SfWindow *w=list+j;
        Client *c=NULL;
        for (int i=0;i<SF_WIN_COUNT;i++) {
            if (clients[i].info.id==w->id) { c=clients+i; break; }
            if (!clients[i].window) c=clients+i;
        }
        if (!c) continue;
        if (!c->window) {
            unsigned width=w->w>=160 && w->w<=SF_MAX_WIDTH?w->w:400;
            unsigned height=w->h>=120 && w->h<=SF_MAX_HEIGHT?w->h-SF_TITLE_HEIGHT:160;
            c->window=XCreateSimpleWindow(d,DefaultRootWindow(d),0,0,width,height,0,0,0xffffff);
            XSelectInput(d,c->window,ExposureMask|KeyPressMask|KeyReleaseMask|ButtonPressMask|
                         ButtonReleaseMask|PointerMotionMask|StructureNotifyMask);
            XSetWMProtocols(d,c->window,&close_window,1);
            set_class(d,c->window,w->title);
            XStoreName(d,c->window,w->title);
            XMapWindow(d,c->window);
            fprintf(stderr,"[sf-display] Win32 %s\n",w->title);
        } else if (strcmp(w->title,c->info.title)) XStoreName(d,c->window,w->title);
        else if (w->revision && w->revision==c->info.revision) continue;
        if (w->revision!=c->info.revision) {
            XImage *image=w->revision?surface(d,w):NULL;
            if (w->revision && !image) { c->info.id=w->id; continue; }
            if (c->image) XDestroyImage(c->image);
            c->image=image;
        }
        c->info=*w;
        draw(d,c);
    }
}

void window_event(Display *d,XEvent *event) {
    Client *c=NULL;
    for (int i=0;i<SF_WIN_COUNT;i++) if (clients[i].window==event->xany.window) { c=clients+i; break; }
    if (!c || !c->window) return;
    SfMessage m={.id=c->info.id};
    switch (event->type) {
    case Expose:
        if (!event->xexpose.count) draw(d,c);
        return;
    case ClientMessage:
        if (event->xclient.message_type!=protocols || (Atom)event->xclient.data.l[0]!=close_window) return;
        m.msg=0x10;
        break;
    case ConfigureNotify: {
        unsigned w=event->xconfigure.width,h=event->xconfigure.height;
        if (w==c->info.w && h+SF_TITLE_HEIGHT==c->info.h) return;
        m.msg=5; m.param=(h<<16)|w;
        break;
    }
    case KeyPress: case KeyRelease: {
        XKeyEvent *e=&event->xkey;
        KeySym key;
        char text[8];
        XLookupString(e,text,sizeof(text),&key,NULL);
        int extended=0;
        if (key>=XK_a && key<=XK_z) key-=XK_a-XK_A;
        else if (key>=XK_Left && key<=XK_Down) { key=37+key-XK_Left; extended=1; }
        else if (key==XK_Return) key=13;
        else if (key==XK_BackSpace) key=8;
        else if (key==XK_Escape) key=27;
        else if (key==XK_Tab) key=9;
        else if (key>127) return;
        if ((e->state&ControlMask) && key>=XK_A && key<=XK_Z) key-=XK_A-1;
        m.msg=event->type==KeyPress?0x100:0x101;
        m.key=key; m.param=1|(((e->keycode-8)&127)<<16)|(extended<<24)|((e->state&ShiftMask)<<25);
        break;
    }
    case MotionNotify:
        m.msg=0x200; m.key=!!(event->xmotion.state&Button1Mask);
        m.param=((uint32_t)event->xmotion.y<<16)|(event->xmotion.x&65535);
        break;
    case ButtonPress: case ButtonRelease:
        if (event->xbutton.button!=Button1) return;
        m.key=event->type==ButtonPress; m.msg=m.key?0x201:0x202;
        m.param=((uint32_t)event->xbutton.y<<16)|(event->xbutton.x&65535);
        break;
    default: return;
    }
    ioctl(0,SF_DISPLAY_SEND,&m);
}
