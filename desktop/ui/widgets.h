#ifndef AICORE_DESKTOP_WIDGETS_H
#define AICORE_DESKTOP_WIDGETS_H
#include <stdint.h>
/* Shared paint/hit geometry for titlebar buttons. Coordinates are local. */
#define ADE_TITLE_HEIGHT 34
#define ADE_CONTROL_WIDTH 34
typedef enum {ADE_CONTROL_NONE=0,ADE_CONTROL_CLOSE=1,ADE_CONTROL_MAXIMIZE=2,ADE_CONTROL_MINIMIZE=3} AdeControl;
static inline int ade_control_left(int width,AdeControl control){
 if(width<100||control<ADE_CONTROL_CLOSE||control>ADE_CONTROL_MINIMIZE)return -1;
 if(width<160&&control!=ADE_CONTROL_CLOSE)return -1;
 return width-(int)control*ADE_CONTROL_WIDTH;
}
static inline AdeControl ade_control_hit(int width,int x,int y){
 if(x<0||x>=width||y<0||y>=ADE_TITLE_HEIGHT)return ADE_CONTROL_NONE;
 for(int i=ADE_CONTROL_CLOSE;i<=ADE_CONTROL_MINIMIZE;i++){
  int left=ade_control_left(width,(AdeControl)i);
  if(left>=0&&x>=left&&x-left<ADE_CONTROL_WIDTH)return (AdeControl)i;
 }
 return ADE_CONTROL_NONE;
}
/* Exact floor(width*value/total), without 128-bit division or overflow. */
static inline uint32_t ade_progress_width(uint32_t width,uint64_t value,uint64_t total){
 if(!total||!value||!width)return 0;
 if(value>=total)return width;
 uint64_t rem=0;uint32_t result=0;
 for(int bit=31;bit>=0;bit--){
  result*=2;
  if(rem>=total-rem){rem-=total-rem;result++;}
  else rem+=rem;
  if((width>>bit)&1u){
   if(rem>=total-value){rem-=total-value;result++;}
   else rem+=value;
  }
 }
 return result;
}
#endif
