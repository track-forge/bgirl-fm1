/* SPDX-License-Identifier: GPL-3.0-only
 * Original wire art: a sidewalk, stairwell and island-platform journey.
 * Lateral distance follows musical phase, not wall time or repaint count.
 */
#include "../../../lib/cyberart-fm1-adapter/native.h"
#include "subway_art_wall.h"
#include "subway_art_column.h"
#include "subway_art_crown.h"
#include "subway_art_car.h"
#include "subway_art_stair.h"

_Static_assert(sizeof sw_wall_segments + sizeof sw_wall_palette +
               sizeof sw_column_segments + sizeof sw_column_palette +
               sizeof sw_crown_segments + sizeof sw_crown_palette +
               sizeof sw_car_segments + sizeof sw_car_palette +
               sizeof sw_stair_segments + sizeof sw_stair_palette <= 192,
               "generated subway const art table budget");

enum { SW_STREET = 0, SW_PLATFORM = -1, SW_CAP = 192 };
enum { SW_MORTAR, SW_BRICK, SW_STEEL, SW_RAIL, SW_LIGHT, SW_TAG,
       SW_SKY, SW_SHADOW, SW_TILE, SW_TILE_LOW, SW_TILE_JOINT, SW_INKS, SW_FILL = 128 };
enum { SW_WIDTH = 240, SW_FLOOR = 78, SW_RISE = 94, SW_WALK = 32,
       SW_STAIR_STROKES = 8*3 + NELEM(sw_stair_segments), SW_LAMP_STROKES = 9,
       SW_CURB_STROKES = 8, SW_TAG_STROKES = NELEM(sw_crown_segments) };
typedef struct {
    int8_t level, target;
    uint32_t progress; /* Q16 along the directed edge; zero on a landing. */
} sw_route;
typedef struct { uint8_t x0, y0, x1, y1, ink; } sw_stroke;

static uint32_t subway_seed;
static struct {
    uint32_t word, seed, variant, ms, paints, notice;
} subway_graph;
static struct {
    uint32_t last_word, distance, changed_ms;
    uint8_t active, initialized, overlay;
    uint8_t rate;
} subway_ui = {.rate = 1};

enum { SW_DISTANCE_MASK = (32u << 16) - 1, SW_OVERLAY_MS = 1000 };

static void subway_observe(uint32_t word)
{
    if (!subway_ui.initialized) {
        subway_ui.distance = (word & SUB_PHASE_MASK) * 2u & SW_DISTANCE_MASK;
        subway_ui.initialized = 1;
    } else if (subway_ui.active && (subway_ui.last_word & SUB_RUNNING) &&
               !((word ^ subway_ui.last_word) & SUB_EPOCH_MASK)) {
        /* Include any movement published with STOP. An epoch change is a
         * reset, not a forward wrap; all distances are in half-Q16 units. */
        uint32_t delta = (word - subway_ui.last_word) & SUB_PHASE_MASK;
        subway_ui.distance = (subway_ui.distance + (delta << subway_ui.rate)) & SW_DISTANCE_MASK;
    }
    subway_ui.last_word = word;
    subway_ui.active = 1;
}

static void subway_hide(void)
{
    if (subway_ui.active)
        ui.force = 1;
    subway_ui.active = subway_ui.overlay = 0;
}

static void subway_turn(int32_t detents)
{
    uint32_t rate = (uint32_t)clamp(subway_ui.rate + clamp(detents, -2, 2), 0, 2);
    if (rate == subway_ui.rate)
        return;
    subway_observe(BG_SNAPSHOT_LOAD(&subway_state));
    subway_ui.rate = (uint8_t)rate;
    subway_ui.changed_ms = fm1_ms;
    subway_ui.overlay = 1;
}
static struct {
    ca_fm1_camera camera;
    uint32_t count, attempted, clipped, dropped, cells, submissions;
    sw_stroke stroke[SW_CAP];
} sw_geometry;

