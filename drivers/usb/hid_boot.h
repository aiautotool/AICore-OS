#ifndef AICORE_HID_BOOT_H
#define AICORE_HID_BOOT_H
#include <stddef.h>
#include <stdint.h>

/* Boot protocol reports only. The caller must select boot protocol on the
   interface before providing reports; arbitrary report descriptors differ. */
typedef struct { uint8_t modifiers,keys[6]; } HidBootKeyboard;
typedef void (*HidBootKeyEvent)(void *ctx,uint8_t usage,int pressed);
/* On rollover/error, malformed reports or invalid arguments, no events are
   emitted and the previous state is preserved. A report can append bytes. */
int hid_boot_keyboard(HidBootKeyboard*,const uint8_t*,size_t,HidBootKeyEvent,void*);
typedef struct { uint8_t buttons; int x,y; } HidBootMouse;
/* Mouse deltas use HID coordinates: positive y moves down. */
int hid_boot_mouse(const uint8_t*,size_t,HidBootMouse*);
typedef struct { uint8_t interface_number,protocol,endpoint,interval; uint16_t max_packet; } HidBootInterface;
/* Select the nth boot keyboard/mouse interface with an interrupt IN endpoint
   from a complete USB configuration descriptor. Reject malformed input. */
int hid_boot_find_interface(const uint8_t*,size_t,unsigned index,HidBootInterface*);
#endif
