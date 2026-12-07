/* SPDX-License-Identifier: GPL-3.0-only
 * Audio-owned Q32 bars; project replacement owns the same state with IRQ off.
 * UI reads only the aligned snapshot: six bar bits, four fractional bits and
 * one running bit. The 64-bar cycle wraps on a four-bar phrase boundary. */
enum { BP_PHASE_MASK = 1023u, BP_RUNNING = 1024u };
static uint64_t block_party_phase;
static uint32_t block_party_state;

/* Subway: Q16 bars modulo 64, transport and settled audio cues, plus
 * an epoch that distinguishes a phase reset from an ordinary wrap. */
enum {
    SUB_PHASE_MASK = (1u << 22) - 1u, SUB_RUNNING = 1u << 22,
    SUB_DROP = 1u << 23, SUB_SECTION = 1u << 24, SUB_EPOCH_MASK = 127u << 25
};
/* Audio-owned Q32 entry phase; valid only while the chain runs. */
static uint64_t subway_section_start;
static uint32_t subway_state, subway_epoch;
static void subway_publish(void);

static void block_party_publish(int running)
{
    uint32_t phase = (uint32_t)(block_party_phase >> 28) & BP_PHASE_MASK;
    BG_SNAPSHOT_STORE(&block_party_state, phase | (running ? BP_RUNNING : 0u));
}
