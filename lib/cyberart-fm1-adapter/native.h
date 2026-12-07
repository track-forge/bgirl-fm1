/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef CYBERART_FM1_ADAPTER_NATIVE_H
#define CYBERART_FM1_ADAPTER_NATIVE_H
#include <stdint.h>

typedef struct {
    const uint16_t *palette;
    const uint8_t (*segments)[6];
    uint32_t count;
} cfa_recipe;

/* The host clips signed coordinates to its surface/band and selects its rasterizer. */
typedef void (*cfa_line)(void *context, int32_t x0, int32_t y0,
                         int32_t x1, int32_t y1, uint16_t color);

/* Draw one pass over an already cleared surface/band. Width and height: 1–65535.
 * Only use validated/exported tables. Phase is unsigned Q16 bars, modulo 64 bars. */
static inline void cfa_draw_lines(const cfa_recipe *recipe, uint16_t width, uint16_t height,
                                  uint32_t seed, uint32_t phase, int drop,
                                  cfa_line line, void *context)
{
    int32_t offset = (((seed * UINT32_C(1664525) + UINT32_C(1013904223)) >> 24)
                      + (phase >> 10)) & 255;
    int32_t max_x = width - 1, max_y = height - 1;
    for (uint32_t i = 0; i < recipe->count; i++) {
        const uint8_t *segment = recipe->segments[i];
        uint32_t role = segment[1];
        if (role == 3 && !drop && (phase & 16383u) >= 2048)
            role = 1;
        uint16_t color = recipe->palette[role];
        int32_t y0 = segment[3] * max_y / 255;
        int32_t y1 = segment[5] * max_y / 255;
        int32_t x0 = segment[2], x1 = segment[4];
        if (segment[0]) {
            x0 -= offset;
            x1 -= offset;
            if (x0 < 0 || x1 < 0)
                line(context, (x0 + 256) * max_x / 255, y0,
                     (x1 + 256) * max_x / 255, y1, color);
        }
        if (x0 >= 0 || x1 >= 0)
            line(context, x0 * max_x / 255, y0, x1 * max_x / 255, y1, color);
    }
}
#endif