enum { SW_LIGHTS_PER_LEVEL = 3 };
static struct {
    ca_fm1_light light[2][SW_LIGHTS_PER_LEVEL];
    uint8_t count[2], before[2];
    uint8_t platform_top;
} sw_lighting;
_Static_assert(sizeof sw_lighting <= 72, "light descriptors and layer marks");

#ifdef BGIRL_SUBWAY_LIGHT_TEST
static struct {
    unsigned visited, blended, rows, band_visits;
} sw_light_work;
static int sw_light_disabled;
#endif

static void sw_receive_light(unsigned layer, int x, int y, int w, int h,
                             uint16_t tint, unsigned strength)
{
    x -= w / 2;
    int top = layer ? 0 : sw_lighting.platform_top;
    if (x+w <= 0 || x >= SW_WIDTH || y+h <= top || y >= sw_geometry.camera.h)
        return;
    /* A 128-pixel strip pitches each fixture by 31 pixels of jitter at
     * most. Visible origins span less than 240+88+31 pixels, so at most
     * three strips can contribute, including partial edge footprints. */
    sw_lighting.light[layer][sw_lighting.count[layer]++] =
        (ca_fm1_light){x,y,w,h,tint,strength};
}

static sw_route sw_journey(uint32_t phase)
{
    phase &= (16u << 16) - 1;
    if (phase < (2u << 16) || phase >= (14u << 16))
        return (sw_route){SW_STREET, SW_STREET, 0};
    if (phase < (4u << 16))
        return (sw_route){SW_STREET, SW_PLATFORM, (phase - (2u << 16)) / 2};
    if (phase < (12u << 16))
        return (sw_route){SW_PLATFORM, SW_PLATFORM, 0};
    return (sw_route){SW_PLATFORM, SW_STREET, (phase - (12u << 16)) / 2};
}

static uint32_t sw_hash(uint32_t seed, int level, int cell)
{
    uint32_t hash = seed ^ ((uint32_t)level * 0x9e3779b9u) ^ ((uint32_t)cell * 0x85ebca6bu);
    hash ^= hash >> 16;
    hash *= 0x7feb352du;
    hash ^= hash >> 15;
    hash *= 0x846ca68bu;
    return hash ^ (hash >> 16);
}

/* Planar elevations use pixel columns and a 100-unit vertical canvas.
 * Short angled returns suggest depth without a perspective vanishing point. */
static void sw_emit(int x, int y, int xx, int yy, uint8_t ink)
{
    sw_geometry.attempted++;
    if (sw_geometry.count == SW_CAP) {
        sw_geometry.dropped++;
        return;
    }
    sw_geometry.stroke[sw_geometry.count++] = (sw_stroke){x,y,xx,yy,ink};
}

static int sw_screen_y(int y)
{
    return y*sw_geometry.camera.h/100;
}

static void sw_line(int x, int y, int xx, int yy, uint8_t ink)
{
    ca_fm1_pixels p;
    if (!ca_fm1_project(sw_geometry.camera, (ca_fm1_point3){x,sw_screen_y(y),128},
                       (ca_fm1_point3){xx,sw_screen_y(yy),128}, &p)) {
        sw_geometry.attempted++;
        sw_geometry.clipped++;
        return;
    }
    sw_emit(p.x0,p.y0,p.x1,p.y1,ink);
}

static void sw_fill(int x, int y, int xx, int yy, uint8_t ink)
{
    int h = sw_geometry.camera.h;
    y = y*h/100;
    yy = yy*h/100;
    if (xx < 0 || x >= SW_WIDTH || yy < 0 || y >= h) {
        sw_geometry.attempted++;
        sw_geometry.clipped++;
        return;
    }
    sw_emit(x < 0 ? 0 : x,y < 0 ? 0 : y,xx >= SW_WIDTH ? SW_WIDTH-1 : xx,
            yy >= h ? h-1 : yy,ink | SW_FILL);
}

typedef struct { int cell, x; } sw_strip;

static sw_strip sw_first(int travel, int stride)
{
    int rem = travel % stride;
    if (rem < 0) rem += stride;
    return (sw_strip){(travel-rem)/stride,-rem};
}

