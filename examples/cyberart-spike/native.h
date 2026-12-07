/* SPDX-License-Identifier: GPL-3.0-only */
#include "../../lib/cyberart-fm1-adapter/native.h"
#include "street.h"

static void street_line(void *context, int32_t x0, int32_t y0,
                        int32_t x1, int32_t y1, uint16_t color)
{
    (void)context;
    cv_line(x0, y0, x1, y1, color);
}

/* UI thread only: BGIRL owns the graph, band buffer and LCD transfer. */
static void street_draw(uint32_t seed, uint32_t phase, int drop)
{
    uint32_t height = graph_h(), y = graph_y();
    for (uint32_t top = 0; top < height; top = cv_end) {
        cv_band(240, height, street_recipe.palette[0], top);
        cv_oy = 0;
        cfa_draw_lines(&street_recipe, 240, height, seed, phase, drop, street_line, 0);
        cv_blit(0, y);
    }
}
