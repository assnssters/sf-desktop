// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <X11/Xlib.h>
void sync_windows(Display *d);
void close_windows(void);
void window_event(Display *d,XEvent *event);