static uint32_t sw_detail(int level, int cell, int period, int salt)
{
    /* Every layer completes an integral number of cells at bar 16. */
    return sw_hash(subway_seed,level,(cell & (period-1)) + salt);
}

/* Assets occupy their native world-unit viewBox. The signed horizontal
 * direction reflects the same landmark for the opposite stair orientation.
 * Select scene ink roles so existing themes and light replay still apply. */
static void sw_art(const cfa_recipe *recipe, int x, int y, int direction,
                   const uint8_t inks[4])
{
    for (unsigned i = 0; i < recipe->count; i++) {
        const uint8_t *segment = recipe->segments[i];
        sw_line(x+direction*segment[2],y+segment[3],
                x+direction*segment[4],y+segment[5],inks[segment[1]]);
    }
}

static void sw_poster(int x, int y, uint32_t detail)
{
    const uint8_t inks[] = {0,detail & 8 ? SW_TAG : SW_LIGHT,SW_STEEL,SW_RAIL};
    sw_fill(x-2,y-2,x+26,y+18,SW_SHADOW);
    sw_art(&sw_crown_recipe,x,y,1,inks);
}

static void sw_tag(int x, int y)
{
    const uint8_t inks[] = {0,SW_TAG,SW_LIGHT,SW_RAIL};
    sw_art(&sw_crown_recipe,x,y-16,1,inks);
}

static int sw_train_x(uint32_t phase)
{
    uint32_t detail = sw_hash(subway_seed,SW_PLATFORM,241);
    int motion = (int)(((phase * 105u) >> 16) + (detail & 127u));
    return 270 - (motion % 840);
}

static void sw_platform(uint32_t phase, int y)
{
    if (y >= 100 || y + 99 < 0) return;
    int wall = phase * 16u >> 16, walk = phase * SW_WALK >> 16;
    sw_fill(0,y+6,239,y+42,SW_TILE);
    sw_fill(0,y+43,239,y+63,SW_TILE_LOW);
    sw_line(0,y+8,239,y+8,SW_LIGHT);
    sw_line(0,y+43,239,y+43,SW_TILE_JOINT);
    const uint8_t tile_ink[] = {0,SW_TILE_JOINT,SW_STEEL,SW_TAG};
    for (sw_strip bay = sw_first(wall,64); bay.x < SW_WIDTH; bay.cell++, bay.x += 64) {
        sw_geometry.cells++;
        uint32_t detail = sw_detail(SW_PLATFORM,bay.cell,4,0);
        int x = bay.x;
        sw_art(&sw_wall_recipe,x,y+9,1,tile_ink);
        int poster = x+21+(int)((detail>>5)&15);
        /* One poster per repeating four-bay run; at most two are in view. */
        uint32_t motif = sw_detail(SW_PLATFORM,0,1,83);
        if ((bay.cell & 3) == (int)(motif & 3))
            sw_poster(poster,y+19,sw_detail(SW_PLATFORM,bay.cell,4,61));
    }
    sw_lighting.before[0] = sw_geometry.count;
    sw_lighting.platform_top = y+6 > 0 ? sw_screen_y(y+6) : 0;
    /* A three-car consist, including a pause with an empty track. Only
     * car bodies intersecting the viewport are submitted. */
    int train = sw_train_x(phase);
    for (int car = 0; car < 3; car++) {
        int x = train + car*104;
        if (x+98 < 0 || x >= SW_WIDTH) continue;
        sw_fill(x,y+34,x+98,y+70,SW_STEEL);
        const uint8_t car_ink[] = {0,SW_LIGHT,SW_RAIL,SW_SHADOW};
        for (unsigned i = 0; i < sw_car_recipe.count; i++) {
            const uint8_t *segment = sw_car_recipe.segments[i];
            if (segment[1] == 2) {
                /* The traced window lintel fixes the position and width;
                 * its procedural ten-unit warm fill reads at LCD scale. */
                int top = y+34+segment[3], end = y+34+segment[5];
                sw_fill(x+segment[2],top < end ? top : end,
                        x+segment[4],(top > end ? top : end)+10,SW_RAIL);
            } else {
                sw_line(x+segment[2],y+34+segment[3],x+segment[4],y+34+segment[5],
                        car_ink[segment[1]]);
            }
        }
    }
    sw_line(0,y+72,239,y+72,SW_STEEL);
    sw_fill(0,y+SW_FLOOR,239,y+99,SW_SHADOW);
    sw_line(0,y+SW_FLOOR,239,y+SW_FLOOR,SW_RAIL);
    sw_line(0,y+84,239,y+84,SW_MORTAR);
    for (sw_strip p = sw_first(phase * 24u >> 16,96); p.x < SW_WIDTH; p.x += 96) {
        sw_geometry.cells++;
        sw_line(p.x,y+78,p.x-11,y+84,SW_RAIL);
    }
    for (sw_strip p = sw_first(walk,128); p.x < SW_WIDTH+CA_FM1_LIGHT_W/2-36; p.cell++, p.x += 128) {
        int x = p.x+34+(int)(sw_detail(SW_PLATFORM,p.cell,4,91)&31);
        int dim = p.cell & 1;
        sw_receive_light(0,x+2,sw_screen_y(y+11),dim ? 56 : CA_FM1_LIGHT_W,
                         dim ? 56 : CA_FM1_LIGHT_H,0x77ff,dim ? 2 : CA_FM1_LIGHT_ALPHA);
        if (p.x >= SW_WIDTH) break; /* Only the wash reaches in from that bay. */
        sw_geometry.cells++;
        sw_fill(x,y+10,x+6,y+80,SW_SHADOW);
        const uint8_t column_ink[] = {0,SW_STEEL,SW_MORTAR,SW_LIGHT};
        sw_art(&sw_column_recipe,x-5,y+10,1,column_ink);
    }
}

