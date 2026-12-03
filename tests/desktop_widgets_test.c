#include "widgets.h"
#include <assert.h>
#include <stdio.h>
#include <stdint.h>
int main(void){
 for(int width=100;width<=2560;width+=5){
  for(int i=1;i<=3;i++){
   int x=ade_control_left(width,(AdeControl)i);
   if(width<160&&i>1){assert(x==-1);continue;}
   assert(ade_control_hit(width,x,0)==(AdeControl)i);
   assert(ade_control_hit(width,x+33,33)==(AdeControl)i);
   assert(ade_control_hit(width,x,34)==ADE_CONTROL_NONE);
  }
  assert(ade_control_hit(width,-1,1)==ADE_CONTROL_NONE);
  assert(ade_control_hit(width,width,1)==ADE_CONTROL_NONE);
 }
 assert(ade_progress_width(100,0,10)==0);
 assert(ade_progress_width(100,10,0)==0);
 assert(ade_progress_width(100,20,10)==100);
 assert(ade_progress_width(100,1,3)==33);
 assert(ade_progress_width(UINT32_MAX,UINT64_MAX-1,UINT64_MAX)==UINT32_MAX-1);
 assert(ade_progress_width(UINT32_MAX,UINT64_MAX/2,UINT64_MAX)==UINT32_MAX/2);
 for(unsigned w=0;w<256;w++)for(unsigned v=0;v<=31;v++)assert(ade_progress_width(w,v,31)==w*v/31);
 puts("PASS shared titlebar hit geometry and overflow-safe progress");
}
