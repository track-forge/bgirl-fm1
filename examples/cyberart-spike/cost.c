/* SPDX-License-Identifier: GPL-3.0-only */
#include <stdint.h>
#include <time.h>

#ifdef SUBWAY_WATERFRONT_COMPARE
enum { QUANTA = 49152, SCENE_CAP = 8192 };
#else
enum { QUANTA = 8192, SCENE_CAP = 1024 };
#endif
enum { AUDIO_CAP = QUANTA * 5 };
static uint64_t irq_times[AUDIO_CAP], scene_times[SCENE_CAP];
static uint32_t irq_count, scene_count;
static int measuring;

static uint64_t nanos(void)
{
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (uint64_t)now.tv_sec * UINT64_C(1000000000) + now.tv_nsec;
}

static void probe(void (*run)(void))
{
    if (!measuring) {
        run();
        return;
    }
    uint64_t start = nanos();
    run();
    if (irq_count < AUDIO_CAP)
        irq_times[irq_count++] = nanos() - start;
}

#define BGIRL_HOST_AUDIO_PROBE probe
#define BGIRL_STAGE_COST_LIBRARY
#ifdef BGIRL_SUBWAY_COMPARE
#include <stage-full-cost.c>
#else
#include "../../tests/stage-full-cost.c"
#endif
#ifdef BGIRL_CYBERART_SPIKE
#include "native.h"
#endif

static int compare(const void *left, const void *right)
{
    uint64_t a = *(const uint64_t *)left, b = *(const uint64_t *)right;
    return a > b ? 1 : a < b ? -1 : 0;
}

static void distribution(const char *label, uint64_t *samples, uint32_t count)
{
    if (!count) return;
    qsort(samples, count, sizeof *samples, compare);
    printf("%s n=%u p50=%llu p95=%llu p99=%llu max=%llu ns\n", label, count,
           (unsigned long long)samples[count / 2], (unsigned long long)samples[count * 95 / 100],
           (unsigned long long)samples[count * 99 / 100], (unsigned long long)samples[count - 1]);
}

#ifdef SUBWAY_WAREHOUSE_COMPARE
enum { RETAINED_FIRST=2, RETAINED_END=30 };
static void warehouse_cohort(void)
{
    uint32_t checksum=2166136261u;
    for (uint32_t phase=RETAINED_FIRST*SW_BAR;phase<RETAINED_END*SW_BAR;phase+=512) {
#ifdef SUBWAY_WAREHOUSE_PARENT
        sw_route r=sw_journey(phase);
        int x=r.x;
#else
        sw_route r=sw_journey(phase+16*SW_BAR);
        int x=r.x-SW_INSERT;
#endif
        int sample[]={x,r.eye,r.place,r.target};
        for (unsigned i=0;i<NELEM(sample);i++)
            checksum=(checksum^(uint32_t)sample[i])*16777619u;
    }
    printf("retained route grid: %08x\n",checksum);
}
#endif