static void sw_storefront(int x, int y, uint32_t detail)
{
    if (detail & 1) {
        sw_line(x+6,y+51,x+6,y+SW_FLOOR,SW_BRICK);
        sw_line(x+57,y+51,x+57,y+SW_FLOOR,SW_BRICK);
        sw_fill(x+6,y+49,x+57,y+55,SW_TAG);
        for (int stripe = 11; stripe <= 31; stripe += 16)
            sw_line(x+stripe,y+49,x+stripe-3,y+55,SW_LIGHT);
        sw_fill(x+12,y+58,x+34,y+70,SW_BRICK);
        sw_fill(x+13,y+59,x+33,y+69,SW_SHADOW);
        sw_line(x+42,y+57,x+42,y+SW_FLOOR,SW_LIGHT);
    } else {
        sw_fill(x+24,y+49,x+41,y+71,SW_BRICK);
        sw_fill(x+25,y+51,x+40,y+71,SW_SHADOW);
        for (int step = 0; step < 3; step++)
            sw_line(x+22-step*3,y+71+step*3,x+43+step*3,y+71+step*3,SW_BRICK);
        sw_line(x+22,y+70,x+15,y+77,SW_LIGHT);
    }
}

static void sw_car(int x, int y, uint32_t detail)
{
    int roof = y+78-(int)(detail & 3);
    sw_fill(x,y+83,x+44,y+89,SW_TAG);
    sw_line(x,y+83,x+8,roof,SW_TAG);
    sw_line(x+8,roof,x+30,roof,SW_TAG);
    sw_line(x+30,roof,x+44,y+83,SW_TAG);
    sw_line(x+18,roof,x+18,y+83,SW_LIGHT);
    sw_fill(x+6,y+88,x+11,y+92,SW_MORTAR);
    sw_fill(x+33,y+88,x+38,y+92,SW_MORTAR);
    sw_line(x+41,y+84,x+44,y+84,SW_LIGHT);
}

static void sw_bike(int x, int y)
{
    sw_fill(x,y+86,x+5,y+90,SW_STEEL);
    sw_fill(x+18,y+86,x+23,y+90,SW_STEEL);
    sw_line(x+3,y+87,x+8,y+81,SW_LIGHT);
    sw_line(x+8,y+81,x+16,y+81,SW_LIGHT);
    sw_line(x+16,y+81,x+21,y+87,SW_LIGHT);
    sw_line(x+3,y+87,x+12,y+87,SW_LIGHT);
    sw_line(x+12,y+87,x+16,y+81,SW_LIGHT);
    sw_line(x+16,y+81,x+19,y+79,SW_STEEL);
}

