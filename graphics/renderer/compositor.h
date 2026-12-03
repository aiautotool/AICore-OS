#ifndef AICORE_GRAPHICS_COMPOSITOR_H
#define AICORE_GRAPHICS_COMPOSITOR_H
#include "surface.h"
#define GRAPHICS_DAMAGE_LIMIT 8u
typedef struct {int32_t x,y,w,h;} GraphicsRect;
typedef struct {GraphicsRect rects[GRAPHICS_DAMAGE_LIMIT];unsigned count;int full;uint32_t width,height;} GraphicsDamage;
/* Caller owns all memory. Source and destination storage must not alias. */
void graphics_damage_init(GraphicsDamage *d,uint32_t width,uint32_t height);
void graphics_damage_add(GraphicsDamage *d,GraphicsRect r);
void graphics_damage_full(GraphicsDamage *d);
/* Copies only the damaged pixels, converting GOP formats if needed. */
int graphics_present(const GraphicsSurface *dst,const GraphicsSurface *src,const GraphicsDamage *d);
/* Source-over with constant opacity and a rounded corner mask. No heap access. */
int graphics_composite(const GraphicsSurface *dst,const GraphicsSurface *src,int32_t x,int32_t y,unsigned opacity,unsigned radius);
#endif
