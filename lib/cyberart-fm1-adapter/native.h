/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef CYBERART_FM1_ADAPTER_NATIVE_H
#define CYBERART_FM1_ADAPTER_NATIVE_H
#include <stdint.h>

/* Downward light from a fixture, in a half-open screen rectangle.
 * Widen to two thirds of the height, then close into the floor. Three
 * centered spans feather the sides; the last quarter also fades the core.
 * Clipping and occlusion order belong to the consumer. */
enum { CA_FM1_LIGHT_W = 88, CA_FM1_LIGHT_H = 72, CA_FM1_LIGHT_ALPHA = 4 };
typedef struct {
    int16_t x, y;
    uint8_t w, h;
    uint16_t tint; /* RGB565, host order */
    uint8_t strength;
} ca_fm1_light;

static inline unsigned ca_fm1_light_width(ca_fm1_light light, int row)
{
    unsigned w = light.w, h = light.h;
    if (w > CA_FM1_LIGHT_W || h > CA_FM1_LIGHT_H || (unsigned)row >= h)
        return 0;
    unsigned depth = 2*row + 1;
    unsigned rise = 3*depth, fall = 6*(2*h - depth);
    unsigned spread = rise < fall ? rise : fall;
    return w * spread / (4*h);
}

static inline unsigned ca_fm1_light_core(ca_fm1_light light, unsigned row)
{
    unsigned cap = 4*row >= 3u*light.h ? 2 : CA_FM1_LIGHT_ALPHA;
    return light.strength < cap ? light.strength : cap;
}

static inline unsigned ca_fm1_light_alpha(ca_fm1_light light, int x, int y)
{
    int row = y - light.y;
    int dx = 2*(x - light.x) + 1 - light.w;
    unsigned distance = dx < 0 ? -dx : dx;
    unsigned width = ca_fm1_light_width(light,row);
    if (distance >= width) return 0;
    unsigned core = ca_fm1_light_core(light,row);
    unsigned edge = 3*distance;
    unsigned alpha = edge < width ? core : edge < 2*width ? 2 : 1;
    return alpha < core ? alpha : core;
}

typedef struct {
    const uint16_t *palette;
    const uint8_t (*segments)[6];
    uint32_t count;
} cfa_recipe;

/* The host clips signed coordinates to its surface/band and selects its rasterizer. */
typedef void (*cfa_line)(void *context, int32_t x0, int32_t y0,
                         int32_t x1, int32_t y1, uint16_t color);

/* Draw one pass over an already cleared surface/band. Width and height: 1–65535.
 * Only use validated/exported tables. Phase is unsigned Q16 bars, modulo 64 bars. */
static inline void cfa_draw_lines(const cfa_recipe *recipe, uint16_t width, uint16_t height,
                                  uint32_t seed, uint32_t phase, int drop,
                                  cfa_line line, void *context)
{
    int32_t offset = (((seed * UINT32_C(1664525) + UINT32_C(1013904223)) >> 24)
                      + (phase >> 10)) & 255;
    int32_t max_x = width - 1, max_y = height - 1;
    for (uint32_t i = 0; i < recipe->count; i++) {
        const uint8_t *segment = recipe->segments[i];
        uint32_t role = segment[1];
        if (role == 3 && !drop && (phase & 16383u) >= 2048)
            role = 1;
        uint16_t color = recipe->palette[role];
        int32_t y0 = segment[3] * max_y / 255;
        int32_t y1 = segment[5] * max_y / 255;
        int32_t x0 = segment[2], x1 = segment[4];
        if (segment[0]) {
            x0 -= offset;
            x1 -= offset;
            if (x0 < 0 || x1 < 0)
                line(context, (x0 + 256) * max_x / 255, y0,
                     (x1 + 256) * max_x / 255, y1, color);
        }
        if (x0 >= 0 || x1 >= 0)
            line(context, x0 * max_x / 255, y0, x1 * max_x / 255, y1, color);
    }
}
/* Camera-space integer coordinates, positive Z forward. Units are caller
 * defined; |x|, |y|, |z| <= 4096. Depth bounds are inclusive; widths, heights
 * and pixel focal lengths are 1..256. Division rounds toward zero.
 * A rejected segment does not modify out. Draw order belongs to the caller. */
typedef struct { int32_t x, y, z; } ca_fm1_point3;
typedef struct { int32_t x0, y0, x1, y1; } ca_fm1_pixels;
typedef struct { int32_t near_z, far_z, w, h, cx, cy, fx, fy; } ca_fm1_camera;

/* Repeating planar parent. The signed slot identifies the unwrapped copy;
 * use its floor-modulo period for casting, never a clipped screen position.
 * Coordinates are native horizontal columns and caller-defined vertical units.
 * Scale is integral (1 in the static catalog); children do not wrap again. */
