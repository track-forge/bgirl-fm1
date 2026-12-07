/* SPDX-License-Identifier: GPL-3.0-only
 * Original wire art: a sidewalk, stairwell and island-platform journey.
 * Forward distance follows musical phase, not wall time or repaint count.
 */
#include "../../../lib/cyberart-fm1-adapter/native.h"

enum { SW_STREET = 0, SW_PLATFORM = -1, SW_CAP = 192 };
enum { SW_MORTAR, SW_STRUCTURE, SW_RAIL, SW_LIGHT, SW_TAG, SW_INKS };
typedef struct {
    int8_t level, target;
    uint32_t progress; /* Q16 along the directed edge; zero on a landing. */
} sw_route;
typedef struct { uint8_t x0, y0, x1, y1, ink; } sw_stroke;

static uint32_t subway_seed;
static struct {
    uint32_t word, seed, variant, ms, frame, paints;
} subway_graph;
static struct {
    ca_fm1_camera camera;
    uint32_t count, attempted;
    sw_stroke stroke[SW_CAP];
} sw_geometry;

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

static void sw_line(int x, int y, int z, int xx, int yy, int zz, uint8_t ink)
{
    ca_fm1_pixels p;
    if (sw_geometry.attempted >= SW_CAP) return;
    sw_geometry.attempted++;
    if (!ca_fm1_project(sw_geometry.camera, (ca_fm1_point3){x,y,z},
                       (ca_fm1_point3){xx,yy,zz}, &p)) return;
    sw_geometry.stroke[sw_geometry.count++] = (sw_stroke){p.x0,p.y0,p.x1,p.y1,ink};
}

/* Side elevation panels, with the art extending in depth rather than
 * sliding laterally across the glass. */
static void sw_panel(int x, int y, int bottom, int z, int end, uint8_t ink)
{
    sw_line(x,y,z,x,y,end,ink);
    sw_line(x,bottom,z,x,bottom,end,ink);
    sw_line(x,y,z,x,bottom,z,ink);
    sw_line(x,y,end,x,bottom,end,ink);
}

static void sw_crown(int x, int z, uint32_t detail)
{
    int span = 62 + (detail & 31u);
    int height = 43 + ((detail >> 5) & 15u);
    const int y = -33;
    sw_line(x,y,z,x,y-height,z-12,SW_TAG);
    sw_line(x,y-height,z-12,x,y-20,z+span/4,SW_TAG);
    sw_line(x,y-20,z+span/4,x,y-height-10,z+span/2,SW_TAG);
    sw_line(x,y-height-10,z+span/2,x,y-20,z+span*3/4,SW_TAG);
    sw_line(x,y-20,z+span*3/4,x,y-height,z+span+12,SW_TAG);
    sw_line(x,y-height,z+span+12,x,y,z+span,SW_TAG);
    sw_line(x,y,z,x,y,z+span,SW_TAG);
    sw_line(x,y+10,z,x,y+10,z+span,SW_TAG);
}

