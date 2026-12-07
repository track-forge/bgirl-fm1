/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* A song uses the sequences of four saved projects, with the current sounds.
 * Sources are copied in the main loop before PLAY. The ISR changes only their
 * index and five timing parameters; the editable steps stay untouched.
 *
 * Lanes (1.2): a section (a row) names the slot each track plays (core.h chain_row_t). Each track reads its steps (with
 * CHANCE, RATCH, NUDGE), its automation and locks, LEN / DIV / SWING / GATE and QUANTIZE from its own slot's copy for
 * that track only; all four slots in use are copied before PLAY (chain_prepare: the four sources were there already
 * for whole rows, so lanes cost no more RAM). Sections keep one boundary for all four tracks: a section lasts `repeat`
 * loops of its clock track (chain_clock): the first track that is not silent there (track 1 when it plays: every song
 * before lanes counts as it did), or, every track silent, a 4/4 bar (CHAIN_SIL_*). At each section all four tracks
 * start together from their step 1, as rows always did.
 * A silent track ("-", CHAIN_SILENT) plays nothing in that section: at its start the track's sequenced notes are
 * released (seq_release, as at every section) and its automation goes back to the sound's own values (motion_restore);
 * no step, automation or lock of any slot plays there. Live keys and the arp still play it (the sound stays). */
typedef struct {
    step_t step[NTRK][NSTEP];
    int16_t timing[NTRK][4];
    uint8_t qnt[NTRK];                       /* each track's QUANTIZE (P_SQNT) as saved */
    motion_store_t motion;
} chain_pattern_t;
static chain_config_t chain_config;
static struct {
    chain_pattern_t source[4];
    chain_config_t config;
    int16_t timing[NTRK][4];                 /* the editable LEN DIV SWING GATE and QUANTIZE, back on STOP */
    uint8_t qnt[NTRK];
    volatile uint8_t armed, running, row, remaining;
    uint8_t lane[NTRK];                      /* the slot each track plays in this section, CHAIN_SILENT none */
    uint8_t clk;                             /* the track whose loop counts the section (chain_clock) */
    uint8_t rec;
    uint32_t carry;
} chain;
/* One writer per mailbox: the panel writes requests, transport publishes status.
 * Status is zero when stopped; its low 24 bits describe the playing row, and
 * its high byte acknowledges the last panel request. Epoch changes occur only
 * between runs, while status is zero. An interrupted panel write is harmless:
 * it retains the old epoch and the next run ignores it. */
#define CHAIN_NO_TARGET CHAIN_ROWS
#define CHAIN_STATUS_MASK 0xffffffu
#define CHAIN_SERIAL_SHIFT 5u
#define CHAIN_EPOCH_SHIFT 13u
#define CHAIN_EPOCH_STEP (1u << CHAIN_EPOCH_SHIFT)
static uint32_t chain_request, chain_epoch, chain_status;
static uint8_t chain_target, chain_ack;

/* DROP has its own panel mailbox. A generation covers one eligible phase,
 * not just one run: a detent interrupted by entry or return cannot rearm it. */
enum { DROP_STOPPED, DROP_IDLE, DROP_ARMED, DROP_ACTIVE, DROP_UNAVAILABLE, DROP_ACTIVE_END };
#define DROP_FIRST_LANE 2u
#define DROP_PHASE_MASK 7u
#define DROP_TAG_STEP 256u
static uint32_t drop_request, drop_status, drop_seen, drop_tag, chain_view;
static uint8_t drop_phase;
static int drop_active(void) { return drop_phase == DROP_ACTIVE || drop_phase == DROP_ACTIVE_END; }
static int chain_can_continue(void)
{
    return chain_target != CHAIN_NO_TARGET || chain.remaining > 1u ||
           chain.row + 1u < chain.config.count;
}

static int chain_drop_turn(int32_t detents)
{
    uint32_t status = BG_SNAPSHOT_LOAD(&drop_status);
    uint32_t phase = status & DROP_PHASE_MASK;
    if (phase == DROP_STOPPED)
        return 0;
    if (phase != DROP_ACTIVE && phase != DROP_ACTIVE_END) {
        uint32_t serial = BG_SNAPSHOT_LOAD(&drop_request);
        serial = (serial + 2u) & (DROP_TAG_STEP - 2u);
        BG_SNAPSHOT_STORE(&drop_request, (status & ~(DROP_TAG_STEP - 1u)) | serial | (detents > 0));
    }
    return 1;
}

