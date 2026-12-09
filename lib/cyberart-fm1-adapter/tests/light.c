/* SPDX-License-Identifier: GPL-3.0-only */
#include <stdio.h>
#include "native.h"

int main(void)
{
    const ca_fm1_light lights[] = {
        {-6,-4,40,32,0xfe45,5}, {14,13,23,17,0x77ff,2},
        {8,8,1,1,0xffff,20}, {0,0,2,32,0,0},
        {0,0,41,32,0,5}, {1,1,0,0,0,5},
    };
    for (unsigned i = 0; i < sizeof lights / sizeof lights[0]; i++) {
        for (int y = -6; y < 36; y++)
            for (int x = -8; x < 44; x++)
                putchar('0' + ca_fm1_light_alpha(lights[i],x,y));
        putchar('\n');
    }
}