static void sw_street(uint32_t phase, int y)
{
    if (y >= 100 || y + 93 < 0) return;
    for (sw_strip p = sw_first(phase * 8u >> 16,32); p.x < SW_WIDTH; p.cell++, p.x += 32) {
        sw_geometry.cells++;
        int roof = 10+(int)(sw_detail(SW_STREET,p.cell,4,131)&15);
        sw_fill(p.x,y+roof,p.x+26,y+60,SW_SKY);
    }
    for (sw_strip p = sw_first(phase * 16u >> 16,64); p.x < SW_WIDTH; p.cell++, p.x += 64) {
        sw_geometry.cells++;
        int x = p.x;
        uint32_t detail = sw_detail(SW_STREET,p.cell,4,0);
        int roof = 23+(int)((detail>>3)&15), right = x+55+(int)((detail>>9)&7);
        sw_fill(x,y+roof,right,y+SW_FLOOR,SW_SHADOW);
        sw_line(x,y+roof,right,y+roof,SW_BRICK);

        sw_line(right,y+roof,right+4,y+roof+4,SW_BRICK);
        for (int n = 0; n < 2; n++) {
            int w = x+11+n*26;
            sw_fill(w,y+roof+6,w+7,y+roof+12,SW_RAIL);
        }
        sw_storefront(x,y,detail);
    }
    sw_line(0,y+SW_FLOOR,239,y+SW_FLOOR,SW_STEEL);
    sw_line(0,y+82,239,y+82,SW_MORTAR);
    sw_line(0,y+93,239,y+93,SW_MORTAR);
}

static void sw_street_details(uint32_t phase, int y, unsigned limit)
{
    if (y >= 100 || y + 93 < 0) return;
    for (sw_strip p = sw_first(phase * 16u >> 16,64); p.x < SW_WIDTH; p.cell++, p.x += 64) {
        uint32_t detail = sw_detail(SW_STREET,p.cell,4,0);
        if ((detail & 3) == 2 && sw_geometry.count + SW_TAG_STROKES <= limit)
            sw_tag(p.x+52,y+70);
    }
    for (sw_strip p = sw_first(phase * 24u >> 16,96); p.x < SW_WIDTH; p.cell++, p.x += 96) {
        sw_geometry.cells++;
        uint32_t detail = sw_detail(SW_STREET,p.cell,4,41);
        int x = p.x+10+(int)((detail>>3)&31);
        if (sw_geometry.count + SW_CURB_STROKES > limit) continue;
        if ((detail & 3) == 3) sw_bike(x,y);
        else if (detail & 1) sw_car(x,y,detail);
    }
}

static void sw_street_lamps(uint32_t phase, int y)
{
    if (y >= 100 || y + 93 < 0) return;
    for (sw_strip p = sw_first(phase * SW_WALK >> 16,128); p.x < SW_WIDTH; p.cell++, p.x += 128) {
        int x = p.x+35+(int)(sw_detail(SW_STREET,p.cell,4,91)&31);
        sw_receive_light(1,x+12,sw_screen_y(y+38),72,60,0xfe45,3);
        sw_geometry.cells++;
        sw_line(x,y+79,x,y+40,SW_STEEL);
        sw_line(x,y+40,x+9,y+37,SW_STEEL);
        sw_line(x+9,y+38,x+15,y+38,SW_LIGHT);
    }
}

static int sw_elevation(int level)
{
    return -level * SW_RISE;
}

static int sw_eye(sw_route route)
{
    int start = sw_elevation(route.level), end = sw_elevation(route.target);
    /* Use nonnegative operands, so ascending and descending meet the exact
     * same endpoints (without signed-shift or negative division artifacts). */
    return (start*(65536u-route.progress) + end*route.progress) >> 16;
}

