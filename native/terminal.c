// SPDX-License-Identifier: GPL-2.0-or-later
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <unistd.h>
#include <vterm.h>
#include "client.h"

enum { CW=9, CH=19, PAD_X=16, PAD_Y=12, FOOTER=32, COLS=80, ROWS=18,
       WIDTH=2*PAD_X+COLS*CW, HEIGHT=2*PAD_Y+ROWS*CH+FOOTER,
       BG=0x191a2a, FG=0xebeefa, CURSOR=0x83f0d2 };
static VTerm *vt;
static VTermScreen *screen;
static struct pollfd master={.fd=-1,.events=POLLIN};
static char path[64],pending[8192];
static size_t queued;
static int rows=ROWS,cols=COLS;
static pid_t child;
static bool visible=true,failed;
static char *const *command;
static int command_count;

static VTermColor color(unsigned rgb) {
    VTermColor c;
    vterm_color_rgb(&c,rgb>>16,rgb>>8,rgb);
    return c;
}
static uint32_t rgb(VTermColor c) {
    vterm_screen_convert_color_to_rgb(screen,&c);
    return c.rgb.red<<16|c.rgb.green<<8|c.rgb.blue;
}
static int property(VTermProp prop,VTermValue *value,void *user) {
    if (prop==VTERM_PROP_CURSORVISIBLE) visible=value->boolean;
    return 1;
}
static int resize(void) {
    struct winsize size={rows,cols,cols*CW,rows*CH};
    return ioctl(master.fd,TIOCSWINSZ,&size);
}
static void paint(Canvas c) {
    int w=(c.w-2*PAD_X)/CW,h=(c.h-2*PAD_Y-FOOTER)/CH;
    if (cols!=w || rows!=h) {
        cols=w; rows=h;
        vterm_set_size(vt,rows,cols);
        if (resize()<0) failed=true;
    }
    box(c,0,0,c.w,c.h,BG);
    for (int j=0;j<rows;j++) for (int i=0;i<cols;i++) {
        VTermScreenCell cell;
        if (!vterm_screen_get_cell(screen,(VTermPos){j,i},&cell) || cell.chars[0]==UINT32_MAX) continue;
        int x=PAD_X+i*CW,y=PAD_Y+j*CH;
        uint32_t fg=rgb(cell.attrs.reverse?cell.bg:cell.fg),bg=rgb(cell.attrs.reverse?cell.fg:cell.bg);
        if (bg!=BG) box(c,x,y,CW*cell.width,CH,bg);
        if (cell.attrs.conceal) continue;
        if (cell.chars[0] && cell.chars[0]!=' ')
            glyph(c,x,y+1,codepoint(cell.chars[0],cell.attrs.bold?MONO_BOLD:MONO),fg);
        if (cell.attrs.underline) box(c,x,y+17,CW,1,fg);
        if (cell.attrs.strike) box(c,x,y+10,CW,1,fg);
    }
    VTermPos cursor;
    vterm_state_get_cursorpos(vterm_obtain_state(vt),&cursor);
    if (visible) box(c,PAD_X+cursor.col*CW,PAD_Y+cursor.row*CH+1,2,CH-2,CURSOR);
    int y=c.h-FOOTER;
    box(c,0,y,c.w,FOOTER,0x24253b);
    box(c,0,y,c.w,1,0x353752);
    rounded(c,17,y+13,7,7,3,CURSOR,256);
    label(c,33,y+8,command?"Command":"Bash",BOLD,FG,105);
    label(c,108,y+9,path,SMALL,0xb9bad6,c.w);
    char text[64];
    snprintf(text,sizeof(text),"%d columns    %d rows",cols,rows);
    right(c,c.w-PAD_X,y+9,text,SMALL,0xcacbe4);
}

/* libvterm emits both key sequences and terminal replies. Preserve their
 * order across short writes without blocking the X11 event loop. */
