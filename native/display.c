// SPDX-License-Identifier: GPL-2.0-or-later
#include <stdio.h>
#include <stdlib.h>
#include <sys/ioctl.h>
#include <unistd.h>
#include "shell.h"

SfDisplayInfo output;
int scale=100;
bool effects=true;
static uint32_t *frame,*background;
static unsigned columns[SF_MAX_WIDTH];
static int cached=-1;

/* Keep client coordinates in logical pixels. Only the final scanout is scaled. */
bool configure_display(unsigned w,unsigned h,unsigned percent) {
    if (w<800 || w>SF_MAX_WIDTH || w%8 || h<600 || h>SF_MAX_HEIGHT ||
        percent<100 || percent>200 || percent%25) return false;
    int x=w*100/percent,y=h*100/percent;
    if (x<800 || y<540) return false;
    SfDisplayInfo mode={w,h};
    uint32_t *next=malloc(x*y*4),*scaled=percent==100?NULL:malloc(w*h*4);
    if (!next || (percent!=100 && !scaled) || ioctl(0,SF_DISPLAY_MODE,&mode)<0) {
        free(next); free(scaled); return false;
    }
    free(screen.px); free(frame); free(background);
    frame=scaled; cached=-1;
    background=x==SF_WIDTH && y==SF_HEIGHT?NULL:malloc(x*y*4);
    for (unsigned i=0;i<w;i++) columns[i]=i*x/w;
    if (output.width) { mx=mx*x/screen.w; my=my*y/screen.h; }
    mx=min(mx,x-1); my=min(my,y-1);
    screen=(Canvas){next,x,y}; output=mode; scale=percent;
    for (int i=0;i<count;i++) {
        View *v=stack[i];
        if (!v->mapped) continue;
        v->x=clamp(v->x,0,max(0,x-v->normal_w));
        v->y=clamp(v->y,TOP,max(TOP,BOTTOM-v->normal_h-BAR));
        if (v->maximized) {
            Rect r=bounds(v);
            v->send(v,(SfInput){RESIZE,0,r.w,r.h-BAR,0});
        }
    }
    wayland_resize(); dirty=true;
    printf("[sfscreen] mode %ux%u at %u%%, workspace %dx%d\n",w,h,percent,x,y);
    return true;
}
void paint_wallpaper(void) {
    const uint32_t *src=sky+FRAME*wallpaper;
    int w=screen.w,h=screen.h;
    if (w==SF_WIDTH && h==SF_HEIGHT) { memcpy(screen.px,src,FRAME*4); return; }
    if (!background || cached!=wallpaper) {
        int sw=min(SF_WIDTH,SF_HEIGHT*w/h),sh=min(SF_HEIGHT,SF_WIDTH*h/w);
        uint32_t *dst=background?background:screen.px;
        for (int y=0;y<h;y++) {
            const uint32_t *row=src+((SF_HEIGHT-sh)/2+y*sh/h)*SF_WIDTH+(SF_WIDTH-sw)/2;
            for (int x=0;x<w;x++) *dst++=row[x*sw/w];
        }
        cached=wallpaper;
    }
    if (background) memcpy(screen.px,background,w*h*4);
}
int flip(void) {
    if (!frame) return ioctl(0,SF_DISPLAY_FLIP,screen.px);
    for (unsigned y=0;y<output.height;y++) {
        uint32_t *row=screen.px+(y*screen.h/output.height)*screen.w;
        uint32_t *dest=frame+y*output.width;
        for (unsigned x=0;x<output.width;x++) dest[x]=row[columns[x]];
    }
    return ioctl(0,SF_DISPLAY_FLIP,frame);
}
static const char *settings(void) {
    return access("/.sfroot",F_OK)==0?"/root/.sf-display":"/tmp/.sf-display";
}
void save_settings(void) {
    char tmp[64];
    snprintf(tmp,sizeof(tmp),"%s.XXXXXX",settings());
    int fd=mkstemp(tmp);
    if (fd<0) { perror("display settings"); return; }
    int n=dprintf(fd,"%ux%u %d %d %d\n",output.width,output.height,scale,wallpaper,effects);
    if (close(fd) || n<=0 || rename(tmp,settings())) { perror("display settings"); unlink(tmp); }
}
int read_settings(int argc,char **argv) {
    unsigned w=SF_WIDTH,h=SF_HEIGHT,p=100,image,fx;
    FILE *file=fopen(settings(),"r");
    if (file) {
        unsigned a,b,c;
        if (fscanf(file,"%ux%u %u %u %u",&a,&b,&c,&image,&fx)==5 && image<WALLPAPERS) {
            w=a; h=b; p=c; wallpaper=image; effects=!!fx;
        }
        fclose(file);
    }
    int i=1; char tail;
    while (i<argc) {
        if (!strcmp(argv[i],"--resolution")) {
            if (++i>=argc || sscanf(argv[i],"%ux%u%c",&w,&h,&tail)!=2) return -1;
        } else if (!strcmp(argv[i],"--scale")) {
            if (++i>=argc || sscanf(argv[i],"%u%c",&p,&tail)!=1) return -1;
        } else if (!strcmp(argv[i],"--no-effects")) effects=false;
        else break;
        i++;
    }
    if (!configure_display(w,h,p) && (i!=1 || !configure_display(SF_WIDTH,SF_HEIGHT,100))) return -1;
    return i;
}
