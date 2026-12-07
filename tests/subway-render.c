/* SPDX-License-Identifier: GPL-3.0-only */
#define BGIRL_STAGE_RENDER_MAIN stage_full_main
#include "stage-full-render.c"

static uint32_t graph_hash(void)
{
    return fnv(2166136261u,host_screen + graph_y()*240,graph_h()*240*sizeof(uint16_t));
}

static uint32_t readout_hash(void)
{
    uint32_t hash = fnv(2166136261u,host_screen,graph_y()*240*sizeof(uint16_t));
    uint32_t end = (graph_y()+graph_h())*240;
    return fnv(hash,host_screen+end,(240*240-end)*sizeof(uint16_t));
}

static uint32_t subway_frame(uint32_t phase, uint32_t seed)
{
    subway_seed = seed;
    block_party_phase = (uint64_t)phase << 16;
    subway_publish();
    draw(S_ENV);
    assert(sw_geometry.attempted < SW_CAP);
    assert(sw_geometry.count > 10);
    return graph_hash();
}

int main(int argc, char **argv)
{
    assert(argc == 2);
    const uint32_t phases[] = {0,2*65536+32768,3*65536+32768,4*65536,5*65536,
        5*65536+16384,7*65536,12*65536+32768,13*65536+32768,14*65536};
    const char *names[] = {"street","down-entry","down-exit","platform","train-a",
        "train-b","train-c","up-entry","up-exit","street-return"};
    unsigned max_attempts = 0, max_emitted = 0;
    for (int large = 0; large < 2; large++) {
        stage_setup(0); pal(UI_STUDIO_INDEX);
        ui_home_view = HV_SUBWAY;
        ui_prefs = large ? PREF_LARGE : 0;
        song.playing = 1;
        uint32_t hashes[NELEM(phases)];
        for (unsigned i = 0; i < NELEM(phases); i++) {
            hashes[i] = subway_frame(phases[i],0x106u);
            char name[64];
            snprintf(name,sizeof name,"%s-%02u-%s",large?"large":"normal",i,names[i]);
            write_ppm(argv[1],"SUBWAY",name);
            if (i) assert(hashes[i] != hashes[i-1]);
            printf("%s phase=%u hash=%08x\n",name,phases[i],hashes[i]);
        }
        uint32_t readouts = readout_hash();
        for (unsigned seed = 1; seed < 6; seed++) {
            for (int i = NELEM(phases)-1; i >= 0; i--) {
                uint32_t other = subway_frame(phases[i],seed);
                assert(other != hashes[i]);
                assert(readout_hash() == readouts);
                fm1_ms += (i % 2 ? 142u : 23u);
                assert(subway_frame(phases[i],0x106u) == hashes[i]);
            }
        }
        for (unsigned i = 0; i < 512; i++) {
            (void)subway_frame(i*2048,0x106u);
            if (sw_geometry.attempted > max_attempts) max_attempts = sw_geometry.attempted;
            if (sw_geometry.count > max_emitted) max_emitted = sw_geometry.count;
        }
        sw_route down = sw_journey(2u<<16), up = sw_journey(12u<<16);
        assert(down.level == 0 && down.target == -1 && sw_journey(4u<<16).level == down.target);
        assert(up.level == -1 && up.target == 0 && sw_journey(14u<<16).level == up.target);
        assert(sw_journey(64u<<16).level == 0);
        song.playing = 0;
        (void)subway_frame(phases[7],0x106u);
        uint32_t frozen = subway_graph.paints, frozen_hash = graph_hash();
        for (unsigned i = 0; i < 16; i++) { fm1_ms += 71; ui_draw(); }
        assert(subway_graph.paints == frozen && graph_hash() == frozen_hash);
    }
    printf("Native RGB565 PASS candidates=%u/%u emitted=%u cached=%zu state=%zu\n",
           max_attempts,SW_CAP,max_emitted,sizeof sw_geometry,sizeof subway_graph);
}
