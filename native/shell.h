#pragma once
#include "desktop.h"
#include "draw.h"

enum { MAX_VIEWS=24, WORKSPACES=2, WALLPAPERS=3, FRAME=SF_WIDTH*SF_HEIGHT };
enum Popup { NONE, LAUNCHER, APPEARANCE, CALENDAR, NETWORK };
extern Canvas screen;
extern SfDisplayInfo output;
extern int scale;
extern bool effects;
bool configure_display(unsigned w,unsigned h,unsigned percent);
void save_settings(void);
int read_settings(int argc,char **argv);
void paint_wallpaper(void);
int flip(void);
extern uint32_t *sky;
extern const char *const backend[];
extern const char *const names[];
extern View *stack[MAX_VIEWS];
extern int count,mx,my,workspace,wallpaper;
extern enum Popup popup;

static inline bool inside(Rect r) { return contains(r,mx,my); }
static inline bool local(View *v) { return v->mapped && v->workspace==workspace; }
View *focus(void);
void activate(int app,bool toggle);
void show_desktop(void);
void switch_workspace(int number,bool move);
void end_session(void);
void draw_frame(View *v,bool active);
void shadow(Rect r,int radius,bool active);
Rect bounds(View *v);
void draw_panel(void);
void shortcuts(bool click);
void toggle_menu(enum Popup menu);
bool panel_pointer(bool down);
bool panel_key(SfInput ev);
