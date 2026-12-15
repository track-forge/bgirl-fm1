/* SPDX-License-Identifier: GPL-3.0-only
 * Original wire art: a sidewalk, island-platform and waterfront journey.
 * Lateral distance follows musical phase, not wall time or repaint count.
 */
#include "../../../lib/cyberart-fm1-adapter/native.h"
#include "subway_art_cutaway_tile.h"
#include "subway_art_cutaway_post.h"
#include "subway_art_wall.h"
#include "subway_art_column.h"
#include "subway_art_catalog.h"
#include "subway_art_venue_sub.h"
#include "subway_art_venue_twin.h"
#include "subway_art_venue_horn.h"
#include "subway_art_venue_mid.h"
#include "subway_art_venue_crate.h"
#include "subway_art_venue_steel.h"
#include "subway_art_car.h"
#include "subway_art_pier.h"
#include "subway_art_skyline.h"
#include "subway_art_plinth.h"
#include "subway_art_warehouse_truss.h"
#include "subway_art_warehouse_speaker.h"

_Static_assert(sizeof sw_wall_segments + sizeof sw_wall_palette +
               sizeof sw_column_segments + sizeof sw_column_palette +
               sizeof sw_crown_segments + sizeof sw_crown_palette +
               sizeof sw_car_segments + sizeof sw_car_palette <= 192,
               "generated subway const art table budget");

typedef enum { SW_STREET, SW_PLATFORM, SW_WATERFRONT, SW_INTERIOR, SW_PLACES } sw_place;
enum { SW_CAP = 192, SW_BAR = 1u << 16, SW_LOOP = 48 * SW_BAR };
enum { SW_WIDTH = 240, SW_FLOOR = 78, SW_RISE = 94, SW_WALK = 32, SW_WORLD = 1536, SW_INSERT = 512, SW_ROUTE_WORLD = SW_WORLD+SW_INSERT };
typedef enum { SW_STAIRS, SW_GRADE, SW_DOOR } sw_treatment;
typedef enum { SW_BAY, SW_PIER, SW_SHOP } sw_owner;
enum { SW_LOWER, SW_UPPER, SW_FIXTURE };
/* X is the fixed bay plus its local socket; Y is nominal, positive down.
 * The aperture bounds are local to the walking surface. */
typedef struct {
    uint16_t bay;
    int8_t x, facing, top, bottom;
    uint8_t floor, width, layer;
    sw_owner owner;
    sw_place place;
} sw_endpoint;
enum { STREET_DOWN, PLATFORM_WEST, PLATFORM_EAST, WATER_UP, WATER_DOWN,
       PLATFORM_RETURN, PLATFORM_EXIT, STREET_UP, WATER_OVER, STREET_WEST,
       STREET_EAST, WATER_BACK, STREET_DOOR, ROOM_DOOR, ROOM_EXIT, STREET_DOOR_OUT };
#define END(b,x,f,w,l,o,p) {b,x,f,-32,0,(l)==SW_LOWER?SW_FLOOR+SW_RISE:SW_FLOOR,w,l,o,p}
static const sw_endpoint sw_ends[] = {
    [STREET_DOWN]     = END(64,0,1,20,SW_UPPER,SW_BAY,SW_STREET),
    [PLATFORM_WEST]   = END(64,64,-1,20,SW_LOWER,SW_BAY,SW_PLATFORM),
    [PLATFORM_EAST]   = END(500,0,1,20,SW_LOWER,SW_BAY,SW_PLATFORM),
    [WATER_UP]        = END(500,64,-1,20,SW_UPPER,SW_BAY,SW_WATERFRONT),
    [WATER_DOWN]      = END(1040,0,1,20,SW_UPPER,SW_BAY,SW_WATERFRONT),
    [PLATFORM_RETURN] = END(1040,64,-1,20,SW_LOWER,SW_BAY,SW_PLATFORM),
    [PLATFORM_EXIT]   = END(1376,0,1,20,SW_LOWER,SW_BAY,SW_PLATFORM),
    [STREET_UP]       = END(1376,64,-1,20,SW_UPPER,SW_BAY,SW_STREET),
    [WATER_OVER]      = END(680,-40,1,24,SW_UPPER,SW_PIER,SW_WATERFRONT),
    [STREET_WEST]     = END(680,40,-1,24,SW_UPPER,SW_PIER,SW_STREET),
    [STREET_EAST]     = END(940,-40,1,24,SW_UPPER,SW_PIER,SW_STREET),
    [WATER_BACK]      = END(940,40,-1,24,SW_UPPER,SW_PIER,SW_WATERFRONT),
    [STREET_DOOR]     = END(24,-16,1,36,SW_UPPER,SW_SHOP,SW_STREET),
    [ROOM_DOOR]       = END(24,32,-1,36,SW_FIXTURE,SW_SHOP,SW_INTERIOR),
    [ROOM_EXIT]       = END(552,-32,1,30,SW_FIXTURE,SW_SHOP,SW_INTERIOR),
    [STREET_DOOR_OUT] = END(552,8,-1,30,SW_UPPER,SW_SHOP,SW_STREET),
};
#undef END
typedef struct { uint8_t a,b; sw_treatment treatment; uint8_t cover; } sw_link;
enum { WEST_FLIGHT, EAST_FLIGHT, RETURN_FLIGHT, EXIT_FLIGHT,
       WEST_PIER, EAST_PIER, SIDE_DOOR, EXIT_DOOR };
static const sw_link sw_links[] = {
    [WEST_FLIGHT]   = {STREET_DOWN,PLATFORM_WEST,SW_STAIRS,0},
    [EAST_FLIGHT]   = {PLATFORM_EAST,WATER_UP,SW_STAIRS,0},
    [RETURN_FLIGHT] = {WATER_DOWN,PLATFORM_RETURN,SW_STAIRS,0},
    [EXIT_FLIGHT]   = {PLATFORM_EXIT,STREET_UP,SW_STAIRS,0},
    [WEST_PIER]     = {WATER_OVER,STREET_WEST,SW_GRADE,12},
    [EAST_PIER]     = {STREET_EAST,WATER_BACK,SW_GRADE,12},
    [SIDE_DOOR]     = {STREET_DOOR,ROOM_DOOR,SW_DOOR,3},
    [EXIT_DOOR]     = {ROOM_EXIT,STREET_DOOR_OUT,SW_DOOR,5},
};
/* Leg times are in quarters of a route bar, not sequencer time. */
typedef struct { uint8_t start,end,link,reverse; } sw_leg;
static const sw_leg sw_legs[] = {
    {1,5,SIDE_DOOR,0}, {61,67,EXIT_DOOR,0},
    {72,80,WEST_FLIGHT,0}, {112,120,EAST_FLIGHT,0},
    {122,126,WEST_PIER,0}, {130,134,EAST_PIER,0},
    {136,144,RETURN_FLIGHT,0}, {176,184,EXIT_FLIGHT,0},
};
static int sw_world_x(const sw_endpoint *e) { return e->bay+e->x; }
static int sw_grade_x(const sw_endpoint *a, const sw_endpoint *b)
{
    return (sw_world_x(a)+sw_world_x(b))/2;
}