typedef struct { int cell, x; } ca_fm1_strip;
typedef struct { int x, y, scale; } ca_fm1_mount_pose;
typedef struct { int left, top, right, bottom; } ca_fm1_rect;

static inline ca_fm1_strip ca_fm1_first(int travel, int pitch)
{
    int rem = travel % pitch;
    if (rem < 0) rem += pitch;
    return (ca_fm1_strip){(travel-rem)/pitch,-rem};
}

static inline ca_fm1_rect ca_fm1_mount_rect(ca_fm1_mount_pose pose, ca_fm1_rect rect)
{
    return (ca_fm1_rect){
        pose.x + rect.left * pose.scale, pose.y + rect.top * pose.scale,
        pose.x + rect.right * pose.scale, pose.y + rect.bottom * pose.scale
    };
}

/* Inclusive raster rectangles. An empty intersection has reversed bounds. */
static inline ca_fm1_rect ca_fm1_intersect(ca_fm1_rect a, ca_fm1_rect b)
{
    return (ca_fm1_rect){
        a.left > b.left ? a.left : b.left, a.top > b.top ? a.top : b.top,
        a.right < b.right ? a.right : b.right, a.bottom < b.bottom ? a.bottom : b.bottom
    };
}

static inline int32_t ca_fm1_lerp(int32_t a, int32_t b, int32_t n, int32_t d)
{
    return a + (int32_t)((int64_t)(b - a) * n / d);
}

static inline unsigned ca_fm1_outcode(int32_t x, int32_t y, ca_fm1_camera c)
{
    return (x < 0 ? 1u : x >= c.w ? 2u : 0u) |
           (y < 0 ? 4u : y >= c.h ? 8u : 0u);
}

static inline void ca_fm1_depth(ca_fm1_point3 *a, ca_fm1_point3 b, int32_t z)
{
    a->x = ca_fm1_lerp(a->x, b.x, z - a->z, b.z - a->z);
    a->y = ca_fm1_lerp(a->y, b.y, z - a->z, b.z - a->z);
    a->z = z;
}

static inline int ca_fm1_point_valid(ca_fm1_point3 a)
{
    return a.x >= -4096 && a.x <= 4096 && a.y >= -4096 && a.y <= 4096 &&
           a.z >= -4096 && a.z <= 4096;
}

static inline int ca_fm1_project(ca_fm1_camera c, ca_fm1_point3 a,
                                  ca_fm1_point3 b, ca_fm1_pixels *out)
{
    if (!out || c.near_z < 1 || c.far_z <= c.near_z || c.far_z > 4096 ||
        c.w < 1 || c.w > 256 || c.h < 1 || c.h > 256 ||
        c.cx < 0 || c.cx >= c.w || c.cy < 0 || c.cy >= c.h ||
        c.fx < 1 || c.fx > 256 || c.fy < 1 || c.fy > 256 ||
        !ca_fm1_point_valid(a) || !ca_fm1_point_valid(b))
        return 0;
    if ((a.z < c.near_z && b.z < c.near_z) || (a.z > c.far_z && b.z > c.far_z))
        return 0;
    if (a.z < c.near_z) ca_fm1_depth(&a, b, c.near_z);
    if (b.z < c.near_z) ca_fm1_depth(&b, a, c.near_z);
    if (a.z > c.far_z) ca_fm1_depth(&a, b, c.far_z);
    if (b.z > c.far_z) ca_fm1_depth(&b, a, c.far_z);

    int32_t x[2] = {c.cx + a.x * c.fx / a.z, c.cx + b.x * c.fx / b.z};
    int32_t y[2] = {c.cy + a.y * c.fy / a.z, c.cy + b.y * c.fy / b.z};
    for (unsigned pass = 0; pass < 8; pass++) {
        unsigned left = ca_fm1_outcode(x[0], y[0], c);
        unsigned right = ca_fm1_outcode(x[1], y[1], c);
        if (!(left | right)) {
            *out = (ca_fm1_pixels){x[0], y[0], x[1], y[1]};
            return 1;
        }
        if (left & right) return 0;
        unsigned i = left ? 0u : 1u, j = i ^ 1u, edge = left ? left : right;
        if (edge & 12u) {
            int32_t bound = edge & 4u ? 0 : c.h - 1;
            x[i] = ca_fm1_lerp(x[i], x[j], bound - y[i], y[j] - y[i]);
            y[i] = bound;
        } else {
            int32_t bound = edge & 1u ? 0 : c.w - 1;
            y[i] = ca_fm1_lerp(y[i], y[j], bound - x[i], x[j] - x[i]);
            x[i] = bound;
        }
    }
    return 0;
}
#endif
