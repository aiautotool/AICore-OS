#include "text_font.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void){
 const char *p="Mở tệp";assert(ade_text_next(&p)=='M');assert(ade_text_next(&p)==0x1edf);
 assert(ade_text_next(&p)==' ');assert(ade_text_next(&p)=='t');assert(ade_text_next(&p)==0x1ec7);
 assert(ade_text_next(&p)=='p'&&!*p);
 p="\xe1";assert(ade_text_next(&p)==0xfffd&&!*p);
 p="\xed\xa0\x80";assert(ade_text_next(&p)==0xfffd);
 p="😀";assert(ade_text_next(&p)==0x1f600&&!*p);
 assert(ade_text_glyph(0x1edf).pixels!=ade_text_glyph('?').pixels);
 assert(ade_text_glyph(0x1ec7).pixels!=ade_text_glyph('?').pixels);
 assert(ade_text_glyph(0x1f600).pixels==ade_text_glyph('?').pixels);
 assert(ade_text_fit("ở",16,2)==0);
 assert(ade_text_fit("ở",16,3)==3);
 assert(ade_text_fit("Mở",16,20)==1);
 assert(ade_text_width("Mở")==ade_text_glyph('M').advance+ade_text_glyph(0x1edf).advance);
 for(unsigned i=0;i<sizeof inter_vn/sizeof inter_vn[0];i++){
  if(i)assert(inter_vn[i-1].code<inter_vn[i].code);
  assert(inter_vn[i].advance>0&&inter_vn[i].advance<=16);
  unsigned ink=0;for(unsigned j=0;j<168;j++)ink|=inter_vn[i].pixels[j];assert(ink);
 }
 puts("PASS native UTF-8 glyph lookup, widths and scalar-safe clipping");
 return 0;
}
