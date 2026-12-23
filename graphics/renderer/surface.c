#include "surface.h"

int graphics_surface_valid(const GraphicsSurface *s) {
    if (!s || !s->pixels || !s->width || !s->height ||
        s->stride < s->width || s->pixel_format > 1) return 0;
    return (uint64_t)s->stride * s->height <= (uint64_t)s->bytes / sizeof(uint32_t);
}

void graphics_fill_rect(const GraphicsSurface *s, uint32_t x, uint32_t y,
                        uint32_t width, uint32_t height, uint32_t rgb) {
    if (!graphics_surface_valid(s) || x >= s->width || y >= s->height) return;
    if (width > s->width - x) width = s->width - x;
    if (height > s->height - y) height = s->height - y;
    uint32_t color = s->pixel_format == 0
        ? ((rgb & 255u) << 16) | (rgb & 0xff00u) | ((rgb >> 16) & 255u)
        : rgb;
    for (uint32_t row = 0; row < height; ++row)
        for (uint32_t col = 0; col < width; ++col)
            s->pixels[(uint64_t)(y + row) * s->stride + x + col] = color;
}