static void sw_stairs(int x, int from, int to, int eye)
{
    if (x+64 < 0 || x >= SW_WIDTH) return;
    int y = SW_FLOOR + sw_elevation(from) - eye;
    int rise = sw_elevation(to) - sw_elevation(from);
    for (int step = 0; step < 8; step++) {
        int left = x+8*step, a = y+rise*step/8, b = y+rise*(step+1)/8;
        sw_fill(left,a < b ? a-17 : b-17,left+7,a > b ? a+2 : b+2,SW_SHADOW);
        sw_line(left,a,left+8,a,SW_RAIL);
        /* Every other riser also supports the handrail. The post and
         * riser share a column and meet, so emit their union once. */
        int top = (step & 1) ? b : b-16;
        sw_line(left+8,top < a ? top : a,left+8,b > a ? b : a,SW_RAIL);
    }
    const uint8_t stair_ink[] = {0,SW_LIGHT,SW_STEEL,SW_TAG};
    sw_art(&sw_stair_recipe,rise < 0 ? x : x+64,
           (rise < 0 ? y+rise : y)-16,rise < 0 ? 1 : -1,stair_ink);
}

static void sw_scene(uint32_t phase, int h, sw_route route)
{
    int eye = sw_eye(route), walk = phase * SW_WALK >> 16;
    sw_geometry.camera = (ca_fm1_camera){64,256,SW_WIDTH,h,0,0,128,128};
    sw_geometry.count = sw_geometry.attempted = sw_geometry.clipped = 0;
    sw_geometry.dropped = sw_geometry.cells = sw_geometry.submissions = 0;
    sw_lighting.count[0] = sw_lighting.count[1] = 0;
    sw_street(phase,-eye);
    sw_platform(phase,SW_RISE-eye);
    /* Mandatory visible maxima: street 86 (9 skyline + 5*13 facades +
     * 3 curb lines + 3*3 lamps); platform is the sum below.
     * Only one 26-stroke stair bay intersects during either transition.
     * Two can intersect only near the loop seam, with no visible platform.
     * Reserve lamps and stairs before accepting whole optional motifs.
     * The street details are vertically separate from the platform. */
    enum {
        SW_PLATFORM_STROKES = 4 + 5*NELEM(sw_wall_segments) +
            2*(1 + NELEM(sw_crown_segments)) + 3*(1 + NELEM(sw_car_segments)) +
            4 + 3 + 3*(1 + NELEM(sw_column_segments))
    };
    _Static_assert(86 + SW_PLATFORM_STROKES + SW_STAIR_STROKES <= SW_CAP,
                   "shared landing budget");
    _Static_assert(86 + 2*SW_STAIR_STROKES <= SW_CAP, "street seam budget");
    unsigned stairs = route.level == route.target ? 2*SW_STAIR_STROKES : SW_STAIR_STROKES;
    sw_street_details(phase,-eye,SW_CAP-stairs-SW_LAMP_STROKES);
    sw_lighting.before[1] = sw_geometry.count;
    sw_street_lamps(phase,-eye);
    /* Fixed entrance bays in the same moving world, visible on approach
     * and departure, not spawned at the route state boundary. */
    sw_stairs(120+2*SW_WALK-walk,SW_STREET,SW_PLATFORM,eye);
    sw_stairs(120+12*SW_WALK-walk,SW_PLATFORM,SW_STREET,eye);
    sw_stairs(120+2*SW_WALK-walk+16*SW_WALK,SW_STREET,SW_PLATFORM,eye);
    sw_stairs(120+12*SW_WALK-walk-16*SW_WALK,SW_PLATFORM,SW_STREET,eye);
}

/* Put the 5/6/5 channels in separate ten-bit lanes. A weighted sum
 * plus rounding is at most 952 per lane, so neither multiply nor the
 * additions in the exact divide-by-15 can carry across channels. */
static inline uint32_t sw_light_pack(uint16_t pixel)
{
    return ((uint32_t)(pixel & 0xf800) << 9) | ((uint32_t)(pixel & 0x07e0) << 5) |
           (pixel & 0x001f);
}