int main(int argc, char **argv)
{
#ifdef SUBWAY_WAREHOUSE_COMPARE
    warehouse_cohort();
    if (argc == 2 && !strcmp(argv[1],"--retained-grid")) return 0;
#endif
    assert(argc == 4);
    int mode = atoi(argv[1]), large = atoi(argv[2]);
    assert(mode >= 0 && mode <= 2 && (large == 0 || large == 1));
#ifndef BGIRL_SUBWAY_COMPARE
    phase_lifecycle();
#endif
    web_nor_erase();
    web_boot();
    blocks(700);
    assert(!web_bgirl_six_project(0));
    ui.home = 1;
    ui_home_view = HV_BLOCK_PARTY;
#ifdef BGIRL_SUBWAY_COMPARE
    subway_seed = 0x106;
    if (mode) ui_home_view = HV_SUBWAY;
#endif
    ui_prefs = large ? PREF_LARGE : 0;
    blocks(200);
    seq_start();

    char path[512];
    snprintf(path, sizeof path, "%s.pcm", argv[3]);
    FILE *pcm = fopen(path, "wb");
    assert(pcm);
#ifdef BGIRL_CYBERART_SPIKE
    uint32_t last_paint = fm1_ms;
    uint32_t last_word = UINT32_MAX;
    uint32_t captured = 0;
#elif !defined(BGIRL_SUBWAY_COMPARE)
    assert(mode == 0);
#endif
#ifdef BGIRL_SUBWAY_COMPARE
    uint32_t last_frame = fm1_ms;
    uint32_t frames = 0;
    int gestures = getenv("BGIRL_SUBWAY_GESTURES") != NULL;
#endif
#ifdef SUBWAY_LIGHTING_COMPARE
    uint64_t transition_max = 0;
    unsigned busy = 0, transitions = 0, heard = 0;
#ifdef SUBWAY_WAREHOUSE_COMPARE
    uint32_t retained=0, prev_word=BG_SNAPSHOT_LOAD(&subway_state);
#endif
#if defined(SUBWAY_WATERFRONT_COMPARE) && defined(SUBWAY_ROUTE_PLACE) && !defined(SUBWAY_WAREHOUSE_COMPARE)
    uint32_t route_coverage = 0;
#endif
    assert(NTRK == 6);
#endif
    measuring = 1;
    for (int i = 0; i < QUANTA; i++) {
#ifdef BGIRL_SUBWAY_COMPARE
        /* Schedule the identical web main-loop frame separately so it can
         * be timed without including audio IRQ or file writes. */
        web_last_frame = fm1_ms;
#endif
        web_render(128);
#ifdef SUBWAY_LIGHTING_COMPARE
        for (unsigned t = 0; t < NTRK; t++)
            if (web_bgirl_six_info(13,t)) heard |= 1u << t;
#endif
#ifdef BGIRL_SUBWAY_COMPARE
        if (fm1_ms - last_frame >= 15u) {
            last_frame += 15u;
            if (gestures && frames % 73u == 0) {
                for (uint32_t k = EN_K1; k <= EN_K4; k++)
                    web_enc(k, frames % 146u == 0 ? -4 : 4);
            }
#ifdef SUBWAY_LIGHTING_COMPARE
            uint32_t paints_before = subway_graph.paints;
            uint32_t blits_before = blits;
#endif
#ifdef SUBWAY_WAREHOUSE_COMPARE
            /* Feed corresponding route coordinates while preserving the
             * published music word, actual UI gestures and the PCM path. */
            uint32_t word=BG_SNAPSHOT_LOAD(&subway_state);
            retained=(retained+(((word-prev_word)&SUB_PHASE_MASK)<<subway_ui.rate))%(64u*SW_BAR);
            prev_word=word;
            /* Same half-open retained street/platform/waterfront interval:
             * parent [2,30), candidate [18,46). At candidate bar 46
             * the street starts revealing the west warehouse opening. */
            int comparable=!mode || (retained>=2*RETAINED_FIRST*SW_BAR &&
                                     retained<2*RETAINED_END*SW_BAR);
            if (mode) {
                subway_ui.active=subway_ui.initialized=1;
                subway_ui.last_word=word;
                subway_ui.distance=retained;
#ifndef SUBWAY_WAREHOUSE_PARENT
                subway_ui.distance+=32*SW_BAR;
#endif
            }
#endif
            uint64_t start = nanos();
            web_frame();
#ifdef BGIRL_PAINT_NEGATIVE_CONTROL
            /* Candidate-only test injection; no firmware code or outputs change. */
            if (mode && subway_graph.paints != paints_before) {
                uint64_t until = nanos() + UINT64_C(100000);
                while (nanos() < until) { }
            }
#endif
            uint64_t duration = nanos() - start;
#ifdef SUBWAY_LIGHTING_COMPARE
            frames++;
            if (mode ? subway_graph.paints != paints_before : blits != blits_before) {
                busy++;
                /* Discard the first eight busy paints in both revisions. */
                if (busy > 8
#ifdef SUBWAY_WAREHOUSE_COMPARE
                    && comparable
#endif
                ) {
                    assert(scene_count < SCENE_CAP);
                    scene_times[scene_count++] = duration;
                    sw_route route = sw_journey(subway_ui.distance >> 1);
                    #if defined(SUBWAY_WATERFRONT_COMPARE) && defined(SUBWAY_ROUTE_PLACE) && !defined(SUBWAY_WAREHOUSE_COMPARE)
                    if (mode) route_coverage |= 1u << ((subway_ui.distance >> 1) / SW_BAR);
#endif
#ifdef SUBWAY_ROUTE_PLACE
                    if (mode && route.place != route.target) {
#else
                    if (mode && route.level != route.target) {
#endif
                        transitions++;
                        if (duration > transition_max) transition_max = duration;
                    }
                }
            }
#else
            /* SCENE_CAP is intentionally shared with the spike sampler; take
             * evenly spaced UI samples, including all scene families. */
            if ((frames++ & 1u) == 0) {
                assert(scene_count < SCENE_CAP);
                scene_times[scene_count++] = duration;
            }
#endif
        }
#endif
        assert(fwrite(out_l, sizeof(float), 128, pcm) == 128);
        assert(fwrite(out_r, sizeof(float), 128, pcm) == 128);
#ifdef BGIRL_CYBERART_SPIKE
        if (mode && i % 12 == 0)
            captured ^= web_spike_status() ^ web_spike_phase();
        if (mode == 2 && fm1_ms - last_paint >= 67u) {
            uint32_t word = BG_SNAPSHOT_LOAD(&block_party_state);
            if (word == last_word) continue;
            last_word = word;
            last_paint = fm1_ms;
            uint64_t start = nanos();
            street_draw(102, (word & BP_PHASE_MASK) << 12, drop_active());
            assert(scene_count < SCENE_CAP);
            scene_times[scene_count++] = nanos() - start;
        }
#endif
    }
    measuring = 0;
    fclose(pcm);
    seq_stop();
    assert(!project_save(0));
    project_store_t actual;
    assert(st_load(OBJ_PROJECT0, &actual, sizeof actual) == sizeof actual);
    snprintf(path, sizeof path, "%s.project", argv[3]);
    FILE *project = fopen(path, "wb");
    assert(project && fwrite(&actual, sizeof actual, 1, project) == 1);
    fclose(project);
    printf("mode=%d large=%d frames=%u persisted=%zu canvas=%zu\n",
           mode, large, QUANTA * 128, sizeof actual, sizeof cv_px);
#ifdef BGIRL_CYBERART_SPIKE
    printf("table=%zu bytes snapshot checksum=%u\n",
           sizeof street_palette + sizeof street_segments, captured);
#endif
    distribution("half-buffer IRQ", irq_times, irq_count);
#ifdef BGIRL_SUBWAY_COMPARE
    printf("web UI frames=%u blits=%u blit_pixels=%llu\n",frames,blits,(unsigned long long)pixels);
    printf("subway paints=%u state+geometry=%zu\n",subway_graph.paints,
           sizeof subway_graph + sizeof sw_geometry + sizeof subway_state + sizeof subway_seed
#ifdef SUBWAY_VIEWPORT_COMPARE
           + sizeof subway_ui + sizeof subway_epoch
#endif
           );
#ifdef SUBWAY_LIGHTING_COMPARE
    assert(heard == (1u << NTRK)-1 && scene_count > 30 && (!mode || transitions));
#if defined(SUBWAY_WATERFRONT_COMPARE) && defined(SUBWAY_ROUTE_PLACE) && !defined(SUBWAY_WAREHOUSE_COMPARE)
    if (mode) {
        printf("route bars visited=%08x\n",route_coverage);
        assert(route_coverage == UINT32_MAX);
    }
#endif
    printf("active_tracks=%02x busy=%u transitions=%u transition_max=%llu ns\n",
           heard,busy,transitions,(unsigned long long)transition_max);
    distribution("busy UI paint",scene_times,scene_count);
    printf("busy samples (ns):");
    for (unsigned i = 0; i < scene_count; i++)
        printf(" %llu",(unsigned long long)scene_times[i]);
    putchar('\n');
#else
    distribution("web UI frame", scene_times, scene_count);
#endif
#else
    distribution("incremental scene paint", scene_times, scene_count);
#endif
#if defined(SUBWAY_WAREHOUSE_COMPARE) && !defined(SUBWAY_WAREHOUSE_PARENT)
    if (mode && !gestures) {
        const unsigned starts[]={184,0,5,61,0}, ends[]={192,5,61,69,192};
        const char *const names[]={"warehouse west approach","warehouse entry","warehouse hold","warehouse exit","warehouse full cycle"};
        for (unsigned j=0;j<NELEM(starts);j++) {
            scene_count=0;
            for (uint32_t phase=starts[j]*(SW_BAR/4);phase<ends[j]*(SW_BAR/4);phase+=SW_BAR/32) {
                BG_SNAPSHOT_STORE(&subway_state,SUB_RUNNING|phase|((phase&SW_BAR)?SUB_DROP:0));
                subway_ui.initialized=0;
                ui.force=1;
                uint64_t start=nanos();
                draw_subway();
                assert(!sw_geometry.dropped && !sw_lighting.overflow);
                scene_times[scene_count++]=nanos()-start;
            }
            distribution(names[j],scene_times,scene_count);
        }
    }
#endif

}
