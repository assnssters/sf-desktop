#include <math.h>
#include <stdio.h>
#include <time.h>
#include "client.h"

static bool ampm;
static int cx=106,cy=99,scale=1,details=212,top;

static void stroke(Canvas c,double unit,int from,int to,double radius,uint32_t color) {
    double dx=sin(unit*M_PI/30),dy=-cos(unit*M_PI/30);
    from*=scale; to*=scale; radius*=scale;
    int x0=cx+dx*from,y0=cy+dy*from,x1=cx+dx*to,y1=cy+dy*to;
    int m=radius+2;
    for (int y=min(y0,y1)-m;y<=max(y0,y1)+m;y++) for (int x=min(x0,x1)-m;x<=max(x0,x1)+m;x++) {
        double t=fmax(from,fmin(to,(x-cx)*dx+(y-cy)*dy));
        double a=x-cx-t*dx,b=y-cy-t*dy;
        blend(c,x,y,color,(radius+.5-sqrt(a*a+b*b))*256);
    }
}
static void circle(Canvas c,int radius,uint32_t color) {
    int r=radius*scale;
    rounded(c,cx-r,cy-r,2*r+1,2*r+1,r,color,256);
}
static void paint(Canvas c) {
    time_t now=time(NULL);
    struct tm *tm=gmtime(&now);
    box(c,0,0,c.w,c.h,PAPER);
    scale=min(3,min((c.w-184)/212,c.h/192));
    int left=(c.w-184-212*scale)/2;
    cx=left+106*scale; cy=c.h/2-2;
    details=left+212*scale; top=(c.h-202)/2;
    circle(c,82,LILAC);
    circle(c,75,0x41338e);
    circle(c,72,0x5640c7);
    for (int i=0;i<60;i++) stroke(c,i,i%5?65:60,67,i%5?.65:1.45,i%5?0xbeb0ff:0xffffff);
    stroke(c,tm->tm_hour*5+tm->tm_min/12.,-5,35,3,0xffffff);
    stroke(c,tm->tm_min+tm->tm_sec/60.,-5,52,2,0xffffff);
    stroke(c,tm->tm_sec,-13,56,1,0xffbe71);
    circle(c,4,0xffbe71);
    char buf[48];
    strftime(buf,sizeof(buf),"%A, %b %-d",tm);
    label(c,details+1,top+32,buf,MEDIUM,SECONDARY,c.w);
    strftime(buf,sizeof(buf),ampm?"%I:%M %p":"%H:%M:%S",tm);
    label(c,details,top+54,buf,HERO,INK,c.w-5);
    label(c,details+2,top+98,"Universal time",SMALL,SECONDARY,c.w);
    rounded(c,details,top+134,150,34,10,0xf0eff7,256);
    rounded(c,details+3+(ampm?0:72),top+137,72,28,8,0xffffff,256);
    for (int i=0;i<2;i++) centered(c,details+39+i*72,top+142,i?"24 hour":"12 hour",BOLD,i==!ampm?VIOLET:SECONDARY);
}
static bool input(int x,int y,int key,unsigned state) {
    if (key && key!=XK_space && key!=XK_Return) return false;
    if (!key && contains((Rect){details,top+134,150,34},x,y)) ampm=x<details+75;
    else ampm=!ampm;
    return true;
}
int main(void) { return run_client((Client){"Clock","sf-clock",396,202,140,paint,input,NULL,NULL}); }
