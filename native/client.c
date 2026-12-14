#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <xcb/xcb.h>
#include "client.h"

static xcb_atom_t atom(xcb_connection_t *c,const char *name) {
    xcb_intern_atom_reply_t *r=xcb_intern_atom_reply(c,xcb_intern_atom(c,0,strlen(name),name),NULL);
    if (!r) return 0;
    xcb_atom_t a=r->atom;
    free(r);
    return a;
}

int run_client(Client app) {
    xcb_connection_t *c=xcb_connect(NULL,NULL);
    if (xcb_connection_has_error(c)) { fprintf(stderr,"%s: X11 connection failed\n",app.title); return 1; }
    xcb_screen_t *s=xcb_setup_roots_iterator(xcb_get_setup(c)).data;
    xcb_window_t win=xcb_generate_id(c);
    uint32_t events=XCB_EVENT_MASK_EXPOSURE|XCB_EVENT_MASK_BUTTON_PRESS|XCB_EVENT_MASK_KEY_PRESS|
                    XCB_EVENT_MASK_STRUCTURE_NOTIFY;
    Canvas canvas={calloc(app.width*app.height,4),app.width,app.height};
    if (!canvas.px) return 1;
    xcb_create_window(c,24,win,s->root,0,0,app.width,app.height,0,XCB_WINDOW_CLASS_INPUT_OUTPUT,
                      s->root_visual,XCB_CW_EVENT_MASK,&events);
    xcb_change_property(c,XCB_PROP_MODE_REPLACE,win,XCB_ATOM_WM_NAME,XCB_ATOM_STRING,8,strlen(app.title),app.title);
    xcb_atom_t protocols=atom(c,"WM_PROTOCOLS"),close=atom(c,"WM_DELETE_WINDOW");
    xcb_change_property(c,XCB_PROP_MODE_REPLACE,win,protocols,XCB_ATOM_ATOM,32,1,&close);
    xcb_gcontext_t gc=xcb_generate_id(c);
    xcb_create_gc(c,gc,win,XCB_GC_GRAPHICS_EXPOSURES,(uint32_t[]){0});
    xcb_pixmap_t back=xcb_generate_id(c);
    xcb_create_pixmap(c,24,back,win,canvas.w,canvas.h);
    xcb_map_window(c,win);
    xcb_flush(c);
    bool repaint=true;
    time_t last=0;
    struct pollfd fd={.fd=xcb_get_file_descriptor(c),.events=POLLIN};
    while (!xcb_connection_has_error(c)) {
        xcb_generic_event_t *e;
        while ((e=xcb_poll_for_event(c))) {
            int type=e->response_type&127;
            if (type==XCB_CLIENT_MESSAGE && ((xcb_client_message_event_t *)e)->data.data32[0]==close) {
                free(e); free(canvas.px); xcb_disconnect(c);
                printf("[%s] WM_DELETE_WINDOW\n",app.title); return 0;
            }
            if (type==XCB_BUTTON_PRESS || type==XCB_KEY_PRESS) {
                xcb_key_press_event_t *key=(void *)e;
                repaint|=app.input(key->event_x,key->event_y,type==XCB_KEY_PRESS?key->detail-8:0);
            }
            if (type==XCB_EXPOSE) repaint=true;
            if (type==XCB_CONFIGURE_NOTIFY) {
                xcb_configure_notify_event_t *conf=(void *)e;
                if (conf->width>=app.width && conf->height>=app.height &&
                    conf->width<=s->width_in_pixels && conf->height<=s->height_in_pixels) {
                    uint32_t *pixels=realloc(canvas.px,conf->width*conf->height*4);
                    if (!pixels) return 1;
                    canvas=(Canvas){pixels,conf->width,conf->height};
                    xcb_free_pixmap(c,back);
                    xcb_create_pixmap(c,24,back,win,canvas.w,canvas.h);
                    repaint=true;
                }
            }
            if (!type) { fprintf(stderr,"X11 error %d\n",((xcb_generic_error_t *)e)->error_code); return 1; }
            free(e);
        }
        time_t now=time(NULL);
        if (repaint || (app.interval>0 && now!=last)) {
            last=now; repaint=false;
            app.paint(canvas);
            /* Keep the header and image below the negotiated X11 request size. */
            int rows=(65532-sizeof(xcb_put_image_request_t))/(4*canvas.w);
            for (int y=0;y<canvas.h;y+=rows) {
                int n=min(canvas.h-y,rows);
                xcb_put_image(c,XCB_IMAGE_FORMAT_Z_PIXMAP,back,gc,canvas.w,n,0,y,0,24,canvas.w*n*4,
                              (const uint8_t *)(canvas.px+y*canvas.w));
            }
            xcb_copy_area(c,back,win,gc,0,0,0,0,canvas.w,canvas.h);
            if (xcb_flush(c)<=0) break;
            /* XCB may read and queue input while flushing a large image.
             * Drain that queue before sleeping on the socket again. */
            continue;
        }
        if (poll(&fd,1,app.interval)<0) break;
    }
    return 1;
}
