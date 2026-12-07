/* SPDX-License-Identifier: GPL-3.0-only */
#include <stdint.h>
#include <time.h>

enum { QUANTA = 8192, AUDIO_CAP = QUANTA * 5, SCENE_CAP = 1024 };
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

int main(int argc, char **argv)
{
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
    measuring = 1;
    for (int i = 0; i < QUANTA; i++) {
#ifdef BGIRL_SUBWAY_COMPARE
        /* Schedule the identical web main-loop frame separately so it can
         * be timed without including audio IRQ or file writes. */
        web_last_frame = fm1_ms;
#endif
        web_render(128);
#ifdef BGIRL_SUBWAY_COMPARE
        if (fm1_ms - last_frame >= 15u) {
            last_frame += 15u;
            if (gestures && frames % 73u == 0) {
                for (uint32_t k = EN_K1; k <= EN_K4; k++)
                    web_enc(k, frames % 146u == 0 ? -4 : 4);
            }
            uint64_t start = nanos();
            web_frame();
            uint64_t duration = nanos() - start;
            /* SCENE_CAP is intentionally shared with the spike sampler; take
             * evenly spaced UI samples, including all scene families. */
            if ((frames++ & 1u) == 0) {
                assert(scene_count < SCENE_CAP);
                scene_times[scene_count++] = duration;
            }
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
    distribution("web UI frame", scene_times, scene_count);
#else
    distribution("incremental scene paint", scene_times, scene_count);
#endif
}