static void flush(void) {
    while (queued) {
        ssize_t n=write(master.fd,pending,queued);
        if (n<0 && errno==EINTR) continue;
        if (n<0 && errno==EAGAIN) { master.events|=POLLOUT; return; }
        if (n<=0) { failed=true; return; }
        queued-=n;
        memmove(pending,pending+n,queued);
    }
    master.events=POLLIN;
}
static void output(const char *data,size_t len,void *user) {
    if (len>sizeof(pending)-queued) { failed=true; return; }
    memcpy(pending+queued,data,len); queued+=len;
    flush();
}
static bool input(int x,int y,int key,unsigned state) {
    int mods=0;
    if (state&XCB_MOD_MASK_CONTROL) mods|=VTERM_MOD_CTRL;
    if (state&XCB_MOD_MASK_1) mods|=VTERM_MOD_ALT;
    if (key>=32 && key<=126) {
        /* Shift already selected the printable symbol in the X11 map. */
        vterm_keyboard_unichar(vt,key,mods);
        return false;
    }
    if (state&XCB_MOD_MASK_SHIFT) mods|=VTERM_MOD_SHIFT;
    static const struct { int sym; VTermKey code; } keys[]={
        {XK_Return,VTERM_KEY_ENTER},{XK_KP_Enter,VTERM_KEY_ENTER},{XK_Tab,VTERM_KEY_TAB},
        {XK_BackSpace,VTERM_KEY_BACKSPACE},{XK_Escape,VTERM_KEY_ESCAPE},
        {XK_Up,VTERM_KEY_UP},{XK_Down,VTERM_KEY_DOWN},{XK_Left,VTERM_KEY_LEFT},{XK_Right,VTERM_KEY_RIGHT},
        {XK_Insert,VTERM_KEY_INS},{XK_Delete,VTERM_KEY_DEL},{XK_Home,VTERM_KEY_HOME},{XK_End,VTERM_KEY_END},
        {XK_Page_Up,VTERM_KEY_PAGEUP},{XK_Page_Down,VTERM_KEY_PAGEDOWN}
    };
    if (key>=XK_F1 && key<=XK_F12) vterm_keyboard_key(vt,VTERM_KEY_FUNCTION(key-XK_F1+1),mods);
    for (unsigned i=0;i<sizeof(keys)/sizeof(*keys);i++) if (key==keys[i].sym) {
        vterm_keyboard_key(vt,keys[i].code,mods); break;
    }
    return false;
}
static int dispatch(void) {
    if (master.revents&POLLOUT) flush();
    if (failed) return -1;
    if (master.revents&(POLLIN|POLLHUP|POLLERR)) {
        char buf[8192];
        ssize_t n=read(master.fd,buf,sizeof(buf));
        if (n>0) {
            vterm_input_write(vt,buf,n);
            vterm_screen_flush_damage(screen);
            return 1;
        }
        if (!n || (errno!=EAGAIN && errno!=EINTR)) return -1;
    }
    /* A background process can retain the slave after Bash exits. */
    if (waitpid(child,NULL,WNOHANG)==child) { child=0; return -1; }
    return 0;
}
static int start(void) {
    master.fd=posix_openpt(O_RDWR|O_NOCTTY|O_NONBLOCK|O_CLOEXEC);
    if (master.fd<0 || grantpt(master.fd) || unlockpt(master.fd) || resize()) return -1;
    int error=ptsname_r(master.fd,path,sizeof(path));
    if (error) { errno=error; return -1; }
    int slave=open(path,O_RDWR|O_NOCTTY);
    if (slave<0) return -1;
    child=fork();
    if (!child) {
        close(master.fd);
        if (setsid()<0 || ioctl(slave,TIOCSCTTY,0)<0 || tcsetpgrp(slave,getpgrp())<0) {
            perror("terminal: controlling PTY"); _exit(125);
        }
        for (int fd=0;fd<3;fd++) if (dup2(slave,fd)<0) _exit(125);
        close(slave);
        signal(SIGPIPE,SIG_DFL);
        setenv("TERM","xterm-256color",1);
        setenv("HISTFILE","/dev/null",1);
        setenv("PS1","\\[\\e[1;32m\\]root@sf\\[\\e[0m\\] \\[\\e[1;34m\\]\\w\\[\\e[0m\\] # ",1);
        if (command && command[0]) {
            char *args[command_count+7];
            args[0]="bash";
            args[1]="--noprofile";
            args[2]="--norc";
            args[3]="-c";
            args[4]="\"$@\"; status=$?; printf '\\n[exit code %d] Press Enter to close.' \"$status\"; read -r _; exit \"$status\"";
            args[5]="sf-terminal";
            for (int i=0;i<command_count;i++) args[i+6]=command[i];
            args[command_count+6]=NULL;
            execv("/bin/bash",args);
        } else {
            execl("/bin/bash","bash","--noprofile","--norc","-i",NULL);
        }
        perror("terminal"); _exit(127);
    }
    close(slave);
    return child<0?-1:0;
}
static void stop(void) {
    close(master.fd); /* Hang up the foreground process group. */
    if (child<=0 || waitpid(child,NULL,WNOHANG)==child) return;
    kill(child,SIGHUP);
    for (int i=0;i<20;i++) {
        if (waitpid(child,NULL,WNOHANG)==child) return;
        usleep(10000);
    }
    kill(child,SIGKILL);
    while (waitpid(child,NULL,0)<0 && errno==EINTR) {}
}
int main(int argc,char **argv) {
    if (argc>1) {
        if (strcmp(argv[1],"-e") || argc<3) {
            fprintf(stderr,"Usage: terminal [-e command [arguments...]]\n");
            return 2;
        }
        command=argv+2;
        command_count=argc-2;
    }
    if (start()<0) { perror("terminal"); return 1; }
    vt=vterm_new(rows,cols);
    if (!vt) { stop(); return 1; }
    vterm_set_utf8(vt,1);
    vterm_output_set_callback(vt,output,NULL);
    screen=vterm_obtain_screen(vt);
    static const VTermScreenCallbacks callbacks={.settermprop=property};
    vterm_screen_set_callbacks(screen,&callbacks,NULL);
    vterm_screen_enable_altscreen(screen,1);
    vterm_screen_reset(screen,1);
    VTermColor fg=color(FG),bg=color(BG);
    vterm_screen_set_default_colors(screen,&fg,&bg);
    static const unsigned palette[]={0x28293c,0xff8398,0x72dfbd,0xffcd85,0x88afff,0xc3a2ff,0x76daef,0xdee1fa,
                                     0x868ba6,0xff9dad,0x83f0d2,0xffdc98,0xa9bdff,0xd9baff,0x8de9ff,0xffffff};
    for (int i=0;i<16;i++) {
        VTermColor c=color(palette[i]);
        vterm_state_set_palette_color(vterm_obtain_state(vt),i,&c);
    }
    vterm_state_set_bold_highbright(vterm_obtain_state(vt),1);
    int rc=run_client((Client){"Terminal","sf-terminal",
                              WIDTH,HEIGHT,250,paint,input,&master,dispatch});
    stop(); vterm_free(vt);
    return rc || failed;
}
