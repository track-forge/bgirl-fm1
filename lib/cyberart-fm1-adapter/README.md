# Cyberart/FM-1 recipe adapter

This library renders a small declarative recipe as native RGB565 line commands
or directly on a Canvas 2D surface. It is not a CyberArt runtime, a general cart
host, or a Canvas-to-C translator. It needs neither BGIRL nor the CyberArt engine.

## Standalone

Copy this entire directory to a directory outside BGIRL. Run `sh check.sh` in
the copy with Node.js 18+ and a C99 compiler (`CC` defaults to `cc`). This
checks the validator, Canvas command stream, generated table and native
callbacks. For the neutral animated Canvas example, run
`python3 -m http.server 8000 --bind 127.0.0.1` from the copy and open
`http://127.0.0.1:8000/examples/`. It uses a simulated clock, not music telemetry.

Regenerate the native example table:
```sh
node export.mjs examples/signal.json examples/signal.h signal
```
Pass `--check` before the paths in place of regeneration to detect drift.
For another recipe, supply its input path, output path and lowercase C symbol
prefix; include `native.h` before the generated header.

## Contract and host API

- V1 JSON has exactly `version`, `palette` (four unsigned RGB565 words),
  and `segments` (1–32 ordered arrays
  `[operation, role, x0, y0, x1, y1]`). Endpoints are integers 0–255.
  Operations are `line` and horizontally wrapping `scroll`. Role 0 clears
  the background; roles 1–3 draw strokes. Role 3 uses role 1 outside the first
  1/8 of each quarter note, unless DROP is active. No scripts, images, external
  assets, gradients, audio, or user-defined operations.
- Call `validateRecipe(parsedJSON)` once before browser use; invalid input
  throws. Pass the validated, unmodified recipe to
  `paint(ctx, recipe, seed, phase, drop)`; it clears the Canvas and draws in
  order. It sets stroke/fill styles, line width and line join, so give it a
  dedicated context or isolate its state.
- On native, use the immutable exporter output. Clear with
  `recipe.palette[0]`, then call
  `cfa_draw_lines(&recipe, width, height, seed, phase, drop, line, context)`
  once per host band/pass. The callback receives the context, two signed
  coordinate pairs and the RGB565 word. Dimensions are 1–65535; clip signed
  endpoints against the host surface/band, rasterize, and flush in the host.
  No heap, framebuffer, I/O, or persistent renderer state. At most 64 line
  calls per native pass; at most 32 Canvas strokes with two subpaths each.
  Surface size, rasterization cost, number of passes and cadence are host budgets.
- Supply the same unsigned 32-bit seed, absolute Q16 bar phase modulo 64 bars
  and DROP flag for a deterministic replay. Horizontal offset is the top byte of
  `seed * 1664525 + 1013904223` (uint32 wrap), plus `phase >> 10`, modulo 256.
  Neither renderer tracks time or accepts transport messages. Native integer
  rounding and host clipping/rasterization need not match Canvas antialiasing.

## Provenance and extraction

The adapter was extracted in-tree from BGIRL's original Street Signal (#102)
spike. Existing code and the original neutral test pattern are GPL-3.0-only;
see [LICENSE](LICENSE). Street Signal, its BGIRL palette and layout, native
LCD callbacks, music snapshots and transport stay in BGIRL.

BGIRL demonstrates the optional bridge in its Street Signal `demo.mjs`: the
local original cart's render hook calls `paint` and its mailbox consumes
host-owned snapshots. See BGIRL's `docs/cyberart-spike/architecture.md` for
the separately supplied engine 0.0.12 and run instructions. Neither this
directory nor the BGIRL repository redistributes or grants rights to that
source-available engine, third-party carts or assets. Future extraction can copy
this directory, preserve its history/notices and use this same C header and
ES module API from BGIRL. Keep any optional engine dependency outside the core;
review distribution and packaging separately. No new repository or package
is created here. Native checks are host-only, not FM-1 hardware fit evidence.

### Optional camera-space segment primitive

`ca_fm1_project` (C) and `projectSegment` (`project.mjs`) project one
integer segment, clip against inclusive near/far planes, then clip to a
pixel viewport. They do not extend the V1 recipe format or own a camera,
scene graph, time source, draw order or renderer. Callers should submit
far-to-near in a bounded loop and replay clipped lines for each band if
needed. Coordinates are in −4096…4096, near depth is positive, the
viewport is at most 256×256, and focal lengths are 1…256 pixels. Division
rounds toward zero; native interpolation uses signed 64-bit intermediates
and JS products remain exactly representable. Degenerate visible points
are valid. Rejected or invalid segments emit nothing. Integer clipping
rounds at the crossed edge and uses at most eight screen-plane passes.

### Bounded screen-space lighting

`ca_fm1_light` / `{x,y,w,h,tint,strength}` describe the same half-open
pixel rectangle in native and JS, with signed origins, dimensions up to
88×72, host-order RGB565 tint and a strength ceiling in fifteenths.
`ca_fm1_light_alpha` and `lightAlpha` sample a downward wash at pixel
centers: it widens from the fixture, tapers at the floor and feathers
across three horizontal opacity tiers (at most 4/15). An empty or out-of-range footprint emits no
coverage. This is coverage parity, not byte-for-byte Canvas/RGB565 parity.

Submit lights between the receiving scene art and its foreground occluders.
`paintLight` draws non-overlapping runs on Canvas, clipped to the surface
and optional vertical bounds. The SUBWAY native consumer clips the same
coverage to the existing RGB565 bands and composites directly into them;
the adapter owns neither buffers nor world placement, theme, or layer order.

## Static mount catalog (v1)

This companion to the line recipe format does not clear the scene or apply
phase/beat roles. Assets identify static recipes, their logical bounds, family,
surface and palette, with hashed provenance. Props own a front-facing
top-left anchor, a frame and inset content box, compatible layer/tags, admitted
scale and worst-case geometry and storage budgets. Slot definitions reference
a compatible mount and select from its family. World position, occupancy,
palette colors, occlusion and casting are the consumer's responsibility.

The supported profile is `static-line-1x`: integer logical coordinates and
positive one-pixel strokes, one backing fill, no arbitrary stretch, and opaque
strokes over a transparent asset background. Provide a safe surface in the
scene; the native projector or Canvas caller clips at the viewport.
`qualifyCatalog` returns compatible variants in stable ID order. The export
command verifies referenced hashes and emits shared pointers to existing V1
C tables; `paintMount` interprets the same qualified record on an already
positioned Canvas without clearing it. No JSON or SVG is run by firmware.
