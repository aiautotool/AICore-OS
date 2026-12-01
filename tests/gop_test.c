/* Host-only regression for the actual freestanding GOP renderer. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include "uefi_boot.h"
static uint32_t pixels[2+336*257];
const UefiBoot *uefi_boot;
void gop_dashboard(int,int,int);
void gop_put(char);
int main(void){
 for(unsigned format=0;format<2;format++)for(unsigned height=200;height<=257;height++){
  for(unsigned i=0;i<sizeof pixels/sizeof *pixels;i++)pixels[i]=0xdeadbeef;
  UefiBoot h={0};h.fb=(uintptr_t)(pixels+1);h.fb_bytes=336*height*4;h.width=320;h.height=height;h.stride=336;h.pixel_format=format;uefi_boot=&h;
  gop_dashboard(1,0,0);
  uint32_t color=format?0x17365b:0x5b3617;
  assert(pixels[1]==color);
  unsigned top=height>=240?208:176;
  for(unsigned i=0;i<26;i++)gop_put('A');
  gop_put('\b');
  for(unsigned y=top;y<top+16;y++)for(unsigned x=300;x<312;x++)assert(pixels[1+y*336+x]==0x101010);
  assert(pixels[1+top*336+302]==0x101010);
  gop_put('A');
  assert(pixels[1+top*336+302]==0xeeeeee);
  gop_put('\n');
  for(unsigned i=0;i<1000;i++){gop_put('A');gop_put('\n');}
  assert(pixels[1]==color);
  assert(pixels[1+52*336+12]==(format?0x14532d:0x2d5314));
  gop_put('A');gop_put('\b');
  assert(pixels[0]==0xdeadbeef);
  for(unsigned y=0;y<height;y++)for(unsigned x=320;x<336;x++)assert(pixels[1+y*336+x]==0xdeadbeef);
  for(unsigned i=1+336*height;i<sizeof pixels/sizeof *pixels;i++)assert(pixels[i]==0xdeadbeef);
  h.fb_bytes=4;gop_dashboard(0,0,0);gop_put('X');assert(pixels[1]==color);
  h.fb_bytes=336*height*4;h.fb=(uintptr_t)(pixels+1)+1;
  gop_dashboard(0,0,0);gop_put('X');assert(pixels[1]==color);
  h.fb=UINT64_MAX-3;gop_dashboard(0,0,0);gop_put('X');
  h.fb=(uintptr_t)(pixels+1);h.fb_bytes=UINT64_MAX;
  gop_dashboard(0,0,0);gop_put('X');assert(pixels[1]==color);
 }
 puts("PASS GOP guarded framebuffer RGB/BGR regression");
}
