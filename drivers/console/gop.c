#include "uefi_boot.h"
/* Tiny read-only framebuffer console, 5x7 glyphs at 2x scale. No firmware calls. */
static const unsigned char font[36][7]={
 {14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{14,17,16,16,16,17,14},{30,17,17,17,17,17,30},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},{14,17,16,23,17,17,14},{17,17,17,31,17,17,17},{14,4,4,4,4,4,14},{7,2,2,2,18,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},{17,27,21,21,17,17,17},{17,25,21,19,17,17,17},{14,17,17,17,17,17,14},{30,17,17,30,16,16,16},{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},{15,16,16,14,1,1,30},{31,4,4,4,4,4,4},{17,17,17,17,17,17,14},{17,17,17,17,17,10,4},{17,17,17,21,21,21,10},{17,17,10,4,10,17,17},{17,17,10,4,4,4,4},{31,1,2,4,8,16,31},
 {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},{30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,1,30},{14,16,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},{14,17,17,15,1,1,14}};
static unsigned x,y;static int started; static unsigned top=48;
static int valid(const UefiBoot*h){return h&&h->fb&&!(h->fb&3)&&h->fb_bytes<=UINT64_MAX-h->fb&&h->width>=320&&h->height>=200&&h->stride>=h->width&&h->stride<=16384&&h->height<=16384&&h->pixel_format<=1&&(uint64_t)h->stride*h->height*4<=h->fb_bytes;}
static uint32_t rgb(const UefiBoot*h,uint32_t c){return h->pixel_format==0?((c&255)<<16)|(c&0xff00)|((c>>16)&255):c;}
static void rect(const UefiBoot*h,unsigned x0,unsigned y0,unsigned w,unsigned ht,uint32_t color){if(x0>=h->width||y0>=h->height)return;if(w>h->width-x0)w=h->width-x0;if(ht>h->height-y0)ht=h->height-y0;volatile uint32_t*f=(void*)h->fb;for(unsigned r=0;r<ht;r++)for(unsigned c=0;c<w;c++)f[(uint64_t)(y0+r)*h->stride+x0+c]=rgb(h,color);}

static void clear(const UefiBoot*h){volatile uint32_t*f=(void*)h->fb;for(unsigned r=0;r<h->height;r++)for(unsigned c=0;c<h->width;c++)f[(uint64_t)r*h->stride+c]=0x101010;x=y=0;}
static unsigned glyph(char c,unsigned r){if(c>='a'&&c<='z')c-=32;if(c>='A'&&c<='Z')return font[c-'A'][r];if(c>='0'&&c<='9')return font[c-'0'+26][r];if(c==' ')return 0;if(c=='.')return r==6?4:0;if(c==':')return r==2||r==5?4:0;if(c=='-')return r==3?14:0;if(c=='/')return 1u<<(r<5?r:4);if(c=='>')return r<4?1u<<r:1u<<(6-r);return r==0||r==6?14:17;}
static void title(const UefiBoot*h,unsigned x0,unsigned y0,const char*s){for(;*s&&x0+12<=h->width;s++,x0+=12)for(unsigned r=0;r<7;r++)for(unsigned col=0;col<5;col++)if(glyph(*s,r)&(16>>col))rect(h,x0+col*2,y0+r*2,2,2,0xffffff);}
void gop_put(char c){const UefiBoot*h=uefi_boot;if(!valid(h))return;if(!started){clear(h);rect(h,0,0,h->width,40,0x17365b);title(h,12,12,"AICORE OS - NATIVE CONSOLE");y=48;started=1;}if(c=='\r')return;if(c=='\b'){if(x>=12){x-=12;rect(h,x,y,12,16,0x101010);}return;}if(c=='\n'||x+12>h->width){x=0;y+=16;if(y+16>h->height){volatile uint32_t*f=(void*)h->fb;unsigned end=top+((h->height-top)/16)*16;for(unsigned r=top;r+16<end;r++)for(unsigned col=0;col<h->width;col++)f[(uint64_t)r*h->stride+col]=f[(uint64_t)(r+16)*h->stride+col];for(unsigned r=end-16;r<h->height;r++)for(unsigned col=0;col<h->width;col++)f[(uint64_t)r*h->stride+col]=0x101010;y=top+((h->height-top)/16-1)*16;}if(c=='\n')return;}volatile uint32_t*f=(void*)h->fb;for(unsigned r=0;r<16;r++)for(unsigned col=0;col<12;col++)f[(uint64_t)(y+r)*h->stride+x+col]=(r<14&&col<10&&(glyph(c,r/2)&(16>>(col/2))))?0xeeeeee:0x101010;x+=12;}

/* Guest-rendered status dashboard, with serial/graphical console below it. */
void gop_dashboard(int ok,int model,int network){
 const UefiBoot*h=uefi_boot;if(!valid(h))return;
 clear(h);started=1;
 rect(h,0,0,h->width,40,0x17365b);title(h,12,12,"AICORE OS - DASHBOARD");
 rect(h,12,52,h->width-24,32,ok?0x14532d:0x7f1d1d);title(h,20,60,ok?"SYSTEM READY":"SELFTEST FAILED");
 rect(h,12,92,h->width-24,32,0x243247);title(h,20,100,model?"MODEL LOADED":"NO MODEL LOADED");
 rect(h,12,132,h->width-24,32,0x243247);title(h,20,140,network?"NIC AVAILABLE":"NETWORK OFFLINE");
 if(h->height>=240){rect(h,0,176,h->width,28,0x17365b);title(h,12,182,"DIAGNOSTIC CONSOLE");top=208;}else top=176;
 x=0;y=top;
}
