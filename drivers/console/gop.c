#include "uefi_boot.h"
#include "uefi_catalog.h"
#include "../../desktop/files/browser.h"
#include "workspace.h"
#include "../../graphics/renderer/surface.h"
#include "../../graphics/renderer/compositor.h"
#include "../../desktop/window_manager/window.h"
#include "../../desktop/shell/shell.h"
#include "../../desktop/agent/agent.h"
#include "../../desktop/agent/broker.h"
#include "../../ai/provider/provider.h"
#include "../../desktop/theme/theme.h"
#include "text_font.h"
#include "wallpaper.h"
#include "rest.h"
#include "discovery.h"
#include "wifi.h"
#include "pmm.h"
#include "vmm.h"
#include "config.h"
/* Tiny read-only framebuffer console, 5x7 glyphs at 2x scale. No firmware calls. */
static const unsigned char font[36][7]={
 {14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{14,17,16,16,16,17,14},{30,17,17,17,17,17,30},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},{14,17,16,23,17,17,14},{17,17,17,31,17,17,17},{14,4,4,4,4,4,14},{7,2,2,2,18,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},{17,27,21,21,17,17,17},{17,25,21,19,17,17,17},{14,17,17,17,17,17,14},{30,17,17,30,16,16,16},{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},{15,16,16,14,1,1,30},{31,4,4,4,4,4,4},{17,17,17,17,17,17,14},{17,17,17,17,17,10,4},{17,17,17,21,21,21,10},{17,17,10,4,10,17,17},{17,17,10,4,4,4,4},{31,1,2,4,8,16,31},
 {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},{30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,1,30},{14,16,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},{14,17,17,15,1,1,14}};
static unsigned x,y;static int started; static unsigned top=48;
static int desktop, screen, system_ok, network_ready;
static int launcher_open, search_open, quick_open, agent_open;
static AdeAgent user_agent;
static AdeAgent file_query;
static int file_search,file_telex;
static unsigned file_offset,file_preview_scroll,file_preview_lines;
static AdeFiles live_files;
static int file_live;
static int qemu_power_supported(void);
static AdeWorkflow user_workflow;
static int agent_telex;
static AdeBroker user_broker;
static AdeBrokerStatus last_agent_status;
static int agent_session_initialized;
static AiProvider user_provider;
static AdeSearch app_search;
static unsigned quick_selected;
static AdeWindows desktop_windows={.dragging=-1};
static GraphicsDamage desktop_damage;
static int damage_active;
/* A bounded pool of retained, kernel-owned window backing stores. */
#define ADE_LAYER_BUDGET (8u*1024u*1024u)
typedef struct {uint32_t *pixels;size_t bytes;} WindowLayer;
#define ADE_LAYER_SLOTS 18
static WindowLayer window_layers[ADE_LAYER_SLOTS];
static size_t layer_bytes;
static unsigned network_tab, dns_state, model_tab, model_action, settings_tab, dim_background, api_tab;static unsigned char dns_result[4];
static char chat_prompt[256],chat_last[256],chat_answer[512];static int chat_busy,chat_cancel;
int gop_chat_cancelled(void){return chat_cancel;}
static int chat_cancelled_by_user(void){return chat_cancel;}
static const AiLocalBackend local_backend={rest_chat_ready,rest_chat_interactive,chat_cancelled_by_user};static unsigned chat_len,chat_input_tokens,chat_output_tokens,chat_has_usage;
extern int rest_chat_ready(void),rest_model_reload(void),rest_model_unload(void);
extern const char *rest_model_format(void),*rest_model_arch(void),*rest_model_name(void);
extern uint64_t storage_bytes(void),rest_model_source_bytes(void);
extern int rest_model_source_available(void);
static int mouse_x=-1,mouse_y,mouse_saved;static unsigned mouse_buttons;
static uint32_t *wallpaper_cache,*frame_buffer;static unsigned cache_width,cache_height,cache_dim,cache_home,cache_valid,frame_width,frame_height;
static int terminal_mode,terminal_started;static unsigned term_x,term_y,term_left,term_right,term_top,term_bottom;
static void terminal_start(const UefiBoot*h);
static void open_terminal(void);
static void desktop_draw(void);
static void cursor_restore(const UefiBoot*h);static void cursor_draw(const UefiBoot*h);
static unsigned input_epoch;unsigned gop_input_epoch(void){return input_epoch;}
static int valid(const UefiBoot*h){return h&&h->fb&&h->width>=320&&h->height>=200&&h->stride>=h->width&&h->stride<=16384&&h->height<=16384&&h->pixel_format<=1&&(uint64_t)h->stride*h->height*4<=h->fb_bytes;}
static uint32_t rgb(const UefiBoot*h,uint32_t c){return h->pixel_format==0?((c&255)<<16)|(c&0xff00)|((c>>16)&255):c;}
static GraphicsSurface gop_surface(const UefiBoot*h){return (GraphicsSurface){(volatile uint32_t*)(uintptr_t)h->fb,(size_t)h->fb_bytes,h->width,h->height,h->stride,h->pixel_format};}
static void rect(const UefiBoot*h,unsigned x0,unsigned y0,unsigned w,unsigned ht,uint32_t color){GraphicsSurface surface=gop_surface(h);graphics_fill_rect(&surface,x0,y0,w,ht,color);}

static void clear(const UefiBoot*h){volatile uint32_t*f=(void*)h->fb;for(unsigned r=0;r<h->height;r++)for(unsigned c=0;c<h->width;c++)f[(uint64_t)r*h->stride+c]=0x101010;x=y=0;}
static unsigned glyph(char c,unsigned r){if(c>='a'&&c<='z')c-=32;if(c>='A'&&c<='Z')return font[c-'A'][r];if(c>='0'&&c<='9')return font[c-'0'+26][r];if(c==' ')return 0;if(c=='.')return r==6?4:0;if(c==':')return r==2||r==5?4:0;if(c=='-')return r==3?14:0;if(c=='/')return 1u<<(r<5?r:4);if(c=='>')return r<4?1u<<r:1u<<(6-r);return r==0||r==6?14:17;}
static void text_scaled(const UefiBoot*h,unsigned x0,unsigned y0,const char*s,unsigned scale){
 volatile uint32_t*f=(void*)h->fb;
 while(*s&&x0<h->width){AdeGlyph glyph=ade_text_glyph(ade_text_next(&s));
  for(unsigned r=0;r<21&&y0+r*scale<h->height;r++)for(unsigned c=0;c<16&&x0+c*scale<h->width;c++){
   unsigned n=r*16+c,v=glyph.pixels[n/2],alpha=(n&1)?v&15:v>>4;if(!alpha)continue;
   uint64_t pos=(uint64_t)(y0+r*scale)*h->stride+x0+c*scale;uint32_t bg=rgb(h,f[pos]);
   unsigned rr=(((bg>>16)&255)*(15-alpha)+255*alpha)/15,gg=(((bg>>8)&255)*(15-alpha)+255*alpha)/15,bb=((bg&255)*(15-alpha)+255*alpha)/15;
   rect(h,x0+c*scale,y0+r*scale,scale,scale,(rr<<16)|(gg<<8)|bb);
  }
  x0+=glyph.advance*scale;
 }
}
static void title(const UefiBoot*h,unsigned x0,unsigned y0,const char*s){text_scaled(h,x0,y0,s,1);}
/* Inter glyphs have a 16-pixel raster even when their advance is narrower. */
static void title_clipped(const UefiBoot*h,unsigned x,unsigned y,unsigned width,const char*s){
 if(width<16)return;
 char buf[128];unsigned n=ade_text_fit(s,width,sizeof buf-1);
 int clipped=s[n]!=0;
 unsigned dots=2*inter_advance['.'-32]+16;
 if(clipped&&width>=dots)n=ade_text_fit(s,width-dots,sizeof buf-4);
 for(unsigned i=0;i<n;i++)buf[i]=s[i];
 if(clipped&&width>=dots){buf[n++]='.';buf[n++]='.';buf[n++]='.';}
 buf[n]=0;title(h,x,y,buf);
}
static void console_put(char c){const UefiBoot*h=uefi_boot;if(!valid(h)||desktop)return;if(!started){clear(h);rect(h,0,0,h->width,40,0x17365b);title(h,12,12,"AICore OS Terminal - type exit to return to desktop");y=48;started=1;}if(c=='\r')return;if(c=='\n'||x+12>h->width){x=0;y+=16;if(y+16>h->height){volatile uint32_t*f=(void*)h->fb;for(unsigned r=top;r+16<h->height;r++)for(unsigned col=0;col<h->width;col++)f[(uint64_t)r*h->stride+col]=f[(uint64_t)(r+16)*h->stride+col];for(unsigned r=h->height-16;r<h->height;r++)for(unsigned col=0;col<h->width;col++)f[(uint64_t)r*h->stride+col]=0x101010;y-=16;}if(c=='\n')return;}if(c=='\b'){if(x>=12)x-=12;return;}volatile uint32_t*f=(void*)h->fb;for(unsigned r=0;r<16;r++)for(unsigned col=0;col<12;col++)f[(uint64_t)(y+r)*h->stride+x+col]=(r<14&&col<10&&(glyph(c,r/2)&(16>>(col/2))))?0xeeeeee:0x101010;x+=12;}

void gop_put(char c){
 const UefiBoot*h=uefi_boot;if(!valid(h)||desktop)return;if(!terminal_mode){console_put(c);return;}
 if(!terminal_started){terminal_start(h);terminal_started=1;}if(!c||c=='\r')return;
 int redraw=mouse_saved;if(redraw)cursor_restore(h);
 if(c=='\n'||term_x+16>term_right){term_x=term_left;term_y+=22;
  if(term_y+22>term_bottom){volatile uint32_t*f=(void*)h->fb;for(unsigned r=term_top;r+22<term_bottom;r++)for(unsigned col=term_left;col<term_right;col++)f[(uint64_t)r*h->stride+col]=f[(uint64_t)(r+22)*h->stride+col];rect(h,term_left,term_bottom-22,term_right-term_left,22,0x071329);term_y-=22;}
  if(c=='\n'){if(redraw)cursor_draw(h);return;}}
 if(c=='\b'){if(term_x>=term_left+12)term_x-=12;if(redraw)cursor_draw(h);return;}
 char str[2]={c,0};rect(h,term_x,term_y,12,22,0x071329);title(h,term_x,term_y,str);term_x+=12;if(redraw)cursor_draw(h);
}

