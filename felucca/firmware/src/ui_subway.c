/* SPDX-License-Identifier: GPL-3.0-only
 * Original wire art: a sidewalk, island-platform and waterfront journey.
 * Lateral distance follows musical phase, not wall time or repaint count.
 */
#include "../../../lib/cyberart-fm1-adapter/native.h"
#include "subway_art_wall.h"
#include "subway_art_column.h"
#include "subway_art_catalog.h"
#include "subway_art_car.h"
#include "subway_art_stair.h"
#include "subway_art_pier.h"
#include "subway_art_skyline.h"
#include "subway_art_plinth.h"

_Static_assert(sizeof sw_wall_segments + sizeof sw_wall_palette +
               sizeof sw_column_segments + sizeof sw_column_palette +
               sizeof sw_crown_segments + sizeof sw_crown_palette +
               sizeof sw_car_segments + sizeof sw_car_palette +
               sizeof sw_stair_segments + sizeof sw_stair_palette <= 192,
               "generated subway const art table budget");

typedef enum { SW_STREET, SW_PLATFORM, SW_WATERFRONT } sw_place;
enum { SW_CAP = 192, SW_BAR = 1u << 16, SW_LOOP = 32 * SW_BAR };
/* Placenames are independent of the signed physical floor. */
static const int8_t sw_levels[] = {[SW_STREET] = 0, [SW_PLATFORM] = -1, [SW_WATERFRONT] = 0};
typedef struct { uint8_t bar; sw_place from, to; } sw_edge;
static const sw_edge sw_edges[] = {
    {2, SW_STREET, SW_PLATFORM}, {12, SW_PLATFORM, SW_WATERFRONT},
    {18, SW_WATERFRONT, SW_PLATFORM}, {28, SW_PLATFORM, SW_STREET},
};
enum { SW_MORTAR, SW_BRICK, SW_STEEL, SW_RAIL, SW_LIGHT, SW_TAG,
       SW_SKY, SW_SHADOW, SW_TILE, SW_TILE_LOW, SW_TILE_JOINT, SW_WATER, SW_GLINT, SW_INKS, SW_FILL = 128 };
enum { SW_WIDTH = 240, SW_FLOOR = 78, SW_RISE = 94, SW_WALK = 32,
       SW_STAIR_STROKES = 2 + 8*3 + NELEM(sw_stair_segments) };
typedef struct {
    sw_place place, target;
    uint32_t progress; /* Q16 along the directed edge; zero on a landing. */
} sw_route;
typedef struct { uint8_t x0, y0, x1, y1, ink; } sw_stroke;

static uint32_t subway_seed;
static struct {
    uint32_t word, seed, variant, ms, paints, notice;
} subway_graph;
static struct {
    uint32_t last_word, distance, changed_ms;
    uint8_t active, initialized, overlay, entry;
    uint8_t rate;
} subway_ui = {.rate = 1};

enum { SW_DISTANCE_MASK = 2u * SW_LOOP - 1, SW_OVERLAY_MS = 1000 };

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
        uint32_t moved = delta << subway_ui.rate;
        for (unsigned i = 0; i < NELEM(sw_edges); i++) {
            uint32_t arrival = 2u*SW_BAR*(sw_edges[i].bar+2);
            uint32_t ahead = (arrival - subway_ui.distance) & SW_DISTANCE_MASK;
            if (ahead && ahead <= moved && moved-ahead < SW_BAR/4)
                subway_ui.entry = 1;
        }
        subway_ui.distance = (subway_ui.distance + moved) & SW_DISTANCE_MASK;
    }
    subway_ui.last_word = word;
    subway_ui.active = 1;
}