/* The waterfront reach terminates over the underground approaches.
 * Inside it, ordered grade links define every district and seam. */
typedef struct { int left, right; sw_place outside; } sw_district_reach;
static const sw_district_reach sw_reach = {416,1200,SW_STREET};

/* Keep the old streetscape (including its ornamental recessed shops)
 * at the same parallax phase. The warehouse portals are separate. */
enum { SW_STORE_BAY = 64, SW_STORE_PERIOD = 4,
       SW_ROOM_CELL = 1, SW_ROOM_JAMB = 35, SW_STORE_OFFSET = 30 };
static int sw_store_scroll(uint32_t phase)
{
    return (int)(phase * 16u >> 16)-SW_STORE_OFFSET;
}

static int sw_route_x(const sw_endpoint *e)
{
    return sw_world_x(e)+(e->owner==SW_SHOP ? 0 : SW_INSERT);
}

#if defined(BGIRL_SUBWAY_ROUTE_TEST)
typedef enum { SW_VALID, SW_ENDPOINT, SW_APERTURE, SW_FACING, SW_CONTACT,
               SW_TREATMENT, SW_SCHEDULE } sw_validation;
/* A builder has one wash replay mark. Keep non-adjacent instances of
 * the same builder out of one viewport by spacing seams at least a screen. */
static int sw_valid_districts(const sw_district_reach *reach, const sw_endpoint *ends,
                              const sw_link *links, unsigned n)
{
    int left=reach->left, found=0;
    sw_place place=SW_PLACES;
    if (reach->left<0 || reach->right>SW_WORLD ||
        (reach->outside!=SW_STREET && reach->outside!=SW_WATERFRONT)) return 0;
    for (unsigned i=0; i<n; i++) {
        const sw_link *l=links+i;
        if (l->treatment!=SW_GRADE) continue;
        const sw_endpoint *a=ends+l->a, *b=ends+l->b;
        int seam=sw_grade_x(a,b);
        if ((a->place!=SW_STREET && a->place!=SW_WATERFRONT) ||
            (b->place!=SW_STREET && b->place!=SW_WATERFRONT) ||
            (found && a->place!=place) || seam-left<SW_WIDTH ||
            sw_world_x(a)<left || sw_world_x(b)>reach->right) return 0;
        found=1;
        place=b->place;
        left=seam;
    }
    return found && reach->right-left>=SW_WIDTH;
}

static sw_validation sw_validate(const sw_endpoint *ends, unsigned n,
                                 const sw_link *links, unsigned m,
                                 const sw_leg *legs, unsigned count)
{
    for (unsigned i=0; i<n; i++) {
        const sw_endpoint *e=ends+i;
        if (e->place >= SW_PLACES || e->layer > SW_FIXTURE || e->owner > SW_SHOP ||
            e->bay >= SW_WORLD || sw_world_x(e)<0 || sw_world_x(e)>=SW_WORLD ||
            e->layer != (e->place==SW_PLATFORM ? SW_LOWER : e->place==SW_INTERIOR ? SW_FIXTURE : SW_UPPER))
            return SW_ENDPOINT;
        if (e->floor != SW_FLOOR+(e->layer==SW_LOWER ? SW_RISE : 0)) return SW_CONTACT;
        if (e->top >= e->bottom || e->top < -64 || e->bottom != 0 || !e->width || e->width>48)
            return SW_APERTURE;
    }
    for (unsigned i=0; i<m; i++) {
        const sw_link *l=links+i;
        if (l->a>=n || l->b>=n || l->a==l->b) return SW_ENDPOINT;
        const sw_endpoint *a=ends+l->a, *b=ends+l->b;
        int span=sw_world_x(b)-sw_world_x(a);
        if (a->facing!=1 || b->facing!=-1 || span<=0) return SW_FACING;
        if (a->place==b->place || a->bay!=b->bay || a->owner!=b->owner) return SW_ENDPOINT;
        if (a->top>-16 || b->top>-16 || a->width<8 || b->width<8) return SW_APERTURE;
        switch (l->treatment) {
        case SW_STAIRS:
            if (a->owner!=SW_BAY || span!=64 || a->floor==b->floor || l->cover) return SW_TREATMENT;
            break;
        case SW_GRADE:
            if (a->floor!=b->floor) return SW_CONTACT;
            if (a->owner!=SW_PIER || !l->cover || l->cover>=span/2 || a->layer!=SW_UPPER || b->layer!=SW_UPPER)
                return SW_TREATMENT;
            break;
        case SW_DOOR:
            if (a->floor!=b->floor) return SW_CONTACT;
            if (a->owner!=SW_SHOP || !((a->place==SW_STREET && b->place==SW_INTERIOR) ||
                  (a->place==SW_INTERIOR && b->place==SW_STREET)) ||
                !l->cover || l->cover>=span/2) return SW_TREATMENT;
            break;
        default: return SW_TREATMENT;
        }
    }
    sw_place place=SW_STREET;
    unsigned prev=0, door=0;
    int last=0;
    for (unsigned i=0; i<count; i++) {
        const sw_leg *leg=legs+i;
        if (leg->link>=m || leg->reverse>1 || leg->start<prev ||
            leg->end<=leg->start || leg->end>4*SW_LOOP/SW_BAR) return SW_SCHEDULE;
        const sw_link *l=links+leg->link;
        const sw_endpoint *a=ends+(leg->reverse?l->b:l->a);
        const sw_endpoint *b=ends+(leg->reverse?l->a:l->b);
        if (place!=a->place || sw_route_x(a)<last || sw_route_x(b)<=sw_route_x(a))
            return SW_SCHEDULE;
        if (l->treatment==SW_DOOR) {
            if (leg->reverse || sw_world_x(a)>=a->bay || sw_world_x(b)<=b->bay)
                return SW_CONTACT;
            if (door==1 && (leg->start-prev<32 || leg->start-prev>64))
                return SW_SCHEDULE;
            door++;
        }
        place=b->place;
        prev=leg->end;
        last=sw_route_x(b);
    }
    return place==SW_STREET && door==2 && count==m && last<SW_ROUTE_WORLD
         ? SW_VALID : SW_SCHEDULE;
}
#endif
enum { SW_MORTAR, SW_BRICK, SW_STEEL, SW_RAIL, SW_LIGHT, SW_TAG,
       SW_SKY, SW_SHADOW, SW_TILE, SW_TILE_LOW, SW_TILE_JOINT, SW_WATER, SW_GLINT, SW_ROOM_WALL, SW_ROOM_FLOOR, SW_ROOM_TRIM, SW_LASER, SW_EMITTER, SW_ROOM_PAPER, SW_INKS, SW_FILL = 128 };
typedef struct {
    sw_place place, target;
    uint32_t progress; /* Q16 along the directed leg; zero on a landing. */
    int x, eye;
    const sw_leg *leg;
} sw_route;
typedef struct { uint8_t x0, y0, x1, y1, ink; } sw_stroke;

