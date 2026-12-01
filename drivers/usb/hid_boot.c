#include "hid_boot.h"
static int contains(const uint8_t *keys,uint8_t key){for(unsigned i=0;i<6;i++)if(keys[i]==key)return 1;return 0;}
int hid_boot_keyboard(HidBootKeyboard*s,const uint8_t*r,size_t len,HidBootKeyEvent emit,void*ctx){
 if(!s||!r||len<8||!emit)return 0;
 HidBootKeyboard next={0};next.modifiers=r[0];
 for(unsigned i=0;i<6;i++){
  uint8_t k=r[2+i];if(k>=1&&k<=3)return 0; /* rollover and POST errors */
  if(k&&contains(next.keys,k))return 0;
  next.keys[i]=k;
 }
 HidBootKeyboard old=*s;*s=next;
 /* Release before press so replacing six held keys cannot leave stale keys. */
 for(unsigned i=0;i<6;i++)if(old.keys[i]&&!contains(next.keys,old.keys[i]))emit(ctx,old.keys[i],0);
 for(unsigned i=0;i<8;i++)if((old.modifiers&(1u<<i))&&!(next.modifiers&(1u<<i)))emit(ctx,(uint8_t)(0xe0+i),0);
 for(unsigned i=0;i<8;i++)if(!(old.modifiers&(1u<<i))&&(next.modifiers&(1u<<i)))emit(ctx,(uint8_t)(0xe0+i),1);
 for(unsigned i=0;i<6;i++)if(next.keys[i]&&!contains(old.keys,next.keys[i]))emit(ctx,next.keys[i],1);
 return 1;
}
int hid_boot_mouse(const uint8_t*r,size_t len,HidBootMouse*out){
 if(!r||len<3||!out)return 0;
 out->buttons=r[0]&7;out->x=(r[1]&0x80)?(int)r[1]-256:r[1];out->y=(r[2]&0x80)?(int)r[2]-256:r[2];return 1;
}
/* Configuration descriptor traversal is bounded by both the received bytes
   and wTotalLength. Device enumeration and SET_PROTOCOL are separate work. */
int hid_boot_find_interface(const uint8_t*p,size_t len,unsigned index,HidBootInterface*out){
 if(!p||!out||len<9||p[0]<9||p[1]!=2)return 0;
 unsigned total=(unsigned)p[2]|(unsigned)p[3]<<8;if(total<9||total>len||p[0]>total)return 0;
 unsigned off=0,active=0,found=0,hit=0;HidBootInterface cur={0},selected={0};
 while(off<total){
  if(total-off<2)return 0;
  unsigned n=p[off],type=p[off+1];if(n<2||n>total-off)return 0;
  if(type==4){
   if(n<9)return 0;
   active=p[off+3]==0&&p[off+5]==3&&p[off+6]==1&&(p[off+7]==1||p[off+7]==2);
   cur.interface_number=p[off+2];cur.protocol=p[off+7];
  }else if(type==5){
   if(n<7)return 0;
   if(active){
    unsigned endpoint=p[off+2],attr=p[off+3],packet=(unsigned)p[off+4]|(unsigned)p[off+5]<<8,interval=p[off+6];
    unsigned minimum=cur.protocol==1?8:3;
    if((endpoint&0x80)&&(endpoint&15)&&(attr&3)==3&&(packet&0x7ff)>=minimum&&(packet&0x7ff)<=1024&&interval){
     cur.endpoint=(uint8_t)endpoint;cur.interval=(uint8_t)interval;cur.max_packet=(uint16_t)(packet&0x7ff);
     if(found++==index){selected=cur;hit=1;}active=0;
    }
   }
  }
  off+=n;
 }
 if(!hit)return 0;
 *out=selected;return 1;
}
