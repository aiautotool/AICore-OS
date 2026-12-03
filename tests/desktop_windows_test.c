#include "window.h"
#include <assert.h>
#include <stdio.h>
int main(void){
 AdeWindows wm;ade_windows_init(&wm);assert(ade_window_open(&wm,1,20,60,200,130));assert(ade_window_open(&wm,2,80,80,200,130));assert(ade_window_hit(&wm,90,90)==1);assert(ade_window_pointer(&wm,30,70,1,1,800,600));assert(wm.windows[wm.count-1].id==1);assert(ade_window_pointer(&wm,400,300,1,0,800,600));assert(wm.windows[1].x==390&&wm.windows[1].y==290);assert(!ade_window_pointer(&wm,400,300,1,0,800,600));ade_window_pointer(&wm,400,300,0,0,800,600);assert(ade_window_pointer(&wm,580,300,1,1,800,600));assert(!wm.windows[1].visible);assert(ade_window_open(&wm,1,0,0,200,130));assert(wm.windows[1].visible);assert(ade_window_hit(&wm,-1,-1)==-1);
 ade_windows_init(&wm);for(unsigned id=1;id<=ADE_WINDOW_LIMIT;id++)assert(ade_window_open(&wm,id,20,60,200,130));assert(!ade_window_open(&wm,99,20,60,200,130));assert(ade_window_close(&wm,2));assert(ade_window_open(&wm,99,20,60,200,130));assert(wm.count==ADE_WINDOW_LIMIT);assert(wm.windows[0].id==1&&wm.windows[1].id==3&&wm.windows[wm.count-1].id==99);assert(!ade_window_close(&wm,2));for(unsigned id=100;id<120;id++){assert(ade_window_close(&wm,wm.windows[wm.count-1].id));assert(ade_window_open(&wm,id,20,60,200,130));assert(wm.count==ADE_WINDOW_LIMIT);}
 assert(ade_window_minimize(&wm,119));assert(!ade_window_open(&wm,200,20,60,200,130));assert(ade_window_open(&wm,119,0,0,200,130));assert(wm.windows[wm.count-1].visible&&!wm.windows[wm.count-1].minimized);
 const int sizes[][2]={{800,600},{1366,768},{1920,1080},{2560,1440}};
 for(unsigned i=0;i<sizeof sizes/sizeof sizes[0];i++){
  int width=sizes[i][0],height=sizes[i][1];ade_windows_init(&wm);assert(ade_window_open(&wm,1,20,80,340,170));
  assert(ade_window_pointer(&wm,310,90,1,1,width,height));assert(wm.windows[0].maximized&&wm.windows[0].x==160&&wm.windows[0].y==62&&wm.windows[0].w==width-168&&wm.windows[0].h==height-137);
  assert(ade_window_pointer(&wm,180,70,1,1,width,height));assert(!ade_window_pointer(&wm,220,140,1,0,width,height));
  assert(ade_window_pointer(&wm,width-90,70,1,1,width,height));assert(!wm.windows[0].visible&&wm.windows[0].minimized&&wm.windows[0].maximized);assert(ade_window_hit(&wm,180,100)==-1);
  assert(ade_window_open(&wm,1,0,0,200,130));assert(wm.windows[0].maximized&&!wm.windows[0].minimized);
  assert(ade_window_pointer(&wm,width-55,70,1,1,width,height));assert(!wm.windows[0].maximized&&wm.windows[0].x==20&&wm.windows[0].y==80&&wm.windows[0].w==340&&wm.windows[0].h==170);
  assert(ade_window_pointer(&wm,275,90,1,1,width,height));assert(wm.windows[0].minimized);assert(ade_window_close(&wm,1));assert(!wm.windows[0].minimized&&!wm.windows[0].visible);
 }
 for(unsigned i=0;i<sizeof sizes/sizeof sizes[0];i++){
  int width=sizes[i][0],height=sizes[i][1];ade_windows_init(&wm);
  assert(ade_window_open(&wm,1,160,80,340,170));
  assert(ade_window_pointer(&wm,495,245,1,1,width,height));
  assert(wm.resizing&&wm.dragging==1);
  assert(ade_window_pointer(&wm,width-1,height-1,1,0,width,height));
  assert(wm.windows[0].w==width-168&&wm.windows[0].h==height-155);
  assert(!ade_window_pointer(&wm,width-1,height-1,1,0,width,height));
  assert(ade_window_pointer(&wm,161,81,1,0,width,height));
  assert(wm.windows[0].w==340&&wm.windows[0].h==170);
  assert(!ade_window_pointer(&wm,161,81,0,0,width,height));
  assert(!wm.resizing&&wm.dragging==-1);
  assert(ade_window_pointer(&wm,495,245,1,1,width,height));
  assert(ade_window_minimize(&wm,1)&&!wm.resizing&&wm.dragging==-1);
  assert(ade_window_is_minimized(&wm,1)&&!ade_window_restore_minimized(&wm,99));
  assert(ade_window_open(&wm,2,200,100,340,170));
  assert(ade_window_restore_minimized(&wm,1)&&wm.windows[wm.count-1].id==1);
  assert(!ade_window_is_minimized(&wm,1)&&!ade_window_restore_minimized(&wm,1));
  assert(wm.windows[wm.count-1].w==340&&wm.windows[wm.count-1].h==170);
  assert(ade_window_toggle_maximize(&wm,1,width,height));
  assert(ade_window_pointer(&wm,width-13,height-80,1,1,width,height));
  assert(!wm.resizing&&wm.dragging==-1);
 }
 puts("PASS window open, stacking, drag, close, slot reuse, minimize, maximize, restore, resize and task restore");
}