static uint32_t subway_seed;
static struct {
    uint32_t word, seed, variant, ms, paints, notice;
} subway_graph;
static struct {
    uint32_t last_word, distance, changed_ms, lap;
    uint8_t active, initialized, overlay, entry;
    uint8_t rate;
} subway_ui = {.rate = 1};

enum { SW_DISTANCE_PERIOD = 2u * SW_LOOP, SW_OVERLAY_MS = 1000 };

static void subway_observe(uint32_t word)
{
    if (!subway_ui.initialized) {
        subway_ui.distance = ((word & SUB_PHASE_MASK) * 2u) % SW_DISTANCE_PERIOD;
        /* Initial placement does not imply any prior visits. */
        subway_ui.lap = 0;
        subway_ui.initialized = 1;
    } else if (subway_ui.active && (subway_ui.last_word & SUB_RUNNING) &&
               !((word ^ subway_ui.last_word) & SUB_EPOCH_MASK)) {
        /* Include any movement published with STOP. An epoch change is a
         * reset, not a forward wrap; all distances are in half-Q16 units. */
        uint32_t delta = (word - subway_ui.last_word) & SUB_PHASE_MASK;
        uint32_t moved = delta << subway_ui.rate;
        /* Phase has 22 bits, and the largest shift is two: the sum
         * safely fits uint32_t even across several visual periods. */
        uint32_t total = subway_ui.distance + moved;
        uint32_t next = total % SW_DISTANCE_PERIOD;
        subway_ui.lap += total / SW_DISTANCE_PERIOD;
        for (unsigned i = 0; i < NELEM(sw_legs); i++) {
            uint32_t arrival = (SW_BAR/2)*sw_legs[i].end;
            uint32_t since = (next + SW_DISTANCE_PERIOD - arrival) % SW_DISTANCE_PERIOD;
            if (since < moved && since < SW_BAR/4)
                subway_ui.entry = 1;
        }
        subway_ui.distance = next;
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
    int left,right, hidden_left,hidden_right;
    uint32_t count, attempted, clipped, dropped, cells, submissions;
    sw_stroke stroke[SW_CAP];
} sw_geometry;

enum { SW_LIGHTS_PER_LEVEL = 3, SW_LIGHT_LAYERS = 3 };
static struct {
    ca_fm1_light light[SW_LIGHT_LAYERS][SW_LIGHTS_PER_LEVEL];
    uint8_t count[SW_LIGHT_LAYERS], before[SW_LIGHT_LAYERS];
    uint8_t left[SW_LIGHT_LAYERS], right[SW_LIGHT_LAYERS], overflow;
    uint8_t platform_top;
} sw_lighting;
_Static_assert(sizeof sw_lighting <= 112, "light descriptors and layer marks");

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
    if (x+w <= sw_geometry.left || x >= sw_geometry.right || y+h <= top || y >= sw_geometry.camera.h)
        return;
    /* A 128-pixel strip pitches each fixture by 31 pixels of jitter at
     * most. Visible origins span less than 240+88+31 pixels, so at most
     * three strips can contribute, including partial edge footprints. */
    if (sw_lighting.count[layer] == SW_LIGHTS_PER_LEVEL) {
        sw_lighting.overflow++;
        return;
    }
    sw_lighting.left[layer] = sw_geometry.left;
    sw_lighting.right[layer] = sw_geometry.right;
    sw_lighting.light[layer][sw_lighting.count[layer]++] =
        (ca_fm1_light){x,y,w,h,tint,strength};
}

static int sw_lerp(int from, int to, unsigned fraction)
{
    int offset = (to-from)*(int)fraction;
    return from + (offset < 0 ? offset-65535 : offset)/65536;
}

static sw_route sw_journey(uint32_t phase)
{
    phase %= SW_LOOP;
    const sw_endpoint *landing = &sw_ends[STREET_DOOR];
    unsigned prev = 0;
    int x = 0;
    for (unsigned i=0; i<NELEM(sw_legs); i++) {
        const sw_leg *leg = &sw_legs[i];
        const sw_link *link = &sw_links[leg->link];
        const sw_endpoint *a = sw_ends+(leg->reverse ? link->b : link->a);
        const sw_endpoint *b = sw_ends+(leg->reverse ? link->a : link->b);
        unsigned start=leg->start*(SW_BAR/4), end=leg->end*(SW_BAR/4);
        if (phase < start) {
            unsigned t=(uint64_t)(phase-prev)*SW_BAR/(start-prev);
            return (sw_route){landing->place,landing->place,0,
                              sw_lerp(x,sw_route_x(a),t),landing->floor-SW_FLOOR,0};
        }
        if (phase < end) {
            unsigned t=(uint64_t)(phase-start)*SW_BAR/(end-start);
            return (sw_route){a->place,b->place,t,sw_lerp(sw_route_x(a),sw_route_x(b),t),
                              sw_lerp(a->floor,b->floor,t)-SW_FLOOR,leg};
        }
        prev=end;
        landing=b;
        x=sw_route_x(b);
    }
    return (sw_route){landing->place,landing->place,0,
                      sw_lerp(x,SW_ROUTE_WORLD,(uint64_t)(phase-prev)*SW_BAR/(SW_LOOP-prev)),
                      landing->floor-SW_FLOOR,0};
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
    if (x>=sw_geometry.hidden_left && x<sw_geometry.hidden_right &&
        xx>=sw_geometry.hidden_left && xx<sw_geometry.hidden_right) {
        sw_geometry.attempted++;
        sw_geometry.clipped++;
        return;
    }
    ca_fm1_pixels p;
    int left=sw_geometry.left;
    ca_fm1_camera camera=sw_geometry.camera;
    camera.w=sw_geometry.right-left;
    if (!ca_fm1_project(camera, (ca_fm1_point3){x-left,sw_screen_y(y),128},
                       (ca_fm1_point3){xx-left,sw_screen_y(yy),128}, &p)) {
        sw_geometry.attempted++;
        sw_geometry.clipped++;
        return;
    }
    sw_emit(p.x0+left,p.y0,p.x1+left,p.y1,ink);
}

