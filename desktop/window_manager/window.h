#ifndef AICORE_DESKTOP_WINDOW_H
#define AICORE_DESKTOP_WINDOW_H
#include <stdint.h>
#define ADE_WINDOW_LIMIT 4
/* Coordinates are logical framebuffer pixels. Window state owns no surface. */
typedef struct {int x,y,w,h;unsigned id;int visible;} AdeWindow;
typedef struct {AdeWindow windows[ADE_WINDOW_LIMIT];unsigned count;int dragging,dx,dy;} AdeWindows;
void ade_windows_init(AdeWindows *wm);
int ade_window_open(AdeWindows *wm,unsigned id,int x,int y,int w,int h);
int ade_window_close(AdeWindows *wm,unsigned id);
int ade_window_hit(const AdeWindows *wm,int x,int y);
int ade_window_raise(AdeWindows *wm,unsigned id);
int ade_window_pointer(AdeWindows *wm,int x,int y,int down,int pressed,int width,int height);
#endif
