/* SPDX-License-Identifier: GPL-3.0-only */
#include "native.h"
#include <assert.h>
#include <stdio.h>

static void sample(ca_fm1_camera c, ca_fm1_point3 a, ca_fm1_point3 b)
{
    ca_fm1_pixels p = {-1,-1,-1,-1};
    int visible = ca_fm1_project(c,a,b,&p);
    if (visible) {
        assert(p.x0 >= 0 && p.x0 < c.w && p.x1 >= 0 && p.x1 < c.w);
        assert(p.y0 >= 0 && p.y0 < c.h && p.y1 >= 0 && p.y1 < c.h);
    } else assert(p.x0 == -1 && p.y0 == -1 && p.x1 == -1 && p.y1 == -1);
    printf("%d %d %d %d %d %d %d %d %d %d %d\n",
           a.x,a.y,a.z,b.x,b.y,b.z,visible,p.x0,p.y0,p.x1,p.y1);
}

int main(void)
{
    ca_fm1_camera c = {64,2048,240,100,120,45,100,45};
    ca_fm1_pixels p;
    assert(ca_fm1_project(c,(ca_fm1_point3){0,0,0},(ca_fm1_point3){0,0,4096},&p));
    assert(p.x0 == 120 && p.y0 == 45 && p.x1 == 120 && p.y1 == 45);
    ca_fm1_camera invalid = c;
    invalid.near_z = 0;
    assert(!ca_fm1_project(invalid,(ca_fm1_point3){0,0,64},(ca_fm1_point3){0,0,64},&p));
    sample(c,(ca_fm1_point3){-4096,0,64},(ca_fm1_point3){4096,0,64});
    sample(c,(ca_fm1_point3){0,-4096,64},(ca_fm1_point3){0,4096,64});
    sample(c,(ca_fm1_point3){0,0,65},(ca_fm1_point3){0,0,65});
    sample(c,(ca_fm1_point3){0,0,63},(ca_fm1_point3){0,0,63});
    sample(c,(ca_fm1_point3){0,0,2049},(ca_fm1_point3){0,0,2049});
    sample(c,(ca_fm1_point3){0,0,0},(ca_fm1_point3){0,0,4097});
    uint32_t state = 7321u;
    for (unsigned i = 0; i < 4096; i++) {
        int32_t v[6];
        for (unsigned k = 0; k < 6; k++) {
            state = state * 1664525u + 1013904223u;
            v[k] = (int32_t)((state >> 8) % 8193u) - 4096;
        }
        sample(c,(ca_fm1_point3){v[0],v[1],v[2]},(ca_fm1_point3){v[3],v[4],v[5]});
    }
}
