#ifndef AICORE_GRAPHICS_SURFACE_H
#define AICORE_GRAPHICS_SURFACE_H
#include <stddef.h>
#include <stdint.h>

/* CPU-addressable 32-bit surface. Pixel format: 0 = RGB byte order,
 * 1 = BGR byte order (the UEFI GOP convention). No ownership is implied. */
typedef struct {
    volatile uint32_t *pixels;
    size_t bytes;
    uint32_t width, height, stride, pixel_format;
} GraphicsSurface;

int graphics_surface_valid(const GraphicsSurface *surface);
void graphics_fill_rect(const GraphicsSurface *surface, uint32_t x, uint32_t y,
                        uint32_t width, uint32_t height, uint32_t rgb);
#endif