static void drop_reset(uint8_t phase)
{
    drop_phase = phase;
    drop_tag += DROP_TAG_STEP;
}

static void drop_publish(void)
{
    BG_SNAPSHOT_STORE(&drop_status, drop_tag | drop_phase);
}


static uint32_t chain_now(uint32_t status) { return status & 15u; }
static uint32_t chain_count(uint32_t status) { return ((status >> 4) & 15u) + 1u; }
static uint32_t chain_left(uint32_t status) { return ((status >> 8) & 15u) + 1u; }
static uint32_t chain_total(uint32_t status) { return ((status >> 12) & 15u) + 1u; }
static uint32_t chain_clock_label(uint32_t status) { return (status >> 16) & 7u; }
static uint32_t chain_next(uint32_t status) { return (status >> 19) & 31u; }
static uint32_t chain_status_read(void) { return BG_SNAPSHOT_LOAD(&chain_status); }

static void chain_publish(void)
{
    uint32_t clock = chain.lane[chain.clk] == CHAIN_SILENT ? NTRK : chain.clk;
    uint32_t total = chain.config.row[chain.row].repeat;
    uint32_t status = chain.row | ((chain.config.count - 1u) << 4) |
        ((chain.remaining - 1u) << 8) | ((total - 1u) << 12) |
        (clock << 16) | ((uint32_t)chain_target << 19) | ((uint32_t)chain_ack << 24);
    BG_SNAPSHOT_STORE(&chain_status, status);
    BG_SNAPSHOT_STORE(&chain_view, (status & CHAIN_STATUS_MASK) | ((uint32_t)drop_phase << 24));
}

/* A rapid detent composes with the previous unacknowledged request, not the
 * last audio frame. The transport never writes back into the request word. */
static int chain_queue_turn(int32_t detents)
{
    uint32_t epoch = BG_SNAPSHOT_LOAD(&chain_epoch);
    uint32_t status = chain_status_read();
    uint32_t prev = BG_SNAPSHOT_LOAD(&chain_request);
    uint32_t ack = status >> 24, serial = (prev >> CHAIN_SERIAL_SHIFT) & 255u;
    uint32_t current = chain_now(status), next = chain_next(status);
    int32_t target;
    if (epoch != BG_SNAPSHOT_LOAD(&chain_epoch))
        return 1;
    if (!status)
        return 0;
    if ((prev & ~(CHAIN_EPOCH_STEP - 1u)) == epoch && serial != ack)
        next = prev & 31u;
    target = (int32_t)(next < CHAIN_ROWS ? next : current);
    if (detents < -target)
        target = 0;
    else if (detents >= (int32_t)chain_count(status) - target)
        target = (int32_t)chain_count(status) - 1;
    else
        target += detents;
    serial = (serial + 1u) & 255u;
    if (serial == ack)
        serial = (serial + 1u) & 255u;
    /* Resolve cancellation against the audio-owned row: a wrap may interrupt
     * this turn after the panel reads NOW but before it publishes the request. */
    BG_SNAPSHOT_STORE(&chain_request, epoch | (serial << CHAIN_SERIAL_SHIFT) | (uint32_t)target);
    return 1;
}

/* a silent lane: its steps (empty: nothing plays) and its timing (a 4/4 bar of 1/16: the section's length when every
 * track is silent) */
static const step_t chain_silent[NSTEP] = {{{0}}};
#define CHAIN_SIL_LEN 16
#define CHAIN_SIL_DIV 2                      /* 1/16 */

static void seq_release(track_t *t);
static void seq_stop(void);
static void seq_song_jump_release(track_t *t);
static uint32_t div_samples(uint32_t div);
static uint32_t step_samples(const track_t *t, uint32_t period, uint32_t idx);

