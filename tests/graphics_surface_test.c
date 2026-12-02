#include "surface.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

int main(void) {
    uint32_t p[22]; for (unsigned i=0;i<22;i++) p[i]=0xdeadbeef;
    GraphicsSurface s={p+1,20*sizeof(uint32_t),4,4,5,1};
    assert(graphics_surface_valid(&s));
    graphics_fill_rect(&s,2,2,UINT32_MAX,UINT32_MAX,0x123456);
    for(unsigned y=0;y<4;y++) for(unsigned x=0;x<5;x++)
        assert(p[1+y*5+x]==(y>=2 && x>=2 && x<4 ? 0x123456 : 0xdeadbeef));
    assert(p[0]==0xdeadbeef && p[21]==0xdeadbeef);
    s.pixel_format=0; graphics_fill_rect(&s,0,0,1,1,0x123456);assert(p[1]==0x563412);
    uint32_t copy[22];memcpy(copy,p,sizeof p);
    s.bytes--; assert(!graphics_surface_valid(&s));graphics_fill_rect(&s,0,0,4,4,0);
    assert(!memcmp(copy,p,sizeof p));
    s.bytes=20*sizeof(uint32_t);s.stride=3;assert(!graphics_surface_valid(&s));
    s.stride=5;s.pixel_format=2;assert(!graphics_surface_valid(&s));
    assert(!graphics_surface_valid(0));
    puts("PASS graphics surface validation, clipping, stride and GOP pixel formats");
}
