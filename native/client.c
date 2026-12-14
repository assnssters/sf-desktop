#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "client.h"
#include "screen.h"

static xcb_atom_t atom(xcb_connection_t *c,const char *name) {
    xcb_intern_atom_reply_t *r=xcb_intern_atom_reply(c,xcb_intern_atom(c,0,strlen(name),name),NULL);
    if (!r) return 0;
    xcb_atom_t a=r->atom;
    free(r);
    return a;
}

int run_client(Client app) {
    xcb_connection_t *c=xcb_connect(NULL,NULL);
    if (xcb_connection_has_error(c)) { fprintf(stderr,"%s: X11 connection failed\n",app.title); xcb_disconnect(c); return 1; }
    const xcb_setup_t *setup=xcb_get_setup(c);
    xcb_screen_t *s=xcb_setup_roots_iterator(setup).data;
    int status=1,first=setup->min_keycode,nkeys=setup->max_keycode-first+1;
    xcb_get_keyboard_mapping_reply_t *map=xcb_get_keyboard_mapping_reply(c,xcb_get_keyboard_mapping(c,first,nkeys),NULL);
    Canvas canvas={calloc(app.width*app.height,4),app.width,app.height};
    uint32_t *previous=NULL;
    if (!canvas.px || !map || !map->keysyms_per_keycode || map->length<(unsigned)nkeys*map->keysyms_per_keycode) goto done;
    const xcb_keysym_t *symbols=xcb_get_keyboard_mapping_keysyms(map);
    xcb_window_t win=xcb_generate_id(c);
    uint32_t events=XCB_EVENT_MASK_EXPOSURE|XCB_EVENT_MASK_BUTTON_PRESS|XCB_EVENT_MASK_KEY_PRESS|
                    XCB_EVENT_MASK_STRUCTURE_NOTIFY;
    xcb_create_window(c,24,win,s->root,0,0,app.width,app.height,0,XCB_WINDOW_CLASS_INPUT_OUTPUT,
                      s->root_visual,XCB_CW_EVENT_MASK,&events);
    xcb_change_property(c,XCB_PROP_MODE_REPLACE,win,XCB_ATOM_WM_NAME,XCB_ATOM_STRING,8,strlen(app.title),app.title);
    char cls[64];
    int length=snprintf(cls,sizeof(cls),"%s%c%s",app.app_id,0,app.app_id);
    if (length>0 && (size_t)length<sizeof(cls))
        xcb_change_property(c,XCB_PROP_MODE_REPLACE,win,XCB_ATOM_WM_CLASS,XCB_ATOM_STRING,8,length+1,cls);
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
    struct pollfd fds[2]={{.fd=xcb_get_file_descriptor(c),.events=POLLIN}};
    while (!xcb_connection_has_error(c)) {
        xcb_generic_event_t *e;
        while ((e=xcb_poll_for_event(c))) {
            int type=e->response_type&127;
            if (type==XCB_CLIENT_MESSAGE && ((xcb_client_message_event_t *)e)->data.data32[0]==close) {
                free(e); status=0;
                printf("[%s] WM_DELETE_WINDOW\n",app.title); goto done;
            }
            if (type==XCB_BUTTON_PRESS || type==XCB_KEY_PRESS) {
                xcb_key_press_event_t *key=(void *)e;
                int index=key->detail-first,sym=0;
                if (type==XCB_KEY_PRESS && index>=0 && index<nkeys) {
                    int level=map->keysyms_per_keycode>1 && (key->state&XCB_MOD_MASK_SHIFT);
                    sym=symbols[index*map->keysyms_per_keycode+level];
                }
                if (sym || type==XCB_BUTTON_PRESS) repaint|=app.input(key->event_x,key->event_y,sym,key->state);
            }
            if (type==XCB_EXPOSE) { free(previous); previous=NULL; repaint=true; }
            if (type==XCB_CONFIGURE_NOTIFY) {
                xcb_configure_notify_event_t *conf=(void *)e;
                if (conf->width>=app.width && conf->height>=app.height &&
                    conf->width<=SF_MAX_WIDTH && conf->height<=SF_MAX_HEIGHT) {
                    uint32_t *pixels=realloc(canvas.px,conf->width*conf->height*4);
                    if (!pixels) { free(e); goto done; }
                    free(previous); previous=NULL;
                    canvas=(Canvas){pixels,conf->width,conf->height};
                    xcb_free_pixmap(c,back);
                    xcb_create_pixmap(c,24,back,win,canvas.w,canvas.h);
                    repaint=true;
                }
            }
            if (!type) { fprintf(stderr,"X11 error %d\n",((xcb_generic_error_t *)e)->error_code); free(e); goto done; }
            free(e);
        }
        time_t now=time(NULL);
        if (repaint || (!app.io && app.interval>0 && now!=last)) {
            last=now; repaint=false;
            app.paint(canvas);
            /* Retain the pixmap and upload only the changed band on keystrokes. */
            int top=0,end=canvas.h,stride=4*canvas.w;
            if (previous) {
                while (top<end && !memcmp(previous+top*canvas.w,canvas.px+top*canvas.w,stride)) top++;
                while (end>top && !memcmp(previous+(end-1)*canvas.w,canvas.px+(end-1)*canvas.w,stride)) end--;
                if (top==end) continue;
            } else previous=malloc(stride*canvas.h);
            if (previous) memcpy(previous+top*canvas.w,canvas.px+top*canvas.w,(end-top)*stride);
            int rows=(65532-sizeof(xcb_put_image_request_t))/(4*canvas.w);
            for (int y=top;y<end;y+=rows) {
                int n=min(end-y,rows);
                xcb_put_image(c,XCB_IMAGE_FORMAT_Z_PIXMAP,back,gc,canvas.w,n,0,y,0,24,canvas.w*n*4,
                              (const uint8_t *)(canvas.px+y*canvas.w));
            }
            xcb_copy_area(c,back,win,gc,0,top,0,top,canvas.w,end-top);
            if (xcb_flush(c)<=0) break;
            /* XCB may read and queue input while flushing a large image.
             * Drain that queue before sleeping on the socket again. */
            continue;
        }
        if (app.io) fds[1]=*app.io;
        int n=poll(fds,app.io?2:1,app.interval);
        if (n<0) { if (errno==EINTR) continue; break; }
        if (app.io && (!n || fds[1].revents)) {
            app.io->revents=fds[1].revents;
            int result=app.dispatch();
            if (result<0) { status=0; break; }
            repaint=result>0;
        }
    }
done:
    free(map); free(canvas.px); free(previous); xcb_disconnect(c);
    return status;
}
