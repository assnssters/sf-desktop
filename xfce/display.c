// SPDX-License-Identifier: GPL-2.0-or-later
// Minimal Xvfb-to-SF framebuffer bridge for XFCE4.
#include <X11/Xlib.h>
#include <X11/XWDFile.h>
#include <X11/extensions/Xdamage.h>
#include <X11/extensions/XTest.h>
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include "screen.h"

static volatile sig_atomic_t stopping;
static void stop(int sig) { (void)sig; stopping = 1; }

static unsigned keycode(int code) {
    static const unsigned char extended[128] = {
        [28]=96,[29]=97,[53]=98,[56]=100,[71]=102,[72]=103,[73]=104,
        [75]=105,[77]=106,[79]=107,[80]=108,[81]=109,[82]=110,[83]=111,
        [91]=125,[92]=126,[93]=127
    };
    if (code < 0 || code >= 256) return 0;
    return (code < 128 ? (unsigned)code : extended[code-128]) + 8;
}

int main(int argc, char **argv) {
    if (argc != 2) return 2;
    Display *d = XOpenDisplay(NULL);
    if (!d) { fputs("sf-display: X server unavailable\n", stderr); return 1; }
    int fd = open(argv[1], O_RDONLY);
    struct stat st;
    if (fd < 0 || fstat(fd, &st) || st.st_size < (off_t)sizeof(XWDFileHeader)) {
        perror("sf-display: XWD"); return 1;
    }
    const XWDFileHeader *h = mmap(NULL, st.st_size, PROT_READ, MAP_SHARED, fd, 0);
    close(fd);
    if (h == MAP_FAILED) { perror("sf-display: mmap"); return 1; }

    SfDisplayInfo mode = {(uint32_t)ntohl(h->pixmap_width), (uint32_t)ntohl(h->pixmap_height)};
    size_t offset = ntohl(h->header_size) + (size_t)ntohl(h->ncolors) * sizeof(XWDColor);
    if (ntohl(h->file_version) != XWD_FILE_VERSION || ntohl(h->bits_per_pixel) != 32 ||
        ntohl(h->byte_order) != LSBFirst || mode.width > SF_MAX_WIDTH || mode.height > SF_MAX_HEIGHT ||
        ntohl(h->bytes_per_line) != mode.width * 4 ||
        offset + (size_t)mode.width * mode.height * 4 > (size_t)st.st_size) {
        fputs("sf-display: unsupported XWD format\n", stderr); return 1;
    }
    const void *pixels = (const char *)h + offset;

    int damage_event, error;
    if (!XDamageQueryExtension(d, &damage_event, &error)) return 1;
    Damage damage = XDamageCreate(d, DefaultRootWindow(d), XDamageReportNonEmpty);
    XSync(d, False);
    signal(SIGINT, stop); signal(SIGTERM, stop);
    int tty = open("/dev/tty", O_RDWR | O_NOCTTY);
    if (tty < 0 || ioctl(tty, SF_DISPLAY_OPEN, 0) || ioctl(tty, SF_DISPLAY_MODE, &mode)) {
        perror("sf-display: mode"); return 1;
    }

    int buttons = 0;
    int redraw = 1;
    fprintf(stderr, "[sf-display] X11 %ux%u\n", mode.width, mode.height);
    while (!stopping) {
        SfInput input;
        int dx = 0, dy = 0;
        while (!stopping && ioctl(tty, SF_DISPLAY_INPUT, &input) > 0) {
            if (input.type == SF_KEY) {
                unsigned key = keycode(input.code);
                if (input.code == 1 && input.y && (input.mods & 4)) stopping = 1;
                else if (key) XTestFakeKeyEvent(d, key, input.y, CurrentTime);
            } else if (input.type == SF_MOUSE) {
                dx += input.x; dy += input.y;
                if (buttons != input.code) {
                    XTestFakeRelativeMotionEvent(d, dx, dy, CurrentTime); dx = dy = 0;
                    static const unsigned map[3] = {1, 3, 2};
                    for (int i = 0; i < 3; i++) if ((buttons ^ input.code) & (1 << i))
                        XTestFakeButtonEvent(d, map[i], !!(input.code & (1 << i)), CurrentTime);
                    buttons = input.code;
                }
                redraw = 1;
            } else if (input.type == SF_REPAINT) redraw = 1;
        }
        if (stopping) break;
        if (dx || dy) XTestFakeRelativeMotionEvent(d, dx, dy, CurrentTime);
        while (XPending(d)) {
            XEvent event;
            XNextEvent(d, &event);
            if (event.type == damage_event + XDamageNotify) {
                XDamageSubtract(d, damage, None, None); redraw = 1;
            }
        }
        XFlush(d);
        if (redraw) {
            XSync(d, False);
            if (ioctl(tty, SF_DISPLAY_FLIP, pixels) < 0) break;
            redraw = 0;
        }
        usleep(1000);
    }
    ioctl(tty, SF_DISPLAY_CLOSE, 0);
    close(tty);
    XDamageDestroy(d, damage);
    XCloseDisplay(d);
    munmap((void *)h, st.st_size);
    return 0;
}