static void subway_hide(void)
{
    if (subway_ui.active)
        ui.force = 1;
    subway_ui.active = subway_ui.overlay = subway_ui.entry = 0;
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
    phase &= SW_LOOP - 1;
    sw_place landing = SW_STREET;
    for (unsigned i = 0; i < NELEM(sw_edges); i++) {
        const sw_edge *edge = &sw_edges[i];
        uint32_t start = edge->bar * SW_BAR;
        if (phase < start) break;
        if (phase < start + 2*SW_BAR)
            return (sw_route){edge->from, edge->to, (phase-start)/2};
        landing = edge->to;
    }
    return (sw_route){landing, landing, 0};
}

static uint32_t sw_hash(uint32_t seed, sw_place place, int cell)
{
    /* Preserve the established street and platform seed identities. */
    uint32_t salt = place == SW_PLATFORM ? UINT32_MAX : (uint32_t)place;
    uint32_t hash = seed ^ (salt * 0x9e3779b9u) ^ ((uint32_t)cell * 0x85ebca6bu);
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

typedef ca_fm1_strip sw_strip;
#define sw_first ca_fm1_first

static uint32_t sw_detail(sw_place place, int cell, int period, int salt)
{
    /* Every layer completes an integral number of cells at bar 16. */
    return sw_hash(subway_seed,place,(cell & (period-1)) + salt);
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

typedef struct {
    uint8_t bay, variant, accent;
} sw_cast;

static struct {
    uint32_t seed;
    uint8_t ready;
    sw_cast platform, street;
} sw_posters;

static sw_cast sw_cast_poster(sw_place place, const cfa_mount_slot *slot)
{
    /* Salts own three independent choices. Four authored facade/wall bays
     * repeat every 16 bars; the selected bay is the stable wrapped key. */
    unsigned bay = sw_detail(place,0,1,83) & 3;
    unsigned variant = sw_detail(place,bay,4,307) % slot->count;
    return (sw_cast){bay,variant,(sw_detail(place,0,1,389) & 8) ? SW_TAG : SW_LIGHT};
}

#ifdef BGIRL_SUBWAY_SPATIAL_TEST
enum { SW_OBS_FACE, SW_OBS_FRAME, SW_OBS_MOTIF, SW_OBS_PIER, SW_OBS_SHOE, SW_OBS_BRACE, SW_OBS_DECK, SW_OBS_LANDING, SW_OBS_TREAD };
static void sw_observe_rect(int kind, int id, int x, int y, int xx, int yy);
#define SW_OBSERVE(kind, id, x, y, xx, yy) \
    sw_observe_rect(kind,id,x,sw_screen_y(y),xx,sw_screen_y(yy))
#else
#define SW_OBSERVE(kind, id, x, y, xx, yy) ((void)0)
#endif

static void sw_draw_poster(ca_fm1_mount_pose parent, ca_fm1_rect face,
                           int local_x, int local_y, const cfa_mount_slot *slot, sw_cast cast)
{
    const int8_t *f = slot->mount->frame;
    const uint8_t inks[] = {0,cast.accent,SW_STEEL,SW_RAIL};
    const cfa_recipe *recipe = slot->variants[cast.variant];
    face = ca_fm1_mount_rect(parent,face);
    ca_fm1_mount_pose anchor = {parent.x+local_x*parent.scale,
                               parent.y+local_y*parent.scale,parent.scale};
    ca_fm1_rect frame = ca_fm1_mount_rect(anchor,(ca_fm1_rect){f[0],f[1],f[2],f[3]});
    ca_fm1_rect clip = ca_fm1_intersect(frame,face);
    if (clip.left > clip.right || clip.top > clip.bottom) return;
    SW_OBSERVE(SW_OBS_FACE,parent.x,face.left,face.top,face.right,face.bottom);
    SW_OBSERVE(SW_OBS_FRAME,parent.x,frame.left,frame.top,frame.right,frame.bottom);
    sw_fill(clip.left,clip.top,clip.right,clip.bottom,SW_SHADOW);
    /* This profile accepts only fully contained recipes offline. Reject
     * a partially covered recipe at replay rather than painting off-face. */
    if (clip.left != frame.left || clip.right != frame.right ||
        clip.top != frame.top || clip.bottom != frame.bottom) return;
    for (unsigned i = 0; i < recipe->count; i++) {
        const uint8_t *line = recipe->segments[i];
        int x = anchor.x+line[2]*anchor.scale, y = anchor.y+line[3]*anchor.scale;
        int xx = anchor.x+line[4]*anchor.scale, yy = anchor.y+line[5]*anchor.scale;
        if (!i) SW_OBSERVE(SW_OBS_MOTIF,parent.x,x,y,xx,yy);
        sw_line(x,y,xx,yy,inks[line[1]]);
    }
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
    for (sw_strip bay = sw_first(wall,64); bay.x < SW_WIDTH; bay.cell++, bay.x += 64) {
        sw_geometry.cells++;
        int x = bay.x;
        /* Mortar starts at each bay's left edge; the advert recess
         * occupies the unbroken upper tile course above passing cars. */
        sw_line(x,y+9,x,y+63,SW_TILE_JOINT);
        sw_line(x,y+41,x+63,y+41,SW_STEEL);
        if ((bay.cell & 3) == sw_posters.platform.bay) {
            ca_fm1_rect face = ca_fm1_mount_rect((ca_fm1_mount_pose){x,y,1},sw_face_platform);
            sw_fill(face.left,face.top,face.right,face.bottom,SW_STEEL);
            sw_draw_poster((ca_fm1_mount_pose){x,y,1},sw_face_platform,
                           sw_anchor_platform_x,sw_anchor_platform_y,
                           &sw_slot_platform,sw_posters.platform);
        } else {
            sw_line(x+32,y+10,x+32,y+22,SW_TILE_JOINT);
            sw_line(x,y+23,x+63,y+23,SW_TILE_JOINT);
        }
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
    for (sw_strip p = sw_first(walk,128); p.x < SW_WIDTH; p.x += 128) {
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
        sw_fill(x,y+10,x+6,y+SW_FLOOR,SW_SHADOW);
        sw_fill(x-3,y+SW_FLOOR-3,x+9,y+SW_FLOOR,SW_STEEL);
        const uint8_t column_ink[] = {0,SW_STEEL,SW_MORTAR,SW_LIGHT};
        sw_art(&sw_column_recipe,x-5,y+10,1,column_ink);
    }
}

static void sw_storefront(ca_fm1_mount_pose bay, unsigned mounted, uint32_t detail)
{
    int x = bay.x, y = bay.y;
    int roof = mounted ? 23 : 23+(int)((detail>>4)&7);
    sw_fill(x,y+roof,x+62,y+SW_FLOOR,SW_SHADOW);
    sw_line(x,y+roof,x+62,y+roof,SW_BRICK);
    sw_line(x,y+roof+2,x,y+SW_FLOOR,SW_BRICK);
    sw_fill(x+1,y+74,x+62,y+77,SW_BRICK);
    sw_fill(x+8,y+54,x+33,y+69,SW_TILE_LOW);
    sw_line(x+20,y+54,x+20,y+69,SW_STEEL);
    sw_fill(x+43,y+49,x+56,y+74,SW_STEEL);
    sw_fill(x+45,y+51,x+54,y+74,SW_SHADOW);
    sw_line(x+6,y+51,x+35,y+51,detail & 1 ? SW_TAG : SW_LIGHT);
    if (mounted) {
        ca_fm1_rect face = ca_fm1_mount_rect(bay,sw_face_street);
        sw_fill(face.left,face.top,face.right,face.bottom,SW_BRICK);
        sw_draw_poster(bay,sw_face_street,sw_anchor_street_x,sw_anchor_street_y,
                       &sw_slot_street,sw_posters.street);
    } else {
        sw_fill(x+12,y+roof+6,x+24,y+roof+13,SW_RAIL);
        sw_fill(x+42,y+roof+6,x+51,y+roof+13,SW_RAIL);
    }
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
        sw_storefront((ca_fm1_mount_pose){p.x,y,1},(p.cell & 3) == sw_posters.street.bay,
                      sw_detail(SW_STREET,p.cell,4,0));
    }
    sw_fill(0,y+SW_FLOOR,239,y+84,SW_MORTAR);
    sw_line(0,y+SW_FLOOR,239,y+SW_FLOOR,SW_STEEL);
    sw_line(0,y+84,239,y+84,SW_RAIL);
    sw_line(0,y+93,239,y+93,SW_MORTAR);
    for (sw_strip p = sw_first(phase*SW_WALK >> 16,128); p.x < SW_WIDTH; p.x += 128)
        sw_line(p.x+64,y+SW_FLOOR,p.x+58,y+84,SW_STEEL);
}

static void sw_street_lamps(uint32_t phase, int y)
{
    if (y >= 100 || y + 93 < 0) return;
    for (sw_strip p = sw_first(phase * SW_WALK >> 16,128); p.x < SW_WIDTH; p.cell++, p.x += 128) {
        int x = p.x+35+(int)(sw_detail(SW_STREET,p.cell,4,91)&31);
        sw_receive_light(1,x+12,sw_screen_y(y+38),72,60,0xfe45,3);
        sw_geometry.cells++;
        sw_fill(x-3,y+SW_FLOOR,x+3,y+80,SW_STEEL);
        sw_line(x,y+SW_FLOOR,x,y+40,SW_STEEL);
        sw_line(x,y+40,x+9,y+37,SW_STEEL);
        sw_line(x+9,y+38,x+15,y+38,SW_LIGHT);
    }
}

/* Upper district replaces the street. Width/stride bounds include the
 * partially visible cell at either edge, and cover either viewport. */
_Static_assert(sizeof sw_pier_segments + sizeof sw_pier_palette +
               sizeof sw_skyline_segments + sizeof sw_skyline_palette +
               sizeof sw_plinth_segments + sizeof sw_plinth_palette <= 512,
               "waterfront immutable art budget");

static void sw_waterfront(uint32_t phase, int y)
{
    if (y >= 100 || y + 93 < 0) return;
    sw_fill(0,y,239,y+54,SW_SKY);
    sw_fill(0,y+55,239,y+73,SW_WATER);
    sw_line(0,y+55,239,y+55,SW_STEEL);
    sw_fill(0,y+SW_FLOOR,239,y+93,SW_MORTAR);
    sw_line(0,y+SW_FLOOR,239,y+SW_FLOOR,SW_TILE_LOW);
    sw_line(0,y+84,239,y+84,SW_SHADOW);
    sw_line(0,y+70,239,y+70,SW_STEEL);
    sw_line(0,y+64,239,y+64,SW_STEEL);

    for (sw_strip p = sw_first(phase*8u >> 16,256); p.x < SW_WIDTH; p.x += 256, p.cell++) {
        uint32_t detail = sw_detail(SW_WATERFRONT,p.cell,4,11);
        int dir = detail & 1 ? -1 : 1;
        int origin = p.x+(dir < 0 ? 255 : 0);
        int top = y+26+(int)((detail >> 4) & 3);
        for (unsigned i = 0; i < sw_skyline_recipe.count; i++) {
            const uint8_t *roof = sw_skyline_recipe.segments[i];
            int a = origin + dir*roof[2], b = origin + dir*roof[4];
            /* Flat ink-1 ridgelines anchor solid silhouettes against the
             * common waterline; the other ink keeps the traced spire. */
            if (roof[1] == 1)
                sw_fill(dir > 0 ? a : b,top+roof[3],dir > 0 ? b : a,y+54,SW_SHADOW);
            else
                sw_line(a,top+roof[3],b,top+roof[5],SW_STEEL);
        }
    }
    for (sw_strip p = sw_first(phase*12u >> 16,128); p.x < SW_WIDTH; p.x += 128, p.cell++) {
        uint32_t detail = sw_detail(SW_WATERFRONT,p.cell,4,23);
        int x = p.x+16+(int)(detail & 63);
        sw_line(x,y+60,x+19,y+60,SW_GLINT);
        sw_line(x+10,y+67,x+23,y+67,SW_STEEL);
    }
    int walk = phase*SW_WALK >> 16;
    sw_strip first = sw_first(walk,128);
    /* Draw the opaque architecture after wash replay. The lamp lens is
     * twelve local units left of the pier center, on its side bracket. */
    for (sw_strip p = first; p.x < SW_WIDTH; p.x += 128, p.cell++) {
        int pier = p.x+27+(int)(sw_detail(SW_WATERFRONT,p.cell,4,37)&15);
        sw_receive_light(1,pier-12,sw_screen_y(y+48),72,48,0xfe45,3);
    }
    sw_lighting.before[1] = sw_geometry.count;
    const uint8_t graffiti[] = {0,SW_TAG,SW_STEEL,SW_GLINT};
    for (sw_strip p = first; p.x < SW_WIDTH; p.x += 128, p.cell++) {
        uint32_t detail = sw_detail(SW_WATERFRONT,p.cell,4,37);
        int pier = p.x+27+(int)(detail & 15);
        int head = y+21, foot = y+SW_FLOOR;
        /* Each cap lies inside its deck bay. Horizontal chord ends share
         * a pixel at the underlying cell boundary; the diagonal shares
         * the actual jittered cap socket, not the cell's nominal center. */
        sw_fill(p.x,y+5,p.x+127,head,SW_SHADOW);
        sw_line(p.x,y+9,p.x+128,y+9,SW_STEEL);
        sw_line(p.x,head,p.x+128,head,SW_STEEL);
        SW_OBSERVE(SW_OBS_DECK,p.cell,p.x,y+9,p.x+127,head);
        SW_OBSERVE(SW_OBS_BRACE,p.cell,pier,head,p.x+127,y+9);
        sw_line(pier,head,p.x+127,y+9,SW_MORTAR);
        int cap_underside = head+4;
        sw_fill(pier-11,head,pier+11,cap_underside,SW_STEEL);
        sw_fill(pier-7,cap_underside,pier+7,foot-3,SW_SHADOW);
        sw_line(pier-7,cap_underside,pier-7,foot-3,SW_STEEL);
        SW_OBSERVE(SW_OBS_PIER,p.cell,pier,head,pier,foot-3);
        int shoe = foot;
#ifdef BGIRL_SUBWAY_SPATIAL_NEGATIVE_CONTROL
        shoe += 3;
#endif
        SW_OBSERVE(SW_OBS_SHOE,p.cell,pier-13,shoe-3,pier+13,shoe);
        sw_fill(pier-13,shoe-3,pier+13,shoe,SW_STEEL);
        sw_line(pier-12,y+48,pier-7,y+44,SW_STEEL);
        sw_fill(pier-15,y+47,pier-10,y+49,SW_RAIL);
        if (detail & 512) {
            sw_fill(p.x+72,y+66,p.x+114,foot,SW_SHADOW);
            sw_art(&sw_plinth_recipe,p.x+74,y+66,1,graffiti);
        }
    }
}

static int sw_elevation(sw_place place)
{
    return -sw_levels[place] * SW_RISE;
}

static int sw_eye(sw_route route)
{
    int start = sw_elevation(route.place), end = sw_elevation(route.target);
    int offset = (end-start)*(int)route.progress;
    /* Round down at either sign without relying on a signed right shift. */
    return start + (offset < 0 ? offset-65535 : offset)/65536;
}

static void sw_stairs(int x, sw_place from, sw_place to, int eye)
{
    if (x+72 < 0 || x-8 >= SW_WIDTH) return;
    int y = SW_FLOOR + sw_elevation(from) - eye;
    int rise = sw_elevation(to) - sw_elevation(from);
    /* Short horizontal thresholds meet the first tread and the last
     * riser. They replay over the aperture and both scene coverings. */
    sw_line(x-8,y,x,y,SW_RAIL);
    sw_line(x+64,y+rise,x+72,y+rise,SW_RAIL);
    SW_OBSERVE(SW_OBS_LANDING,x,x,y,x+64,y+rise);
    for (int step = 0; step < 8; step++) {
        int left = x+8*step, a = y+rise*step/8, b = y+rise*(step+1)/8;
        sw_fill(left,a < b ? a-17 : b-17,left+7,a > b ? a+2 : b+2,SW_SHADOW);
        if (step == 0 || step == 7)
            SW_OBSERVE(SW_OBS_TREAD,x,left,a,left+8,step == 7 ? b : a);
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
    if (!sw_posters.ready || sw_posters.seed != subway_seed) {
        sw_posters.seed = subway_seed;
        sw_posters.platform = sw_cast_poster(SW_PLATFORM,&sw_slot_platform);
        sw_posters.street = sw_cast_poster(SW_STREET,&sw_slot_street);
        sw_posters.ready = 1;
    }
    int eye = sw_eye(route), walk = phase * SW_WALK >> 16;
    uint32_t local = phase & (16u*SW_BAR-1);
    /* District changes at platform midpoints, where the upper floor is out
     * of view. A district spans the preceding ascent and following descent. */
    sw_place district = phase >= 8*SW_BAR && phase < 24*SW_BAR ? SW_WATERFRONT : SW_STREET;
    sw_geometry.camera = (ca_fm1_camera){64,256,SW_WIDTH,h,0,0,128,128};
    sw_geometry.count = sw_geometry.attempted = sw_geometry.clipped = 0;
    sw_geometry.dropped = sw_geometry.cells = sw_geometry.submissions = 0;
    sw_lighting.count[0] = sw_lighting.count[1] = 0;
    if (district == SW_STREET) sw_street(local,-eye);
    sw_platform(local,SW_RISE-eye);
    if (district == SW_STREET) {
        sw_lighting.before[1] = sw_geometry.count;
        sw_street_lamps(local,-eye);
    } else {
        sw_waterfront(phase,-eye);
    }
    /* Fixed entrance bays in the same moving world, visible on approach
     * and departure, not spawned at the route state boundary. */
    for (unsigned i = 0; i < NELEM(sw_edges); i++) {
        const sw_edge *edge = &sw_edges[i];
        int delta = (edge->bar*SW_WALK-walk+32*SW_WALK+16*SW_WALK) % (32*SW_WALK)
                    - 16*SW_WALK;
        sw_place upper = edge->from == SW_PLATFORM ? edge->to : edge->from;
        if (upper == district)
            sw_stairs(120+delta,edge->from,edge->to,eye);
    }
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
        T_MID,T_TEXT,T_THEME,T_SUPPORT,T_ACCENT,T_PLAY,T_BG,T_SURF,T_SURF,T_BG,T_MID,T_MID,T_SUPPORT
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
        ink[SW_WATER] = 0x22b0u;
        ink[SW_GLINT] = beat || section ? 0xfc9eu : 0xa45au;
    } else if (section || (beat && (word & SUB_DROP))) {
        ink[SW_LIGHT] = T_TEXT;
    }
    const char *landing = route.place == SW_PLATFORM ? "-1 PLATFORM" :
        route.place == SW_WATERFRONT ? "0 WATERFRONT" : "0 STREET";
    const char *sign = route.place == route.target ? landing :
        (sw_levels[route.target] < sw_levels[route.place] ? "0 > -1 DOWN" : "-1 > 0 UP");
    int entry = subway_ui.entry && route.place == route.target;
    subway_ui.entry = 0;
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
        cv_rect(4,4,route.place == SW_WATERFRONT && route.target == SW_WATERFRONT ? 110 : 85,18,T_BG);
        cv_text(6,5,&AF_C,sign,entry ? T_TEXT : ink[SW_LIGHT]);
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