/* Native GOP desktop. All status values come from the booted kernel. */
static void rounded(const UefiBoot*h,unsigned px,unsigned py,unsigned w,unsigned ht,unsigned radius,uint32_t color){
 if(!w||!ht||px>=h->width||py>=h->height)return;
 if(radius>w/2)radius=w/2;
 if(radius>ht/2)radius=ht/2;
 if(!radius){rect(h,px,py,w,ht,color);return;}
 for(unsigned yy=0;yy<ht&&yy<h->height-py;yy++){
  if(yy>=radius&&yy<ht-radius){rect(h,px,py+yy,w,1,color);continue;}
  unsigned inset=0,dy=yy<radius?yy:ht-1-yy;
  /* 4x4 coverage at curved boundaries; solid interior stays a fast span. */
  while(inset<radius){int dx=(int)(radius-inset-1);int ddy=(int)(radius-dy-1);if(dx*dx+ddy*ddy<=(int)(radius*radius))break;inset++;}
  unsigned start=inset?inset-1:0,end=radius;
  if(w>2*end)rect(h,px+end,py+yy,w-2*end,1,color);
  for(unsigned xx=start;xx<end;xx++){
   unsigned covered=0;int cy=(int)(radius*4),cx=cy;
   for(int sy=0;sy<4;sy++)for(int sx=0;sx<4;sx++){
    int ax=(int)(xx*4)+sx-cx,ay=(int)(dy*4)+sy-cy;
    if(ax*ax+ay*ay<=cx*cx)covered++;
   }
   if(!covered)continue;
   for(unsigned side=0;side<2;side++){
    unsigned q=side?w-1-xx:xx;if(q>=w||q>=h->width-px)continue;
    volatile uint32_t*f=(void*)h->fb;uint64_t pos=(uint64_t)(py+yy)*h->stride+px+q;
    if(covered==16)f[pos]=rgb(h,color);
    else{uint32_t bg=rgb(h,f[pos]);unsigned r=(((bg>>16)&255)*(16-covered)+((color>>16)&255)*covered)/16;
     unsigned g=(((bg>>8)&255)*(16-covered)+((color>>8)&255)*covered)/16,b=((bg&255)*(16-covered)+(color&255)*covered)/16;
     f[pos]=rgb(h,(r<<16)|(g<<8)|b);}
   }
  }
 }
}
static void panel(const UefiBoot*h,unsigned px,unsigned py,unsigned w,unsigned ht,uint32_t border,uint32_t fill){
 rounded(h,px+3,py+6,w,ht,16,0x050a19);rounded(h,px,py,w,ht,14,border);if(w>2&&ht>2)rounded(h,px+1,py+1,w-2,ht-2,13,fill);
 if(w>28&&ht>30){
  unsigned fr=(fill>>16)&255,fg=(fill>>8)&255,fb=fill&255;
  unsigned br=(border>>16)&255,bg=(border>>8)&255,bb=border&255;
  unsigned band=ht<70?ht/3:22;
  for(unsigned row=0;row<band;row++){unsigned a=(band-row)*3;unsigned r=(fr*(256-a)+br*a)>>8,g=(fg*(256-a)+bg*a)>>8,b=(fb*(256-a)+bb*a)>>8;rect(h,px+14,py+2+row,w-28,1,(r<<16)|(g<<8)|b);}
  rect(h,px+14,py+2,w-28,1,((fr+(br>>2))<<16)|((fg+(bg>>2))<<8)|(fb+(bb>>2)));
 }
}
static char *ui_add(char *p,const char *s);
static char *ui_num(char *p,uint64_t v);
static void wrapped(const UefiBoot*,unsigned,unsigned,unsigned,unsigned,const char*);
#include "../../desktop/files/writable.h"
static void files_reset(void){ws_close();file_search=file_telex=file_live=0;file_offset=file_preview_scroll=file_preview_lines=0;ade_agent_reset(&file_query);ade_files_clear_preview(&live_files);live_files.scope=0;live_files.count=0;live_files.path[0]=0;}
static void wrapped(const UefiBoot*,unsigned,unsigned,unsigned,unsigned,const char*);
static unsigned live_matches(unsigned out[ADE_FILES_CAP]){unsigned n=0;for(unsigned i=0;i<live_files.count;i++)if(ade_files_match(&live_files.entries[i],file_query.input))out[n++]=i;return n;}
static void live_mount(void){BlockDevice d;file_live=1;file_offset=0;file_search=0;ade_agent_reset(&file_query);if(!qemu_power_supported()||!ata_open(&d)){live_files.scope=live_files.count=0;live_files.status=ADE_FILES_UNSUPPORTED;ade_files_clear_preview(&live_files);return;}ade_files_mount(&live_files,d);}
static void live_open(void){unsigned out[ADE_FILES_CAP],n=live_matches(out);if(file_offset>=n)return;if(ade_files_open(&live_files,out[file_offset])){file_preview_scroll=0;if(!live_files.preview_open){file_offset=0;ade_agent_reset(&file_query);}}}
static void live_back(void){if(ade_files_back(&live_files)){file_offset=0;ade_agent_reset(&file_query);}else if(!live_files.depth&&!live_files.preview_open)files_reset();}
static void live_preview_text(const UefiBoot*h,unsigned x,unsigned y,unsigned w,unsigned bottom,const char*s){
 unsigned row=0;char line[128];
 while(*s){
  unsigned n=ade_text_fit(s,w,sizeof line-1);if(!n)break;
  unsigned i=0;while(i<n&&s[i]!='\n'){line[i]=s[i];i++;}
  line[i]=0;
  if(row>=file_preview_scroll&&y+21<bottom){title(h,x,y,line);y+=23;}
  s+=i;if(*s=='\n')s++;row++;
 }
 file_preview_lines=row;
}
static void live_draw(const UefiBoot*h,unsigned left,unsigned area,unsigned ht){
 title(h,left+18,78,"Tài liệu cục bộ");title_clipped(h,left+18,108,area-36,"Ổ ATA thử nghiệm / DOCS - chỉ đọc");
 panel(h,left+18,140,area-36,ht-146,ADE_BORDER,ADE_PANEL);
 char buf[180],*p;title(h,left+32,150,"DOCS/");title_clipped(h,left+88,150,area-120,live_files.path);
 if(live_files.preview_open){
  p=ui_add(buf,"Byte ");p=ui_num(p,live_files.preview_bytes?live_files.preview_start+1:0);p=ui_add(p,"-");p=ui_num(p,live_files.preview_start+live_files.preview_bytes);p=ui_add(p," / ");ui_num(p,live_files.preview_total);title_clipped(h,left+32,178,area-64,buf);
  /* Render only supported UTF-8 scalars; never treat a document as commands. */
  char clean[ADE_FILES_PREVIEW_CAP+4];unsigned used=0;const char *s=live_files.preview;
  while(*s){const char *q=s;unsigned c=ade_text_next(&s);if(c=='\n'||(c>=32&&c<=126)||(c>=0xa0&&c<=0x24f)||(c>=0x1e00&&c<=0x1eff)){while(q<s&&used<sizeof clean-1)clean[used++]=*q++;}else if(used<sizeof clean-1)clean[used++]='?';}clean[used]=0;
  live_preview_text(h,left+32,212,area-64,ht-136,clean);
  const char *controls[]={"< P","N >","Up","Down"};for(unsigned i=0;i<4;i++){unsigned xx=left+32+i*62;panel(h,xx,ht-126,54,26,ADE_BORDER,ADE_ELEVATED);title(h,xx+8,ht-123,controls[i]);}
 }else{
  rounded(h,left+32,174,area-64,36,ADE_RADIUS_CONTROL,ADE_ELEVATED);title_clipped(h,left+44,181,area-88,file_query.length?file_query.input:"/ : tìm tên tài liệu");
  unsigned out[ADE_FILES_CAP],n=live_matches(out);if(file_offset>=n)file_offset=n?n-1:0;
  unsigned row=220;for(unsigned i=file_offset;i<n&&row+32<ht-100;i++,row+=36){const FatEntry *e=&live_files.entries[out[i]];panel(h,left+32,row,area-64,32,i==file_offset?ADE_PRIMARY:ADE_BORDER,ADE_ELEVATED);title_clipped(h,left+44,row+5,area-170,e->name);p=ui_add(buf,e->directory?"DIR":"");if(!e->directory){p=ui_num(p,e->bytes);ui_add(p," B");}title_clipped(h,left+area-112,row+5,76,buf);}
  if(!n)title_clipped(h,left+32,224,area-64,live_files.scope?"Không có kết quả":"Không tìm thấy ổ dữ liệu DOCS");
 }
 const char *status=live_files.status==ADE_FILES_IO?"Lỗi đọc ổ dữ liệu":live_files.status==ADE_FILES_UNSUPPORTED?"Không hỗ trợ tập tin hoặc ổ dữ liệu":live_files.status==ADE_FILES_TRUNCATED?"Danh sách giới hạn 64 mục":"Chỉ đọc - không gửi dữ liệu ra ngoài";
 title_clipped(h,left+32,ht-90,area-64,status);title_clipped(h,left+32,ht-66,area-64,live_files.preview_open?"P/N: trang | Up/Down: cuộn | Esc: về":"Enter: mở | Up/Down: chọn | Backspace: về | U: USB");
}
static void files_page(const UefiBoot*h,unsigned left,unsigned area,unsigned ht){
 if(file_write){ws_draw(h,left,area,ht);return;}
 if(file_live){live_draw(h,left,area,ht);return;}
 unsigned topy=78;title(h,left+18,topy,"Tập tin");
 title_clipped(h,left+18,topy+30,area-36,"USB boot - danh mục chỉ đọc lúc khởi động");
 panel(h,left+18,topy+62,area-36,ht-146,ADE_BORDER,ADE_PANEL);
 rounded(h,left+32,topy+76,area-64,36,ADE_RADIUS_CONTROL,ADE_ELEVATED);
 title_clipped(h,left+44,topy+83,area-88,file_query.length?file_query.input:file_search?"Nhập tên tập tin":"Nhấn / để tìm theo tên");
 char buf[96],*p=ui_add(buf,"Mục: ");unsigned n=catalog_count(h),matches=0;
 for(unsigned i=0;i<n;i++)if(catalog_matches(&h->catalog[i],file_query.input))matches++;
 p=ui_num(p,matches);p=ui_add(p," / ");ui_num(p,n);
 title(h,left+38,topy+122,buf);
 unsigned row=topy+154,shown=0,skip=0;
 for(unsigned i=0;i<n&&row+36<ht-94;i++){
  const UefiCatalogEntry *e=&h->catalog[i];if(!catalog_matches(e,file_query.input))continue;
  if(skip++<file_offset)continue;
  char name[UEFI_NAME_CAP];unsigned k=0;while(k+1<sizeof name&&e->name[k]){name[k]=e->name[k];k++;}name[k]=0;
  panel(h,left+32,row,area-64,34,ADE_BORDER,ADE_ELEVATED);
  title_clipped(h,left+44,row+6,area>250?area-220:area-88,name);
  if(area>250){p=ui_add(buf,e->directory?"DIR":"");if(!e->directory){p=ui_num(p,e->bytes);ui_add(p," B");}title_clipped(h,left+area-162,row+6,118,buf);}
  row+=40;shown++;
 }
 if(!shown)title_clipped(h,left+38,row,area-76,n?"Không tìm thấy":"Danh mục chưa khả dụng");
 title_clipped(h,left+38,ht-90,area-76,h->catalog_version!=UEFI_CATALOG_VERSION?"Firmware catalog unavailable":h->catalog_state==UEFI_CATALOG_COMPLETE?"Snapshot đầy đủ - không cập nhật trực tiếp":"Snapshot giới hạn - có thể thiếu mục");
 title_clipped(h,left+38,ht-66,area-76,file_search?(file_telex?"Tab: EN | Enter: xong | Esc: thoát tìm":"Tab: Telex | Enter: xong | Esc: thoát tìm"):"D: ổ FAT | W: ổ cá nhân ghi được | / : tìm");
}
static void stroke(const UefiBoot*h,int x0,int y0,int x1,int y1,unsigned width,uint32_t color){
 int dx=x1>x0?x1-x0:x0-x1, sx=x0<x1?1:-1, dy=-(y1>y0?y1-y0:y0-y1), sy=y0<y1?1:-1, err=dx+dy;
 for(;;){if(x0>=0&&y0>=0)rounded(h,(unsigned)x0,(unsigned)y0,width,width,width/2,color);if(x0==x1&&y0==y1)break;int e=2*err;if(e>=dy){err+=dy;x0+=sx;}if(e<=dx){err+=dx;y0+=sy;}}
}
static void icon(const UefiBoot*h,unsigned id,unsigned px,unsigned py,uint32_t color){
 int x=(int)px,y=(int)py;
 if(id==0){stroke(h,x,y+12,x+14,y,3,color);stroke(h,x+14,y,x+28,y+12,3,color);stroke(h,x+5,y+11,x+5,y+26,3,color);stroke(h,x+5,y+26,x+23,y+26,3,color);stroke(h,x+23,y+26,x+23,y+11,3,color);}
 else if(id==1){rounded(h,px,py,30,23,6,color);rounded(h,px+3,py+3,24,17,4,0x17264b);for(unsigned i=0;i<3;i++)rounded(h,px+7+i*7,py+9,4,4,2,color);stroke(h,x+7,y+21,x+5,y+28,3,color);stroke(h,x+5,y+28,x+13,y+22,3,color);}
 else if(id==2){for(int i=0;i<3;i++){int yy=y+i*8;stroke(h,x+2,yy+5,x+15,yy,3,color);stroke(h,x+15,yy,x+28,yy+5,3,color);stroke(h,x+28,yy+5,x+15,yy+11,3,color);stroke(h,x+15,yy+11,x+2,yy+5,3,color);}}
 else if(id==3){stroke(h,x+2,y+8,x+9,y+3,3,color);stroke(h,x+9,y+3,x+20,y+3,3,color);stroke(h,x+20,y+3,x+27,y+8,3,color);stroke(h,x+7,y+15,x+14,y+11,3,color);stroke(h,x+14,y+11,x+22,y+15,3,color);rounded(h,px+12,py+22,6,6,3,color);}
 else if(id==4){ /* settings */
  rounded(h,px+3,py+3,24,24,8,color);rounded(h,px+6,py+6,18,18,6,0x253b7e);rounded(h,px+11,py+11,8,8,4,color);
  stroke(h,x+15,y,x+15,y+5,3,color);stroke(h,x+15,y+25,x+15,y+30,3,color);stroke(h,x,y+15,x+5,y+15,3,color);stroke(h,x+25,y+15,x+30,y+15,3,color);
 }
 else if(id==5){ /* terminal */
  rounded(h,px+1,py+2,28,25,5,color);rounded(h,px+4,py+5,22,19,3,0x1a285b);
  stroke(h,x+7,y+10,x+11,y+14,2,color);stroke(h,x+11,y+14,x+7,y+18,2,color);stroke(h,x+14,y+20,x+21,y+20,2,color);
 }
 else if(id==6){ /* code */
  stroke(h,x+10,y+5,x+3,y+14,3,color);stroke(h,x+3,y+14,x+10,y+23,3,color);stroke(h,x+20,y+5,x+27,y+14,3,color);stroke(h,x+27,y+14,x+20,y+23,3,color);stroke(h,x+17,y+3,x+13,y+25,2,color);
 }
 else if(id==7){ /* information */
  rounded(h,px+2,py+2,26,26,13,color);rounded(h,px+5,py+5,20,20,10,0x253b7e);rounded(h,px+13,py+8,4,4,2,color);rect(h,px+13,py+14,4,9,color);
 }
 else if(id==9){ /* files */
  rounded(h,px+1,py+6,28,21,4,color);rounded(h,px+4,py+10,22,13,2,ADE_PANEL);rect(h,px+3,py+3,12,5,color);
 }
 else if(id==8){ /* application grid */
  for(unsigned row=0;row<3;row++)for(unsigned col=0;col<3;col++)rounded(h,px+3+col*9,py+3+row*9,6,6,2,color);
 }
}
/* Individual vector icon tiles, rendered by the software framebuffer. */
static void app_tile(const UefiBoot*h,unsigned x,unsigned y,unsigned id,unsigned selected){
 static const uint32_t base[]={0x495ee6,0x8b43d6,0x2478d5,0x079da8,0x6a56c7,0x205b9c,0x604ed0,0x4266a2,0x5b4ddd,0x3568a3};
 uint32_t c=base[id<10?id:0];panel(h,x,y,44,42,selected?0xa9bfff:0x607bd0,c);
 rect(h,x+8,y+3,28,1,0xb3c5ff);icon(h,id,x+7,y+7,0xe4edff);
}
static void logo(const UefiBoot*h,unsigned px,unsigned py){stroke(h,px,py+30,px+16,py,5,0x47d4f8);stroke(h,px+16,py,px+32,py+30,5,0x678bff);stroke(h,px+32,py+30,px+16,py+22,5,0xc879f6);stroke(h,px+16,py+22,px,py+30,5,0xa67cff);}
static void wrapped(const UefiBoot*h,unsigned x,unsigned y,unsigned maxw,unsigned maxy,const char*text){
 char line[128];
 while(*text&&y+21<maxy){
  if(*text=='\n'){text++;y+=23;continue;}
  unsigned n=ade_text_fit(text,maxw,sizeof line-1);
  if(!n)break;
  unsigned i=0;while(i<n&&text[i]!='\n'){line[i]=text[i];i++;}
  line[i]=0;title(h,x,y,line);text+=i;if(*text=='\n')text++;y+=23;
 }
}
static char *ui_add(char *p,const char *s){while(*s)*p++=*s++;*p=0;return p;}
static char *ui_num(char *p,uint64_t v){char b[24];unsigned n=0;do{b[n++]=(char)('0'+v%10);v/=10;}while(v&&n<sizeof b);while(n)*p++=b[--n];*p=0;return p;}
static void progress(const UefiBoot*h,unsigned x,unsigned y,unsigned w,uint64_t used,uint64_t total,uint32_t color){
 rounded(h,x,y,w,8,4,ADE_BORDER);unsigned n=ade_progress_width(w,used,total);if(n)rounded(h,x,y,n,8,4,color);
}
static void ip_line(const UefiBoot*h,unsigned x,unsigned y,const char*label,const unsigned char ip[4]){
 char buf[64],*p=ui_add(buf,label);for(unsigned i=0;i<4;i++){if(i)p=ui_add(p,".");p=ui_num(p,ip[i]);}title(h,x,y,buf);
}
static void network_page(const UefiBoot*h,unsigned left,unsigned area,unsigned ht){
 unsigned gap=14, col=(area-gap)/2, right=left+col+gap;const char*tabs[]={"Wi-Fi","Ethernet","Diagnostics","Advanced"};
 icon(h,3,left+8,82,0x23dfdb);text_scaled(h,left+52,72,"Network",2);title(h,left+52,112,"Connections and diagnostics");
 panel(h,left,145,area,47,0x304d87,0x0b1933);
 for(unsigned i=0;i<4;i++){unsigned x=left+5+i*(area-10)/4,width=(area-10)/4;if(i==network_tab)panel(h,x,149,width-4,38,0x8060ec,0x243d78);title(h,x+12,157,tabs[i]);}
 panel(h,left,208,col,262,0x345e9c,0x0a1832);title(h,left+15,225,"Wi-Fi networks");rect(h,left+1,253,col-2,1,0x29476f);
 icon(h,3,left+18,276,0x6d80b1);title(h,left+60,276,"Wi-Fi scanning unavailable");title(h,left+60,300,"No supported driver installed");
 uint16_t vendor=0,device=0;WifiDevice wifi;int present=pci_wireless_candidate(&vendor,&device);wifi_discover(&wifi,present,vendor,device,0,0);
 if(present){char info[]="PCI ID: 0000:0000";const char*d="0123456789ABCDEF";for(unsigned i=0;i<4;i++){info[8+i]=d[(vendor>>(12-4*i))&15];info[13+i]=d[(device>>(12-4*i))&15];}title(h,left+20,344,info);if(wifi.identity)title(h,left+20,370,wifi.identity->family);}
 else title(h,left+20,344,"No PCI network-other device detected");
 {const char*details[]={"Wi-Fi driver: unavailable","Ethernet details shown on right","Run DNS test below","Advanced settings unavailable"};title(h,left+20,420,details[network_tab]);}
 panel(h,right,208,col,262,0x345e9c,0x0a1832);title(h,right+15,225,"Current connection");rect(h,right+1,253,col-2,1,0x29476f);
 title(h,right+18,272,network_ready?"Ethernet adapter available":"Ethernet adapter unavailable");
 if(network_ready){ip_line(h,right+18,309,"IPv4: ",net_ip);ip_line(h,right+18,338,"Gateway: ",net_gateway);ip_line(h,right+18,367,"DNS: ",net_dns);title(h,right+18,396,net_dhcp_ready()?"DHCP: lease obtained":"DHCP: no lease; defaults shown");}
 else title(h,right+18,309,"No network configuration available");
 if(ht>650){unsigned bottom=ht-510;if(bottom>190)bottom=190;
  panel(h,left,486,col,bottom,0x345e9c,0x0a1832);title(h,left+15,502,"Ethernet");rect(h,left+1,530,col-2,1,0x29476f);title(h,left+20,547,network_ready?"RTL8139: initialized":"RTL8139: unavailable");title(h,left+20,575,"Adapter status is not Internet proof");
  panel(h,right,486,col,bottom,0x584e9e,0x0d1936);title(h,right+15,502,"Diagnostics");rect(h,right+1,530,col-2,1,0x29476f);
  title(h,right+20,544,"DNS lookup: huggingface.co");if(dns_state==2)ip_line(h,right+20,571,"Result: ",dns_result);else title(h,right+20,571,dns_state==1?"Lookup failed":"Not tested");
  panel(h,right+20,606,170,35,0x735ad8,0x253c78);title(h,right+32,612,"Run DNS test (D)");
 }
}
static void network_dns_test(void){unsigned char out[4];dns_state=1;if(network_ready&&net_resolve("huggingface.co",out)){for(unsigned i=0;i<4;i++)dns_result[i]=out[i];dns_state=2;}}
static void chat_clear(void){chat_len=0;chat_prompt[0]=chat_last[0]=chat_answer[0]=0;chat_has_usage=0;}
static void chat_page(const UefiBoot*h,unsigned left,unsigned area,unsigned ht){
 unsigned sidebar=160, gap=10, stats=190, mainx=left+sidebar+gap, mainw=area-sidebar-stats-2*gap, statx=mainx+mainw+gap;char buf[80],*p;
 icon(h,1,left+8,82,0xa974ff);text_scaled(h,left+52,72,"AI Chat",2);title(h,left+52,112,"Local AI - no cloud fallback");
 panel(h,left,145,sidebar,ht-190,0x304d87,0x0a1730);title(h,left+12,160,"Conversation");rect(h,left+1,188,sidebar-2,1,0x29476f);
 panel(h,left+9,203,sidebar-18,42,0x6c5dd4,0x243568);title(h,left+20,214,"Current session");
 title(h,left+12,270,"Single prompt");title(h,left+12,295,"No saved history");
 panel(h,left+9,ht-100,sidebar-18,36,0x6559ba,0x1b2951);title(h,left+20,ht-94,"New chat");
 panel(h,mainx,145,mainw,ht-190,0x315d9a,0x09152c);title(h,mainx+15,159,rest_qwen_context()?rest_model_name():"No model loaded");
 if(rest_qwen_context()){p=ui_add(buf,"Context: ");ui_num(p,rest_qwen_context());title(h,mainx+mainw-145,159,buf);}rect(h,mainx+1,188,mainw-2,1,0x29476f);
 if(chat_last[0]){panel(h,mainx+14,205,mainw-28,65,0x315a9b,0x15356b);title(h,mainx+26,211,"You");wrapped(h,mainx+26,235,mainw-52,270,chat_last);}
 if(chat_answer[0]){title(h,mainx+22,288,"AICore");wrapped(h,mainx+22,316,mainw-44,ht-160,chat_answer);}
 if(!chat_last[0]){title(h,mainx+22,220,rest_chat_ready()?"Type a message below":"No compatible model loaded");title(h,mainx+22,247,rest_chat_ready()?"Enter to send":"Add a GGUF model to the USB image");}
 panel(h,mainx+12,ht-105,mainw-84,42,0x7569c2,0x182342);title(h,mainx+23,ht-94,chat_len?chat_prompt:"Type a message...");
 panel(h,mainx+mainw-65,ht-105,53,42,0x2299e9,0x174a8c);title(h,mainx+mainw-56,ht-94,chat_busy?"Stop":"Send");
 panel(h,statx,145,stats,154,0x315d9a,0x09152c);title(h,statx+12,160,"Assistant status");title(h,statx+12,194,chat_busy?"Generating (Esc to stop)":rest_chat_ready()?"Ready":"Unavailable");title(h,statx+12,220,rest_qwen_context()?rest_model_format():"No model");
 panel(h,statx,313,stats,142,0x594aa0,0x101936);title(h,statx+12,327,"Last request");if(chat_has_usage){p=ui_add(buf,"Input tokens: ");ui_num(p,chat_input_tokens);title(h,statx+12,360,buf);p=ui_add(buf,"Output tokens: ");ui_num(p,chat_output_tokens);title(h,statx+12,387,buf);}else title(h,statx+12,363,"No completed request");
 panel(h,statx,469,stats,118,0x315d9a,0x09152c);title(h,statx+12,485,"Generation speed");title(h,statx+12,518,"Unavailable");
}
/* Developer reference reflects the built-in native TCP implementation. */
static void api_page(const UefiBoot*h,unsigned left,unsigned area,unsigned ht){
 unsigned rightw=220,gap=12,mainw=area-rightw-gap,rx=left+mainw+gap;char buf[80],*p;
 const char*tabs[]={"Overview","Endpoints","Examples","Security"};
 icon(h,1,left+8,82,0x9b7cff);text_scaled(h,left+52,72,"AI API",2);title(h,left+52,112,"Native API reference and integration");
 panel(h,left,145,mainw,47,0x304d87,0x0b1933);
 for(unsigned i=0;i<4;i++){unsigned x=left+5+i*(mainw-10)/4,w=(mainw-10)/4;if(i==api_tab)panel(h,x,149,w-4,38,0x8265ef,0x243c76);title(h,x+8,157,tabs[i]);}
 panel(h,left,208,mainw,ht>253?ht-253:1,0x345e9c,0x0a1832);
 if(api_tab==0){
  title(h,left+16,225,"Quick start");rect(h,left+1,253,mainw-2,1,0x29476f);
  title(h,left+20,273,"1. Enable experimental network in the boot image");
  title_clipped(h,left+20,302,mainw-40,"2. Console: httpdev enable (isolated test LAN only)");
  if(network_ready){ip_line(h,left+20,335,"Guest IPv4: ",net_ip);title(h,left+20,363,"HTTP port: 8080");}
  else {title(h,left+20,335,"Guest network is disabled or unavailable");title(h,left+20,363,"Build an image with --network to enable it");}
  title(h,left+20,407,"3. POST /v1/chat/completions");title(h,left+20,436,"GGUF model ID: aicore-gguf");
  title(h,left+20,476,"Guest localhost is not the host localhost.");title(h,left+20,502,"QEMU host access needs explicit port forwarding.");
 }else if(api_tab==1){
  title(h,left+16,225,"Available endpoints");rect(h,left+1,253,mainw-2,1,0x29476f);
  title(h,left+20,274,"GET   /health                 Kernel and chat status");
  title(h,left+20,308,"GET   /v1/models              Available model IDs");
  title(h,left+20,342,"GET   /system/model           Active model details");
  title(h,left+20,376,"POST  /v1/chat/completions    Chat and SSE");
  title(h,left+20,410,"POST  /v1/token-completions   Token inference");
  title(h,left+20,460,"Embeddings, audio and images: unavailable");
 }else if(api_tab==2){
  title(h,left+16,225,"Example: GGUF chat completion");rect(h,left+1,253,mainw-2,1,0x29476f);
  title(h,left+20,275,"POST http://GUEST_IP:8080/v1/chat/completions");
  title(h,left+20,305,"Content-Type: application/json");
  title(h,left+20,345,"{ ");title(h,left+36,371,"\"model\": \"aicore-gguf\",");
  title(h,left+36,397,"\"messages\": [{\"role\": \"user\",");
  title(h,left+52,423,"\"content\": \"Hello\"}],");title(h,left+36,449,"\"max_tokens\": 8");title(h,left+20,475,"}");
  title(h,left+20,517,"For streaming add: \"stream\": true");
 }else{
  title(h,left+16,225,"Network safety");rect(h,left+1,253,mainw-2,1,0x29476f);
  title(h,left+20,275,"No authentication or API key is implemented.");
  title(h,left+20,309,"No rate limiting is implemented.");
  title_clipped(h,left+20,343,mainw-40,"UEFI default: deny. Dev console opt-in only.");
  title(h,left+20,383,"HTTPS, SDKs and webhooks are unavailable.");
  title(h,left+20,425,"Requests run synchronously on the kernel.");
 }
 panel(h,rx,145,rightw,140,0x7657bd,0x111d3b);title(h,rx+12,161,"Active model");title(h,rx+12,194,rest_qwen_context()?rest_model_name():"No model loaded");title(h,rx+12,223,rest_chat_ready()?"Chat ready":"Chat unavailable");
 panel(h,rx,299,rightw,145,0x315d9a,0x09152c);title(h,rx+12,315,"API status");title(h,rx+12,347,network_ready?(rest_network_enabled()?"Dev HTTP enabled":"HTTP blocked"):"HTTP unavailable");title(h,rx+12,375,network_ready?"Port 8080":"Network disabled");title(h,rx+12,404,"Authentication: none");
 panel(h,rx,458,rightw,145,0x584e9e,0x0d1936);title(h,rx+12,474,"Current context");p=ui_add(buf,"Context: ");ui_num(p,rest_qwen_context());title(h,rx+12,508,buf);title(h,rx+12,540,"Usage metrics: unavailable");title(h,rx+12,568,"Tab / 1-4: section");
}
static void model_page(const UefiBoot*h,unsigned left,unsigned area,unsigned ht){
 unsigned rightw=260,gap=12,mainw=area-rightw-gap,rx=left+mainw+gap;char buf[80],*p;
 const char*tabs[]={"Library","Active","Import","Settings"};int active=rest_qwen_context()!=0,source=rest_model_source_available();
 logo(h,left+10,80);text_scaled(h,left+60,74,"Model Manager",2);title(h,left+62,115,"Local model management");
 panel(h,left,145,mainw,47,0x304d87,0x0b1933);
 for(unsigned i=0;i<4;i++){unsigned x=left+5+i*(mainw-10)/4,width=(mainw-10)/4;if(i==model_tab)panel(h,x,149,width-4,38,0x8060ec,0x243d78);title(h,x+12,157,tabs[i]);}
 panel(h,left,208,mainw,ht-253,0x345e9c,0x0a1832);title(h,left+16,224,"Model library");rect(h,left+1,253,mainw-2,1,0x29476f);
 if(source||active){panel(h,left+14,270,mainw-28,175,0x5b63cf,0x142346);icon(h,2,left+29,287,0x89a7ff);title(h,left+72,285,active?rest_model_name():"GGUF source detected");
  if(active){p=ui_add(buf,"Architecture: ");ui_add(p,rest_model_arch());title(h,left+72,315,buf);p=ui_add(buf,"Format: ");ui_add(p,rest_model_format());title(h,left+72,341,buf);p=ui_add(buf,"Context: ");ui_num(p,rest_qwen_context());title(h,left+72,367,buf);}else title(h,left+72,320,"Ready to attempt reload");
  if(source){p=ui_add(buf,"Source bytes: ");ui_num(p,rest_model_source_bytes());title(h,left+72,393,buf);}
  panel(h,left+mainw-150,390,120,38,active?0x9362e0:0x16c8ad,active?0x472d72:0x0b5b56);title(h,left+mainw-138,397,active?"Unload (U)":"Load (L)");
 }else {title(h,left+20,286,"No model source found");title(h,left+20,315,"Add MODEL.GUF when building the USB image");}
 {const char*details[]={"One model source is available at a time","Active model details appear on the right","Native download and import unavailable","Model settings unavailable"};title(h,left+20,480,details[model_tab]);}
 if(model_action){const char*m=model_action==1?"Model loaded":model_action==2?"Model unloaded":model_action==3?"Load failed or source unavailable":"Unload failed or unavailable";title(h,left+20,515,m);}
 panel(h,rx,145,rightw,ht-190,0x5a4b9e,0x101936);title(h,rx+14,162,"Model details");rect(h,rx+1,192,rightw-2,1,0x354a72);
 if(active){p=ui_add(buf,"Architecture: ");ui_add(p,rest_model_arch());title(h,rx+14,213,buf);p=ui_add(buf,"Format: ");ui_add(p,rest_model_format());title(h,rx+14,245,buf);p=ui_add(buf,"Context: ");ui_num(p,rest_qwen_context());title(h,rx+14,277,buf);title(h,rx+14,309,rest_chat_ready()?"Chat: ready":"Chat: unavailable");}
 else title(h,rx+14,214,"No model active");
 title(h,rx+14,350,active?rest_model_name():"Name: unavailable");title(h,rx+14,380,"Quantization: unavailable");title(h,rx+14,410,"Speed: unavailable");
 if(source){p=ui_add(buf,"Source bytes: ");ui_num(p,rest_model_source_bytes());title(h,rx+14,451,buf);}
 title(h,rx+14,ht-105,"L: load    U: unload");
}
static void model_command(int load){int ok=load?rest_model_reload():rest_model_unload();model_action=ok?(load?1:2):(load?3:4);}
static void settings_page(const UefiBoot*h,unsigned left,unsigned area,unsigned ht){
 unsigned mainw=(area*55)/100,gap=12,rx=left+mainw+gap,rw=area-mainw-gap;const char*tabs[]={"Display","Input","Storage","System","AI Privacy"};char buf[80],*p;PmmStats m=rest_memory_stats();
 logo(h,left+8,80);text_scaled(h,left+58,74,"System Settings",2);title(h,left+60,115,"View system status and appearance");
 panel(h,left,145,area,52,0x304d87,0x0b1933);for(unsigned i=0;i<5;i++){unsigned xx=left+5+i*(area-10)/5,ww=(area-10)/5;if(settings_tab==i)panel(h,xx,150,ww-4,42,0x8060ec,0x243d78);title(h,xx+12,161,tabs[i]);}
 panel(h,left,212,mainw,ht-257,0x345e9c,0x0a1832);title(h,left+16,230,tabs[settings_tab]);rect(h,left+1,258,mainw-2,1,0x29476f);
 if(settings_tab==0){title(h,left+18,276,"Appearance");panel(h,left+18,309,mainw-36,80,0x6c5dd4,0x172b54);title(h,left+31,326,dim_background?"Wallpaper: Dim":"Wallpaper: Standard");title(h,left+31,351,"Click below or press B to change");panel(h,left+18,405,190,38,0x7464d2,0x253c78);title(h,left+30,412,"Toggle wallpaper (B)");p=ui_add(buf,"Resolution: ");p=ui_num(p,h->width);p=ui_add(p," x ");ui_num(p,h->height);title(h,left+18,470,buf);title(h,left+18,502,"GOP mode set by firmware");title(h,left+18,532,"Brightness / refresh: unavailable");}
 else if(settings_tab==1){HardwareInfo hw=hardware_info();title(h,left+18,280,"PS/2 keyboard and mouse");title(h,left+18,310,hw.usb_xhci_controllers?"xHCI controller detected":"No xHCI controller detected");title(h,left+18,340,"USB HID driver: unavailable");}
 else if(settings_tab==2){title(h,left+18,280,storage_bytes()?"Storage device detected":"Storage capacity unavailable");title(h,left+18,310,"Writable model store: unavailable");}
 else if(settings_tab==3){title(h,left+18,280,system_ok?"Boot selftests passed":"Boot selftests failed");title(h,left+18,310,"System update: unavailable");}
 else {
  title(h,left+18,276,"Local AI / Cloud locked");
  const char *labels[]={"F  Open Files","D  Diagnostics","S  Settings / Models","W  Wallpaper","C  Local chat"};
  for(unsigned i=0;i<5;i++){
   unsigned y=310+i*36,scope=1u<<i;
   panel(h,left+18,y,mainw-36,30,ADE_BORDER,ADE_ELEVATED);
   title_clipped(h,left+28,y+4,mainw-120,labels[i]);
   title(h,left+mainw-92,y+4,user_broker.allowed&scope?"Allow":"Deny");
  }
  title_clipped(h,left+18,496,mainw-36,rest_network_enabled()?"Inbound HTTP: dev mode (unsafe LAN)":"Inbound HTTP: blocked");
  AdeAudit audit;if(ade_broker_recent(&user_broker,0,&audit))title_clipped(h,left+18,524,mainw-36,ade_broker_status(audit.status));
  else title(h,left+18,524,"No agent audit events");
 }
 panel(h,rx,212,rw,198,0x345e9c,0x0a1832);title(h,rx+15,229,"System information");title(h,rx+15,267,"AICore OS v1.1");title(h,rx+15,296,"x86_64 / UEFI");p=ui_add(buf,"Framebuffer: ");p=ui_num(p,h->width);p=ui_add(p," x ");ui_num(p,h->height);title(h,rx+15,325,buf);title(h,rx+15,354,system_ok?"Selftests: pass":"Selftests: fail");
 panel(h,rx,425,rw,ht>470?ht-470:1,0x584e9e,0x0d1936);title(h,rx+15,442,"System resources");p=ui_add(buf,"Managed RAM: ");p=ui_num(p,m.usable/1048576);ui_add(p," MiB");title(h,rx+15,479,buf);p=ui_add(buf,"Free RAM: ");p=ui_num(p,m.free/1048576);ui_add(p," MiB");title(h,rx+15,508,buf);title(h,rx+15,540,"CPU usage: unavailable");title(h,rx+15,570,"Storage usage: unavailable");
}
static void about_page(const UefiBoot*h,unsigned left,unsigned area,unsigned ht){
 unsigned mainw=(area*58)/100,gap=12,rx=left+mainw+gap,rw=area-mainw-gap;char buf[80],*p;PmmStats m=rest_memory_stats();
 logo(h,left+10,80);text_scaled(h,left+60,74,"About AICore OS",2);title(h,left+62,115,"Native AI operating system - development preview");
 panel(h,left,145,mainw,145,0x7657bd,0x111d3b);title(h,left+18,162,"AICore OS v1.1 development");title(h,left+18,193,"A freestanding operating system for local AI");title(h,left+18,219,"Kernel, inference and networking run in the guest");title(h,left+18,245,"No Linux guest or external inference runtime");
 panel(h,left,305,mainw,ht-350,0x345e9c,0x0a1832);title(h,left+18,322,"Architecture and features");rect(h,left+1,350,mainw-2,1,0x29476f);
 title(h,left+18,370,"AI Chat: native model inference");title(h,left+18,400,"Model Manager: one GGUF source");title(h,left+18,430,"Network: RTL8139 Ethernet preview");title(h,left+18,460,"Display: UEFI GOP framebuffer");title(h,left+18,490,"Input: PS/2 keyboard and mouse");title(h,left+18,520,"Wi-Fi / USB HID: not implemented");
 panel(h,rx,145,rw,190,0x345e9c,0x0a1832);title(h,rx+15,162,"System overview");title(h,rx+15,198,system_ok?"Boot selftests: pass":"Boot selftests: fail");p=ui_add(buf,"Managed RAM: ");p=ui_num(p,m.usable/1048576);ui_add(p," MiB");title(h,rx+15,229,buf);p=ui_add(buf,"Free RAM: ");p=ui_num(p,m.free/1048576);ui_add(p," MiB");title(h,rx+15,260,buf);title(h,rx+15,291,network_ready?"Ethernet: initialized":"Ethernet: unavailable");
 panel(h,rx,350,rw,ht-395,0x584e9e,0x0d1936);title(h,rx+15,367,"Platform details");title(h,rx+15,404,"Architecture: x86_64");title(h,rx+15,435,"Boot: UEFI native");title(h,rx+15,466,"Kernel: freestanding");title(h,rx+15,497,"Model: GGUF / AQW subsets");title(h,rx+15,528,"Build metadata: unavailable");title(h,rx+15,559,"License: not specified in repository");
}
/* CMOS RTC is sampled twice around update-in-progress; never invent a time. */
static unsigned char cmos(unsigned char reg){unsigned char v;__asm__ volatile("outb %0,$0x70"::"a"(reg):"memory");__asm__ volatile("inb $0x71,%0":"=a"(v));return v;}
static unsigned bcd(unsigned v){return (v&15)+10*(v>>4);}
static int rtc_time(unsigned *hour,unsigned *minute,unsigned *second){
 for(unsigned attempt=0;attempt<4;attempt++){
  if(cmos(0x0a)&0x80)continue;
  unsigned s=cmos(0),m=cmos(2),h=cmos(4),mode=cmos(0x0b),s2=cmos(0);
  if((cmos(0x0a)&0x80)||s!=s2)continue;
  unsigned pm=h&0x80;h&=0x7f;if(!(mode&4)){s=bcd(s);m=bcd(m);h=bcd(h);}
  if(!(mode&2)){if(h<1||h>12)continue;h=(h%12)+(pm?12:0);}
  if(h>23||m>59||s>59)continue;
  *hour=h;*minute=m;*second=s;return 1;
 }return 0;
}
static int qemu_power_supported(void){
 unsigned a,b,c,d;__asm__ volatile("cpuid":"=a"(a),"=b"(b),"=c"(c),"=d"(d):"a"(1),"c"(0));
 if(!(c&(1u<<31)))return 0;
 __asm__ volatile("cpuid":"=a"(a),"=b"(b),"=c"(c),"=d"(d):"a"(0x40000000),"c"(0));
 return b==0x54474354&&c==0x43544743&&d==0x47435447; /* TCGTCGTCGTCG */
}
static unsigned power_confirm;
static void status_draw(const UefiBoot*h){
 unsigned w=h->width;if(w<900)return;char buf[80],*p;PmmStats mem=rest_memory_stats();
 if(desktop&&screen==0){rect(h,w-214,4,210,46,ADE_SURFACE);}
 else {rect(h,w-670,4,666,46,0x071226);
 title(h,w-660,16,network_ready?(net_dhcp_ready()?"LAN connected":"LAN no DHCP"):"LAN offline");
 title(h,w-508,16,"CPU: --");
 p=ui_add(buf,"RAM PMM ");p=ui_num(p,mem.usable>=mem.free?(mem.usable-mem.free)/1048576:0);p=ui_add(p,"/");p=ui_num(p,mem.usable/1048576);ui_add(p," MiB");title(h,w-405,16,buf);}
 unsigned hr,min,sec;if(rtc_time(&hr,&min,&sec)){char clock[]={ 'R','T','C',' ','0'+hr/10,'0'+hr%10,':','0'+min/10,'0'+min%10,':','0'+sec/10,'0'+sec%10,0};title(h,w-205,16,clock);}else title(h,w-205,16,"Clock --:--");
 panel(h,w-90,7,82,37,qemu_power_supported()?0x805ee0:0x405073,0x172a4a);
 title(h,w-81,16,power_confirm?"Confirm?":qemu_power_supported()?"Power":"No power");
}
void gop_status_poll(void){
 const UefiBoot*h=uefi_boot;static uint64_t last;unsigned lo,hi;
 if((!desktop&&!terminal_mode)||!valid(h)||h->width<900)return;
 __asm__ volatile("rdtsc":"=a"(lo),"=d"(hi));uint64_t now=((uint64_t)hi<<32)|lo;
 if(last&&now-last<250000000ULL)return;
 last=now;
 static unsigned previous_sec=99,previous_min=99,previous_hour=99,previous_net=99,previous_confirm=99;
 static uint64_t previous_free=~(uint64_t)0,previous_usable=~(uint64_t)0;
 unsigned hr=99,min=99,sec=99;rtc_time(&hr,&min,&sec);PmmStats mem=rest_memory_stats();
 unsigned net=network_ready?(net_dhcp_ready()?2:1):0;
 if(sec==previous_sec&&min==previous_min&&hr==previous_hour&&net==previous_net&&power_confirm==previous_confirm&&mem.free==previous_free&&mem.usable==previous_usable)return;
 previous_sec=sec;previous_min=min;previous_hour=hr;previous_net=net;previous_confirm=power_confirm;previous_free=mem.free;previous_usable=mem.usable;
 int redraw=mouse_saved;if(redraw)cursor_restore(h);status_draw(h);if(redraw)cursor_draw(h);
}
/* Transitional overlapping windows use live kernel data. They are only drawn
   on Home; existing applications retain their full-page interfaces. */
