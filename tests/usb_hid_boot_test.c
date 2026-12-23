#include "hid_boot.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
typedef struct { unsigned count; uint8_t usage[32]; int pressed[32]; } Events;
static void event(void *ctx,uint8_t usage,int pressed){Events*e=ctx;assert(e->count<32);e->usage[e->count]=usage;e->pressed[e->count++]=pressed;}
int main(void){
 HidBootKeyboard k={0};Events e={0};uint8_t a[]={2,0xff,4,5,0,0,0,0,0xaa};
 assert(hid_boot_keyboard(&k,a,sizeof a,event,&e));
 assert(e.count==3&&e.usage[0]==0xe1&&e.pressed[0]&&e.usage[1]==4&&e.usage[2]==5);
 assert(hid_boot_keyboard(&k,a,8,event,&e)&&e.count==3); /* held keys do not repeat */
 uint8_t replace[]={0,0,5,6,0,0,0,0};
 assert(hid_boot_keyboard(&k,replace,8,event,&e));
 assert(e.count==6&&e.usage[3]==4&&!e.pressed[3]&&e.usage[4]==0xe1&&!e.pressed[4]&&e.usage[5]==6&&e.pressed[5]);
 HidBootKeyboard before=k;uint8_t rollover[]={0,0,1,1,1,1,1,1};
 assert(!hid_boot_keyboard(&k,rollover,8,event,&e)&&!memcmp(&before,&k,sizeof k)&&e.count==6);
 uint8_t duplicate[]={0,0,5,5,0,0,0,0};
 assert(!hid_boot_keyboard(&k,duplicate,8,event,&e)&&!memcmp(&before,&k,sizeof k));
 assert(!hid_boot_keyboard(&k,replace,7,event,&e)&&!memcmp(&before,&k,sizeof k));
 uint8_t empty[8]={0};assert(hid_boot_keyboard(&k,empty,8,event,&e));
 assert(e.count==8&&e.usage[6]==5&&!e.pressed[6]&&e.usage[7]==6&&!e.pressed[7]);
 HidBootMouse m={0};uint8_t mouse[]={0xfd,0x80,0x7f,9};
 assert(hid_boot_mouse(mouse,sizeof mouse,&m)&&m.buttons==5&&m.x==-128&&m.y==127);
 assert(!hid_boot_mouse(mouse,2,&m));
 /* Composite configuration: keyboard and mouse share one USB device. */
 uint8_t config[]={9,2,41,0,2,1,0,0x80,50,
  9,4,0,0,1,3,1,1,0, 7,5,0x81,3,8,0,10,
  9,4,1,0,1,3,1,2,0, 7,5,0x82,3,4,0,8};
 HidBootInterface iface={0};
 assert(hid_boot_find_interface(config,sizeof config,0,&iface)&&iface.interface_number==0&&iface.protocol==1&&iface.endpoint==0x81&&iface.max_packet==8);
 assert(hid_boot_find_interface(config,sizeof config,1,&iface)&&iface.interface_number==1&&iface.protocol==2&&iface.endpoint==0x82);
 assert(!hid_boot_find_interface(config,sizeof config,2,&iface));
 assert(!hid_boot_find_interface(config,sizeof config-1,0,&iface));
 config[25]=0;assert(!hid_boot_find_interface(config,sizeof config,0,&iface));
 puts("PASS USB boot HID descriptors, keyboard transitions, rollover, modifiers, mouse and bounds");return 0;
}
