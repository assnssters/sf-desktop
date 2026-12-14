#pragma once
#include <stdbool.h>
#include <poll.h>
#include <X11/keysym.h>
#include <xcb/xcb.h>
#include "draw.h"

typedef struct {
    const char *title,*app_id;
    int width,height,interval;
    void (*paint)(Canvas);
    bool (*input)(int x,int y,int key,unsigned state);
    struct pollfd *io;
    /* Return positive to redraw, zero to wait, negative to leave. */
    int (*dispatch)(void);
} Client;
int run_client(Client client);
