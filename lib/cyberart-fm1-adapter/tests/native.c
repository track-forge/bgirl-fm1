/* SPDX-License-Identifier: GPL-3.0-only */
#include "native.h"
#include "signal.h"
#include <assert.h>
#include <stddef.h>

typedef struct {
    int32_t x0, y0, x1, y1;
    uint16_t color;
} stroke;

typedef struct {
    stroke lines[4];
    unsigned count;
} pass;

static void collect(void *context, int32_t x0, int32_t y0,
                    int32_t x1, int32_t y1, uint16_t color)
{
    pass *output = context;
    assert(output->count < 4);
    output->lines[output->count++] = (stroke){ x0, y0, x1, y1, color };
}

static void expect(const pass *output, unsigned index, stroke wanted)
{
    assert(index < output->count);
    stroke actual = output->lines[index];
    assert(actual.x0 == wanted.x0 && actual.y0 == wanted.y0);
    assert(actual.x1 == wanted.x1 && actual.y1 == wanted.y1);
    assert(actual.color == wanted.color);
}

int main(void)
{
    pass output = {0};
    assert(signal_recipe.palette[0] == 0);
    cfa_draw_lines(&signal_recipe, 256, 256, 0, 2048, 0, collect, &output);
    assert(output.count == 4);
    expect(&output, 0, (stroke){0, 0, 255, 255, 2016});
    expect(&output, 1, (stroke){194, 128, 449, 128, 65535});
    expect(&output, 2, (stroke){-62, 128, 193, 128, 65535});
    expect(&output, 3, (stroke){64, 192, 192, 192, 65535});
    output.count = 0;
    cfa_draw_lines(&signal_recipe, 256, 256, 0, 2048 + (64u << 16), 1, collect, &output);
    expect(&output, 2, (stroke){-62, 128, 193, 128, 65535});
    expect(&output, 3, (stroke){64, 192, 192, 192, 63488});
    output.count = 0;
    cfa_draw_lines(&signal_recipe, 256, 256, 102, 2048, 0, collect, &output);
    assert(output.lines[2].x0 != -62);
}
