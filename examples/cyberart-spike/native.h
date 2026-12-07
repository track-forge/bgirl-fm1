/* SPDX-License-Identifier: GPL-3.0-only */
#include "street.h"

/* UI thread only. Reuse the existing band canvas and line primitive. */
static void street_draw(uint32_t seed, uint32_t phase, int drop)
{
    uint32_t height = graph_h(), y = graph_y();
    int32_t offset = ((seed * UINT32_C(1664525) + UINT32_C(1013904223)) >> 24)
                     + (phase >> 10);
    offset &= 255;
    for (uint32_t top = 0; top < height; top = cv_end) {
        cv_band(240, height, street_palette[0], top);
        cv_oy = 0;
        for (uint32_t i = 0; i < NELEM(street_segments); i++) {
            const uint8_t *segment = street_segments[i];
            uint32_t role = segment[1];
            if (role == 3 && !drop && (phase & 16383u) >= 2048)
                role = 1;
            int32_t y0 = segment[3] * (height - 1) / 255;
            int32_t y1 = segment[5] * (height - 1) / 255;
            int32_t x0 = segment[2], x1 = segment[4];
            if (segment[0]) {
                x0 -= offset;
                x1 -= offset;
                if (x0 < 0 || x1 < 0)
                    cv_line((x0 + 256) * 239 / 255, y0, (x1 + 256) * 239 / 255,
                            y1, street_palette[role]);
            }
            if (x0 >= 0 || x1 >= 0)
                cv_line(x0 * 239 / 255, y0, x1 * 239 / 255, y1, street_palette[role]);
        }
        cv_blit(0, y);
    }
}