static void window_content(const UefiBoot*h,const AdeWindow*w,unsigned x,unsigned y,int active){
 unsigned ww=(unsigned)w->w,hh=(unsigned)w->h;
  panel(h,x,y,ww,hh,active?ADE_PRIMARY:ADE_BORDER,ADE_PANEL);
  rect(h,x+1,y+ADE_TITLE_HEIGHT,ww-2,1,ADE_BORDER);
  unsigned title_width=ww-(ww>=160?3:1)*ADE_CONTROL_WIDTH-24;
  const char *app_title = w->id==1?"System Monitor":w->id==2?"Active Model":w->id==3?"AI Assistant":
   w->id==10?"AI Chat":w->id==11?"Model Manager":w->id==12?"Files":w->id==13?"Terminal":
   w->id==14?"Network":w->id==15?"System Settings":w->id==16?"AI API":"About";
  unsigned tint=w->id==10?0x9b6cff:w->id==11?0x39b8ff:w->id==14?0x22d3ee:ADE_PRIMARY;
  rounded(h,x+10,y+6,30,26,8,tint);
  icon(h,w->id==12?2:w->id==13?5:w->id==14?3:1,x+10,y+8,ADE_TEXT);
  title_clipped(h,x+48,y+8,title_width,app_title);
  for(int i=ADE_CONTROL_CLOSE;i<=ADE_CONTROL_MINIMIZE;i++){
   int left=ade_control_left((int)ww,(AdeControl)i);if(left<0)continue;
   unsigned bx=x+(unsigned)left+4;
   rounded(h,bx,y+5,26,24,6,i==ADE_CONTROL_CLOSE?0x40283c:ADE_ELEVATED);
   if(i==ADE_CONTROL_CLOSE){stroke(h,bx+9,y+12,bx+17,y+20,2,ADE_TEXT);stroke(h,bx+17,y+12,bx+9,y+20,2,ADE_TEXT);}
   else if(i==ADE_CONTROL_MINIMIZE)rect(h,bx+8,y+19,10,2,ADE_TEXT);
   else{
    rect(h,bx+8,y+11,10,2,ADE_TEXT);rect(h,bx+8,y+19,10,2,ADE_TEXT);
    rect(h,bx+8,y+13,2,6,ADE_TEXT);rect(h,bx+16,y+13,2,6,ADE_TEXT);
    if(w->maximized){rect(h,bx+11,y+8,10,2,ADE_MUTED);rect(h,bx+19,y+10,2,7,ADE_MUTED);}
   }
  }
  if(!w->maximized){for(unsigned i=0;i<3;i++)rect(h,x+ww-5-3*i,y+hh-4-3*i,2,2+3*i,0x94a3b8);}
  if(w->id==1){PmmStats m=rest_memory_stats();char line[80],*p=ui_add(line,"RAM managed: ");p=ui_num(p,m.usable/1048576);ui_add(p," MiB");title(h,x+16,y+52,line);
   p=ui_add(line,"RAM free: ");p=ui_num(p,m.free/1048576);ui_add(p," MiB");title(h,x+16,y+80,line);
   title(h,x+16,y+108,"CPU usage: unavailable");
   progress(h,x+16,y+137,ww-32,m.usable>=m.free?m.usable-m.free:0,m.usable,ADE_ACCENT);}
  else if(w->id==2){title_clipped(h,x+16,y+52,ww-32,rest_qwen_context()?rest_model_name():"No model loaded");
   title(h,x+16,y+80,rest_chat_ready()?"Chat ready":"Chat unavailable");
   title(h,x+16,y+108,"Open Model Manager to manage");}
  else if(w->id==3){title(h,x+16,y+52,"Welcome to AICore OS");title(h,x+16,y+82,"Open an app from the launcher.");title(h,x+16,y+130,rest_chat_ready()?"Model ready for chat":"No model loaded");}
  else if(w->id==10){
   title(h,x+18,y+54,"What can I help you with?");
   title(h,x+18,y+78,rest_chat_ready()?"Local model ready":"Local model unavailable");
   panel(h,x+18,y+102,ww-36,112,ADE_BORDER,ADE_ELEVATED);
   title(h,x+32,y+118,"AI Assistant");title(h,x+32,y+146,"Ask a question or describe a task");
   title(h,x+32,y+174,"Your files stay inside the authorized workspace.");
   rounded(h,x+18,y+230,ww-100,42,10,ADE_PANEL);stroke(h,x+18,y+230,x+ww-82,y+272,2,ADE_PRIMARY);
   title(h,x+32,y+244,"Type a message...");rounded(h,x+ww-72,y+230,54,42,10,0x7c3aed);title(h,x+ww-58,y+244,">");
   rounded(h,x+18,y+286,118,30,8,0x24345c);title(h,x+30,y+294,"Summarize files");
   rounded(h,x+144,y+286,112,30,8,0x24345c);title(h,x+156,y+294,"Check memory");
  }
  else if(w->id==11){
   title(h,x+18,y+54,"Model Center");title(h,x+18,y+78,"Local models discovered on this system");
   panel(h,x+18,y+104,ww-36,74,ADE_BORDER,ADE_ELEVATED);
   rounded(h,x+30,y+118,42,42,10,0x273d82);icon(h,1,x+36,y+126,ADE_TEXT);
   title_clipped(h,x+84,y+118,ww-130,rest_qwen_context()?rest_model_name():"No model loaded");
   title(h,x+84,y+146,rest_chat_ready()?"Ready for inference":"Unavailable");
   rounded(h,x+18,y+196,140,34,8,0x24345c);title(h,x+32,y+206,"Reload model");
   rounded(h,x+168,y+196,132,34,8,0x24345c);title(h,x+182,y+206,"Model details");
  }
  else if(w->id==12){
   title(h,x+18,y+54,"Files");title(h,x+18,y+78,"Authorized workspace");
   rounded(h,x+18,y+102,ww-36,36,9,ADE_ELEVATED);title(h,x+32,y+113,"Search files");
   for(unsigned i=0;i<3;i++){unsigned yy=y+154+i*42;panel(h,x+18,yy,ww-36,34,ADE_BORDER,ADE_PANEL);icon(h,2,x+32,yy+4,0x7dd3fc);title(h,x+58,yy+9,i==0?"Documents":i==1?"Reports":"Workspace root");}
  }
  else if(w->id==13){title(h,x+16,y+52,"AICore Terminal");title(h,x+16,y+84,"Terminal application window");title(h,x+16,y+116,"Use Ctrl+T for the full terminal console.");}
  else if(w->id==14){title(h,x+16,y+52,network_ready?(net_dhcp_ready()?"Ethernet: connected":"Ethernet: no DHCP"):"Network: offline");title(h,x+16,y+84,"Wi-Fi scanning requires a supported native driver.");title(h,x+16,y+116,"Press Esc to close this application.");}
  else if(w->id==15){title(h,x+16,y+52,"System Settings");title(h,x+16,y+84,"Display, input and security settings");title(h,x+16,y+116,"Changes are applied by the Native shell.");}
  else if(w->id==16){title(h,x+16,y+52,"Local API");title(h,x+16,y+84,"API server status: loopback only");title(h,x+16,y+116,"Authentication is required before publishing externally.");}
  else {title(h,x+16,y+52,"AICore OS 2.0");title(h,x+16,y+84,"Native UEFI AI workspace");title(h,x+16,y+116,"Platform: x86_64 Native");}
}
static int layer_release(WindowLayer *l){
 if(!l->pixels)return 1;
 if(!kfree(l->pixels))return 0;
 layer_bytes-=l->bytes;*l=(WindowLayer){0};return 1;
}
static void layer_collect(void){
  for(unsigned id=1;id<ADE_LAYER_SLOTS;id++){
  int live=0;for(unsigned i=0;i<desktop_windows.count;i++){const AdeWindow*w=&desktop_windows.windows[i];if(w->id==id&&(w->visible||w->minimized)){live=1;break;}}
  if(!live)layer_release(&window_layers[id-1]);
 }
}
static int layer_prepare(const UefiBoot*h,const AdeWindow*w,UefiBoot*out){
 if(!kernel_heap_ready()||w->id<1||w->id>=ADE_LAYER_SLOTS||w->w<=0||w->h<=0)return 0;
 uint64_t need=(uint64_t)(unsigned)w->w*(unsigned)w->h*4;
 if(need>ADE_LAYER_BUDGET)return 0;
 WindowLayer*l=&window_layers[w->id-1];size_t bytes=(size_t)((need+4095u)&~4095ULL);
 if(l->bytes<bytes){
  /* Do not evict a working surface until the budget check succeeds. */
  if(bytes>ADE_LAYER_BUDGET-(layer_bytes-l->bytes))return 0;
  if(!layer_release(l))return 0;
  l->pixels=kmalloc(bytes);if(!l->pixels)return 0;
  l->bytes=bytes;layer_bytes+=bytes;
 }
 *out=*h;out->fb=(uintptr_t)l->pixels;out->fb_bytes=l->bytes;
 out->width=(unsigned)w->w;out->height=(unsigned)w->h;out->stride=out->width;return 1;
}
static void desktop_window_draw(const UefiBoot *h){
 layer_collect();
 int active=-1;
 for(unsigned i=0;i<desktop_windows.count;i++)if(desktop_windows.windows[i].visible)active=(int)i;
 for(unsigned i=0;i<desktop_windows.count;i++){
  const AdeWindow*w=&desktop_windows.windows[i];if(!w->visible)continue;
  unsigned x=(unsigned)w->x,y=(unsigned)w->y,ww=(unsigned)w->w,hh=(unsigned)w->h;
  UefiBoot local;
  if(layer_prepare(h,w,&local)){
   rect(&local,0,0,ww,hh,ADE_PANEL);
   window_content(&local,w,0,0,(int)i==active);
   /* Shadow only outside the layer, so translucent pixels blend with the real scene. */
   rounded(h,x+ww,y+8,3,hh>8?hh-8:0,1,0x050a19);
   rounded(h,x+5,y+hh,ww>5?ww-5:0,6,3,0x050a19);
   GraphicsSurface dst=gop_surface(h),src=gop_surface(&local);
   graphics_composite(&dst,&src,w->x,w->y,255,ADE_RADIUS_PANEL);
  }else window_content(h,w,x,y,(int)i==active);
 }
}
static void desktop_window_open(unsigned id){
 const UefiBoot*h=uefi_boot;int w=id==3?500:340,ht=id==3?240:170;
 if(id>=10){w=700;ht=470;}
 if(h->width<400||h->height<300)return;
 int x=(int)h->width/2-w/2+(id==2?80:0),y=id==3?92:(int)h->height/2-100+(id==2?55:0);
 if(x+w>(int)h->width)x=(int)h->width-w;
 if(y+ht>(int)h->height)y=(int)h->height-ht;
 ade_window_open(&desktop_windows,id,x,y,w,ht);
}
/* A separate task shelf leaves the six application shortcuts unchanged. */
static int desktop_has_minimized(void){
 for(unsigned id=1;id<=3;id++)if(ade_window_is_minimized(&desktop_windows,id))return 1;
 return 0;
}
static void desktop_task_shelf(const UefiBoot *h){
 if(h->width<650||h->height<360||!desktop_has_minimized())return;
 unsigned x=(h->width-420)/2,y=h->height-105;
 static const char *names[]={"System Monitor","Active Model","AI Assistant"};
 panel(h,x,y,420,32,ADE_BORDER,ADE_PANEL);
 for(unsigned i=0;i<3;i++)if(ade_window_is_minimized(&desktop_windows,i+1)){
  unsigned bx=x+5+i*138;
  rounded(h,bx,y+3,134,26,7,0x334155);
  title_clipped(h,bx+8,y+6,118,names[i]);
 }
}
static void shell_close(void){files_reset();launcher_open=search_open=quick_open=agent_open=0;quick_selected=0;ade_search_reset(&app_search);ade_workflow_cancel(&user_workflow);ade_agent_reset(&user_agent);}
static unsigned app_window_id(unsigned index){
 static const unsigned ids[]={10,11,12,13,14,15,16,17};
 return index<8?ids[index]:3;
}
static void shell_toggle(int mode){
 if(!ade_shell_layout(uefi_boot->width,uefi_boot->height).overlay.w)return;
 int already=mode==1?launcher_open&&!search_open:mode==2?search_open:mode==3?quick_open:agent_open;
 shell_close();if(already)return;
 if(mode==4)agent_open=1;else if(mode==3)quick_open=1;else {launcher_open=1;search_open=mode==2;}
}
static void shell_launch(unsigned index){
 if(index>=ADE_APP_COUNT)return;
 shell_close();
 /* Files uses the functional catalog/workspace page until its window has a real backend. */
 if(index==2){screen=8;}
 else if(index==8){screen=0;desktop_window_open(3);}
 else if(index>=9){screen=0;desktop_window_open(index-8);}
 else {screen=0;desktop_window_open(app_window_id(index));}
 desktop_draw();
}
static void quick_activate(unsigned i){
 static const unsigned apps[]={0,9,1,4,5,6};
 if(i>=6)return;
 if(!i){dim_background=!dim_background;desktop_draw();}else shell_launch(apps[i]);
}
static const char *agent_examples[]={"Mở tệp","Kiểm tra mạng","Kiểm tra RAM","Mở cài đặt","Làm tối hình nền và mở tệp","Hỏi AI"};
static AdeShellRect agent_button(AdeShellRect r,unsigned i){
 int w=(r.w-48)/3;
 return (AdeShellRect){r.x+16+(int)(i%3)*(w+8),r.y+108+(int)(i/3)*44,w,38};
}
static void agent_request(const char *s){
 ade_workflow_cancel(&user_workflow);ade_agent_reset(&user_agent);
 if(ade_agent_insert_utf8(&user_agent,s)&&!ade_workflow_preview(&user_workflow,&user_agent))ade_agent_preview(&user_agent);
 desktop_draw();
}
static int agent_dispatch(AdeAgentAction action,void *ctx){
 (void)ctx;
 switch(action){
 case ADE_AGENT_FILES:shell_launch(2);return 1;
 case ADE_AGENT_SETTINGS:shell_launch(5);return 1;
 case ADE_AGENT_NETWORK:shell_launch(4);return 1;
 case ADE_AGENT_MEMORY:shell_launch(9);return 1;
 case ADE_AGENT_MODELS:shell_launch(1);return 1;
 case ADE_AGENT_DIM:case ADE_AGENT_STANDARD:
  dim_background=action==ADE_AGENT_DIM;if(!user_workflow.count)ade_agent_reset(&user_agent);return 1;
 case ADE_AGENT_CHAT:{
  unsigned n=user_agent.length;const char*input=user_agent.input;
  if(n==6&&input[0]=='a'&&input[1]=='s'&&input[2]=='k'&&input[3]==' '&&input[4]=='a'&&input[5]=='i')n=0;
  if(n==6&&input[0]=='h'&&input[1]=='o'&&input[2]=='i'&&input[3]==' '&&input[4]=='a'&&input[5]=='i')n=0;
  if(n==sizeof("Hỏi AI")-1){const char *p=input,*q="Hỏi AI";while(*p&&*p==*q){p++;q++;}if(!*p&&!*q)n=0;}
  for(unsigned i=0;i<n;i++)chat_prompt[i]=input[i];
  chat_len=n;chat_prompt[n]=0;shell_launch(0);return 1;
 }
 default:return 0;
 }
}
static void agent_submit(void){
 if(user_workflow.count){last_agent_status=ade_workflow_step(&user_workflow,&user_broker,&user_agent,agent_dispatch,0);desktop_draw();return;}
 if(user_agent.pending==ADE_AGENT_NONE){last_agent_status=ADE_BROKER_NONE;if(!ade_workflow_preview(&user_workflow,&user_agent))ade_agent_preview(&user_agent);desktop_draw();return;}
 if(user_agent.pending==ADE_AGENT_UNSUPPORTED){desktop_draw();return;}
 last_agent_status=ade_broker_execute(&user_broker,&user_agent,agent_dispatch,0);desktop_draw();
}
static void agent_overlay_draw(const UefiBoot*h,AdeShellRect r){
 panel(h,r.x,r.y,r.w,r.h,ADE_PRIMARY,ADE_PANEL);
 title(h,r.x+18,r.y+12,"Trợ lý AICore");
 title_clipped(h,r.x+18,r.y+36,r.w-36,"AI cục bộ - không tự chuyển cloud");
 rounded(h,r.x+16,r.y+62,r.w-32,38,ADE_RADIUS_CONTROL,ADE_ELEVATED);
 title_clipped(h,r.x+26,r.y+70,r.w-52,user_agent.length?user_agent.input:"Thử: Mở tệp");
 for(unsigned i=0;i<6;i++){AdeShellRect q=agent_button(r,i);panel(h,q.x,q.y,q.w,q.h,ADE_BORDER,ADE_ELEVATED);title_clipped(h,q.x+10,q.y+8,q.w-20,i==4?"Hình nền + Files":agent_examples[i]);}
 panel(h,r.x+16,r.y+200,r.w-32,70,ADE_BORDER,ADE_SURFACE);
 if(user_workflow.count){
  title_clipped(h,r.x+26,r.y+208,r.w-52,user_workflow.steps[0]==ADE_AGENT_DIM?(user_workflow.next==0?"> 1. Làm tối hình nền":"1. Đã gửi: Làm tối hình nền"):(user_workflow.next==0?"> 1. Khôi phục hình nền":"1. Đã gửi: Khôi phục hình nền"));
  title_clipped(h,r.x+26,r.y+235,r.w-52,user_workflow.steps[1]==ADE_AGENT_FILES?(user_workflow.next==1?"> 2. Mở tệp":"2. Mở tệp"):(user_workflow.next==1?"> 2. Mở cài đặt":"2. Mở cài đặt"));
 }else{
 title(h,r.x+26,r.y+208,user_agent.pending==ADE_AGENT_NONE?(last_agent_status?ade_broker_status(last_agent_status):"Preview your request with Enter"):ade_agent_label(user_agent.pending));
 title_clipped(h,r.x+26,r.y+235,r.w-52,user_agent.pending==ADE_AGENT_UNSUPPORTED?"Try a suggested action or ask AI explicitly.":user_agent.pending==ADE_AGENT_NONE?"Local actions only. Nothing runs without approval.":!(user_broker.allowed&ade_broker_scope(user_agent.pending))?"Blocked by AI Privacy permissions":"Confirm with Enter or click Apply");
 }
 panel(h,r.x+16,r.y+278,132,36,ADE_PRIMARY,ADE_ELEVATED);title_clipped(h,r.x+28,r.y+285,108,user_workflow.count?(!ade_workflow_allowed(&user_workflow,&user_broker)?"Bị chặn":user_workflow.next?"Duyệt bước 2":"Duyệt bước 1"):user_agent.pending?"Xác nhận":"Xem trước");
 panel(h,r.x+158,r.y+278,110,36,ADE_BORDER,ADE_ELEVATED);title(h,r.x+170,r.y+285,"Xóa");
 title_clipped(h,r.x+18,r.y+324,r.w-36,"Thao tác đã duyệt trong phiên");
 if(user_agent.history_count){
  unsigned half=(r.w-44)/2;
  title_clipped(h,r.x+18,r.y+348,half,ade_agent_label(user_agent.history[0]));
  if(user_agent.history_count>1)title_clipped(h,r.x+24+half,r.y+348,half,ade_agent_label(user_agent.history[1]));
 }else title(h,r.x+18,r.y+348,"Chưa có thao tác");
 title_clipped(h,r.x+18,r.y+373,r.w-36,agent_telex?"Telex ON   Tab: English   Esc: close":"English / Viet   Tab: Telex   Esc: close");
}
static int agent_pointer(AdeShellRect r,int px,int py){
 for(unsigned i=0;i<6;i++)if(ade_shell_contains(agent_button(r,i),px,py)){agent_request(agent_examples[i]);return 1;}
 if(ade_shell_contains((AdeShellRect){r.x+16,r.y+278,132,36},px,py)){agent_submit();return 1;}
 if(ade_shell_contains((AdeShellRect){r.x+158,r.y+278,110,36},px,py)){ade_workflow_cancel(&user_workflow);ade_agent_reset(&user_agent);desktop_draw();return 1;}
 return 1;
}
static void shell_overlay_draw(const UefiBoot*h){
 AdeShellLayout l=ade_shell_layout(h->width,h->height);AdeShellRect r=l.overlay;
 if(!r.w)return;
 if(agent_open){agent_overlay_draw(h,r);return;}
 if(launcher_open){
  panel(h,r.x,r.y,r.w,r.h,ADE_PRIMARY,ADE_PANEL);
  title(h,r.x+18,r.y+12,search_open?"Search applications":"Applications");
  rounded(h,r.x+16,r.y+42,r.w-32,38,ADE_RADIUS_CONTROL,ADE_ELEVATED);
  title_clipped(h,r.x+26,r.y+50,r.w-52,app_search.length?app_search.query:search_open?"Type an app or keyword":"Click here or Ctrl+K to search");
  unsigned out[ADE_APP_COUNT],n=ade_search_results(&app_search,out);
  for(unsigned i=0;i<n;i++){
   AdeShellRect q=ade_shell_card(l,i);const AdeApp *a=&ade_apps[out[i]];
   panel(h,q.x,q.y,q.w,q.h,app_search.selected==i?ADE_PRIMARY:ADE_BORDER,ADE_ELEVATED);
   app_tile(h,q.x+6,q.y+8,a->icon,app_search.selected==i);
   title_clipped(h,q.x+56,q.y+20,q.w-62,a->name);
  }
  if(!n)title(h,r.x+26,r.y+112,"No matching applications");
  title(h,r.x+18,r.y+373,"Up / Down: select   Enter: open   Esc: close");
 }else if(quick_open){
  panel(h,r.x,r.y,r.w,r.h,ADE_PRIMARY,ADE_PANEL);
  title(h,r.x+18,r.y+14,"Quick Settings");
  title(h,r.x+18,r.y+49,network_ready?(net_dhcp_ready()?"Ethernet connected (DHCP)":"Ethernet without DHCP"):"Ethernet unavailable");
  title(h,r.x+18,r.y+76,rest_chat_ready()?"AI model ready":"AI model unavailable");
  const char*labels[]={dim_background?"Wallpaper: Dim":"Wallpaper: Standard","System Monitor","Model Manager","Network","Settings","AI API"};
  for(unsigned i=0;i<6;i++){AdeShellRect q=ade_shell_card(l,i+3);panel(h,q.x,q.y,q.w,q.h,i==quick_selected?ADE_PRIMARY:ADE_BORDER,ADE_ELEVATED);title(h,q.x+12,q.y+20,labels[i]);}
  title(h,r.x+18,r.y+373,"Up / Down: select   Enter: apply   Esc: close");
 }
}
static int shell_key(char c){
 if(c==7){if(ade_shell_layout(uefi_boot->width,uefi_boot->height).overlay.w){screen=0;shell_toggle(4);desktop_draw();}return 1;}
 if(agent_open){
  if(c==27){shell_close();desktop_draw();}
  else if(c==11){shell_toggle(2);desktop_draw();}
  else if(c==10||c==13)agent_submit();
  else if(c==9){agent_telex=!agent_telex;ade_workflow_cancel(&user_workflow);user_agent.pending=ADE_AGENT_NONE;desktop_draw();}
  else if(agent_telex?ade_agent_telex_edit(&user_agent,(unsigned char)c):ade_agent_edit(&user_agent,(unsigned char)c)){ade_workflow_cancel(&user_workflow);desktop_draw();}
  return 1;
 }
 if(c==11){if(ade_shell_layout(uefi_boot->width,uefi_boot->height).overlay.w){screen=0;shell_toggle(2);desktop_draw();}return 1;}
 if(screen==0&&!search_open&&(c=='g'||c=='G')){shell_toggle(4);desktop_draw();return 1;}
 if(screen==0&&!search_open&&(c=='q'||c=='Q')){shell_toggle(3);desktop_draw();return 1;}
 if(!launcher_open&&!quick_open)return 0;
 if(c==27||(!search_open&&(c=='a'||c=='A'))){shell_close();desktop_draw();return 1;}
 if(quick_open){
  if(c==1||c==2||c==9){quick_selected=(quick_selected+(c==1?5:1))%6;desktop_draw();}
  else if(c==10||c==13)quick_activate(quick_selected);
  return 1;
 }
 if(c==1||c==2||c==9){ade_search_move(&app_search,c==1?-1:1);desktop_draw();return 1;}
 if(c==10||c==13){unsigned out[ADE_APP_COUNT],n=ade_search_results(&app_search,out);if(app_search.selected<n)shell_launch(out[app_search.selected]);return 1;}
 if(search_open&&ade_search_edit(&app_search,(unsigned char)c))desktop_draw();
 return 1;
}
static int shell_pointer(const UefiBoot*h,int px,int py){
 AdeShellLayout l=ade_shell_layout(h->width,h->height);
 if(h->width>=1200&&ade_shell_contains((AdeShellRect){185,8,170,36},px,py)){shell_toggle(4);desktop_draw();return 1;}
 if(ade_shell_contains(l.apps,px,py)){shell_toggle(1);desktop_draw();return 1;}
 if(ade_shell_contains(l.system,px,py)){shell_toggle(3);desktop_draw();return 1;}
 if(ade_shell_contains(l.search,px,py)){shell_toggle(2);desktop_draw();return 1;}
 if(!launcher_open&&!quick_open&&!agent_open)return 0;
 if(!ade_shell_contains(l.overlay,px,py)){shell_close();desktop_draw();return 1;}
 if(agent_open)return agent_pointer(l.overlay,px,py);
 if(launcher_open){
  AdeShellRect input={l.overlay.x+16,l.overlay.y+42,l.overlay.w-32,38};
  if(ade_shell_contains(input,px,py)){search_open=1;desktop_draw();return 1;}
  unsigned out[ADE_APP_COUNT],n=ade_search_results(&app_search,out);
  for(unsigned i=0;i<n;i++)if(ade_shell_contains(ade_shell_card(l,i),px,py)){shell_launch(out[i]);return 1;}
 }else{
  for(unsigned i=0;i<6;i++)if(ade_shell_contains(ade_shell_card(l,i+3),px,py)){quick_selected=i;quick_activate(i);return 1;}
 }
 return 1;
}
static void desktop_home(const UefiBoot*h){
 unsigned w=h->width,ht=h->height;
 rect(h,0,0,w,54,ADE_SURFACE);logo(h,16,9);title(h,59,15,"AICore-OS");
 AdeShellLayout l=ade_shell_layout(w,ht);
 if(w>=1200){rounded(h,185,8,170,36,ADE_RADIUS_CONTROL,agent_open?ADE_ELEVATED:ADE_PANEL);title(h,197,15,"Assistant  Ctrl+G");}
 if(l.apps.w){rounded(h,l.apps.x,l.apps.y,l.apps.w,l.apps.h,ADE_RADIUS_CONTROL,launcher_open?ADE_ELEVATED:ADE_PANEL);title(h,l.apps.x+12,15,"Apps");}
 if(l.system.w){rounded(h,l.system.x,l.system.y,l.system.w,l.system.h,ADE_RADIUS_CONTROL,quick_open?ADE_ELEVATED:ADE_PANEL);title(h,l.system.x+10,15,"System");}
 if(l.search.w){rounded(h,l.search.x,l.search.y,l.search.w,l.search.h,ADE_RADIUS_CONTROL,ADE_ELEVATED);title(h,l.search.x+10,15,l.search.w>210?"Search apps   Ctrl+K":"Ctrl+K");}
 if(w>=900)status_draw(h);
 const char*names[]={"Home","AI Chat","Models","Network","Settings","Terminal","AI API","About"};
 for(unsigned i=0;i<8;i++){unsigned yy=70+i*61;if(yy+46>ht-72)break;
  app_tile(h,18,yy,i,i==0);title(h,69,yy+10,names[i]);
 }
 if(w>=800&&ht>=500){unsigned x=w-260;
  panel(h,x,72,242,82,ADE_PRIMARY,ADE_PANEL);title(h,x+16,84,"AICore OS");title(h,x+16,112,"Native AI workspace");
  panel(h,x,168,242,144,ADE_BORDER,ADE_PANEL);title(h,x+16,182,"System Monitor");title(h,x+16,213,"CPU: native telemetry");
  title(h,x+16,242,"RAM and storage in top bar");
  PmmStats mem=rest_memory_stats();
  progress(h,x+16,276,210,mem.usable>=mem.free?mem.usable-mem.free:0,mem.usable?mem.usable:1,0x43d8de);
 panel(h,x,326,242,110,ADE_BORDER,ADE_PANEL);title(h,x+16,340,"AI Runtime");title(h,x+16,370,rest_qwen_context()?rest_model_name():"No model loaded");title(h,x+16,398,rest_chat_ready()?"Chat ready":"Chat unavailable");
 }
 /* Workspace surfaces are real AdeWindow instances, drawn after the shell. */
 desktop_window_draw(h);
 if(ht>=360&&w>=650){unsigned dx=(w-420)/2,dy=ht-67;panel(h,dx,dy,420,55,ADE_BORDER,ADE_SURFACE);
  static const unsigned icons[]={8,1,2,3,5,4};
  for(unsigned i=0;i<6;i++){unsigned bx=dx+14+i*68;app_tile(h,bx,dy+6,icons[i],i==0&&launcher_open);}
 }

 desktop_task_shelf(h);
 shell_overlay_draw(h);
}
static void desktop_draw(void){
 const UefiBoot*display=uefi_boot;if(!valid(display))return;
 unsigned w=display->width,ht=display->height;size_t screen_pixels=(size_t)w*ht;
 if(!frame_buffer&&screen_pixels<=2097152&&kernel_heap_ready()){
  frame_buffer=kmalloc(screen_pixels*sizeof(uint32_t));
  if(frame_buffer){frame_width=w;frame_height=ht;}
 }
 int buffered=frame_buffer&&frame_width==w&&frame_height==ht;
 UefiBoot surface=*display;
 if(buffered){surface.fb=(uintptr_t)frame_buffer;surface.stride=w;surface.fb_bytes=screen_pixels*sizeof(uint32_t);}
 const UefiBoot*h=&surface;
 mouse_saved=0;
 /* Cache the rendered wallpaper: input and streamed chat redraws should not
    resample every pixel. Limit allocation and retain the low-memory fallback. */
 volatile uint32_t *fb=(void*)h->fb;
 size_t pixels=(size_t)w*ht;
 if(!wallpaper_cache&&pixels<=2097152&&kernel_heap_ready()){
  wallpaper_cache=kmalloc(pixels*sizeof(uint32_t));
  if(wallpaper_cache){cache_width=w;cache_height=ht;}
 }
 int cache_ok=wallpaper_cache&&cache_width==w&&cache_height==ht;
 if(cache_ok&&cache_valid&&cache_dim==dim_background&&cache_home==(unsigned)(screen==0)){
  for(unsigned py=0;py<ht;py++)for(unsigned px=0;px<w;px++)fb[(uint64_t)py*h->stride+px]=wallpaper_cache[(size_t)py*w+px];
 }else for(unsigned py=0;py<ht;py++)for(unsigned px=0;px<w;px++){
  unsigned sx=(uint64_t)px*111*256/(w-1),sy=(uint64_t)py*62*256/(ht-1),x0=sx>>8,y0=sy>>8,fx=sx&255,fy=sy&255;
  unsigned x1=x0<111?x0+1:x0,y1=y0<62?y0+1:y0;
  unsigned weights[4]={(256-fx)*(256-fy),fx*(256-fy),(256-fx)*fy,fx*fy};
  unsigned samples[4]={wallpaper[y0*112+x0],wallpaper[y0*112+x1],wallpaper[y1*112+x0],wallpaper[y1*112+x1]};
  unsigned r=0,g=0,b=0;for(unsigned i=0;i<4;i++){r+=((samples[i]>>11)&31)*weights[i];g+=((samples[i]>>5)&63)*weights[i];b+=(samples[i]&31)*weights[i];}
  /* Home uses a separate purple/blue procedural wallpaper, while the
     existing application pages keep their original wallpaper. */
  if(screen==0){
   unsigned u=(uint64_t)px*1024/w,v=(uint64_t)py*1024/ht;
   int curve=(int)u-430, bend=(curve*curve)/1700;
   int d=(int)v-(int)(710-(u*3)/5+bend);if(d<0)d=-d;
   unsigned glow=d<190?190-(unsigned)d:0,edge=d<14?14-(unsigned)d:0;
   int d2=(int)v-(int)(930-(u*2)/3-(curve*curve)/2500);if(d2<0)d2=-d2;
   unsigned blue=d2<180?180-(unsigned)d2:0,blueedge=d2<10?10-(unsigned)d2:0;
   r=13+u/50+glow/2+edge*3+blue/10;
   g=13+u/45+glow/7+blue/3+blueedge*3;
   b=58+u/20+glow/2+edge*2+blue/2+blueedge*2;
   if(dim_background){r=r*2/3;g=g*2/3;b=b*2/3;}
   if(r>255)r=255;
   if(g>255)g=255;
   if(b>255)b=255;
  }else{r=(r>>16)*(dim_background?3:5);g=(g>>16)*(dim_background?1:2);b=(b>>16)*(dim_background?3:5);}
  uint32_t color=rgb(h,(r<<16)|(g<<8)|b);fb[(uint64_t)py*h->stride+px]=color;if(cache_ok)wallpaper_cache[(size_t)py*w+px]=color;
 }
 if(cache_ok){cache_dim=dim_background;cache_home=(unsigned)(screen==0);cache_valid=1;}
 if(screen==0){desktop_home(h);goto present;}
 rounded(h,0,0,w,54,18,0x071226);logo(h,18,8);title(h,62,9,"AICore OS v1.1");title(h,62,28,"Native AI Operating System");
 if(w>=900)status_draw(h);else if(w>650)title(h,w-270,18,network_ready?(net_dhcp_ready()?"Ethernet: DHCP":"Ethernet: no DHCP"):"Ethernet unavailable");
 unsigned side=w>=800?225:135;panel(h,12,64,side-18,ht>96?ht-96:1,0x273a68,0x081329);
 const char*nav[]={"Home","AI Chat","Model Manager","Network","Settings","Terminal","AI API","About"};
 const unsigned nav_screen[]={0,1,2,3,4,5,7,6};
 for(unsigned i=0;i<8;i++){unsigned yy=78+i*42;if(yy+30>=ht)break;if((int)nav_screen[i]==screen)panel(h,20,yy-5,side-34,31,0x8265ef,0x243c76);icon(h,i<5?i:4,30,yy-2,0x91a9df);title(h,72,yy+2,nav[i]);}
 unsigned left=side+12, right=(w>1050&&screen!=3&&screen!=1&&screen!=2&&screen!=4&&screen!=5&&screen!=6&&screen!=7)?235:0, area=w>left+right+24?w-left-right-24:0;
 if(area<120)goto present;
 if(screen==5){}
 else if(screen==8&&area>=320&&ht>=500){files_page(h,left,area,ht);}
 else if(screen==6&&area>=800&&ht>=650){about_page(h,left,area,ht);}
 else if(screen==7&&area>=800&&ht>=650){api_page(h,left,area,ht);}
 else if(screen==1&&area>=800&&ht>=650){chat_page(h,left,area,ht);}
 else if(screen==2&&area>=800&&ht>=650){model_page(h,left,area,ht);}
 else if(screen==4&&area>=800&&ht>=650){settings_page(h,left,area,ht);}
 else if(screen==3&&area>=520&&ht>=600){network_page(h,left,area,ht);}
 else {
 logo(h,left+10,80);text_scaled(h,left+60,74,"AICore OS v1.1",2);title(h,left+62,115,"Native AI Operating System");
 if(screen==0){
  const char*labels[]={"AI Chat","Model Manager","Network","Settings"};
  const char*details[]={"Chat status","Model status","Network status","System status"};
  uint32_t colors[]={0x9250ef,0x1688df,0x09bb9d,0xd2a04d};
  unsigned gap=8, cw=(area-3*gap)/4;
  if(cw>=65){for(unsigned i=0;i<4;i++){unsigned xx=left+i*(cw+gap);panel(h,xx,150,cw,150,colors[i],i==0?0x251b54:i==1?0x082d55:i==2?0x073f43:0x433929);icon(h,i==3?4:i+1,xx+16,168,colors[i]);title(h,xx+16,215,labels[i]);title(h,xx+16,244,details[i]);}}
  if(ht>390){panel(h,left,318,area,ht-363,0x315d9a,0x09152c);icon(h,1,left+16,335,0x9879ef);title(h,left+58,339,"AI Chat");rect(h,left+1,378,area-2,1,0x274f80);title(h,left+22,400,rest_qwen_context()?"Model loaded":"No model loaded");title(h,left+22,427,"Select AI Chat from menu");}
 }else{
  panel(h,left,132,area,ht>185?ht-185:1,0x315d9a,0x09152c);
  title(h,left+16,151,screen==8?"Files":screen==7?"AI API":screen==6?"About":nav[screen]);
  if(screen==1){
   if(chat_last[0]){title(h,left+20,193,"You");wrapped(h,left+20,219,area-40,ht-145,chat_last);}
   if(chat_answer[0]){title(h,left+20,272,"AICore");wrapped(h,left+20,298,area-40,ht-145,chat_answer);}
   else title(h,left+20,193,rest_chat_ready()?"Type a message and press Enter":"No chat model loaded. Add MODEL.GUF to the USB image.");
   if(ht>260){panel(h,left+15,ht-105,area-30,43,0x7569c2,0x182342);title(h,left+27,ht-94,chat_len?chat_prompt:"Type a message and press Enter");}
  }
  if(screen==2){title(h,left+16,193,rest_qwen_context()?"Model loaded":"No model loaded");title(h,left+16,220,"L: load   U: unload   Esc: Home");}
  if(screen==3){
   title(h,left+16,193,network_ready?"Ethernet adapter available":"Ethernet offline");
   title(h,left+16,232,"Wi-Fi scan and connection unavailable");
   uint16_t vendor=0,device=0;
   WifiDevice wifi;int present=pci_wireless_candidate(&vendor,&device);wifi_discover(&wifi,present,vendor,device,0,0);
   if(present){
    char info[]="PCI network-other: 0000:0000 (driver unavailable)";const char*digits="0123456789ABCDEF";
    for(unsigned i=0;i<4;i++){info[19+i]=digits[(vendor>>(12-4*i))&15];info[24+i]=digits[(device>>(12-4*i))&15];}
    title(h,left+16,260,info);
    if(wifi.identity)title(h,left+16,316,wifi.identity->family);
   }else title(h,left+16,260,"No PCI network-other device detected");
   title(h,left+16,288,"QEMU Ethernet does not expose nearby Wi-Fi networks");
  }
  if(screen==7){title(h,left+16,193,"AI API: HTTP port 8080");title(h,left+16,220,network_ready?"Network enabled":"Network unavailable");title(h,left+16,247,"No authentication: isolated networks only");}
  if(screen==4){title(h,left+16,193,system_ok?"System ready":"SELFTEST FAILED");title(h,left+16,220,"UEFI NATIVE X86 64");}
 }
 }
 if(right){
  unsigned rx=w-right,rw=right-12;char buf[96],*q;PmmStats mem=rest_memory_stats();
  panel(h,rx,150,rw,210,0x315d9a,0x09152c);title(h,rx+12,165,"System Monitor");
  title(h,rx+12,198,"CPU: unavailable");
  title(h,rx+12,230,"RAM: managed / free");
  q=ui_add(buf,"");q=ui_num(q,mem.usable/1048576);q=ui_add(q," / ");q=ui_num(q,mem.free/1048576);ui_add(q," MiB");title(h,rx+12,254,buf);
  progress(h,rx+12,279,rw-24,mem.usable>=mem.free?mem.usable-mem.free:0,mem.usable,0x11dba6);
  if(storage_bytes()){q=ui_add(buf,"Storage: ");q=ui_num(q,storage_bytes()/1048576);ui_add(q," MiB capacity");title(h,rx+12,305,buf);}else title(h,rx+12,305,"Storage: unavailable");
  panel(h,rx,378,rw,185,0x684caa,0x101936);title(h,rx+12,393,"Active Model");
  if(rest_qwen_context()){
   q=ui_add(buf,"Architecture: ");ui_add(q,rest_model_arch());title(h,rx+12,425,buf);
   q=ui_add(buf,"Format: ");ui_add(q,rest_model_format());title(h,rx+12,450,buf);
   q=ui_add(buf,"Context: ");ui_num(q,rest_qwen_context());title(h,rx+12,475,buf);
   title(h,rx+12,500,rest_chat_ready()?"Chat ready":"Chat unavailable");
   title(h,rx+12,525,rest_model_name());
  }else {title(h,rx+12,428,"No model loaded");title(h,rx+12,455,"Add GGUF to boot image");}
 }

 rect(h,0,ht-28,w,28,0x050c1b);title(h,12,ht-22,"UEFI NATIVE  X86 64");if(w>800)title(h,w-590,ht-22,"S: SYSTEM   M: MODEL   T: TERMINAL   ESC: HOME");
present:
 if(buffered){
  GraphicsSurface dst=gop_surface(display),src=gop_surface(h);
  if(!damage_active){graphics_damage_init(&desktop_damage,w,ht);graphics_damage_full(&desktop_damage);}
  graphics_present(&dst,&src,&desktop_damage);
 }
 damage_active=0;
}
static void terminal_start(const UefiBoot*h){
 screen=5;desktop_draw();unsigned left=(h->width>=800?225:135)+12,area=h->width>left+24?h->width-left-24:0;
 if(area>=600&&h->height>=500){unsigned mainw=(area*65)/100,rx=left+mainw+12,rw=area-mainw-12;logo(h,left+8,80);text_scaled(h,left+58,74,"Terminal",2);title(h,left+60,115,"Native command shell");
  panel(h,left,145,mainw,h->height-190,0x315d9a,0x071329);title(h,left+15,160,"AICore Terminal");rect(h,left+1,188,mainw-2,1,0x29476f);
  panel(h,rx,145,rw,165,0x594aa0,0x101936);title(h,rx+12,160,"Quick reference");title(h,rx+12,195,"help  - list commands");title(h,rx+12,220,"model - model status");title(h,rx+12,245,"mem   - memory stats");title(h,rx+12,270,"exit  - return to desktop");
  panel(h,rx,325,rw,140,0x315d9a,0x09152c);title(h,rx+12,342,"Session");title(h,rx+12,375,system_ok?"Selftests: pass":"Selftests: fail");title(h,rx+12,405,rest_qwen_context()?"Model loaded":"No model loaded");
  term_left=left+16;term_right=left+mainw-16;term_top=205;term_bottom=h->height-65;
 }else {clear(h);term_left=0;term_right=h->width;term_top=48;term_bottom=h->height;title(h,12,12,"Terminal - type exit to return");}
 term_x=term_left;term_y=term_top;
}
static void open_terminal(void){desktop=0;terminal_mode=1;terminal_started=0;gop_put(0);gop_put('a');gop_put('i');gop_put('>');gop_put(' ');if(mouse_x<0){mouse_x=(int)uefi_boot->width/2;mouse_y=(int)uefi_boot->height/2;}cursor_draw(uefi_boot);}
void gop_dashboard(int ok,int model,int network){(void)model;system_ok=ok;network_ready=network;screen=0;desktop=1;terminal_mode=0;started=1;if(!agent_session_initialized){ai_provider_init(&user_provider);ade_broker_init(&user_broker);agent_session_initialized=1;}shell_close();last_agent_status=ADE_BROKER_NONE;ade_windows_init(&desktop_windows);desktop_window_open(3);desktop_window_open(1);desktop_window_open(2);desktop_draw();}
/* Update only chat content for keystrokes and streamed output. Preserve the
   software cursor when it overlaps a dirty rectangle. */
