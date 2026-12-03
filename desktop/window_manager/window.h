#ifndef AICORE_DESKTOP_WINDOW_H
#define AICORE_DESKTOP_WINDOW_H
#include <stdint.h>
#define ADE_WINDOW_LIMIT 4
#define ADE_TITLE_HEIGHT 34
#define ADE_CONTROL_WIDTH 34
#define ADE_RESIZE_GRIP 14
/* Coordinates are logical framebuffer pixels. Window state owns no surface.
 * A minimized window retains its slot and geometry; a closed one is recyclable. */
typedef struct {int x,y,w,h;unsigned id;int visible;int minimized,maximized;int restore_x,restore_y,restore_w,restore_h;int min_w,min_h;} AdeWindow;
typedef struct {AdeWindow windows[ADE_WINDOW_LIMIT];unsigned count;int dragging,dx,dy,resizing;} AdeWindows;
void ade_windows_init(AdeWindows *wm);
int ade_window_open(AdeWindows *wm,unsigned id,int x,int y,int w,int h);
int ade_window_close(AdeWindows *wm,unsigned id);
int ade_window_hit(const AdeWindows *wm,int x,int y);
int ade_window_raise(AdeWindows *wm,unsigned id);
int ade_window_minimize(AdeWindows *wm,unsigned id);
int ade_window_is_minimized(const AdeWindows *wm,unsigned id);
int ade_window_restore_minimized(AdeWindows *wm,unsigned id);
int ade_window_toggle_maximize(AdeWindows *wm,unsigned id,int width,int height);
int ade_window_pointer(AdeWindows *wm,int x,int y,int down,int pressed,int width,int height);
#endif