static void sw_fill(int x, int y, int xx, int yy, uint8_t ink)
{
    int h = sw_geometry.camera.h;
    y = y*h/100;
    yy = yy*h/100;
    if (xx < sw_geometry.left || x >= sw_geometry.right || yy < 0 || y >= h ||
        (x>=sw_geometry.hidden_left && xx<sw_geometry.hidden_right)) {
        sw_geometry.attempted++;
        sw_geometry.clipped++;
        return;
    }
    sw_emit(x < sw_geometry.left ? sw_geometry.left : x,y < 0 ? 0 : y,
            xx >= sw_geometry.right ? sw_geometry.right-1 : xx,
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
                           int local_x, int local_y, const cfa_mount_slot *slot, sw_cast cast, uint8_t paper)
{
    const int8_t *f = slot->mount->frame;
    const uint8_t inks[] = {0,cast.accent,SW_STEEL,SW_RAIL};
    const cfa_recipe *recipe = cast.variant < slot->count ? slot->variants[cast.variant] : NULL;
    face = ca_fm1_mount_rect(parent,face);
    ca_fm1_mount_pose anchor = {parent.x+local_x*parent.scale,
                               parent.y+local_y*parent.scale,parent.scale};
    ca_fm1_rect frame = ca_fm1_mount_rect(anchor,(ca_fm1_rect){f[0],f[1],f[2],f[3]});
    ca_fm1_rect clip = ca_fm1_intersect(frame,face);
    if (clip.left > clip.right || clip.top > clip.bottom) return;
    SW_OBSERVE(SW_OBS_FACE,parent.x,face.left,face.top,face.right,face.bottom);
    SW_OBSERVE(SW_OBS_FRAME,parent.x,frame.left,frame.top,frame.right,frame.bottom);
    sw_fill(clip.left,clip.top,clip.right,clip.bottom,paper);
    /* This profile accepts only fully contained recipes offline. Reject
     * a partially covered recipe at replay rather than painting off-face. */
    if (!recipe || clip.left != frame.left || clip.right != frame.right ||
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

static void sw_platform(uint32_t phase, uint32_t train_phase, int y)
{
    if (y >= 100 || y + 99 < 0) return;
    int wall = phase * 16u >> 16, walk = phase * SW_WALK >> 16;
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
                           &sw_slot_platform,sw_posters.platform,SW_SHADOW);
        } else {
            sw_line(x+32,y+10,x+32,y+22,SW_TILE_JOINT);
            sw_line(x,y+23,x+63,y+23,SW_TILE_JOINT);
        }
    }
    sw_lighting.before[0] = sw_geometry.count;
    sw_lighting.platform_top = y+6 > 0 ? sw_screen_y(y+6) : 0;
    /* A three-car consist, including a pause with an empty track. Only
     * car bodies intersecting the viewport are submitted. */
    int train = sw_train_x(train_phase);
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
    sw_fill(0,y+SW_FLOOR+4,239,y+99,SW_SHADOW);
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

/* Mounted shop, with the poster on the left face and a separate
 * projected opening on the right. The room itself is behind this wall. */
static void sw_shop_wall(int x, int y, int top, int l, int r)
{
    sw_fill(x,y+16,x+62,top-1,SW_BRICK);
    sw_fill(x,top,l-1,y+77,SW_BRICK);
    sw_fill(r+1,top,x+62,y+77,SW_BRICK);
    sw_line(x,y+18,x+62,y+18,SW_STEEL);
    sw_line(x,y+37,x+62,y+37,SW_MORTAR);
    sw_fill(l-2,top-3,r+2,top-1,SW_STEEL);
    sw_fill(l-3,top,l-1,y+77,SW_STEEL);
    sw_fill(r+1,top,r+3,y+77,SW_STEEL);
    sw_fill(l,top,r,y+77,SW_SHADOW);
}

static void sw_storefront(ca_fm1_mount_pose bay, unsigned mounted, uint32_t detail, int room)
{
    int x = bay.x, y = bay.y;
    int roof = mounted ? 23 : 23+(int)((detail>>4)&7);
    if (room) {
        int l=x+SW_ROOM_JAMB+3;
        sw_shop_wall(x,y,y+SW_FLOOR-32,l,l+22);
    } else {
        sw_fill(x,y+roof,x+62,y+SW_FLOOR,SW_SHADOW);
        sw_line(x,y+roof,x+62,y+roof,SW_BRICK);
        sw_line(x,y+roof+2,x,y+SW_FLOOR,SW_BRICK);
        sw_fill(x+1,y+74,x+62,y+77,SW_BRICK);
        sw_fill(x+8,y+54,x+33,y+69,SW_TILE_LOW);
        sw_line(x+20,y+54,x+20,y+69,SW_STEEL);
        sw_fill(x+43,y+49,x+56,y+74,SW_STEEL);
        sw_fill(x+45,y+51,x+54,y+74,SW_SHADOW);
        sw_line(x+6,y+51,x+35,y+51,detail & 1 ? SW_TAG : SW_LIGHT);
    }
    if (mounted) {
        ca_fm1_rect face = ca_fm1_mount_rect(bay,sw_face_street);
        sw_fill(face.left,face.top,face.right,face.bottom,SW_BRICK);
        sw_draw_poster(bay,sw_face_street,sw_anchor_street_x,sw_anchor_street_y,
                       &sw_slot_street,sw_posters.street,SW_SHADOW);
    } else if (!room) {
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
    int store_scroll=sw_store_scroll(phase);
    for (sw_strip p = sw_first(store_scroll,SW_STORE_BAY); p.x < SW_WIDTH; p.cell++, p.x += SW_STORE_BAY) {
        sw_geometry.cells++;
        sw_storefront((ca_fm1_mount_pose){p.x,y,1},(p.cell & 3) == sw_posters.street.bay,
                      sw_detail(SW_STREET,p.cell,SW_STORE_PERIOD,0),
                      (p.cell & (SW_STORE_PERIOD-1))==SW_ROOM_CELL);
    }
    sw_fill(0,y+SW_FLOOR,239,y+84,SW_MORTAR);
    sw_line(0,y+SW_FLOOR,239,y+SW_FLOOR,SW_STEEL);
    sw_line(0,y+84,239,y+84,SW_RAIL);
    sw_line(0,y+93,239,y+93,SW_MORTAR);
    for (sw_strip p = sw_first(phase*SW_WALK >> 16,128); p.x < SW_WIDTH; p.x += 128)
        sw_line(p.x+64,y+SW_FLOOR,p.x+58,y+84,SW_STEEL);
    for (sw_strip p=sw_first(store_scroll,SW_STORE_BAY); p.x<sw_geometry.right;
         p.cell++, p.x+=SW_STORE_BAY) {
        if ((p.cell & (SW_STORE_PERIOD-1))!=SW_ROOM_CELL) continue;
        int l=p.x+SW_ROOM_JAMB+3, floor=y+SW_FLOOR;
        sw_line(l-3,floor,l+25,floor,SW_RAIL);
    }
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
        sw_receive_light(2,pier-12,sw_screen_y(y+48),72,48,0xfe45,3);
    }
    sw_lighting.before[2] = sw_geometry.count;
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

static int sw_eye(sw_route route) { return route.eye; }

static int sw_relative(int world, sw_route route)
{
    int dx=world-route.x;
    if (dx < -SW_WORLD/2) dx+=SW_WORLD;
    if (dx >= SW_WORLD/2) dx-=SW_WORLD;
    return SW_WIDTH/2+dx;
}

static const sw_endpoint *sw_lower(const sw_link *link)
{
    const sw_endpoint *a=sw_ends+link->a;
    return a->layer==SW_LOWER ? a : sw_ends+link->b;
}

enum { SW_LANDING = 8 };

static void sw_platform_bounds(sw_route route, int *left, int *right)
{
    /* Choose the nearest lower interval; the gap between runs is wider
     * than a viewport, so changing the selected interval exposes nothing. */
    int west=-SW_WORLD, east=2*SW_WORLD;
    int next=2*SW_WORLD, previous=-SW_WORLD;
    for (unsigned i=0; i<NELEM(sw_links); i++) {
        const sw_link *link=sw_links+i;
        if (link->treatment!=SW_STAIRS) continue;
        const sw_endpoint *e=sw_lower(link);
        int x=sw_relative(sw_world_x(e),route);
        if (e->facing<0) {
            if (x<=SW_WIDTH/2 && x>west) west=x;
            if (x>SW_WIDTH/2 && x<next) next=x;
        } else {
            if (x>=SW_WIDTH/2 && x<east) east=x;
            if (x<SW_WIDTH/2 && x>previous) previous=x;
        }
    }
    if (next<east && previous>west) {
        if (SW_WIDTH/2-previous < next-SW_WIDTH/2) east=previous;
        else west=next;
    }
    *left=clamp(west-SW_LANDING,0,SW_WIDTH);
    *right=clamp(east+SW_LANDING+1,0,SW_WIDTH);
}

/* The rear masonry extends under the entire street, independently of
 * the open platform reach. Its world phase agrees with the platform bays
 * and wraps on a multiple of the tile period. Only the foreground train,
 * walk, adverts and washes are confined to the lower sockets. */
static void sw_cutaway(sw_route route)
{
    int y=SW_RISE-route.eye, floor=y+SW_FLOOR;
    int right=SW_WIDTH-1;
#if defined(BGIRL_SUBWAY_SPATIAL_TEST) && defined(BGIRL_SUBWAY_BROKEN_WALL_CONTROL)
    right-=24;
#endif
    sw_fill(0,y+6,right,y+42,SW_TILE);
    sw_fill(0,y+43,right,y+63,SW_TILE_LOW);
    sw_fill(0,y+64,right,floor-1,SW_MORTAR);
    sw_fill(0,floor,right,floor+3,SW_STEEL);
    sw_fill(0,floor+4,right,floor+21,SW_SHADOW);
    sw_line(0,floor+21,right,floor+21,SW_MORTAR);
    sw_line(0,y+43,right,y+43,SW_TILE_JOINT);
    const uint8_t tile_ink[] = {0,SW_TILE_JOINT};
    sw_geometry.right=right+1;
    for (sw_strip tile=sw_first(route.x/2,64); tile.x<=right; tile.x+=64)
        sw_art(&sw_cutaway_tile_recipe,tile.x,y+6,1,tile_ink);
    sw_geometry.right=SW_WIDTH;
}

/* The portal bay is a physical socket. The exterior reveals the room in
 * the same world coordinates used by the moving camera after crossing.
 * Near-face expansion clips the reveal; it never rescales the props. */
typedef struct {
    sw_route route;
    int center, depth, visible, exit, width, trim;
} sw_portal;

static int sw_west_approach(sw_route route)
{
    return route.x>SW_ROUTE_WORLD-SW_WIDTH/2;
}

static int sw_room_world(sw_route route)
{
    return route.x-(sw_west_approach(route) ? SW_ROUTE_WORLD : 0);
}

static uint32_t sw_room_visit(sw_route route, uint32_t lap)
{
    /* West aperture previews the incoming cast even before phase zero. */
#ifdef BGIRL_SUBWAY_VENUE_LATE_CONTROL
    return lap;
#else
    return lap+sw_west_approach(route);
#endif
}

static sw_portal sw_warehouse_portal(sw_route route)
{
    int world=sw_room_world(route);
    const sw_endpoint *entry=sw_ends+STREET_DOOR;
    const sw_endpoint *exit=sw_ends+STREET_DOOR_OUT;
    int east=world>=(entry->bay+exit->bay)/2;
    const sw_endpoint *socket=east ? exit : entry;
    int dx=socket->bay-world, depth=east ? dx : -dx;
    int visible=route.eye==0 && depth>=-SW_WIDTH/2 && (!east || world<576);
    return (sw_portal){route,SW_WIDTH/2+dx,depth,visible,east,socket->width,
                       sw_links[east?EXIT_DOOR:SIDE_DOOR].cover};
}

enum { SW_LENS_TOP = 30, SW_LENS_BOTTOM = 33, SW_EMITTER_Y = 77 };

static int sw_deck(int base, uint32_t cast)
{
    return base+((cast&16) ? 4+(cast&15) : 73+((cast>>8)&7));
}

#ifdef BGIRL_SUBWAY_LIGHT_TEST
#define BGIRL_WAREHOUSE_FAN_WITNESS 1
static int sw_fan_disabled, sw_emitter_disabled;
#endif

enum { SW_ACID, SW_DUB, SW_CHROME, SW_VENUES };
    static const uint16_t sw_room_colors[SW_VENUES][4] = {
        {0x2123,0x4207,0xc649,0x31a3}, /* acid yellow / soot */
        {0x3105,0x51e7,0xd50d,0x3945}, /* amber / walnut */
        {0x1968,0x324c,0x6e59,0x220a}, /* cyan / steel */
    };


typedef struct { uint32_t visit; int venue, raven; } sw_encounter;

static uint32_t sw_venue_hash(uint32_t visit, int bay, uint32_t purpose)
{
    return sw_hash(subway_seed ^ sw_hash(visit,SW_INTERIOR,purpose),SW_INTERIOR,bay);
}

static sw_encounter sw_encounter_at(uint32_t visit)
{
    /* A seed-selected permutation, not a random walk: every three visits
     * feature all venues. UINT32_MAX bridges phase 2 to phase 0 on rollover. */
    unsigned order=sw_venue_hash(0,0,11);
    unsigned phase=visit==UINT32_MAX ? 1 : visit%SW_VENUES;
#ifdef BGIRL_SUBWAY_VENUE_REPEAT_CONTROL
    phase=0;
#endif
    int venue=(order%3 + (order&8 ? phase : 2*phase))%SW_VENUES;
    uint32_t rare=sw_venue_hash(visit,0,73);
    return (sw_encounter){visit,venue,(rare&31)==0 ? (int)((rare>>5)&3) : -2};
}

enum { SUB, TWIN, HORN, MID, CRATE, STACK_END };
static const struct { const cfa_recipe *recipe; uint8_t w,h; } sw_modules[] = {
    {&sw_venue_sub_recipe,40,13}, {&sw_venue_twin_recipe,32,15},
    {&sw_venue_horn_recipe,24,9}, {&sw_venue_mid_recipe,26,12}, {&sw_venue_crate_recipe,32,10},
};
static const uint8_t sw_stacks[SW_VENUES][2][4] = {
    {{SUB,MID,STACK_END}, {SUB,TWIN,STACK_END}},
    {{SUB,TWIN,MID,HORN}, {SUB,CRATE,MID,HORN}},
    {{CRATE,HORN,STACK_END}, {SUB,HORN,STACK_END}},
};

static void sw_sound_system(int center, int venue, int bay, const uint8_t *structure)
{
    int y=SW_EMITTER_Y;
#ifdef BGIRL_SUBWAY_VENUE_FLOAT_CONTROL
    y-=4;
#endif
    const uint8_t *modules=sw_stacks[venue][(unsigned)bay&1u];
    for (unsigned i=0; i<4 && modules[i]!=STACK_END; i++) {
        unsigned kind=modules[i];
        int x=center-sw_modules[kind].w/2, bottom=y;
        y-=sw_modules[kind].h;
        if (x+sw_modules[kind].w<sw_geometry.left || x>=sw_geometry.right) continue;
        sw_fill(x,y,x+sw_modules[kind].w,bottom,SW_SHADOW);
        sw_art(sw_modules[kind].recipe,x,y,1,structure);
    }
}

static void sw_warehouse(sw_route route, int left, int right, sw_encounter room)
{
    int world=sw_room_world(route);
    sw_geometry.left=left;
    sw_geometry.right=right;
    sw_fill(left,0,right-1,100,SW_ROOM_WALL);
    sw_fill(left,69,right-1,100,SW_ROOM_FLOOR);
    sw_line(left,78,right-1,78,SW_ROOM_TRIM);
    sw_line(left,88,right-1,88,SW_ROOM_TRIM);
    const uint8_t structure[4]={0,SW_ROOM_TRIM};
    for (int x=((SW_WIDTH/2-world+640)&63)-64; x<right; x+=64)
        if (x+64>=left)
            sw_art(&sw_warehouse_truss_recipe,x,12,1,structure);
    uint32_t word=subway_graph.word;
    int beat=(word&16383u)<2700u;
    int drop=!!(word&SUB_DROP);
    /* Fixtures are at 128-column pitch: at most three wash footprints
     * intersect a viewport. Record the wash before foreground gear. */
    sw_lighting.before[2]=sw_geometry.count;
    /* At LCD height 220 the nominal cone is 86 rows. Keep its origin
     * attached to the lamp but fit the adapter's supported footprint. */
    int beam_top=sw_screen_y(SW_LENS_BOTTOM)-2;
    int beam_height=clamp(sw_screen_y(70)-beam_top,1,CA_FM1_LIGHT_H);
    for (int cell=-1; cell<=5; cell++) {
        int base=SW_WIDTH/2-world+128*cell, lamp=base+57;
        if (base+128<left || base>=right) continue;
        sw_geometry.cells++;
        sw_receive_light(2,lamp,beam_top,64,beam_height,
                         drop?0xf81f:0x47fe,2+beat+2*drop);
    }
    /* One sweep per four beats. The phase mask repeats on a whole cycle;
     * camera speed, display refresh and stop do not drive the angles. */
    unsigned cycle=word&(SW_BAR-1);
    unsigned ramp=cycle<=SW_BAR/2 ? cycle : SW_BAR-cycle;
    int swing=(int)((ramp*112u+SW_BAR/2)/SW_BAR)-28;
#ifdef BGIRL_SUBWAY_LIGHT_TEST
    if (!sw_fan_disabled)
#endif
    for (int cell=-1; cell<=5; cell++) {
        int base=SW_WIDTH/2-world+128*cell;
        if (base+151<left || base-20>=right) continue;
        int emitter=sw_deck(base,sw_venue_hash(room.visit,cell,23))+18;
        if (emitter+40<left || emitter-40>=right) continue;
        for (int ray=-12; ray<=12; ray+=12)
            sw_line(emitter,SW_EMITTER_Y,emitter+swing+ray,97,SW_LASER);
    }
    for (int cell=-1; cell<=5; cell++) {
        uint32_t cast=sw_venue_hash(room.visit,cell,23);
        int base=SW_WIDTH/2-world+128*cell, lamp=base+57;
        if (base+128<left || base>=right) continue;
        sw_line(lamp,20,lamp,SW_LENS_TOP,SW_ROOM_TRIM);
        sw_fill(lamp-6,SW_LENS_TOP,lamp+6,SW_LENS_BOTTOM,drop?SW_TAG:SW_LIGHT);
        int stack=base+((cast&16) ? 97+((cast>>8)&7) : 24+(cast&7));
        int deck=sw_deck(base,cast);
        sw_sound_system(stack,room.venue,cell,structure);
        if (room.venue==SW_CHROME)
            sw_art(&sw_venue_steel_recipe,base+50,51,1,structure);
        sw_fill(deck,60,deck+37,77,SW_SHADOW);
        sw_line(deck,60,deck+37,60,SW_ROOM_TRIM);
        sw_fill(deck+13,59,deck+23,63,SW_ROOM_TRIM);
        sw_line(deck+3,58,deck+11,58,SW_LIGHT);
        sw_line(deck+25,58,deck+34,58,SW_LIGHT);
#ifdef BGIRL_SUBWAY_LIGHT_TEST
        if (!sw_emitter_disabled)
#endif
        sw_fill(deck+16,76,deck+20,SW_EMITTER_Y,SW_EMITTER);
        static const cfa_mount_slot *const flyers[] = {
            &sw_slot_venue_flyer_0, &sw_slot_venue_flyer_1, &sw_slot_venue_flyer_2
        };
        uint32_t flyer=sw_venue_hash(room.visit,cell,41);
        int raven=cell==room.raven;
        int variant=raven ? 1 : room.venue==SW_CHROME ? 0 : room.venue==SW_ACID ?
                    (flyer&3)==0 : flyer&1;
        sw_draw_poster((ca_fm1_mount_pose){base,0,1},sw_face_venue_flyer_0,
                       deck-base+4+(int)((flyer>>4)&3),34+(int)((flyer>>6)&7),
                       flyers[raven ? SW_CHROME : room.venue],
                       (sw_cast){cell,variant,(flyer&256) ? SW_ROOM_TRIM : SW_LIGHT},
                       flyer&512 ? SW_SHADOW : SW_ROOM_PAPER);
    }
    sw_geometry.left=0;
    sw_geometry.right=SW_WIDTH;
}

static void sw_portal_paint(sw_portal p, sw_encounter room)
{
    int near=clamp(p.depth,0,32);
    /* Exit width and trim differ; the sill remains on the street chord
     * until the expanding opening exposes the continuing interior floor. */
    int half=p.width/2+near*5;
    if (p.exit && p.depth<0) {
        /* The east return is a recessed, side-on view; let the opening
         * hide behind its return as the camera approaches the stairs. */
        half += p.depth;
        if (half<=0) return;
    }
    int top=SW_FLOOR-36-near*2;
    int bottom=SW_FLOOR+near;
    int left=p.center-half, right=p.center+half;
#ifdef BGIRL_SUBWAY_DOOR_DRIFT_CONTROL
    left-=12;
    right-=12;
#endif
    int l=clamp(left,0,SW_WIDTH), r=clamp(right+1,0,SW_WIDTH);
    if (l>=r) return;
    sw_warehouse(p.route,l,r,room);
    /* Mask room top and bottom, including its wash. Cheeks remain opaque. */
    sw_fill(left-p.trim,0,right+p.trim,top,SW_SHADOW);
    sw_fill(left-p.trim,bottom,right+p.trim,100,SW_MORTAR);
    sw_fill(left-p.trim,top,left-1,bottom,SW_STEEL);
    sw_fill(right+1,top,right+p.trim,bottom,SW_STEEL);
    sw_line(left-1,top,right+1,top,p.exit?SW_TAG:SW_LIGHT);
    if (!near) {
        sw_line(left-p.trim,SW_FLOOR,right+p.trim,SW_FLOOR,SW_RAIL);
        sw_line(left-8,82,right+8,82,p.exit?SW_TAG:SW_LIGHT);
    }
}

static void sw_stairs(const sw_endpoint *a, const sw_endpoint *b, sw_route route)
{
    int x=sw_relative(sw_world_x(a),route), span=sw_world_x(b)-sw_world_x(a);
    if (x+span+8 < 0 || x-8 >= SW_WIDTH) return;
    int y=a->floor-route.eye, rise=b->floor-a->floor;
    /* The solid interior removes the face/curb across the actual aperture.
     * The rail and its supports use the same sockets as the treads. */
    sw_line(x-SW_LANDING,y,x,y,SW_RAIL);
    sw_line(x+span,y+rise,x+span+SW_LANDING,y+rise,SW_RAIL);
    SW_OBSERVE(SW_OBS_LANDING,x,x,y,x+span,y+rise);
    for (int step=0; step<8; step++) {
        int left=x+span*step/8, right=x+span*(step+1)/8;
        int p=y+rise*step/8, q=y+rise*(step+1)/8;
        sw_fill(left,(p<q?p:q)-16,right-1,(p>q?p:q)+2,SW_SHADOW);
        if (step==0 || step==7)
            SW_OBSERVE(SW_OBS_TREAD,x,left,p,right,step==7?q:p);
        sw_line(left,p,right,p,SW_RAIL);
        sw_line(right,p,right,q,SW_RAIL);
    }
    /* Matching returns and posts are reflected out onto the existing
     * ledges; both posts meet the upper ends of the same landing chords. */
    const uint8_t post_ink[] = {0,SW_LIGHT};
    sw_art(&sw_cutaway_post_recipe,x,y-15,-a->facing,post_ink);
    sw_art(&sw_cutaway_post_recipe,x+span,y+rise-15,-b->facing,post_ink);
    sw_line(x,y-15,x+span,y+rise-15,SW_LIGHT);
    sw_fill(x+span/2-2,y+rise/2-17,x+span/2+2,y+rise/2-14,SW_RAIL);
    for (int i=2; i<8; i+=2) {
        int p=y+rise*i/8, xx=x+span*i/8;
        sw_line(xx,p-15,xx,p,SW_STEEL);
    }
}

static void sw_pier_gate(int x, int y, int cover, int aperture_top)
{
    int l=x-cover, r=x+cover;
    sw_fill(l-5,y-100,r+5,y-2,SW_SHADOW);
    sw_fill(l-18,y-60,r+18,y-51,SW_STEEL);
    sw_line(l-18,y-57,r+18,y-57,SW_MORTAR);
    sw_fill(l-9,y-51,l-4,y-5,SW_STEEL);
    sw_fill(r+4,y-51,r+9,y-5,SW_STEEL);
    sw_fill(l-14,y-11,r+14,y-5,SW_SHADOW);
    sw_fill(l-18,y-5,r+18,y+16,SW_STEEL);
    sw_line(l-18,y,r+18,y,SW_RAIL);
    sw_fill(x-3,y+aperture_top+4,x+3,y+aperture_top+8,SW_LIGHT);
}

static void sw_domain(int l, int r)
{
    sw_geometry.left=l;
    sw_geometry.right=r;
}

static void sw_upper(sw_place place, uint32_t local, uint32_t phase, int eye, int l, int r)
{
    if (l >= r) return;
    sw_domain(l,r);
    switch (place) {
    case SW_STREET:
        sw_street(local,-eye);
        sw_lighting.before[1] = sw_geometry.count;
        sw_street_lamps(local,-eye);
        break;
    case SW_WATERFRONT:
        sw_waterfront(phase,-eye);
        break;
    default:
        break; /* Fixture and lower-layer builders are not upper districts. */
    }
}

static void sw_district(sw_place place, int left, int right, sw_route route,
                        uint32_t local, uint32_t walk)
{
    int origin=SW_WIDTH/2-route.x;
    sw_upper(place,local,walk,route.eye,clamp(left+origin,0,SW_WIDTH),
             clamp(right+origin,0,SW_WIDTH));
}

static void sw_districts(const sw_district_reach *reach, const sw_endpoint *ends,
                         const sw_link *links, unsigned n, sw_route route,
                         uint32_t local, uint32_t walk)
{
#ifdef BGIRL_SUBWAY_FIXED_DISTRICT_CONTROL
    /* The old compositor ignored relocated endpoint ownership/bounds. */
    reach=&sw_reach;
    ends=sw_ends;
    links=sw_links;
    n=NELEM(sw_links);
#endif
    int left=reach->left, started=0;
    sw_place place=reach->outside;
    for (unsigned i=0; i<n; i++) {
        const sw_link *link=links+i;
        if (link->treatment!=SW_GRADE) continue;
        const sw_endpoint *a=ends+link->a, *b=ends+link->b;
        int seam=sw_grade_x(a,b);
        if (!started) {
            if (a->place==reach->outside) left=-SW_WIDTH;
            else sw_district(reach->outside,-SW_WIDTH,left,route,local,walk);
            started=1;
        }
        sw_district(a->place,left,seam,route,local,walk);
        left=seam;
        place=b->place;
    }
    int right=place==reach->outside ? SW_WORLD+SW_WIDTH : reach->right;
    sw_district(place,started ? left : -SW_WIDTH,right,route,local,walk);
    if (place!=reach->outside)
        sw_district(reach->outside,right,SW_WORLD+SW_WIDTH,route,local,walk);
}

static void sw_grade_gate(const sw_endpoint *a, const sw_endpoint *b,
                          const sw_link *link, sw_route route)
{
    int x=sw_relative(sw_grade_x(a,b),route), y=a->floor-route.eye;
    if (x+link->cover+18>=0 && x-link->cover-18<SW_WIDTH && y>=0)
        sw_pier_gate(x,y,link->cover,(a->top>b->top ? a->top : b->top));
}

static void sw_scene(uint32_t phase, int h, sw_route route, sw_encounter room)
{
    if (!sw_posters.ready || sw_posters.seed != subway_seed) {
        sw_posters.seed = subway_seed;
        sw_posters.platform = sw_cast_poster(SW_PLATFORM,&sw_slot_platform);
        sw_posters.street = sw_cast_poster(SW_STREET,&sw_slot_street);
        sw_posters.ready = 1;
    }
    int eye=sw_eye(route);
    sw_geometry.camera = (ca_fm1_camera){64,256,SW_WIDTH,h,0,0,128,128};
    sw_geometry.hidden_left=sw_geometry.hidden_right=0;
    sw_geometry.count = sw_geometry.attempted = sw_geometry.clipped = 0;
    sw_geometry.dropped = sw_geometry.cells = sw_geometry.submissions = 0;
    memset(sw_lighting.count,0,sizeof sw_lighting.count);
    sw_lighting.overflow=0;
    sw_domain(0,SW_WIDTH);

    sw_portal portal=sw_warehouse_portal(route);
    int near=clamp(portal.depth,0,32);
    int half=portal.width/2+near*5;
    if (portal.depth>=32 || (near>=22 && portal.center-half<=0 && portal.center+half>=SW_WIDTH-1)) {
        sw_warehouse(route,0,SW_WIDTH,room);
        return;
    }
    /* At x<512 in the east wing the aperture is already full. */
    if (route.x>=SW_INSERT) route.x-=SW_INSERT;
    uint32_t walk=route.x*(SW_BAR/SW_WALK);
    uint32_t local=walk & (16u*SW_BAR-1);
    if (portal.visible && near>0) {
        int l=clamp(portal.center-half,0,SW_WIDTH);
        int r=clamp(portal.center+half+1,0,SW_WIDTH);
        /* At the threshold the opaque surround overwrites its complete
         * horizontal strip. Render only the visible exterior sides. */
        if (l==0 || r==SW_WIDTH) {
            sw_upper(SW_STREET,local,walk,eye,l==0?r:0,l==0?SW_WIDTH:l);
            sw_domain(0,SW_WIDTH);
            sw_portal_paint(portal,room);
            return;
        }
        sw_geometry.hidden_left=l;
        sw_geometry.hidden_right=r;
    }
    if (eye < SW_FLOOR+15)
        sw_districts(&sw_reach,sw_ends,sw_links,NELEM(sw_links),route,local,walk);
    sw_domain(0,SW_WIDTH);
    if (SW_RISE-eye+6 < 100) {
        sw_cutaway(route);
        int left,right;
        sw_platform_bounds(route,&left,&right);
        if (left<right) {
            sw_domain(left,right);
            sw_platform(local,phase % (8u*SW_BAR),SW_RISE-eye);
            sw_domain(0,SW_WIDTH);
        }
    }
    for (unsigned i=0; i<NELEM(sw_links); i++) {
        const sw_link *link=sw_links+i;
        const sw_endpoint *a=sw_ends+link->a, *b=sw_ends+link->b;
        if (link->treatment==SW_STAIRS) {
            sw_stairs(a,b,route);
        }
        else if (link->treatment==SW_GRADE)
            sw_grade_gate(a,b,link,route);
    }
    sw_geometry.hidden_left=sw_geometry.hidden_right=0;
    if (portal.visible) sw_portal_paint(portal,room);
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
                                 unsigned alpha, unsigned layer)
{
    from = clamp(from,sw_lighting.left[layer],sw_lighting.right[layer]);
    to = clamp(to,sw_lighting.left[layer],sw_lighting.right[layer]);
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
    if (sw_light_disabled==1 || (sw_light_disabled==2 && layer!=2)) return;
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
            sw_light_span(l+outer,l+middle,pixels,packed,1,layer);
            sw_light_span(l+middle,l+inner,pixels,packed,2,layer);
            sw_light_span(l+inner,r-inner,pixels,packed,core,layer);
            sw_light_span(r-inner,r-middle,pixels,packed,2,layer);
            sw_light_span(r-middle,r-outer,pixels,packed,1,layer);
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
    sw_encounter room=sw_encounter_at(sw_room_visit(route,subway_ui.lap));
    sw_scene(phase,h,route,room);

    int beat = (word & 16383u) < 2700u;
    int section = word & SUB_SECTION;
    uint16_t ink[SW_INKS] = {
        T_MID,T_TEXT,T_THEME,T_SUPPORT,T_ACCENT,T_PLAY,T_BG,T_SURF,T_SURF,T_BG,T_MID,T_MID,T_SUPPORT,T_SURF,T_MID,T_THEME
    };
    ink[SW_LASER] = T_SUPPORT;
    ink[SW_EMITTER] = T_ACCENT;
    ink[SW_ROOM_PAPER] = T_BG;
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
        ink[SW_ROOM_WALL] = sw_room_colors[room.venue][0];
        ink[SW_ROOM_FLOOR] = sw_room_colors[room.venue][1];
        ink[SW_ROOM_TRIM] = sw_room_colors[room.venue][2];
        ink[SW_ROOM_PAPER] = sw_room_colors[room.venue][3];
        ink[SW_LASER] = word & SUB_DROP ? (beat ? 0xecaf : 0xd40c)
                                      : (beat ? 0xde8b : 0xce09);
        ink[SW_EMITTER] = 0xfed0u;
        ink[SW_GLINT] = beat || section ? 0xfc9eu : 0xa45au;
    } else if (section || (beat && (word & SUB_DROP))) {
        ink[SW_LIGHT] = T_TEXT;
    }
    static const char *const place_name[] = {"ST","PLAT","WATER","RAVE"};
    static const char *const landings[] = {"0 STREET","-1 PLATFORM","0 WATERFRONT","0 WAREHOUSE"};
    const char *sign=landings[route.place];
    char travel[20];
    if (route.leg) {
        const sw_link *link=sw_links+route.leg->link;
        const sw_endpoint *from=sw_ends+(route.leg->reverse?link->b:link->a);
        const sw_endpoint *to=sw_ends+(route.leg->reverse?link->a:link->b);
        const char *label= link->treatment==SW_STAIRS ? (from->floor<to->floor?"DOWN":"UP")
                         : link->treatment==SW_GRADE ? "OVER"
                         : route.place==SW_INTERIOR ? "OUT" : "IN";
        unsigned at=0;
        while (*label) travel[at++]=*label++;
        travel[at++]=' ';
        travel[at++]='>';
        travel[at++]=' ';
        const char *name=place_name[route.target];
        while (*name) travel[at++]=*name++;
        travel[at]=0;
        sign=travel;
    }
    int entry = subway_ui.entry && route.place == route.target;
    subway_ui.entry = 0;
#ifdef BGIRL_SUBWAY_LIGHT_TEST
    memset(&sw_light_work,0,sizeof sw_light_work);
#endif
    for (uint32_t top = 0; top < h; top = cv_end) {
        cv_band(240,h,T_BG,top);
        cv_oy = 0;
        for (uint32_t i = 0; i <= sw_geometry.count; i++) {
            for (unsigned layer=0; layer<SW_LIGHT_LAYERS; layer++)
                if (sw_lighting.count[layer] && i==sw_lighting.before[layer]) sw_light_band(layer,palette);
            if (i == sw_geometry.count) break;
            sw_stroke s = sw_geometry.stroke[i];
            if ((s.y0 < top && s.y1 < top) || (s.y0 >= cv_end && s.y1 >= cv_end)) continue;
            sw_geometry.submissions++;
            if (s.ink & SW_FILL)
                cv_rect(s.x0,s.y0,s.x1-s.x0+1,s.y1-s.y0+1,ink[s.ink & ~SW_FILL]);
            else
                cv_line(s.x0,s.y0,s.x1,s.y1,ink[s.ink]);
        }
        cv_rect(4,4,110,18,T_BG);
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