static void chat_update(int input){
 const UefiBoot*h=uefi_boot;if(!desktop||screen!=1||!valid(h))return;
 unsigned side=h->width>=800?225:135,left=side+12;
 unsigned area=h->width>left+24?h->width-left-24:0,ht=h->height;
 if(area<120||ht<260){desktop_draw();return;}
 int redraw=mouse_saved;if(redraw)cursor_restore(h);
 unsigned mainx=left,mainw=area;
 int wide=area>=800&&ht>=650;
 if(wide){mainx=left+170;mainw=area-370;}
 if(input){
  unsigned x=mainx+(wide?21:24),w=mainw-(wide?102:48),y=ht-100;
  rect(h,x,y,w,32,0x182342);
  const char*text=chat_len?chat_prompt:(wide?"Type a message...":"Type a message and press Enter");
  unsigned width=0,start=0,n=0;while(text[n]){unsigned c=(unsigned char)text[n];width+=inter_advance[(c>=32&&c<=126?c:63)-32];n++;}
  while(width>w-2&&start<n){unsigned c=(unsigned char)text[start++];width-=inter_advance[(c>=32&&c<=126?c:63)-32];}
  title(h,x+2,ht-94,text+start);
 }else{
  unsigned y=wide?286:270,limit=ht-(wide?160:145);
  if(limit>y){rect(h,mainx+(wide?14:16),y,mainw-(wide?28:32),limit-y,0x09152c);if(chat_answer[0]){title(h,mainx+(wide?22:20),wide?288:272,"AICore");wrapped(h,mainx+(wide?22:20),wide?316:298,mainw-(wide?44:40),limit,chat_answer);}}
 }
 if(redraw)cursor_draw(h);
}
/* Render output as it is generated; inference itself still runs synchronously. */
static void chat_emit(const char *chunk){
 static unsigned used;
 if(!chunk){used=0;chat_answer[0]=0;return;}
 while(*chunk && used+1<sizeof chat_answer)chat_answer[used++]=*chunk++;
 chat_answer[used]=0;
 if(screen==1)chat_update(0);
}
/* Return nonzero when the desktop consumed a key. T opens the real shell. */
int gop_key(char c){
 if(!desktop)return 0;
 if(chat_busy){
  if(c==27){chat_cancel=1;return 1;}
  if(c==1||c==2){static const unsigned pages[]={0,1,2,3,4,7,6};unsigned i=0;while(i<7&&pages[i]!=(unsigned)screen)i++;if(i==7)i=0;screen=pages[(i+(c==1?6:1))%7];desktop_draw();}
  else if(c==9){if(screen==7)api_tab=(api_tab+1)%4;else if(screen==4)settings_tab=(settings_tab+1)%5;else if(screen==3)network_tab=(network_tab+1)%4;else if(screen==2)model_tab=(model_tab+1)%4;else return 1;desktop_draw();}
  return 1;
 }
 if(screen==8&&file_write){ws_key(c);desktop_draw();return 1;}
 if((c==7||c==11||screen==0)&&shell_key(c))return 1;
 if(screen==0&&(c=='a'||c=='A')){shell_toggle(1);desktop_draw();return 1;}
 if(screen==8){
  if(file_search){
   if(c==27){file_search=0;file_offset=0;ade_agent_reset(&file_query);desktop_draw();return 1;}
   if(c==10||c==13){file_search=0;desktop_draw();return 1;}
   if(c==9){file_telex=!file_telex;desktop_draw();return 1;}
   if(file_telex?ade_agent_telex_edit(&file_query,(unsigned char)c):ade_agent_edit(&file_query,(unsigned char)c)){file_offset=0;desktop_draw();}
   return 1;
  }
  if(!file_live&&(c=='w'||c=='W')){ws_start();desktop_draw();return 1;}
  if(!file_live&&(c=='d'||c=='D')){live_mount();desktop_draw();return 1;}
  if(file_live){
   if(c=='u'||c=='U'){files_reset();desktop_draw();return 1;}
   if(c==27||c==8){live_back();desktop_draw();return 1;}
   if(live_files.preview_open){
    if(c=='n'||c=='N'){if(ade_files_next(&live_files))file_preview_scroll=0;desktop_draw();}
    else if(c=='p'||c=='P'){if(ade_files_previous(&live_files))file_preview_scroll=0;desktop_draw();}
    else if(c==1||c==2){if(c==1&&file_preview_scroll)file_preview_scroll--;else if(c==2&&file_preview_scroll+1<file_preview_lines)file_preview_scroll++;desktop_draw();}
    return 1;
   }
   if(c=='r'||c=='R'){if(live_files.scope)ade_files_refresh(&live_files);else live_mount();file_offset=0;desktop_draw();return 1;}
   if(c==10||c==13){live_open();desktop_draw();return 1;}
   if(c==1||c==2){unsigned out[ADE_FILES_CAP],n=live_matches(out);if(c==1&&file_offset)file_offset--;else if(c==2&&file_offset+1<n)file_offset++;desktop_draw();return 1;}
   if(c!='/')return 1;
  }
  if(c=='/'){file_search=1;file_offset=0;ade_agent_reset(&file_query);desktop_draw();return 1;}
  if(c==1||c==2){unsigned n=0;for(unsigned i=0;i<catalog_count(uefi_boot);i++)if(catalog_matches(&uefi_boot->catalog[i],file_query.input))n++;
   if(c==1&&file_offset)file_offset--;else if(c==2&&file_offset+1<n)file_offset++;desktop_draw();return 1;}
  if(c==27)files_reset();
 }
 if(screen==0&&(c=='m'||c=='M'||c=='s'||c=='S'||c=='w'||c=='W')){desktop_window_open((c=='s'||c=='S')?1:(c=='m'||c=='M')?2:3);desktop_draw();return 1;}
 if(c==1||c==2){static const unsigned pages[]={0,1,2,3,4,7,6};unsigned i=0;while(i<7&&pages[i]!=(unsigned)screen)i++;if(i==7)i=0;screen=pages[(i+(c==1?6:1))%7];desktop_draw();return 1;}
 if(c==9){if(screen==7)api_tab=(api_tab+1)%4;else if(screen==4)settings_tab=(settings_tab+1)%5;else if(screen==3)network_tab=(network_tab+1)%4;else if(screen==2)model_tab=(model_tab+1)%4;else screen=(screen==6?0:6);desktop_draw();return 1;}
 if(c==27){screen=0;desktop_draw();return 1;}
 if(screen==1){
  if(c==8){if(chat_len){do{chat_len--;}while(chat_len&&((unsigned char)chat_prompt[chat_len]&0xc0)==0x80);chat_prompt[chat_len]=0;chat_update(1);}return 1;}
  if(c=='\n'||c=='\r'){
   if(chat_len){chat_has_usage=0;unsigned i=0;while(i<chat_len){chat_last[i]=chat_prompt[i];i++;}chat_last[i]=0;chat_len=0;chat_prompt[0]=0;
    if(!rest_chat_ready()){const char*m="No compatible chat model loaded.";i=0;while((chat_answer[i]=m[i]))i++;}
    else {unsigned prompt_length=i;chat_busy=1;chat_cancel=0;const char*m="Generating...";i=0;while((chat_answer[i]=m[i]))i++;desktop_draw();
     AiRequest request={chat_last,prompt_length,64,AI_ROUTE_LOCAL};AiResult result;
     AiStatus status=ai_provider_run(&user_provider,&local_backend,&request,chat_emit,&result);
     if(status==AI_OK){chat_input_tokens=result.input_tokens;chat_output_tokens=result.output_tokens;chat_has_usage=1;}
     else if(!chat_cancelled_by_user()||!chat_answer[0]){m=ai_provider_status(status);i=0;while((chat_answer[i]=m[i]))i++;}
     chat_busy=0;}
   }desktop_draw();return 1;
  }
  if((unsigned char)c>=32&&(unsigned char)c<127&&chat_len+1<sizeof chat_prompt){chat_prompt[chat_len++]=c;chat_prompt[chat_len]=0;chat_update(1);}return 1;
 }
 if(screen==7&&c>='1'&&c<='4'){api_tab=c-'1';desktop_draw();return 1;}
 if(screen==4&&settings_tab==4){unsigned scope=c=='f'||c=='F'?ADE_SCOPE_FILES:c=='d'||c=='D'?ADE_SCOPE_DIAGNOSTICS:c=='s'||c=='S'?ADE_SCOPE_SETTINGS:c=='w'||c=='W'?ADE_SCOPE_APPEARANCE:c=='c'||c=='C'?ADE_SCOPE_CHAT:0;if(scope){ade_broker_set_scope(&user_broker,&user_agent,scope,!(user_broker.allowed&scope));desktop_draw();return 1;}}
 if(screen==4&&(c=='b'||c=='B')&&settings_tab==0){dim_background=!dim_background;desktop_draw();return 1;}
 if(screen==4&&c>='1'&&c<='5'){settings_tab=c-'1';desktop_draw();return 1;}
 if(screen==3&&(c=='d'||c=='D')){network_dns_test();desktop_draw();return 1;}
 if(screen==3&&c>='1'&&c<='4'){network_tab=c-'1';desktop_draw();return 1;}
 if(screen==2&&(c=='l'||c=='L'||c=='u'||c=='U')){model_command(c=='l'||c=='L');desktop_draw();return 1;}
 if(screen==2&&c>='1'&&c<='4'){model_tab=c-'1';desktop_draw();return 1;}
 if(c=='f'||c=='F'){shell_launch(2);return 1;}
 if(c>='1'&&c<='6'){screen=c=='6'?6:c-'1';desktop_draw();return 1;}
 if(c=='t'||c=='T'){open_terminal();return 1;}return 1;
}