static inline uint16_t sw_light_mix(uint16_t pixel, unsigned inv, uint32_t tint)
{
    const uint32_t lane = (1u << 20) | (1u << 10) | 1u;
    uint32_t sum = sw_light_pack(pixel)*inv + tint + 8*lane;
    /* Divide each lane by 15: (n+1), plus its high nibbles, then >>4.
     * The added 8 above includes the +1 and the usual rounding bias 7. */
    sum += (sum >> 4) & (63*lane);
    sum += (sum >> 8) & (3*lane);
    sum >>= 4;
    return ((sum >> 9) & 0xf800) | ((sum >> 5) & 0x07e0) | (sum & 0x001f);
}

static inline void sw_light_span(int from, int to, uint16_t *row, uint32_t tint,
                                 unsigned alpha)
{
    from = clamp(from,0,SW_WIDTH);
    to = clamp(to,0,SW_WIDTH);
    unsigned inv = 15-alpha;
    tint *= alpha;
#ifdef BGIRL_SUBWAY_LIGHT_TEST
    sw_light_work.visited += to-from;
    sw_light_work.blended += to-from;
#endif
    for (int x = from; x < to; x++)
        row[x] = swap16(sw_light_mix(swap16(row[x]),inv,tint));
}

static void sw_light_band(unsigned layer, uint32_t palette)
{
#ifdef BGIRL_SUBWAY_LIGHT_TEST
    if (sw_light_disabled) return;
#endif
    for (unsigned i = 0; i < sw_lighting.count[layer]; i++) {
        const ca_fm1_light *light = &sw_lighting.light[layer][i];
        int top = clamp(light->y,(int)cv_top,(int)cv_end);
        int end = clamp(light->y+light->h,(int)cv_top,(int)cv_end);
        if (!layer && top < sw_lighting.platform_top) top = sw_lighting.platform_top;
        if (top >= end) continue;
#ifdef BGIRL_SUBWAY_LIGHT_TEST
        sw_light_work.band_visits++;
#endif
        uint16_t tint = light->tint;
        if (palette == UI_GREY_INDEX || palette == UI_BW_INDEX)
            tint = bp_luma(T_BG) < 85 ? 0xbdf7 : 0x6b4d;
        uint32_t packed = sw_light_pack(tint);
        for (int y = top; y < end; y++) {
            unsigned row = y-light->y;
            unsigned width = ca_fm1_light_width(*light,row);
            if (!width) continue;
            unsigned core = ca_fm1_light_core(*light,row);
            int outer = (light->w-width+1)/2;
            int middle = core >= 2 ? (light->w-(2*width+2)/3+1)/2 : outer;
            int inner = core > 2 ? (light->w-(width+2)/3+1)/2 : middle;
            int l = light->x, r = l+light->w;
            uint16_t *pixels = cv_px+(y-cv_top)*SW_WIDTH;
#ifdef BGIRL_SUBWAY_LIGHT_TEST
            sw_light_work.rows++;
#endif
            sw_light_span(l+outer,l+middle,pixels,packed,1);
            sw_light_span(l+middle,l+inner,pixels,packed,2);
            sw_light_span(l+inner,r-inner,pixels,packed,core);
            sw_light_span(r-inner,r-middle,pixels,packed,2);
            sw_light_span(r-middle,r-outer,pixels,packed,1);
        }
    }
}

