/* SPDX-License-Identifier: GPL-3.0-only */
#define UI_LINT_LIMIT 12000
#define BGIRL_RENDER_LIBRARY
#include "../../felucca/tests/ui_render.c"
#undef main
#include <assert.h>
#include "native.h"

static uint16_t control[240 * 240];

static uint32_t capture(uint32_t seed, uint32_t phase, int drop, const char *out, const char *name)
{
    block_party_phase = (uint64_t)phase << 16;
    block_party_publish(1);
    uint32_t snapshot = BG_SNAPSHOT_LOAD(&block_party_state);
    assert((snapshot & BP_PHASE_MASK) == (phase >> 12));
    uint32_t top = graph_y() * 240, end = top + graph_h() * 240;
    street_draw(seed, phase, drop);
    assert(!memcmp(control, host_screen, top * sizeof(uint16_t)));
    assert(!memcmp(control + end, host_screen + end, (240 * 240 - end) * sizeof(uint16_t)));
    assert(swap16(host_screen[top + ((graph_h() - 1) * 19 / 255) * 240 + 127 * 239 / 255])
           == street_palette[2]);
    assert(swap16(host_screen[top + ((graph_h() - 1) * 222 / 255) * 240 + 30])
           == street_palette[phase < 2048 || drop ? 3 : 1]);
    if (name) write_ppm(out, "STREET", name);
    return fnv(2166136261u, host_screen + top, (end - top) * sizeof(uint16_t));
}

int main(int argc, char **argv)
{
    assert(argc == 2);
    for (int large = 0; large < 2; large++) {
        setup(S_HOME);
        ui_home_view = HV_SCOPE;
        ui.msg_t = 0;
        pal(UI_STUDIO_INDEX);
        ui_prefs = large ? PREF_LARGE : 0;
        cur_name = "street";
        draw(S_ENV);
        memcpy(control, host_screen, sizeof control);
        uint32_t first[8];
        for (uint32_t i = 0; i < NELEM(first); i++) {
            char name[32];
            snprintf(name, sizeof name, "%s-%u", large ? "large" : "normal", i);
            first[i] = capture(102, i * 1024, 0, argv[1], name);
            if (i) assert(first[i] != first[i - 1]);
        }
        for (uint32_t i = 0; i < NELEM(first); i++)
            assert(first[i] == capture(102, i * 1024, 0, argv[1], NULL));
        assert(first[0] != capture(2048, 0, 0, argv[1], NULL));
        assert(first[7] != capture(102, 7 * 1024, 1, argv[1], NULL));
        printf("%s graph=240x%u at y=%u; eight frames, deterministic replay, seed, DROP and unchanged controls PASS\n",
               large ? "LARGE" : "NORMAL", graph_h(), graph_y());
    }
}
