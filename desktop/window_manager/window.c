#include "window.h"
void ade_windows_init(AdeWindows *wm){if(wm)*wm=(AdeWindows){.dragging=-1};}
int ade_window_raise(AdeWindows *wm,unsigned id){
 if(!wm)return 0;
 for(unsigned i=0;i<wm->count;i++)if(wm->windows[i].id==id&&wm->windows[i].visible){
  AdeWindow w=wm->windows[i];for(unsigned j=i;j+1<wm->count;j++)wm->windows[j]=wm->windows[j+1];wm->windows[wm->count-1]=w;return 1;
 }
 return 0;
}
int ade_window_open(AdeWindows *wm,unsigned id,int x,int y,int w,int h){
 if(!wm||!id||w<100||h<80)return 0;
 for(unsigned i=0;i<wm->count;i++)if(wm->windows[i].id==id){wm->windows[i].visible=1;return ade_window_raise(wm,id);}
 /* Closed slots retain geometry for reopening the same app, but must not
    prevent a different app from opening when the registry is full. */
 if(wm->count==ADE_WINDOW_LIMIT){
  unsigned i=0;while(i<wm->count&&wm->windows[i].visible)i++;
  if(i==wm->count)return 0;
  for(unsigned j=i;j+1<wm->count;j++)wm->windows[j]=wm->windows[j+1];
  wm->count--;
 }
 wm->windows[wm->count++]=(AdeWindow){x,y,w,h,id,1};return 1;
}
int ade_window_close(AdeWindows *wm,unsigned id){
 if(!wm)return 0;
 for(unsigned i=0;i<wm->count;i++)if(wm->windows[i].id==id&&wm->windows[i].visible){wm->windows[i].visible=0;wm->dragging=-1;return 1;}
 return 0;
}
int ade_window_hit(const AdeWindows *wm,int x,int y){
 if(!wm)return -1;
 for(unsigned i=wm->count;i>0;i--){const AdeWindow *w=&wm->windows[i-1];if(w->visible&&x>=w->x&&y>=w->y&&(int64_t)x<(int64_t)w->x+w->w&&(int64_t)y<(int64_t)w->y+w->h)return (int)(i-1);}return -1;
}
int ade_window_pointer(AdeWindows *wm,int x,int y,int down,int pressed,int width,int height){
 if(!wm)return 0;
 if(!down){wm->dragging=-1;return 0;}
 if(pressed){int i=ade_window_hit(wm,x,y);if(i<0)return 0;unsigned id=wm->windows[i].id;ade_window_raise(wm,id);AdeWindow *w=&wm->windows[wm->count-1];
  if(y<w->y+34&&x>=w->x+w->w-34){ade_window_close(wm,id);return 1;}
  if(y<w->y+34){wm->dragging=(int)id;wm->dx=x-w->x;wm->dy=y-w->y;}return 1;
 }
 if(wm->dragging>=0){for(unsigned i=0;i<wm->count;i++){AdeWindow *w=&wm->windows[i];if(w->visible&&w->id==(unsigned)wm->dragging){int nx=x-wm->dx,ny=y-wm->dy;int maxx=width-w->w,maxy=height-w->h;if(maxx<0)maxx=0;if(maxy<54)maxy=54;if(nx<0)nx=0;if(ny<54)ny=54;if(nx>maxx)nx=maxx;if(ny>maxy)ny=maxy;if(w->x==nx&&w->y==ny)return 0;w->x=nx;w->y=ny;return 1;}}wm->dragging=-1;}
 return 0;
}