static void draw_subway(void)
{
    uint32_t word = BG_SNAPSHOT_LOAD(&subway_state);
    uint32_t h = graph_h(), palette = palette_cur();
    uint32_t variant = h | palette << 8 | (uint32_t)ux.style << 16;
    if (subway_ui.overlay && fm1_ms - subway_ui.changed_ms >= SW_OVERLAY_MS)
        subway_ui.overlay = 0;
    variant |= (uint32_t)(subway_ui.overlay ? subway_ui.rate + 1u : 0u) << 20;
    variant |= (uint32_t)!!(ui_prefs & PREF_LARGE) << 22;
    uint32_t notice = ui.msg_t ? str_hash(1, ui.msg) : 0;
    int refresh = ui.force || !subway_ui.active || !subway_graph.paints ||
        variant != subway_graph.variant || subway_seed != subway_graph.seed ||
        notice != subway_graph.notice;
    subway_observe(word);
    int stop = !(word & SUB_RUNNING) && (subway_graph.word & SUB_RUNNING);
    if (!refresh && (word == subway_graph.word || (!stop && fm1_ms - subway_graph.ms < 67u)))
        return;

    subway_graph.word = word;
    subway_graph.seed = subway_seed;
    subway_graph.variant = variant;
    subway_graph.notice = notice;
    subway_graph.ms = fm1_ms;
    subway_graph.paints++;
    uint32_t phase = subway_ui.distance >> 1;
    sw_route route = sw_journey(phase);
    sw_scene(phase,h,route);

    int beat = (word & 16383u) < 2700u;
    int section = word & SUB_SECTION;
    uint16_t ink[SW_INKS] = {
        T_MID,T_TEXT,T_THEME,T_SUPPORT,T_ACCENT,T_PLAY,T_BG,T_SURF,T_SURF,T_BG,T_MID
    };
    if (palette != UI_GREY_INDEX && palette != UI_BW_INDEX && bp_luma(T_BG) < 85) {
        ink[SW_MORTAR] = 0x3a8cu;
        ink[SW_BRICK] = 0xd450u;
        ink[SW_STEEL] = 0x548fu;
        ink[SW_RAIL] = 0xfd82u;
        ink[SW_LIGHT] = beat && (word & SUB_DROP) ? 0xffffu : section ? 0x7fffu : 0xbff6u;
        ink[SW_TAG] = 0xfc9eu;
        ink[SW_SKY] = 0x294cu;
        ink[SW_SHADOW] = 0x1928u;
        ink[SW_TILE] = 0xcdceu;
        ink[SW_TILE_LOW] = 0x54f0u;
        ink[SW_TILE_JOINT] = 0x8c48u;
    } else if (section || (beat && (word & SUB_DROP))) {
        ink[SW_LIGHT] = T_TEXT;
    }
    const char *sign = route.level == route.target ?
        (route.level == SW_PLATFORM ? "-1 PLATFORM" : "0 STREET") :
        (route.target == SW_PLATFORM ? "0 > -1 DOWN" : "-1 > 0 UP");
#ifdef BGIRL_SUBWAY_LIGHT_TEST
    memset(&sw_light_work,0,sizeof sw_light_work);
#endif
    for (uint32_t top = 0; top < h; top = cv_end) {
        cv_band(240,h,T_BG,top);
        cv_oy = 0;
        for (uint32_t i = 0; i <= sw_geometry.count; i++) {
            if (sw_lighting.count[0] && i == sw_lighting.before[0]) sw_light_band(0,palette);
            if (sw_lighting.count[1] && i == sw_lighting.before[1]) sw_light_band(1,palette);
            if (i == sw_geometry.count) break;
            sw_stroke s = sw_geometry.stroke[i];
            if ((s.y0 < top && s.y1 < top) || (s.y0 >= cv_end && s.y1 >= cv_end)) continue;
            sw_geometry.submissions++;
            if (s.ink & SW_FILL)
                cv_rect(s.x0,s.y0,s.x1-s.x0+1,s.y1-s.y0+1,ink[s.ink & ~SW_FILL]);
            else
                cv_line(s.x0,s.y0,s.x1,s.y1,ink[s.ink]);
        }
        cv_rect(4,4,85,18,T_BG);
        cv_text(6,5,&AF_C,sign,ink[SW_LIGHT]);
        if (subway_ui.overlay) {
            static const char *const rates[] = {"SPEED: 1/4", "SPEED: 1/8", "SPEED: 1/16"};
            cv_rect(149,4,87,18,T_BG);
            cv_text(153,5,&AF_C,rates[subway_ui.rate],T_TEXT);
        }
        if (ui.msg_t) {
            cv_rect(4,24,232,19,T_BG);
            cv_free_text(8,25,&AF_C,ui.msg + (ui.msg[0] == MSG_NOFILE[0]),T_TEXT,T_BG,224);
        }
        cv_blit(0,graph_y());
    }
}
