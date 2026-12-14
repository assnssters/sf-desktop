#pragma once
#include <stdint.h>
#include <string.h>
#include "glyphs.h"
#include "icons.h"

enum Font { SMALL, BOLD, BODY, TITLE, HERO, MEDIUM, CAPTION, HEADING, MONO, MONO_BOLD };
enum Color { PAPER=0xfdfdff, INK=0x202239, SECONDARY=0x686c85, RULE=0xe9e9f3, VIOLET=0x6649df,
             LILAC=0xefecff, MINT=0x0a9484, AMBER=0xe69a28 };
typedef struct { int x,y,w,h; } Rect;
static inline int contains(Rect r,int x,int y) { return x>=r.x && y>=r.y && x<r.x+r.w && y<r.y+r.h; }

typedef struct { uint32_t *px; int w,h; } Canvas;
#ifdef min
#undef min
#undef max
#endif
static inline int min(int a,int b) { return a<b?a:b; }
static inline int max(int a,int b) { return a>b?a:b; }
static inline int clamp(int x,int a,int b) { return min(max(x,a),b); }
static inline uint32_t mix(uint32_t fg,uint32_t bg,unsigned alpha) {
    unsigned inv=256-alpha;
    uint32_t rb=(fg&0xff00ff)*alpha+(bg&0xff00ff)*inv;
    uint32_t g=(fg&0xff00)*alpha+(bg&0xff00)*inv;
    return ((rb>>8)&0xff00ff)|((g>>8)&0xff00);
}
static inline void dot(Canvas c,int x,int y,uint32_t color) {
    if ((unsigned)x<(unsigned)c.w && (unsigned)y<(unsigned)c.h) c.px[y*c.w+x]=color;
}
static inline void box(Canvas c,int x,int y,int w,int h,uint32_t color) {
    for (int j=max(0,y);j<min(y+h,c.h);j++)
        for (int i=max(x,0);i<min(x+w,c.w);i++) c.px[j*c.w+i]=color;
}
static inline void blend(Canvas c,int x,int y,uint32_t color,int alpha) {
    if (alpha<=0 || (unsigned)x>=(unsigned)c.w || (unsigned)y>=(unsigned)c.h) return;
    uint32_t *p=c.px+y*c.w+x;
    *p=alpha>=256?color:mix(color,*p,alpha);
}
static inline void sprite(Canvas c,int x,int y,int icon,int size) {
    const uint32_t *src=sprites[icon]+(size==20?1600:0);
    for (int j=0;j<size;j++) for (int i=0;i<size;i++) {
        uint32_t pixel=*src++;
        if (pixel>>24) blend(c,x+i,y+j,pixel&0xffffff,(pixel>>24)+1);
    }
}
/* Coverage at the outside of a circular corner, with centers in half pixels. */
static inline int coverage(int dx,int dy,int r) {
    return clamp(128+((4*r*r-dx*dx-dy*dy)*64)/r,0,256);
}
static inline void rounded(Canvas c,int x,int y,int w,int h,int radius,uint32_t color,int alpha) {
    int r=clamp(radius,0,min(w,h)/2);
    for (int j=max(y,0);j<min(y+h,c.h);j++) {
        int dy=max(0,2*(r-min(j-y,y+h-1-j))-1);
        int start=max(x,0),end=min(c.w,x+w);
        if (dy) {
            for (int i=0;i<r;i++) {
                int a=alpha*coverage(2*(r-i)-1,dy,r)/256;
                blend(c,x+i,j,color,a); blend(c,x+w-1-i,j,color,a);
            }
            start=max(start,x+r); end=min(end,x+w-r);
        }
        uint32_t *row=c.px+j*c.w;
        if (alpha==256) for (int i=start;i<end;i++) row[i]=color;
        else for (int i=start;i<end;i++) row[i]=mix(color,row[i],alpha);
    }
}
static inline void line(Canvas c,int x,int y,int x1,int y1,uint32_t color) {
    int n=max(max(x1-x,x-x1),max(y-y1,y1-y))+1;
    for (int i=0;i<=n;i++) dot(c,x+(x1-x)*i/n,y+(y1-y)*i/n,color);
}
static inline const struct Glyph *codepoint(uint32_t k,int font) {
    if (k>=32 && k<=126) return &glyphs[font][k-32];
    if (font!=TITLE && font!=HERO) for (unsigned i=0;i<sizeof(extra)/sizeof(*extra);i++)
        if (k==extra[i]) return &glyphs[font][95+i];
    return &glyphs[font]['?'-32];
}
static inline const struct Glyph *next_glyph(const char **text,int font) {
    const unsigned char *p=(const unsigned char *)*text;
    unsigned k=*p++;
    if (k>127) {
        int n=k<192?0:k<224?1:k<240?2:3;
        k&=0x7f>>(n+1);
        while (n-->0 && (*p&192)==128) k=(k<<6)|(*p++&63);
    }
    *text=(const char *)p;
    return codepoint(k,font);
}
static inline int measure(const char *s,int font) {
    int advance=0;
    while (*s) advance+=next_glyph(&s,font)->advance;
    return (advance+32)/64;
}
static inline void glyph(Canvas c,int x,int y,const struct Glyph *g,uint32_t color) {
    const unsigned char *data=mask+g->start;
    for (int j=0;j<g->height;j++) for (int i=0;i<g->width;i++) {
        unsigned a=*data++;
        if (a) blend(c,x+g->left+i,y+g->top+j,color,a+1);
    }
}
static inline int label(Canvas c,int x,int y,const char *s,int font,uint32_t color,int limit) {
    int advance=x*64;
    while (*s) {
        const struct Glyph *g=next_glyph(&s,font);
        if (advance+g->advance>limit*64) break;
        glyph(c,(advance+32)/64,y,g,color);
        advance+=g->advance;
    }
    return (advance+32)/64;
}
static inline void centered(Canvas c,int x,int y,const char *s,int font,uint32_t color) {
    label(c,x-measure(s,font)/2,y,s,font,color,c.w);
}
static inline void right(Canvas c,int x,int y,const char *s,int font,uint32_t color) {
    label(c,x-measure(s,font),y,s,font,color,x+1);
}
