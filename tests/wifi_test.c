#include "wifi.h"
#include <assert.h>
#include <stdio.h>
static int match(uint16_t v,uint16_t d){return v==0x8086&&d==0x2723;}
static int scan(void *p){++*(int*)p;return 1;}
static int fail(void *p){(void)p;return 0;}
int main(void){
 WifiDevice w;int calls=0;WifiDriver d={"test",match,scan,&calls};const WifiDriver *drivers[]={&d};
 wifi_discover(&w,0,0,0,drivers,1);assert(w.state==WIFI_NO_DEVICE&&!wifi_scan_start(&w));
 wifi_discover(&w,1,0x8086,0x2723,0,0);assert(w.identity&&w.state==WIFI_UNSUPPORTED&&!wifi_scan_start(&w));
 wifi_discover(&w,1,0x1234,0x5678,drivers,1);assert(!w.identity&&w.state==WIFI_UNSUPPORTED);
 wifi_discover(&w,1,0x8086,0x2723,drivers,1);assert(w.state==WIFI_READY&&wifi_scan_start(&w)&&w.state==WIFI_SCANNING&&calls==1);
 assert(!wifi_scan_start(&w));d.start_scan=fail;wifi_discover(&w,1,0x8086,0x2723,drivers,1);assert(!wifi_scan_start(&w)&&w.state==WIFI_ERROR);
 puts("PASS Wi-Fi detection, driver selection and scan state");return 0;
}
