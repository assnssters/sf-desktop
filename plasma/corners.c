// SPDX-License-Identifier: GPL-2.0-or-later
// With compositing disabled the visible boundary belongs to the X11 frame,
// including KWin's decorations. Clip that frame, never its individual widgets.
#include <X11/Xlib.h>
#include <X11/keysym.h>
#include <X11/extensions/shape.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct Frame {
    struct Frame *next;
    Window id;
    int width,height;
    bool clipped,custom;
} Frame;
static Frame *frames;
static Window root;
static int screen_width,screen_height;

static void forget(Window id) {
    for (Frame **p=&frames;*p;p=&(*p)->next) {
        Frame *f=*p;
        if (f->id!=id) continue;
        *p=f->next;
        free(f);
        return;
    }
}

static void shape(Display *d,Window id,int w,int h,bool changed) {
    Frame *f=frames;
    while (f && f->id!=id) f=f->next;
    if (!f || !w) {
        XWindowAttributes a;
        if (!XGetWindowAttributes(d,id,&a) || a.class==InputOnly || a.map_state!=IsViewable) return;
        w=a.width;
        h=a.height;
        if (!f) {
            f=calloc(1,sizeof(*f));
            if (!f) return;
            f->id=id;
            f->next=frames;
            frames=f;
            changed=true;
            XShapeSelectInput(d,id,ShapeNotifyMask);
        }
    }
    if (!changed && f->width==w && f->height==h) return;
    // KWin derives the decoration's input mask from the old frame boundary
    // during resize. Clear that stale region before installing the new one.
    // The bounding shape still excludes the rounded pixels from hit testing.
    if (f->clipped && !f->custom && (f->width!=w || f->height!=h))
        XShapeCombineMask(d,id,ShapeInput,0,0,None,ShapeSet);
    f->width=w;
    f->height=h;
    int left=0,top=0;
    if (changed || f->custom) {
        // Plasma's floating panel includes transparent padding and Kickoff
        // supplies its own mask. Intersect with the actual visible rectangle.
        Bool bounded,clip;
        int x,y,cx,cy;
        unsigned bw,bh,cw,ch;
        if (!XShapeQueryExtents(d,id,&bounded,&x,&y,&bw,&bh,&clip,&cx,&cy,&cw,&ch)) return;
        f->custom=bounded;
        if (bounded) { left=x; top=y; w=bw; h=bh; }
    }
    // Keep the wallpaper and fully maximized work area flush with the screen.
    if (w<24 || h<16 || (w>=screen_width && h>=screen_height*3/4)) {
        if (f->clipped && !f->custom) XShapeCombineMask(d,id,ShapeBounding,0,0,None,ShapeSet);
        f->clipped=false;
        return;
    }
    const int r=h<32?6:h<80?10:12;
    XRectangle rows[25];
    for (int i=0;i<r;i++) {
        int dy=2*(r-i)-1,x=0;
        while (x<r) {
            int dx=2*(r-x)-1;
            if (dx*dx+dy*dy<=4*r*r) break;
            x++;
        }
        rows[i]=(XRectangle){x,i,w-2*x,1};
        rows[2*r-i]=(XRectangle){x,h-1-i,w-2*x,1};
    }
    rows[r]=(XRectangle){0,r,w,h-2*r};
    // Ignore our own notifications while still following mask changes on
    // resize, re-open and panel floating/docked transitions.
    XShapeSelectInput(d,id,0);
    XShapeCombineRectangles(d,id,ShapeBounding,left,top,rows,2*r+1,f->custom?ShapeIntersect:ShapeSet,YXBanded);
    XShapeSelectInput(d,id,ShapeNotifyMask);
    f->clipped=true;
}

static int x_error(Display *d,XErrorEvent *err) {
    // A transient popup may already have disappeared by the time we see MapNotify.
    (void)d;
    if (err->error_code!=BadWindow && err->error_code!=BadDrawable)
        fprintf(stderr,"sf-corners: X11 error %u on request %u\n",err->error_code,err->request_code);
    return 0;
}

int main(int argc,char **argv) {
    Display *d=XOpenDisplay(NULL);
    if (!d) return 1;
    int event,error;
    if (!XShapeQueryExtension(d,&event,&error)) return 1;
    XSetErrorHandler(x_error);
    root=DefaultRootWindow(d);
    screen_width=DisplayWidth(d,DefaultScreen(d));
    screen_height=DisplayHeight(d,DefaultScreen(d));
    XSelectInput(d,root,SubstructureNotifyMask|StructureNotifyMask);
    if (argc==2 && !strcmp(argv[1],"--host")) {
        KeyCode key=XKeysymToKeycode(d,XK_Escape);
        const unsigned locks[]={0,LockMask,Mod2Mask,LockMask|Mod2Mask};
        for (size_t i=0;i<sizeof(locks)/sizeof(*locks);i++)
            XGrabKey(d,key,Mod1Mask|locks[i],root,False,GrabModeAsync,GrabModeAsync);
    }
    Window parent,unused,*list;
    unsigned n;
    if (XQueryTree(d,root,&unused,&parent,&list,&n)) {
        for (unsigned i=0;i<n;i++) shape(d,list[i],0,0,false);
        XFree(list);
    }
    for (;;) {
        XEvent e;
        XNextEvent(d,&e);
        if (e.type==KeyPress) break;
        if (e.type==MapNotify) shape(d,e.xmap.window,0,0,false);
        if (e.type==event+ShapeNotify) {
            XShapeEvent *s=(XShapeEvent *)&e;
            if (s->kind==ShapeBounding) shape(d,s->window,0,0,true);
        }
        if (e.type==DestroyNotify) forget(e.xdestroywindow.window);
        if (e.type==ReparentNotify && e.xreparent.parent!=root) forget(e.xreparent.window);
        if (e.type==ConfigureNotify) {
            XConfigureEvent *c=&e.xconfigure;
            if (c->window!=root) shape(d,c->window,c->width,c->height,false);
            else {
                screen_width=c->width;
                screen_height=c->height;
                for (Frame *f=frames;f;f=f->next) {
                    f->width=0;
                    shape(d,f->id,0,0,false);
                }
            }
        }
    }
    XCloseDisplay(d);
    return 0;
}
