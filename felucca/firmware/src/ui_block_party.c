/* SPDX-License-Identifier: GPL-3.0-only
 * Procedural HOME art. All y coordinates are in graph space, not screen space. */
static uint32_t bp_graph_sig, bp_graph_ms, bp_graph_frame, bp_graph_paints;

static int32_t bp_y(int32_t y)
{
    return ((int32_t)cv_h - 1) * y / 100;
}

static void bp_line(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t ink)
{
    cv_line(x0, bp_y(y0), x1, bp_y(y1), ink);
}

static void bp_ring(int32_t x, int32_t y, int32_t r, uint16_t ink)
{
    /* Fixed twelve chords approximate a groove, including on the LARGE strip. */
    static const int8_t unit[][2] = {
        {16,0},{14,8},{8,14},{0,16},{-8,14},{-14,8},
        {-16,0},{-14,-8},{-8,-14},{0,-16},{8,-14},{14,-8},{16,0}
    };
    for (uint32_t i = 0; i + 1 < NELEM(unit); i++)
        bp_line(x + r * unit[i][0] / 16, y + r * unit[i][1] / 13,
                x + r * unit[i+1][0] / 16, y + r * unit[i+1][1] / 13, ink);
}

static int32_t bp_luma(uint16_t c)
{
    return ((c >> 11) * 54 + ((c >> 5) & 63) * 90 + (c & 31) * 18) / 31;
}

static void bp_pixels(uint32_t bar, uint32_t beat, int accent, uint16_t pink, uint16_t mint)
{
    const int32_t crown[][2] = {
        {89,26},{105,39},{120,16},{135,39},{151,26},{141,56},{99,56},{89,26}
    };
    for (uint32_t i = 0; i + 1 < NELEM(crown); i++)
        bp_line(crown[i][0], crown[i][1], crown[i+1][0], crown[i+1][1], pink);
    bp_line(102,62,138,62,pink);

    int32_t phrase = (int32_t)(bar / 4), step = (int32_t)(bar % 4);
    int32_t record_y = 44 + (phrase % 3 - 1) * 5;
    bp_ring(48,record_y,20,mint);
    bp_ring(48,record_y,15,mint);
    bp_ring(48,record_y,5,pink);
    cv_pset(48,bp_y(record_y),pink);

    for (int32_t i = 0; i < 5; i++) {
        int32_t x = 113 + 20 * i;
        int32_t roof = 67 - (i * 5 + phrase * (i + 3) + step * 3) % 23;
        if (i < 2) roof += 23;
        bp_line(x,82,x,roof,mint);
        bp_line(x,roof,x+15,roof,mint);
        bp_line(x+15,roof,x+15,82,mint);
        bp_line(x+4,roof+6,x+10,roof+6,pink);
    }
    bp_line(106,82,218,82,mint);

    int32_t pulse = 40 + 7 * step;
    bp_line(22,82,pulse,82,pink);
    bp_line(pulse,82,pulse+5,73,pink);
    bp_line(pulse+5,73,pulse+10,89,pink);
    bp_line(pulse+10,89,pulse+16,82,pink);
    bp_line(pulse+16,82,94,82,pink);
    for (uint32_t i = 0; i < 4; i++) {
        int32_t x = 175 + 10 * (int32_t)i;
        bp_line(x,26,x + (accent && i == beat ? 6 : 2),26,mint);
    }
}

static void draw_block_party(void)
{
    uint32_t word = BG_SNAPSHOT_LOAD(&block_party_state);
    uint32_t phase = word & BP_PHASE_MASK;
    uint32_t bar = phase >> 4, beat = (phase >> 2) & 3u;
    int accent = (phase & 3u) == 0;
    uint32_t palette = palette_cur(), h = graph_h(), y = graph_y();
    uint32_t sig = bar | (accent ? (beat + 1u) << 6 : 0u) | (word & BP_RUNNING) |
        palette << 11 | (uint32_t)ux.style << 16 | h << 17;
    uint32_t previous_frame = bp_graph_frame;
    bp_graph_frame = ui.frame;
    int refresh = ui.force || !bp_graph_paints || ui.frame - previous_frame > 1u;
    int freeze = !(word & BP_RUNNING) && (bp_graph_sig & BP_RUNNING);
    if (!refresh && (sig == bp_graph_sig || (!freeze && fm1_ms - bp_graph_ms < 67u)))
        return;

    bp_graph_sig = sig;
    bp_graph_ms = fm1_ms;
    bp_graph_paints++;

    uint16_t pink = 0xfc18u, mint = 0x87f6u;
    int32_t light = bp_luma(T_BG);
    if (palette == UI_GREY_INDEX || palette == UI_BW_INDEX ||
        bp_luma(pink) - light < 80 || bp_luma(mint) - light < 80) {
        pink = mint = light < 128 ? 0xffffu : 0;
    }
    for (uint32_t top = 0; top < h; top = cv_end) {
        cv_band(240,h,T_BG,top);
        cv_oy = 0;
        bp_pixels(bar,beat,accent,pink,mint);
        cv_blit(0,y);
    }
}