static void sw_platform(int travel, int landing, int stairs)
{
    /* Whole-cell tile recycling; a full loop advances 16 cells. */
    const int stride = 240, left = landing - travel % stride;
    const int cell = travel / stride;
    for (int i = stairs ? 2 : 4; i >= 0; i--) {
        int z = left + i * stride;
        uint32_t detail = sw_hash(subway_seed, SW_PLATFORM, (cell + i) & 15);
        for (int row = 0; row < 3; row++) {
            int y = -115 + 52 * row;
            int join = z + (row & 1 ? 82 : 147) + (int)(detail & 15u);
            sw_line(-244,y,z,-244,y,z+stride,SW_MORTAR);
            sw_line(-244,y,join,-244,y+52,join,SW_MORTAR);
        }
        int poster = z + 49 + (int)((detail >> 10) & 31u);
        if (detail & 1) {
            sw_panel(-239,-102,31,poster,poster+98,SW_LIGHT);
            sw_line(-238,-75,poster+16,-238,10,poster+80,SW_TAG);
            sw_line(-238,10,poster+16,-238,-51,poster+57,SW_TAG);
        } else {
            sw_crown(-239,poster,detail);
        }
        int post = z + 156 + (int)((detail >> 5) & 31u);
        sw_panel(87,-178,120,post,post+24,SW_STRUCTURE);
        sw_line(105,-166,post,105,120,post,SW_LIGHT);
        sw_line(136,148,z,304,148,z,SW_MORTAR);
        sw_line(-175,-177,z+45,-56,-177,z+45,SW_LIGHT);
        sw_line(-175,-177,z+45,-175,-177,z+121,SW_LIGHT);
    }
    for (int x = 112; x <= 304; x += 48)
        sw_line(x,x < 160 ? 120 : 148,landing,x,x < 160 ? 120 : 148,2100,SW_RAIL);
    sw_line(-244,120,landing,-244,120,2100,SW_STRUCTURE);
    sw_line(-244,-177,landing,-244,-177,2100,SW_STRUCTURE);
    sw_line(105,114,landing,105,114,2100,SW_LIGHT);

    /* Oncoming carriage lane has a different speed from the footpath.
     * Inter-car gaps, framed windows and door seams remain rigid on a pass. */
    int train = landing - (travel * 5 / 2) % 960;
    for (int car = 1; car >= 0; car--) {
        int z = train + car * 960;
        uint32_t detail = sw_hash(subway_seed, SW_PLATFORM, 24 + ((travel * 5 / 2 / 960 + car) & 1));
        if (car == 0 && z + 890 < 64) continue;
        sw_panel(213,-123,105,z,z+890,SW_STRUCTURE);
        sw_line(213,67,z,213,67,z+890,SW_LIGHT);
        for (int win = 0; win < 4; win++) {
            int w = z + 76 + win * 208;
            sw_panel(210,-86,-13,w,w+105+(int)(detail & 31u),SW_LIGHT);
            sw_line(210,-95,w+158,210,66,w+158,SW_STRUCTURE);
        }
        sw_line(205,86,z,286,86,z,SW_RAIL);
        sw_line(218,45,z,247,45,z,SW_LIGHT);
    }
}

static void sw_street(int travel, int landing)
{
    int start = landing - travel % 240;
    for (int i = 6; i >= 0; i--) {
        int z = start + 240 * i;
        uint32_t detail = sw_hash(subway_seed, SW_STREET, (travel / 240 + i) & 15);
        int roof = -186 - (int)(detail & 127u);
        int x = -248 - (int)((detail >> 7) & 63u);
        sw_panel(x,roof,120,z,z+215,SW_STRUCTURE);
        sw_line(x,roof,z,x-105,roof,z,SW_STRUCTURE);
        for (int row = 0; row < 2; row++)
            sw_panel(x+1,roof+56+80*row,roof+91+80*row,z+52,z+126,SW_MORTAR);
        sw_line(-185,120,z,88,120,z,SW_MORTAR);
        sw_line(215,135,z+32,215,135,z+144,SW_LIGHT);
        if (detail & 4) {
            sw_line(182,120,z,182,-168,z,SW_STRUCTURE);
            sw_line(182,-168,z,138,-181,z,SW_LIGHT);
        }
    }
    sw_line(89,120,landing,89,120,2100,SW_STRUCTURE);
    sw_line(94,134,landing,94,134,2100,SW_RAIL);
    sw_line(-186,120,landing,-186,120,2100,SW_RAIL);

    /* Entrance mouth on the sidewalk: canopy, posts and descending rail. */
    int entrance = landing + 650 - travel % 480;
    sw_panel(-117,-52,120,entrance,entrance+128,SW_LIGHT);
    sw_panel(32,-52,120,entrance,entrance+128,SW_LIGHT);
    sw_line(-117,-52,entrance,32,-52,entrance,SW_TAG);
    sw_line(-117,-52,entrance+128,32,-52,entrance+128,SW_STRUCTURE);
    sw_line(-117,70,entrance,-117,120,entrance+128,SW_TAG);
}