static chain_row_t chain_row_of(uint32_t slot, uint32_t repeat)   /* a section with all four tracks on one slot */
{
    chain_row_t r;
    memset(r.slot, (int)slot, sizeof r.slot);
    r.repeat = (uint8_t)repeat;
    return r;
}
static void chain_defaults(chain_config_t *c)
{
    uint32_t i;
    memset(c, 0, sizeof *c);
    for (i = 0; i < CHAIN_ROWS; i++)
        c->row[i].repeat = 1;
}
static int chain_valid(const chain_config_t *c)
{
    uint32_t i, k;
    if (c->count > CHAIN_ROWS)
        return 0;
    for (i = 0; i < c->count; i++) {
        for (k = 0; k < NTRK; k++)
            if (c->row[i].slot[k] > CHAIN_SILENT)
                return 0;
        if (!c->row[i].repeat || c->row[i].repeat > 16u)
            return 0;
    }
    return 1;
}
/* the chain of FUN6..FUN9 (rows {slot, repeat}) -> today's: each row a section with the four tracks on its slot. 0: not
 * a valid one (as chain_valid then) */
static int chain_from_v9(chain_config_t *c, const chain_v9_t *o)
{
    uint32_t i;
    chain_defaults(c);
    if (o->count > CHAIN_ROWS)
        return 0;
    for (i = 0; i < o->count; i++) {
        if (o->row[i].slot >= 4u || !o->row[i].repeat || o->row[i].repeat > 16u)
            return 0;
        c->row[i] = chain_row_of(o->row[i].slot, o->row[i].repeat);
    }
    c->count = o->count;
    return 1;
}
/* the track whose loops count section r's length: the first one not silent; every track silent: track 1 (a bar) */
static uint32_t chain_clock(const chain_row_t *r)
{
    uint32_t k;
    for (k = 0; k < NTRK; k++)
        if (r->slot[k] < CHAIN_SILENT)
            return k;
    return 0;
}
/* a track parameter a playing song sets from its slots (the editor and the pages leave it alone meanwhile) */
static int chain_owns(uint32_t id) { return (id >= P_SLEN && id <= P_SGATE) || id == P_SQNT; }
static const step_t *seq_steps(const track_t *t)
{
    uint32_t k = (uint32_t)(t - trk), s;
    if (!chain.running)
        return t->step;
    s = chain.lane[k];
    return s < 4u ? chain.source[s].step[k] : chain_silent;
}
static void motion_restore(track_t *t);
/* a section starts (chain_start, chain_tick: once a section, not per block; not inlined: off the audio ISR's loop) */
static __attribute__((noinline)) void chain_apply(int manual, int drop_boundary)
{
    uint32_t i;
    const chain_row_t *r = &chain.config.row[chain.row];
    subway_section_start = block_party_phase;
    chain.clk = (uint8_t)chain_clock(r);
    for (i = 0; i < NTRK; i++) {
        track_t *t = &trk[i];
        uint32_t s = r->slot[i];
        chain.lane[i] = (uint8_t)(s < 4u ? s : CHAIN_SILENT);
        if (manual || (drop_boundary && i >= DROP_FIRST_LANE)) seq_song_jump_release(t);
        else seq_release(t);
        motion_restore(t);
        if (s < 4u) {
            memcpy(&t->p[P_SLEN], chain.source[s].timing[i], sizeof chain.timing[i]);
            t->p[P_SQNT] = chain.source[s].qnt[i];
        } else {
            t->p[P_SLEN] = CHAIN_SIL_LEN;
            t->p[P_SDIV] = CHAIN_SIL_DIV;
            t->p[P_SSWING] = 0;
            t->p[P_SQNT] = 1;
        }
        t->seq_idx = (uint16_t)(t->p[P_SLEN] - 1);
        t->seq_pos = 0x7FFFFFFFu;
        t->rh_n = t->rskip_n = 0;
    }
}
static void chain_start(void)
{
    uint32_t i;
    if (!chain.armed && !chain.running)
        return;
    if (!chain.running) {
        chain.rec = song.rec;
        song.rec = 0;
        for (i = 0; i < NTRK; i++) {
            memcpy(chain.timing[i], &trk[i].p[P_SLEN], sizeof chain.timing[i]);
            chain.qnt[i] = (uint8_t)trk[i].p[P_SQNT];
        }
    }
    BG_SNAPSHOT_STORE(&chain_status, 0u);
    chain.row = 0;
    chain.remaining = chain.config.row[0].repeat;
    chain.carry = 0;
    chain.running = 1;
    chain.armed = 0;
    chain_target = CHAIN_NO_TARGET;
    chain_ack = 0;
    BG_SNAPSHOT_STORE(&chain_epoch, BG_SNAPSHOT_LOAD(&chain_epoch) + CHAIN_EPOCH_STEP);
    int was_active = drop_active();
    drop_reset(chain_can_continue() ? DROP_IDLE : DROP_UNAVAILABLE);
    chain_apply(0, was_active);
    drop_publish();
    chain_publish();
}
static void chain_stop(void)
{
    uint32_t i;
    chain.armed = 0;
    if (!chain.running)
        return;
    for (i = 0; i < NTRK; i++) {
        memcpy(&trk[i].p[P_SLEN], chain.timing[i], sizeof chain.timing[i]);
        trk[i].p[P_SQNT] = chain.qnt[i];
    }
    song.rec = chain.rec;
    chain.running = 0;
    drop_reset(DROP_STOPPED);
    drop_publish();
    BG_SNAPSHOT_STORE(&chain_status, 0u);
    BG_SNAPSHOT_STORE(&chain_view, 0u);
}
static void chain_tick(uint32_t n)
{
    const track_t *t;
    uint32_t length, req, serial;
    int changed, manual, exiting, entering;
    uint8_t phase;
    if (!chain.running)
        return;
    req = BG_SNAPSHOT_LOAD(&chain_request);
    serial = (req >> CHAIN_SERIAL_SHIFT) & 255u;
    changed = (req & ~(CHAIN_EPOCH_STEP - 1u)) == BG_SNAPSHOT_LOAD(&chain_epoch) && serial != chain_ack;
    if (changed) {
        uint32_t next = req & 31u;
        chain_ack = (uint8_t)serial;
        chain_target = next < chain.config.count && next != chain.row ? (uint8_t)next : CHAIN_NO_TARGET;
    }
    phase = drop_phase;
    if (drop_active()) {
        drop_phase = chain_can_continue() ? DROP_ACTIVE : DROP_ACTIVE_END;
    } else {
        uint32_t command = BG_SNAPSHOT_LOAD(&drop_request);
        if (command != drop_seen && (command & ~(DROP_TAG_STEP - 1u)) == drop_tag)
            drop_phase = command & 1u ? DROP_ARMED : DROP_IDLE;
        drop_seen = command;
        if (!chain_can_continue())
            drop_phase = DROP_UNAVAILABLE;
        else if (drop_phase == DROP_UNAVAILABLE)
            drop_phase = DROP_IDLE;
        if ((phase == DROP_UNAVAILABLE) != (drop_phase == DROP_UNAVAILABLE))
            drop_tag += DROP_TAG_STEP;
    }
    changed |= phase != drop_phase;
    t = &trk[chain.clk];
    if (t->seq_pos >= 0x7FFFFFFFu || t->seq_idx + 1u != (uint32_t)t->p[P_SLEN])
        goto publish;
    length = step_samples(t, div_samples((uint32_t)t->p[P_SDIV]), t->seq_idx);
    if (t->seq_pos + n < length)
        goto publish;
    changed = 1;
    manual = chain_target != CHAIN_NO_TARGET;
    if (!chain_can_continue()) {
        seq_stop();
        return;
    }
    exiting = drop_active();
    entering = drop_phase == DROP_ARMED;
    /* Drop the gate before installing any incoming row. The row path owns
     * release/restore if it runs; otherwise only entry needs that cleanup. */
    if (exiting)
        drop_reset(DROP_STOPPED);
    if (!manual && chain.remaining > 1u) {
        chain.remaining--;
        if (entering) {
            for (uint32_t i = DROP_FIRST_LANE; i < NTRK; i++) {
                seq_song_jump_release(&trk[i]);
                motion_restore(&trk[i]);
            }
        }
    } else {
        chain.carry = t->seq_pos + n - length;
        chain.row = manual ? chain_target : chain.row + 1u;
        chain_target = CHAIN_NO_TARGET;
        chain.remaining = chain.config.row[chain.row].repeat;
        chain_apply(manual, entering || exiting);
    }
    if (entering)
        drop_reset(chain_can_continue() ? DROP_ACTIVE : DROP_ACTIVE_END);
    else if (exiting || !chain_can_continue()) {
        uint8_t next = chain_can_continue() ? DROP_IDLE : DROP_UNAVAILABLE;
        if (drop_phase != next)
            drop_reset(next);
    }
publish:
    if (changed) {
        drop_publish();
        chain_publish();
    }
}
