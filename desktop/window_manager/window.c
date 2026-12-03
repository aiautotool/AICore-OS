#include "window.h"
void ade_windows_init(AdeWindows *wm){if(wm)*wm=(AdeWindows){.dragging=-1};}
static AdeWindow *find(AdeWindows *wm,unsigned id){
 if(wm)for(unsigned i=0;i<wm->count;i++)if(wm->windows[i].id==id)return &wm->windows[i];
 return 0;
}
static void normal_geometry(AdeWindow *w){
 if(!w->maximized)return;
 w->x=w->restore_x;w->y=w->restore_y;w->w=w->restore_w;w->h=w->restore_h;w->maximized=0;
}
int ade_window_raise(AdeWindows *wm,unsigned id){
 if(!wm)return 0;
 for(unsigned i=0;i<wm->count;i++)if(wm->windows[i].id==id&&wm->windows[i].visible){
  AdeWindow w=wm->windows[i];for(unsigned j=i;j+1<wm->count;j++)wm->windows[j]=wm->windows[j+1];wm->windows[wm->count-1]=w;return 1;
 }
 return 0;
}
int ade_window_open(AdeWindows *wm,unsigned id,int x,int y,int w,int h){
 if(!wm||!id||id>2147483647u||w<100||h<80)return 0;
 AdeWindow *existing=find(wm,id);
 if(existing){existing->visible=1;existing->minimized=0;return ade_window_raise(wm,id);}
 if(wm->count==ADE_WINDOW_LIMIT){
  unsigned i=0;while(i<wm->count&&(wm->windows[i].visible||wm->windows[i].minimized))i++;
  if(i==wm->count)return 0;
  for(unsigned j=i;j+1<wm->count;j++)wm->windows[j]=wm->windows[j+1];
  wm->count--;
 }
 wm->windows[wm->count++]=(AdeWindow){.x=x,.y=y,.w=w,.h=h,.id=id,.visible=1,.min_w=w,.min_h=h};return 1;
}
int ade_window_close(AdeWindows *wm,unsigned id){
 AdeWindow *w=find(wm,id);if(!w||(!w->visible&&!w->minimized))return 0;
 normal_geometry(w);w->visible=0;w->minimized=0;if(wm->dragging==(int)id){wm->dragging=-1;wm->resizing=0;}return 1;
}
int ade_window_minimize(AdeWindows *wm,unsigned id){
 AdeWindow *w=find(wm,id);if(!w||!w->visible)return 0;
 w->visible=0;w->minimized=1;if(wm->dragging==(int)id){wm->dragging=-1;wm->resizing=0;}return 1;
}
int ade_window_is_minimized(const AdeWindows *wm,unsigned id){
 if(wm)for(unsigned i=0;i<wm->count;i++)if(wm->windows[i].id==id)return wm->windows[i].minimized;
 return 0;
}
int ade_window_restore_minimized(AdeWindows *wm,unsigned id){
 AdeWindow *w=find(wm,id);if(!w||!w->minimized)return 0;
 w->minimized=0;w->visible=1;return ade_window_raise(wm,id);
}
int ade_window_toggle_maximize(AdeWindows *wm,unsigned id,int width,int height){
 AdeWindow *w=find(wm,id);if(!w||!w->visible||width<400||height<300)return 0;
 if(w->maximized){normal_geometry(w);}
 else {w->restore_x=w->x;w->restore_y=w->y;w->restore_w=w->w;w->restore_h=w->h;
  /* Leave the top bar, shortcut rail and dock available. */
  w->x=160;w->y=62;w->w=width-168;w->h=height-137;w->maximized=1;
 }
 if(wm->dragging==(int)id){wm->dragging=-1;wm->resizing=0;}
 return ade_window_raise(wm,id);
}
int ade_window_hit(const AdeWindows *wm,int x,int y){
 if(!wm)return -1;
 for(unsigned i=wm->count;i>0;i--){const AdeWindow *w=&wm->windows[i-1];if(w->visible&&x>=w->x&&y>=w->y&&(int64_t)x<(int64_t)w->x+w->w&&(int64_t)y<(int64_t)w->y+w->h)return (int)(i-1);}return -1;
}
int ade_window_pointer(AdeWindows *wm,int x,int y,int down,int pressed,int width,int height){
 if(!wm)return 0;
 if(!down){wm->dragging=-1;wm->resizing=0;return 0;}
 if(pressed){wm->dragging=-1;wm->resizing=0;int i=ade_window_hit(wm,x,y);if(i<0)return 0;unsigned id=wm->windows[i].id;ade_window_raise(wm,id);AdeWindow *w=&wm->windows[wm->count-1];
  if((int64_t)y-w->y<ADE_TITLE_HEIGHT){
   AdeControl control=ade_control_hit(w->w,x-w->x,y-w->y);
   if(control==ADE_CONTROL_CLOSE){ade_window_close(wm,id);return 1;}
   if(control==ADE_CONTROL_MAXIMIZE){ade_window_toggle_maximize(wm,id,width,height);return 1;}
   if(control==ADE_CONTROL_MINIMIZE){ade_window_minimize(wm,id);return 1;}
   if(!w->maximized){wm->dragging=(int)id;wm->dx=x-w->x;wm->dy=y-w->y;}
  }else if(!w->maximized&&(int64_t)w->x+w->w-x<=ADE_RESIZE_GRIP&&(int64_t)w->y+w->h-y<=ADE_RESIZE_GRIP){
   wm->dragging=(int)id;wm->resizing=1;
   wm->dx=(int)((int64_t)w->x+w->w-x);wm->dy=(int)((int64_t)w->y+w->h-y);
  }return 1;
 }
 if(wm->dragging>=0){AdeWindow *w=find(wm,(unsigned)wm->dragging);if(w&&w->visible&&!w->maximized){
  if(wm->resizing){
   /* Preserve each application's original content size and leave room for the dock. */
   int64_t maxw=(int64_t)width-8-w->x,maxh=(int64_t)height-75-w->y;
   if(maxw<w->min_w||maxh<w->min_h)return 0;
   int64_t nw=(int64_t)x+wm->dx-w->x,nh=(int64_t)y+wm->dy-w->y;
   if(nw<w->min_w)nw=w->min_w;
   if(nh<w->min_h)nh=w->min_h;
   if(nw>maxw)nw=maxw;
   if(nh>maxh)nh=maxh;
   if(w->w==nw&&w->h==nh)return 0;
   w->w=(int)nw;w->h=(int)nh;return 1;
  }
  int64_t nx=(int64_t)x-wm->dx,ny=(int64_t)y-wm->dy,maxx=(int64_t)width-w->w,maxy=(int64_t)height-w->h;
  if(maxx<0)maxx=0;
  if(maxy<54)maxy=54;
  if(nx<0)nx=0;
  if(ny<54)ny=54;
  if(nx>maxx)nx=maxx;
  if(ny>maxy)ny=maxy;
  if(w->x==nx&&w->y==ny)return 0;
  w->x=(int)nx;w->y=(int)ny;return 1;
 }wm->dragging=-1;wm->resizing=0;}
 return 0;
}