static void sw_stairs(sw_route route, int travel)
{
    int down = route.target < route.level;
    int walk = (int)(route.progress * 856u >> 16);
    int eye = (down ? 1 : -1) * walk * 31 / 72;
    int depth = 920 - walk;
    /* Geometry on the target landing is already advancing behind the last
     * riser. It becomes the main scene at the edge's exact endpoint. */
    if (down) sw_platform(travel,depth,1);
    else sw_street(travel,depth);
    for (int n = 12; n >= 0; n--) {
        int z = 56 + 72 * n - walk;
        int y = 118 + (down ? 31 : -31) * n - eye;
        int riser = down ? 31 : -31;
        sw_line(-118,y,z,118,y,z,SW_RAIL);
        sw_line(-118,y-riser,z,118,y-riser,z,SW_STRUCTURE);
        sw_line(-118,y,z,-118,y-riser,z,SW_STRUCTURE);
        sw_line(118,y,z,118,y-riser,z,SW_STRUCTURE);
    }
    int floor = 118 - eye;
    int end = floor + (down ? 372 : -372);
    sw_line(-118,floor-88,56-walk,-118,end-88,920-walk,SW_LIGHT);
    sw_line(118,floor-88,56-walk,118,end-88,920-walk,SW_LIGHT);
    sw_line(-139,floor-146,56-walk,-139,end-146,920-walk,SW_MORTAR);
    sw_line(139,floor-146,56-walk,139,end-146,920-walk,SW_MORTAR);
}

static void draw_subway(void)
{
    uint32_t word = BG_SNAPSHOT_LOAD(&subway_state);
    uint32_t h = graph_h(), palette = palette_cur();
    uint32_t variant = h | palette << 8 | (uint32_t)ux.style << 16;
    uint32_t previous_frame = subway_graph.frame;
    subway_graph.frame = ui.frame;
    int refresh = ui.force || !subway_graph.paints || ui.frame - previous_frame > 1u ||
        variant != subway_graph.variant || subway_seed != subway_graph.seed;
    int stop = !(word & SUB_RUNNING) && (subway_graph.word & SUB_RUNNING);
    if (!refresh && (word == subway_graph.word || (!stop && fm1_ms - subway_graph.ms < 67u)))
        return;

    subway_graph.word = word;
    subway_graph.seed = subway_seed;
    subway_graph.variant = variant;
    subway_graph.ms = fm1_ms;
    subway_graph.paints++;
    uint32_t phase = word & SUB_PHASE_MASK;
    int travel = (int)(((phase & ((16u << 16) - 1)) * 240u) >> 16);
    sw_route route = sw_journey(phase);
    sw_geometry.camera = (ca_fm1_camera){64,2050,240,h,121,h*46/100,107,h*46/100};
    sw_geometry.count = sw_geometry.attempted = 0;
    if (route.level != route.target) sw_stairs(route,travel);
    else if (route.level == SW_PLATFORM) sw_platform(travel,64,0);
    else sw_street(travel,64);

    int beat = (phase & 16383u) < 2700u;
    int section = (phase & 65535u) < 6500u && (word & SUB_SECTION);
    uint16_t ink[SW_INKS] = {T_MID,T_TEXT,T_THEME,T_ACCENT,T_PLAY};
    if (palette != UI_GREY_INDEX && palette != UI_BW_INDEX && bp_luma(T_BG) < 85) {
        ink[SW_MORTAR] = 0x64acu;
        ink[SW_STRUCTURE] = route.target == SW_PLATFORM ? 0x65ffu : 0xec91u;
        ink[SW_RAIL] = 0xfd82u;
        ink[SW_LIGHT] = beat && (word & SUB_DROP) ? 0xffffu : section ? 0x7fffu : 0xbff6u;
        ink[SW_TAG] = 0xfc9eu;
    }
    const char *sign = route.level == route.target ?
        (route.level == SW_PLATFORM ? "-1 PLATFORM" : "0 STREET") :
        (route.target == SW_PLATFORM ? "0 > -1 DOWN" : "-1 > 0 UP");
    for (uint32_t top = 0; top < h; top = cv_end) {
        cv_band(240,h,T_BG,top);
        cv_oy = 0;
        for (uint32_t i = 0; i < sw_geometry.count; i++) {
            sw_stroke s = sw_geometry.stroke[i];
            cv_line(s.x0,s.y0,s.x1,s.y1,ink[s.ink]);
        }
        cv_rect(4,4,85,18,T_BG);
        cv_text(6,5,&AF_C,sign,ink[SW_LIGHT]);
        cv_blit(0,graph_y());
    }
}
