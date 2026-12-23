#include "window.h"
#include <assert.h>
#include <stdio.h>
int main(void){AdeWindows wm;ade_windows_init(&wm);assert(ade_window_open(&wm,1,20,60,200,130));assert(ade_window_open(&wm,2,80,80,200,130));assert(ade_window_hit(&wm,90,90)==1);assert(ade_window_pointer(&wm,30,70,1,1,800,600));assert(wm.windows[wm.count-1].id==1);assert(ade_window_pointer(&wm,400,300,1,0,800,600));assert(wm.windows[1].x==390&&wm.windows[1].y==290);assert(!ade_window_pointer(&wm,400,300,1,0,800,600));ade_window_pointer(&wm,400,300,0,0,800,600);assert(ade_window_pointer(&wm,580,300,1,1,800,600));assert(!wm.windows[1].visible);assert(ade_window_open(&wm,1,0,0,200,130));assert(wm.windows[1].visible);assert(ade_window_hit(&wm,-1,-1)==-1);puts("PASS window open, stacking, drag, close and restore");}
