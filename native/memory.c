#define _GNU_SOURCE
#include <math.h>
#include <poll.h>
#include <stdbool.h>
#include <stdio.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>
#include <wayland-client.h>
#include "draw.h"
#include "screen.h"
#include "xdg-client.h"

enum { W=396,H=248,SAMPLES=60 };
static struct wl_compositor *compositor;
static struct wl_shm *shm;
static struct xdg_wm_base *shell;
static struct wl_surface *surface;
static struct wl_buffer *buffer;
static bool configured,busy,closed,update=true;
static int width=W,height=H;
static Canvas canvas={NULL,W,H};
static void global(void *data,struct wl_registry *registry,uint32_t id,const char *name,uint32_t version) {
    if (!strcmp(name,"wl_compositor")) compositor=wl_registry_bind(registry,id,&wl_compositor_interface,1);
    if (!strcmp(name,"wl_shm")) shm=wl_registry_bind(registry,id,&wl_shm_interface,1);
    if (!strcmp(name,"xdg_wm_base")) shell=wl_registry_bind(registry,id,&xdg_wm_base_interface,1);
}
static void removed(void *data,struct wl_registry *r,uint32_t id) {}
static void ping(void *data,struct xdg_wm_base *s,uint32_t serial) { xdg_wm_base_pong(s,serial); }
static void ack(void *data,struct xdg_surface *s,uint32_t seq) { xdg_surface_ack_configure(s,seq); configured=true; }
static void size(void *data,struct xdg_toplevel *t,int w,int h,struct wl_array *states) {
    width=w>=W && w<=SF_MAX_WIDTH?w:W; height=h>=H && h<=SF_MAX_HEIGHT?h:H; update=true;
}
static void quit(void *data,struct xdg_toplevel *t) { closed=true; }
static void release(void *data,struct wl_buffer *b) { busy=false; }
static const struct wl_registry_listener registry_events={global,removed};
static const struct xdg_wm_base_listener shell_events={ping};
static const struct xdg_surface_listener surface_events={ack};
static const struct xdg_toplevel_listener top_events={.configure=size,.close=quit};
static const struct wl_buffer_listener buffer_events={release};
static bool resize_buffer(void) {
    if (buffer && canvas.w==width && canvas.h==height) return true;
    if (buffer) {
        wl_buffer_destroy(buffer);
        munmap(canvas.px,canvas.w*canvas.h*4);
    }
    int fd=memfd_create("memory",MFD_CLOEXEC);
    int bytes=width*height*4;
    if (fd<0 || ftruncate(fd,bytes)) return false;
    canvas=(Canvas){mmap(NULL,bytes,PROT_READ|PROT_WRITE,MAP_SHARED,fd,0),width,height};
    if (canvas.px==MAP_FAILED) { close(fd); return false; }
    struct wl_shm_pool *pool=wl_shm_create_pool(shm,fd,bytes);
    buffer=wl_shm_pool_create_buffer(pool,0,width,height,width*4,WL_SHM_FORMAT_XRGB8888);
    wl_buffer_add_listener(buffer,&buffer_events,NULL);
    wl_shm_pool_destroy(pool); close(fd);
    return true;
}
static void gauge(int used,int total) {
    int cx=85,cy=74;
    double angle=2*M_PI*used/total;
    for (int y=-58;y<=58;y++) for (int x=-58;x<=58;x++) {
        double r=sqrt(x*x+y*y);
        if (r<43 || r>58) continue;
        double a=atan2(x,-y);
        if (a<0) a+=2*M_PI;
        blend(canvas,cx+x,cy+y,a<angle?MINT:0xe0f2f1,(7-fabs(r-50.5))*256);
    }
    for (int i=0;i<2;i++) rounded(canvas,cx+round(50.5*sin(i*angle))-6,cy-round(50.5*cos(i*angle))-6,13,13,6,MINT,256);
    char text[16];
    snprintf(text,sizeof(text),"%d%%",(int)(used*100LL/total));
    centered(canvas,cx,51,text,TITLE,INK);
    centered(canvas,cx,81,"in use",SMALL,SECONDARY);
}
static void graph(int used,int total) {
    static int history[SAMPLES],n;
    static time_t last;
    time_t now=time(NULL);
    if (!n || now!=last) {
        if (n==SAMPLES) memmove(history,history+1,(SAMPLES-1)*sizeof(*history));
        else n++;
        last=now;
    }
    history[n-1]=used*10000LL/total;
    label(canvas,24,150,"Memory usage",BOLD,INK,width);
    right(canvas,width-24,151,"Last 60 seconds",SMALL,SECONDARY);
    if (height>300) for (int i=0;i<=4;i++) {
        int y=height-22-(height-200)*i/4;
        box(canvas,19,y,width-38,1,RULE);
    }
    for (int i=0;i<SAMPLES;i++) {
        int bar=i<SAMPLES-n?0:history[i-SAMPLES+n]*(height-200)/10000;
        int x=19+i*(width-36)/SAMPLES;
        rounded(canvas,x,height-22-max(3,bar),(width-36)/SAMPLES-2,max(3,bar),2,i<SAMPLES-n?0xd9dce8:0x22b3a3,256);
    }
}
static bool paint(void) {
    int total,available;
    FILE *file=fopen("/proc/meminfo","r");
    if (!file) return false;
    int n=fscanf(file,"MemTotal: %d kB MemFree: %d kB",&total,&available);
    fclose(file);
    if (n!=2 || total<=0 || available<0 || available>total) return false;
    int used=total-available;
    char text[64];
    box(canvas,0,0,width,height,PAPER);
    gauge(used,total);
    const int values[]={used,available,total};
    const char *names[]={"Used","Free","Total"};
    for (int i=0;i<3;i++) {
        int y=30+i*35;
        rounded(canvas,172,y+5,9,9,4,(int[]){MINT,0x9bdcd3,0xa29bbe}[i],256);
        label(canvas,190,y,names[i],MEDIUM,SECONDARY,width);
        snprintf(text,sizeof(text),"%.1f MiB",values[i]/1024.);
        right(canvas,width-24,y,text,MEDIUM,INK);
    }
    box(canvas,24,140,width-48,1,RULE);
    graph(used,total);
    wl_surface_attach(surface,buffer,0,0); wl_surface_damage(surface,0,0,width,height);
    wl_surface_commit(surface); busy=true; return true;
}
int main(void) {
    struct wl_display *d=wl_display_connect(NULL);
    if (!d) { perror("wl_display_connect"); return 1; }
    struct wl_registry *registry=wl_display_get_registry(d);
    wl_registry_add_listener(registry,&registry_events,NULL);
    if (wl_display_roundtrip(d)<0 || !compositor || !shm || !shell) { perror("Wayland registry"); return 1; }
    xdg_wm_base_add_listener(shell,&shell_events,NULL);
    surface=wl_compositor_create_surface(compositor);
    struct xdg_surface *xdg=xdg_wm_base_get_xdg_surface(shell,surface);
    xdg_surface_add_listener(xdg,&surface_events,NULL);
    struct xdg_toplevel *top=xdg_surface_get_toplevel(xdg);
    xdg_toplevel_add_listener(top,&top_events,NULL); xdg_toplevel_set_title(top,"Memory");
    wl_surface_commit(surface);
    struct pollfd socket={.fd=wl_display_get_fd(d),.events=POLLIN};
    while (!closed) {
        if (configured && !busy && update) {
            if (!resize_buffer()) { perror("memory: shared buffer"); return 1; }
            if (!paint()) { fprintf(stderr,"memory: cannot read /proc/meminfo\n"); return 1; }
            update=false;
        }
        if (wl_display_flush(d)<0) break;
        int n=poll(&socket,1,1000);
        if (n<0 || (n && wl_display_dispatch(d)<0)) break;
        if (!n) update=true;
    }
    if (closed) puts("[memory] xdg_toplevel.close");
    if (buffer) wl_buffer_destroy(buffer);
    xdg_toplevel_destroy(top); xdg_surface_destroy(xdg); wl_surface_destroy(surface);
    wl_display_flush(d); wl_display_disconnect(d); return !closed;
}
