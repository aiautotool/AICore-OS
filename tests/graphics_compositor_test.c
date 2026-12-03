#include "compositor.h"
#include <assert.h>
#include <stdio.h>
#include <stdint.h>
int main(void){
 uint32_t raw[82],srcbuf[16];for(unsigned i=0;i<82;i++)raw[i]=0xdeadbeef;
 for(unsigned i=0;i<16;i++)srcbuf[i]=0xff0000;
 GraphicsSurface dst={raw+1,80*4,8,8,10,1},src={srcbuf,16*4,4,4,4,1};
 graphics_fill_rect(&dst,0,0,8,8,0x0000ff);
 assert(graphics_composite(&dst,&src,-2,-2,128,0));
 assert(raw[1]==0x80007f&&raw[2]==0x80007f&&raw[3]==0x0000ff);
 assert(graphics_composite(&dst,&src,4,4,255,2));
 assert(raw[1+5*10+5]==0xff0000&&raw[1+4*10+4]!=0xff0000);
 assert(graphics_composite(&dst,&src,INT32_MIN,INT32_MAX,255,64));
 src.pixel_format=0;assert(graphics_composite(&dst,&src,0,0,255,0));assert(raw[1]==0x0000ff);
 assert(!graphics_composite(&dst,&src,0,0,256,0));assert(!graphics_composite(&dst,&dst,0,0,255,0));
 for(unsigned y=0;y<8;y++)assert(raw[1+y*10+8]==0xdeadbeef&&raw[1+y*10+9]==0xdeadbeef);
 assert(raw[0]==0xdeadbeef&&raw[81]==0xdeadbeef);
 GraphicsDamage d;graphics_damage_init(&d,100,100);
 graphics_damage_add(&d,(GraphicsRect){-5,-5,10,10});assert(d.count==1&&d.rects[0].w==5);
 graphics_damage_add(&d,(GraphicsRect){5,5,10,10});assert(d.count==1&&d.rects[0].w==15);
 graphics_damage_add(&d,(GraphicsRect){80,80,INT32_MAX,INT32_MAX});assert(d.count==2);
 for(unsigned i=0;i<8;i++)graphics_damage_add(&d,(GraphicsRect){20+(int)i*6,30,2,2});
 assert(d.full&&!d.count);
 uint32_t scene[80];GraphicsSurface back={scene,sizeof scene,8,8,10,0};
 graphics_fill_rect(&back,0,0,8,8,0x123456);graphics_damage_init(&d,8,8);
 graphics_damage_add(&d,(GraphicsRect){2,2,2,2});uint32_t old=raw[1];
 assert(graphics_present(&dst,&back,&d));assert(raw[1]==old&&raw[1+2*10+2]==0x123456);
 graphics_damage_full(&d);assert(graphics_present(&dst,&back,&d));assert(raw[1]==0x123456);
 assert(raw[1+7*10+9]==0xdeadbeef);
 d.width=9;assert(!graphics_present(&dst,&back,&d));
 puts("PASS compositor opacity, rounded mask, clipping, GOP formats, damage merge, overflow and presentation");
}