/* Software cursor: save only covered pixels, so motion never redraws the desktop. */
static uint32_t cursor_under[12*18];
static void cursor_restore(const UefiBoot*h){if(!mouse_saved)return;volatile uint32_t*f=(void*)h->fb;for(unsigned r=0;r<18;r++)for(unsigned c=0;c<12;c++)if((unsigned)mouse_x+c<h->width&&(unsigned)mouse_y+r<h->height)f[(uint64_t)(mouse_y+r)*h->stride+mouse_x+c]=cursor_under[r*12+c];mouse_saved=0;}
static void cursor_draw(const UefiBoot*h){volatile uint32_t*f=(void*)h->fb;for(unsigned r=0;r<18;r++)for(unsigned c=0;c<12;c++){if((unsigned)mouse_x+c>=h->width||(unsigned)mouse_y+r>=h->height)continue;uint64_t i=(uint64_t)(mouse_y+r)*h->stride+mouse_x+c;cursor_under[r*12+c]=f[i];if(c<=r/2&&r<16)f[i]=rgb(h,(c==0||c==r/2||r==15)?0x101a2b:0xffffff);}mouse_saved=1;}
void gop_mouse(int dx,int dy,unsigned buttons){
 const UefiBoot*h=uefi_boot;if((!desktop&&!terminal_mode)||!valid(h))return;
 if(mouse_x<0){mouse_x=(int)h->width/2;mouse_y=(int)h->height/2;}
 cursor_restore(h);mouse_x+=dx;mouse_y-=dy;if(mouse_x<0)mouse_x=0;if(mouse_y<0)mouse_y=0;if(mouse_x>=(int)h->width)mouse_x=(int)h->width-1;if(mouse_y>=(int)h->height)mouse_y=(int)h->height-1;
 /* The task shelf and dock are painted above windows. Captured drags still
    receive motion/release; only fresh presses are routed to shell controls. */
 int fresh=(buttons&1)&&!(mouse_buttons&1);
 if(desktop&&screen==0&&fresh&&!chat_busy&&shell_pointer(h,mouse_x,mouse_y)){mouse_buttons=buttons;cursor_draw(h);return;}
 int dock_x=((int)h->width-420)/2;
 int dock_press=desktop&&screen==0&&fresh&&h->width>=650&&h->height>=360&&mouse_x>=dock_x&&mouse_x<dock_x+420&&mouse_y>=(int)h->height-67&&mouse_y<(int)h->height-12;
 if(desktop&&screen==0&&fresh&&!chat_busy&&h->width>=650&&h->height>=360&&desktop_has_minimized()&&mouse_x>=dock_x&&mouse_x<dock_x+420&&mouse_y>=(int)h->height-105&&mouse_y<(int)h->height-73){
  int offset=mouse_x-dock_x-5;
  if(offset>=0&&offset<414&&offset%138<134&&mouse_y>=(int)h->height-102&&mouse_y<(int)h->height-76){
   unsigned id=(unsigned)(offset/138)+1;
   if(ade_window_restore_minimized(&desktop_windows,id)){shell_close();desktop_draw();}
  }
  mouse_buttons=buttons;cursor_draw(h);return;
 }
 /* The launcher is painted above windows; route its clicks first. */
 if(desktop&&screen==0&&!dock_press){
  int hit=ade_window_hit(&desktop_windows,mouse_x,mouse_y);
  int target=desktop_windows.dragging>=0?desktop_windows.dragging:(hit>=0?(int)desktop_windows.windows[hit].id:-1);
  AdeWindow before={0};int found=0;
  for(unsigned i=0;i<desktop_windows.count;i++)if((int)desktop_windows.windows[i].id==target&&desktop_windows.windows[i].visible){before=desktop_windows.windows[i];found=1;break;}
  /* Focus changes also invalidate the old/new active window decorations. */
  AdeWindow old_active={0};
  for(unsigned i=desktop_windows.count;i>0;i--)if(desktop_windows.windows[i-1].visible){old_active=desktop_windows.windows[i-1];break;}
  int shelf_before=desktop_has_minimized();
  int handled=ade_window_pointer(&desktop_windows,mouse_x,mouse_y,(buttons&1)!=0,(buttons&1)&&!(mouse_buttons&1),(int)h->width,(int)h->height);
  if(handled){
   if(found){
    damage_active=1;graphics_damage_init(&desktop_damage,h->width,h->height);
    graphics_damage_add(&desktop_damage,(GraphicsRect){before.x,before.y,before.w+4,before.h+7});
    for(unsigned i=0;i<desktop_windows.count;i++){AdeWindow q=desktop_windows.windows[i];if((int)q.id==target&&q.visible)graphics_damage_add(&desktop_damage,(GraphicsRect){q.x,q.y,q.w+4,q.h+7});}
    AdeWindow new_active={0};
    for(unsigned i=desktop_windows.count;i>0;i--)if(desktop_windows.windows[i-1].visible){new_active=desktop_windows.windows[i-1];break;}
    if(old_active.id!=new_active.id){
     AdeWindow focus[2]={old_active,new_active};
     for(unsigned i=0;i<2;i++){AdeWindow q=focus[i];if(q.visible)graphics_damage_add(&desktop_damage,(GraphicsRect){q.x,q.y,q.w+4,q.h+7});}
    }
   }
   /* Minimize can change the overlay outside the window damage rectangle. */
   if(shelf_before!=desktop_has_minimized()||(target>0&&ade_window_is_minimized(&desktop_windows,(unsigned)target)))damage_active=0;
   mouse_saved=0;desktop_draw();mouse_buttons=buttons;cursor_draw(h);return;
  }
  if((buttons&1)&&hit>=0){mouse_buttons=buttons;cursor_draw(h);return;}
 }
 if(chat_busy){
  if((buttons&1)&&!(mouse_buttons&1)){
   unsigned side=h->width>=800?225:135;
   if(mouse_x>=20&&mouse_x<(int)side-14&&mouse_y>=73&&mouse_y<73+8*42){int target=(mouse_y-73)/42;if(target!=5){screen=target==6?7:target==7?6:target;desktop_draw();}}
   else if(screen==1&&h->width>=1061&&h->height>=650){unsigned left=side+12,area=h->width-left-24,mainx=left+170,mainw=area-160-190-20;if(mouse_x>=(int)(mainx+mainw-65)&&mouse_x<(int)(mainx+mainw-12)&&mouse_y>=(int)h->height-105&&mouse_y<(int)h->height-63)chat_cancel=1;}
  }
  mouse_buttons=buttons;cursor_draw(h);return;
 }
 if((buttons&1)&&!(mouse_buttons&1)){
  if(screen==8&&file_write){unsigned side=h->width>=800?225:135,left=side+12,right=h->width>1050?235:0,area=h->width>left+right+24?h->width-left-right-24:0;if(area>=320&&h->height>=500)ws_pointer(left,area,h->height,mouse_x,mouse_y);desktop_draw();mouse_buttons=buttons;cursor_draw(h);return;}
  if(h->width>=900&&mouse_y>=7&&mouse_y<44&&mouse_x>=(int)h->width-90&&mouse_x<(int)h->width-8){
   if(qemu_power_supported()){if(power_confirm){unsigned short port=0x604,value=0x2000;__asm__ volatile("outw %0,%1"::"a"(value),"Nd"(port));power_confirm=0;}else power_confirm=1;status_draw(h);}
   mouse_buttons=buttons;cursor_draw(h);return;
  }
  power_confirm=0;
  if(screen==0&&h->width>=650&&h->height>=360){
   unsigned dx=(h->width-420)/2,dy=h->height-67;
   if(mouse_y>=(int)dy+7&&mouse_y<(int)dy+47&&mouse_x>=(int)dx+8&&mouse_x<(int)dx+416){
    unsigned slot=((unsigned)mouse_x-dx-8)/68;
    if(slot==0){shell_toggle(1);desktop_draw();}
    else if(slot==4){shell_close();open_terminal();mouse_buttons=buttons;return;}
    else if(slot==1){shell_toggle(4);desktop_draw();}
    else {static const int pages[]={0,1,2,3,0,4};if(slot<6){shell_close();screen=pages[slot];desktop_draw();}}
    mouse_buttons=buttons;cursor_draw(h);return;
   }
   if(mouse_x>=18&&mouse_x<155&&mouse_y>=70&&mouse_y<558){unsigned n=((unsigned)mouse_y-70)/61;if(n<8){shell_close();screen=0;if(n==0){desktop_window_open(3);desktop_draw();}else shell_launch(n-1);}mouse_buttons=buttons;cursor_draw(h);return;}   mouse_buttons=buttons;cursor_draw(h);return;
  }
  unsigned side=h->width>=800?225:135;int selected=-1;
  if(terminal_mode){
   if(mouse_x>=20&&mouse_x<(int)side-14&&mouse_y>=73&&mouse_y<73+8*42){int target=(mouse_y-73)/42;if(target!=5){terminal_mode=0;desktop=1;screen=target==6?7:target==7?6:target;input_epoch++;mouse_saved=0;desktop_draw();}}
   mouse_buttons=buttons;cursor_draw(h);return;
  }
  if(screen==8&&!file_live&&h->height>=500){unsigned left=side+12,right=h->width>1050?235:0,area=h->width>left+right+24?h->width-left-right-24:0;if(area>=320&&mouse_x>=(int)(left+32)&&mouse_x<(int)(left+area-32)&&mouse_y>=(int)h->height-70&&mouse_y<(int)h->height-40){if(mouse_x<(int)(left+area/2))live_mount();else ws_start();desktop_draw();mouse_buttons=buttons;cursor_draw(h);return;}}
  if(screen==8&&file_live&&h->height>=500){unsigned left=side+12,right=h->width>1050?235:0,area=h->width>left+right+24?h->width-left-right-24:0;
   if(area>=320&&mouse_x>=(int)(left+32)&&mouse_x<(int)(left+area-32)){
    if(live_files.preview_open&&mouse_y>=(int)h->height-126&&mouse_y<(int)h->height-100){
     unsigned offset=(unsigned)mouse_x-left-32,slot=offset/62;
     if(slot<4&&offset%62<54){const char keys[]={'p','n',1,2};gop_key(keys[slot]);}
     mouse_buttons=buttons;cursor_draw(h);return;
    }
    if(!live_files.preview_open&&mouse_y>=174&&mouse_y<210){gop_key('/');mouse_buttons=buttons;cursor_draw(h);return;}
    if(!live_files.preview_open&&mouse_y>=220&&mouse_y<(int)h->height-100){unsigned out[ADE_FILES_CAP],n=live_matches(out),idx=file_offset+(unsigned)(mouse_y-220)/36;if(idx<n){file_offset=idx;live_open();desktop_draw();}mouse_buttons=buttons;cursor_draw(h);return;}
    if(mouse_y>=(int)h->height-70&&mouse_y<(int)h->height-40){live_back();desktop_draw();mouse_buttons=buttons;cursor_draw(h);return;}
   }
  }
  if(screen==7&&h->width>=1061&&h->height>=650){unsigned left=side+12,area=h->width-left-24,mainw=area-232;
   if(mouse_y>=149&&mouse_y<187&&mouse_x>=(int)(left+5)&&mouse_x<(int)(left+mainw-5)){api_tab=((unsigned)mouse_x-left-5)/((mainw-10)/4);if(api_tab>3)api_tab=3;desktop_draw();mouse_buttons=buttons;cursor_draw(h);return;}
  }
  if(screen==4&&h->width>=1061&&h->height>=650){unsigned left=side+12,area=h->width-left-24;
   if(mouse_y>=150&&mouse_y<192&&mouse_x>=(int)(left+5)&&mouse_x<(int)(left+area-5)){settings_tab=((unsigned)mouse_x-left-5)/((area-10)/5);if(settings_tab>4)settings_tab=4;desktop_draw();mouse_buttons=buttons;cursor_draw(h);return;}
   if(settings_tab==4&&mouse_y>=310&&mouse_y<490&&mouse_x>=(int)(left+18)&&mouse_x<(int)(left+(area*55)/100-18)){
    unsigned row=(unsigned)(mouse_y-310)/36;
    if((mouse_y-310)%36<30){unsigned scope=1u<<row;ade_broker_set_scope(&user_broker,&user_agent,scope,!(user_broker.allowed&scope));desktop_draw();}
    mouse_buttons=buttons;cursor_draw(h);return;
   }
   if(settings_tab==0&&mouse_y>=405&&mouse_y<443&&mouse_x>=(int)(left+18)&&mouse_x<(int)(left+208)){dim_background=!dim_background;desktop_draw();mouse_buttons=buttons;cursor_draw(h);return;}
  }
  if(screen==2&&h->width>=1061&&h->height>=650){unsigned left=side+12,area=h->width-left-24,mainw=area-272;
   if(mouse_y>=149&&mouse_y<187&&mouse_x>=(int)(left+5)&&mouse_x<(int)(left+mainw-5)){model_tab=((unsigned)mouse_x-left-5)/((mainw-10)/4);if(model_tab>3)model_tab=3;desktop_draw();mouse_buttons=buttons;cursor_draw(h);return;}
   if((rest_model_source_available()||rest_qwen_context())&&mouse_y>=390&&mouse_y<428&&mouse_x>=(int)(left+mainw-150)&&mouse_x<(int)(left+mainw-30)){model_command(!rest_qwen_context());desktop_draw();mouse_buttons=buttons;cursor_draw(h);return;}
  }
  if(screen==1&&h->width>=1061&&h->height>=650){unsigned left=side+12,area=h->width-left-24,mainx=left+170,mainw=area-370;
   if(mouse_x>=(int)(left+9)&&mouse_x<(int)(left+151)&&mouse_y>=(int)h->height-100&&mouse_y<(int)h->height-64){chat_clear();desktop_draw();mouse_buttons=buttons;cursor_draw(h);return;}
   if(mouse_x>=(int)(mainx+mainw-65)&&mouse_x<(int)(mainx+mainw-12)&&mouse_y>=(int)h->height-105&&mouse_y<(int)h->height-63){gop_key('\n');mouse_buttons=buttons;cursor_draw(h);return;}
  }
  if(screen==3&&h->width>=800&&h->height>=650){unsigned left=side+12,area=h->width>left+24?h->width-left-24:0,right=left+(area-14)/2+14;
   if(mouse_y>=149&&mouse_y<187&&mouse_x>=(int)(left+5)&&mouse_x<(int)(left+area-5)){network_tab=((unsigned)mouse_x-left-5)/((area-10)/4);if(network_tab>3)network_tab=3;desktop_draw();mouse_buttons=buttons;cursor_draw(h);return;}
   if(mouse_y>=606&&mouse_y<641&&mouse_x>=(int)(right+20)&&mouse_x<(int)(right+190)){network_dns_test();desktop_draw();mouse_buttons=buttons;cursor_draw(h);return;}
  }
  if(mouse_x>=20&&mouse_x<(int)side-14&&mouse_y>=73&&mouse_y<73+8*42)selected=(mouse_y-73)/42;
  else if(screen==0&&mouse_y>=150&&mouse_y<300){unsigned left=side+12,right=h->width>1050?235:0,area=h->width>left+right+24?h->width-left-right-24:0;if(area>=120&&mouse_x>=(int)left&&mouse_x<(int)(left+area)){unsigned cw=(area-24)/4,col=((unsigned)mouse_x-left)/(cw+8);if(col<4)selected=(int)col+1;}}
  if(selected==5){if(screen==8)files_reset();open_terminal();mouse_buttons=buttons;return;}
  if(selected>=0&&selected<=7){if(screen==8)files_reset();screen=selected==6?7:selected==7?6:selected;mouse_saved=0;desktop_draw();}
 }
 mouse_buttons=buttons;cursor_draw(h);
}
