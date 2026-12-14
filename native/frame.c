// SPDX-License-Identifier: GPL-2.0-or-later
#include "shell.h"

Rect bounds(View *v) {
    if (v->maximized) return (Rect){12,TOP,screen.w-24,BOTTOM-TOP};
    return (Rect){v->x,v->y,max(154,v->normal_w),v->normal_h+BAR};
}

/* Shadow falloff computed only outside the opaque part of the window. */
void shadow(Rect r,int radius,bool active) {
    if (!effects) return;
    int spread=active?26:19;
    int x0=r.x+radius,y0=r.y+radius+7,x1=r.x+r.w-radius-1,y1=r.y+r.h-radius+6;
    int reach=radius+spread;
    for (int y=max(0,y0-reach);y<=min(screen.h-1,y1+reach);y++) {
        int dy=max(0,max(y0-y,y-y1));
        for (int x=max(0,x0-reach);x<=min(screen.w-1,x1+reach);x++) {
            if (x==x0 && y>=r.y && y<r.y+r.h) x=x1;
            int dx=max(0,max(x0-x,x-x1));
            int d=dx*dx+dy*dy;
            int t=clamp(256-(d-radius*radius)*256/(reach*reach-radius*radius),0,256);
            blend(screen,x,y,0x100b2c,t*t/(active?670:980));
        }
    }
}

/* Active, inactive, compact and subtitle states follow WinUI TitleBar. */
static void title_bar(View *v,Rect r,bool active) {
    int x=r.x,y=r.y,w=r.w;
    uint32_t fg=active?INK:0x555971;
    rounded(screen,x,y,w,BAR+13,13,active?0xfafaff:0xf1f1f8,256);
    sprite(screen,x+13,y+8,v->app,20);
    int end=label(screen,x+42,y+9,v->title,MEDIUM,fg,x+w-120);
    if (w>280) label(screen,end+10,y+11,backend[v->kind],SMALL,SECONDARY,x+w-116);
    for (int i=0;i<3;i++) {
        int cx=x+w-18-i*36,cy=y+18;
        bool over=popup==NONE && inside((Rect){cx-18,y,36,BAR});
        if (over) rounded(screen,cx-14,cy-14,28,28,9,i?0xe4e4f3:0xe0445b,256);
        uint32_t color=over && !i?0xffffff:fg;
        if (i==0) {
            for (int j=-5;j<=5;j++) for (int k=-1;k<=1;k++) {
                blend(screen,cx+j,cy+j+k,color,k?76:256);
                blend(screen,cx+j,cy-j+k,color,k?76:256);
            }
        } else if (i==1) {
            int size=v->maximized?9:11;
            if (v->maximized) {
                box(screen,cx-2,cy-6,9,1,color); box(screen,cx+6,cy-6,1,9,color);
            }
            box(screen,cx-5,cy+6-size,size,1,color); box(screen,cx-5,cy+5,size,1,color);
            box(screen,cx-5,cy+6-size,1,size,color); box(screen,cx+size-6,cy+6-size,1,size,color);
        } else box(screen,cx-5,cy+3,11,1,color);
    }
    box(screen,x,y+BAR-1,w,1,0xe7e7f0);
}
static void text_window(View *v,Rect r) {
    int x=r.x+20,y=r.y+BAR+18;
    const char *s=v->text;
    while (*s && y<r.y+r.h-24) {
        bool newline=*s=='\n';
        const struct Glyph *g=next_glyph(&s,BODY);
        int w=(g->advance+32)/64;
        if (newline || x+w>r.x+r.w-20) { x=r.x+20; y+=23; }
        if (!newline) { glyph(screen,x,y,g,INK); x+=w; }
    }
}
void draw_frame(View *v,bool active) {
    Rect r=bounds(v);
    int x=r.x,y=r.y,w=r.w,h=r.h;
    shadow(r,13,active);
    rounded(screen,x-1,y-1,w+2,h+2,14,0xffffff,active?210:110);
    rounded(screen,x,y,w,h,13,PAPER,256);
    title_bar(v,r,active);
    if (!v->pixels) { text_window(v,r); return; }
    y+=BAR; h-=BAR;
    for (int j=0;j<h && y+j<screen.h;j++) {
        int inset=0;
        if (j>=h-13) {
            int dy=2*(j-h+13)+1;
            while (inset<13 && coverage(25-2*inset,dy,13)<128) inset++;
        }
        uint32_t *src=v->pixels+(j*v->h/h)*v->w;
        if (v->w==w && x>=0 && x+w<=screen.w)
            memcpy(screen.px+(y+j)*screen.w+x+inset,src+inset,(w-inset*2)*4);
        else for (int i=inset;i<w-inset;i++) dot(screen,x+i,y+j,src[i*v->w/w]);
    }
}
