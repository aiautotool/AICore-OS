#include "compositor.h"
#include <limits.h>
static int clip(GraphicsRect *r,uint32_t width,uint32_t height){
 if(r->w<=0||r->h<=0||width>INT32_MAX||height>INT32_MAX)return 0;
 int64_t x=r->x,y=r->y,ex=x+r->w,ey=y+r->h;
 if(x<0)x=0;
 if(y<0)y=0;
 if(ex>width)ex=width;
 if(ey>height)ey=height;
 if(ex<=x||ey<=y)return 0;
 *r=(GraphicsRect){(int32_t)x,(int32_t)y,(int32_t)(ex-x),(int32_t)(ey-y)};return 1;
}
void graphics_damage_init(GraphicsDamage *d,uint32_t w,uint32_t h){if(d)*d=(GraphicsDamage){.width=w,.height=h};}
void graphics_damage_full(GraphicsDamage *d){if(d){d->count=0;d->full=1;}}
static int touches(GraphicsRect a,GraphicsRect b){
 return a.x<=b.x+b.w&&b.x<=a.x+a.w&&a.y<=b.y+b.h&&b.y<=a.y+a.h;
}
static GraphicsRect unite(GraphicsRect a,GraphicsRect b){
 int x=a.x<b.x?a.x:b.x,y=a.y<b.y?a.y:b.y;
 int ex=a.x+a.w>b.x+b.w?a.x+a.w:b.x+b.w,ey=a.y+a.h>b.y+b.h?a.y+a.h:b.y+b.h;
 return (GraphicsRect){x,y,ex-x,ey-y};
}
void graphics_damage_add(GraphicsDamage *d,GraphicsRect r){
 if(!d||d->full||!clip(&r,d->width,d->height))return;
 for(unsigned i=0;i<d->count;){
  if(touches(r,d->rects[i])){r=unite(r,d->rects[i]);d->rects[i]=d->rects[--d->count];i=0;}
  else i++;
 }
 if(d->count==GRAPHICS_DAMAGE_LIMIT){graphics_damage_full(d);return;}
 d->rects[d->count++]=r;
}
static uint32_t swap(uint32_t v){return ((v&255u)<<16)|(v&0xff00u)|((v>>16)&255u);}
static uint32_t decode(const GraphicsSurface *s,uint32_t v){return s->pixel_format==0?swap(v):v&0xffffffu;}
static uint32_t encode(const GraphicsSurface *s,uint32_t v){return s->pixel_format==0?swap(v):v&0xffffffu;}
static int compatible(const GraphicsSurface *dst,const GraphicsSurface *src){
 return graphics_surface_valid(dst)&&graphics_surface_valid(src)&&dst->pixels!=src->pixels&&dst->width<=INT32_MAX&&dst->height<=INT32_MAX&&src->width<=INT32_MAX&&src->height<=INT32_MAX;
}
int graphics_present(const GraphicsSurface *dst,const GraphicsSurface *src,const GraphicsDamage *d){
 if(!compatible(dst,src)||!d||d->count>GRAPHICS_DAMAGE_LIMIT||dst->width!=src->width||dst->height!=src->height||d->width!=dst->width||d->height!=dst->height)return 0;
 unsigned count=d->full?1:d->count;
 for(unsigned i=0;i<count;i++){
  GraphicsRect r=d->full?(GraphicsRect){0,0,(int32_t)d->width,(int32_t)d->height}:d->rects[i];
  if(!clip(&r,d->width,d->height))continue;
  for(int y=r.y;y<r.y+r.h;y++)for(int x=r.x;x<r.x+r.w;x++){
   uint32_t p=src->pixels[(uint64_t)y*src->stride+x];
   dst->pixels[(uint64_t)y*dst->stride+x]=dst->pixel_format==src->pixel_format?p:encode(dst,decode(src,p));
  }
 }
 return 1;
}
static uint32_t blend(uint32_t a,uint32_t b,unsigned opacity){
 unsigned inv=255-opacity;
 unsigned r=(((a>>16)&255)*opacity+((b>>16)&255)*inv+127)/255;
 unsigned g=(((a>>8)&255)*opacity+((b>>8)&255)*inv+127)/255;
 unsigned v=((a&255)*opacity+(b&255)*inv+127)/255;
 return (r<<16)|(g<<8)|v;
}
static unsigned coverage(unsigned x,unsigned y,unsigned w,unsigned h,unsigned rad){
 if(!rad)return 16;
 unsigned dx=x<w-1-x?x:w-1-x,dy=y<h-1-y?y:h-1-y;
 if(dx>=rad||dy>=rad)return 16;
 unsigned n=0;int r=(int)rad*8;
 for(int sy=1;sy<8;sy+=2)for(int sx=1;sx<8;sx+=2){
  int a=r-(int)dx*8-sx,b=r-(int)dy*8-sy;if(a*a+b*b<=r*r)n++;
 }
 return n;
}
int graphics_composite(const GraphicsSurface *dst,const GraphicsSurface *src,int32_t x,int32_t y,unsigned opacity,unsigned radius){
 if(!compatible(dst,src)||opacity>255)return 0;
 if(!opacity)return 1;
 if(radius>64)radius=64;
 if(radius>src->width/2)radius=src->width/2;
 if(radius>src->height/2)radius=src->height/2;
 GraphicsRect r={x,y,(int32_t)src->width,(int32_t)src->height};
 if(!clip(&r,dst->width,dst->height))return 1;
 for(int yy=r.y;yy<r.y+r.h;yy++)for(int xx=r.x;xx<r.x+r.w;xx++){
  unsigned sx=(unsigned)((int64_t)xx-x),sy=(unsigned)((int64_t)yy-y);
  unsigned alpha=(opacity*coverage(sx,sy,src->width,src->height,radius)+8)/16;
  if(!alpha)continue;
  uint64_t di=(uint64_t)yy*dst->stride+xx;
  uint32_t p=src->pixels[(uint64_t)sy*src->stride+sx];
  if(alpha==255&&src->pixel_format==dst->pixel_format)dst->pixels[di]=p;
  else dst->pixels[di]=encode(dst,alpha==255?decode(src,p):blend(decode(src,p),decode(dst,dst->pixels[di]),alpha));
 }
 return 1;
}
