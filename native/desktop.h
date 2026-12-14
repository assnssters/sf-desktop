#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "screen.h"

#define BAR SF_TITLE_HEIGHT
#define TOP 12
#define BOTTOM (screen.h-94)
#define COUNT(a) (sizeof(a)/sizeof((a)[0]))
enum Backend { X11, WAYLAND, WIN32 };
typedef struct View {
    enum Backend kind;
    uint32_t id,revision,order;
    int x,y,w,h,normal_w,normal_h,workspace,app;
    char title[96],text[256];
    uint32_t *pixels;
    bool mapped,hidden,maximized,peeked;
    void *client;
    void (*send)(struct View *,SfInput);
} View;
enum { CLOSE=10, BUTTON, MOTION, RESIZE };
extern bool dirty;
View *create(enum Backend,void *,void (*)(View *,SfInput));
void destroy(View *);
void present(View *);
void set_maximized(View *,bool);
int listener(const char *);
int x11_start(void);
void x11_dispatch(void);
int wayland_start(void);
int wayland_dispatch(void);
void wayland_stop(void);
void wayland_focus(View *);
void wayland_leave(void);
void wayland_resize(void);
