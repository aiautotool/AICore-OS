#ifndef AICORE_TEXT_FONT_H
#define AICORE_TEXT_FONT_H
#include "inter_font.h"
#include "inter_vietnamese.h"
typedef struct {const unsigned char *pixels; unsigned advance;} AdeGlyph;
/* Consume one Unicode scalar; malformed input consumes exactly one byte. */
static inline unsigned ade_text_next(const char **text){
 const unsigned char *p=(const unsigned char *)*text;
 unsigned c=*p,n,min;
 if(!c)return 0;
 *text+=1;
 if(c<128)return c;
 if(c>=0xc2&&c<=0xdf){n=1;min=0x80;c&=31;}
 else if(c>=0xe0&&c<=0xef){n=2;min=0x800;c&=15;}
 else if(c>=0xf0&&c<=0xf4){n=3;min=0x10000;c&=7;}
 else return 0xfffd;
 for(unsigned i=1;i<=n;i++){
  unsigned b=p[i];if((b&0xc0)!=0x80)return 0xfffd;
  c=(c<<6)|(b&63);
 }
 if(c<min||c>0x10ffff||(c>=0xd800&&c<=0xdfff))return 0xfffd;
 *text+=n;return c;
}
static inline AdeGlyph ade_text_glyph(unsigned c){
 if(c>=32&&c<=126)return (AdeGlyph){inter_font[c-32],inter_advance[c-32]};
 unsigned lo=0,hi=sizeof inter_vn/sizeof inter_vn[0];
 while(lo<hi){unsigned m=lo+(hi-lo)/2;if(inter_vn[m].code<c)lo=m+1;else hi=m;}
 if(lo<sizeof inter_vn/sizeof inter_vn[0]&&inter_vn[lo].code==c)
  return (AdeGlyph){inter_vn[lo].pixels,inter_vn[lo].advance};
 return (AdeGlyph){inter_font['?'-32],inter_advance['?'-32]};
}
static inline unsigned ade_text_width(const char *s){
 unsigned width=0;while(*s)width+=ade_text_glyph(ade_text_next(&s)).advance;return width;
}
/* Fits complete scalars only, reserving the 16px raster width of the last glyph. */
static inline unsigned ade_text_fit(const char *s,unsigned width,unsigned cap){
 const char *p=s;unsigned used=0,n=0;
 while(*p&&used+16<=width){
  const char *q=p;AdeGlyph g=ade_text_glyph(ade_text_next(&q));
  if((unsigned)(q-s)>cap)break;
  p=q;n=(unsigned)(p-s);used+=g.advance;
 }
 return n;
}
#endif
