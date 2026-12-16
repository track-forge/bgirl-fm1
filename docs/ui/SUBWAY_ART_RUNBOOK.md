# Brooklyn SUBWAY art pipeline

The running HOME composes a generated-derived wall seam, column face, crown,
car roof/windows/doors, and stair handrail into the procedural environment.
The reference and separate five-part sheet are original generations, not
reproductions of a specific console game's art. The sheet uses the concept as
its image reference. The palette uses cream/mint tile, navy structure, pink
signage and amber windows. BK-inspired motifs are fictional; no transit logos.

## Inputs and scene placement

See [assets/subway](../../assets/subway), the generation ledger and per-job
receipts. PNG inputs are known derivatives of the downloaded JPEGs. A raster
seed does not reproduce an output on changed workflow weights. The retained
files and hashes, not a speculative regeneration, are the canonical input.
Crucible CLI 0.1.87 runs under the ordinary account; no social post is required.
Use repository terms for original generated inputs and GPL-3.0-only for code
and generated C. The bridge is MIT; its Cyberart engine dependency is
separately installed and licensed, not vendored or relicensed here.

| Piece | Native viewBox | Anchor and placement | What remains procedural |
|---|---:|---|---|
| wall | 64×36 | Top left of 64-unit bay; fixed repeating width; above platform wash | Two broad tile zones and horizontal trim |
| column | 16×70 | 5 units before fixture x, y+10; foreground after train and wash | Solid navy center and original light receiver |
| crown | 24×16 | Top left of shared platform or street poster; stable seed-dependent accent/bay | Dark poster backing; no model lettering |
| car | 98×36 | Car roof origin at y+34; 104-unit stride, at most three cars | Body and warm LCD-readable window fills anchored by traced lintels |
| stair | 64×94 | Top landing minus 16 nominal y units; x reflected for descent | Tread/riser grid and dark occlusion remain coupled to route rise |

The normalized 2D viewBox uses horizontal LCD columns and vertical scene
units (100 units per viewport). Draw-time RGB565 is mapped through existing
theme ink roles; the V1 stored palette quantizes opaque normalized RGB
using RGB565 bit truncation. Deliberately discard model texture, fills,
minor trim, lettering, gradients and small contour concavities. Use the
ridge of a shape rather than overlay its entire contour on procedural fills.
Train windows use the authored lintel's two endpoints for the fill bounds
and intentionally use a constant, procedural height. Neither SVG paths nor
fills are stored in firmware. Camera, clipping, light receivers, train speed,
audio, strip controls and settings remain separate from these assets.

## Offline regeneration

From the repository root, with Python 3, svgpathtools 1.7.3 and Node 22+:

```sh
python3 tools/trace_subway.py assets/subway/pieces.json
# Obtain the independent bridge checkout at its pinned revision and install
# that project's dependencies (engine 0.0.12) according to its README.
CHROMIUM_PATH=/path/to/chrome node tools/prove_subway_cart.mjs \
  /path/to/svg-to-cyberart /tmp/subway-cart \
  assets/subway/wall.svg assets/subway/column.svg assets/subway/crown.svg \
  assets/subway/car.svg assets/subway/stair.svg
cp /tmp/subway-cart/*.cart.json assets/subway/
tools/subway_art.sh
tools/subway_art.sh --check
sh lib/cyberart-fm1-adapter/check.sh
python3 lib/cyberart-fm1-adapter/tests/cart_lines_test.py
```

Use `pieces.json` to view the crop, source path IDs and edge landmarks.
The normalizer flattens line and cubic/quadratic Bézier contours to 0.15
pixel at the most stretched 220-unit LCD projection. Each editor landmark
must snap to a selected actual contour within the stated input-space
radius. The output connects those snapped samples with chords, dropping
all unselected intermediate outline and fill detail as an explicit
art-direction choice, not a curve flattening guarantee for those chords.
Then scale and quantize to integer coordinates. Only selected foreground
contours enter the normalized SVG: the purple matte is not passed through,
and layer opacity is replaced by explicit opaque stroke choice. Reject
unsupported XML/geometry rather than delegating unknown constructs to
firmware. The cart compiler admits only explicit integer M/L/Z stroke
paths, three drawing colors plus reserved background, and no more than
32 segments. The separately acquired bridge mounts and starts the same
serialized cart in Chromium and compares opaque pixels against a direct
SVG decode. The bridge does not compile native geometry.

## Exact-parent runtime comparison

Build two clean checkouts independently with `./build.sh --web`. Parent
is `4a9d49b8c2ac810ca08e9954942cf1a8a039ccf3` (PR #114) and must be an
ancestor of the candidate. Use `tests/subway-cost.sh PARENT OUT --generated`
for five alternating parent/candidate rounds and byte comparisons. Each
viewport (NORMAL/LARGE) and input scenario (standard/gestures) has its own
gate on p50 and p95 busy SUBWAY paint times (the first eight paints are
discarded). For each metric, a round is over budget only when the candidate
exceeds its matched parent by more than **20% or 10 µs, whichever is larger**.
Three or more over-budget rounds fail that metric and the command. Pairing
and reversing execution order help control for host drift; two outlier
rounds cannot fail the gate, and p99/max are diagnostics rather than gates.
Use the same host and an idle test window; the threshold is a host regression
budget, not a hardware deadline.

```sh
tests/subway-cost.sh PARENT OUT --generated
# Separate output directory. Expected exit 1 from the paint gate, after byte checks:
tests/subway-cost.sh PARENT NEGATIVE_OUT --generated --paint-negative-control
```

The negative control adds 100 µs inside each timed candidate SUBWAY paint in
the host harness only; it must not change PCM or project bytes. Each round's
log is retained in its output directory, and the gate prints all five pairs
and the breach count for each viewport, scenario and metric.

```sh
mkdir -p /tmp/subway-native/ppm
cc -O2 -w -ffp-contract=off -Ifelucca/firmware/hal -Ifelucca/firmware/bsp/chip \
  -Ifelucca/firmware/bsp/boards/fm1 -Ifelucca/build/gen -Ifelucca/firmware/src \
  tests/subway-render.c -lm -o /tmp/subway-native/render
BGIRL_NATIVE_SUBWAY_SEQUENCE=0x106 /tmp/subway-native/render /tmp/subway-native
# Use a different destination for the 0x107 sequence and a same-seed replay.
python3 -m http.server 8767 --bind 127.0.0.1 --directory felucca/build/emu
# In another terminal:
BGIRL_URL=http://127.0.0.1:8767/play/ BGIRL_VISUAL_SEED=0x106 \
  BGIRL_SUBWAY_ARTIFACTS=/tmp/subway-chromium CHROMIUM_PATH=/path/to/chrome \
  PLAYWRIGHT_MODULE=/path/to/playwright node tests/subway-browser.cjs
./tests/run_tests.sh
```

Do not substitute bridge Canvas frames for the real WASM HOME. Native captures
sample exact matched Q16 phases; Chromium snapshots are asynchronous windows
from actual AudioWorklet playback. Inspect at 240×240. Host measurements do
not establish hardware fit or deadlines. Doug's visual/listening review is
separate from technical qualification.

## Qualification results

Production runtime revision: `a510907bd5df616c6769e4288163065208e3caee`;
later provenance and qualification changes do not change firmware.
Exact parent: `4a9d49b8c2ac810ca08e9954942cf1a8a039ccf3`.

- [Raw qualification](subway-art/trace-renders.png): each row shows vector
  input, service PNG, then an independent ImageMagick SVG render. Top is the
  entire simplified concept, bottom the separate kit. Run
  `magick -background none INPUT.svg INDEPENDENT.png` to reproduce. The model
  did not preserve the concept's full stair/tile detail: reject it as a kit
  source, not as a compositional reference. The sheet trace also dropped
  some cream/pink tiles and the crown fill; its outer contours, paired
  windows/doors, flanges and rail are distinct and remain usable.
- [Crown extraction](subway-art/crown-comparison.png): the whole-scene trace
  uses crop `[386,240,263,224]`, one selected path and eight landmarks; the
  independent sheet uses crop `[693,126,313,252]`, two selected paths and the
  same number of landmarks. Generate both with `tools/trace_subway.py` and
  the corresponding JSON. The manual landmark pass took about a minute per
  crop, excluding generation. Both outlines remain recognizable at 24×16,
  but the scene's tip merged into the cream band and the vectorized stairs
  and column ends were not isolated. The sheet has clean gutters, complete
  separate column and stair parts, and unambiguous depth order. Neither
  crop infers hidden geometry; the chosen path is not a semantic rig.
- Raw sheet needs preprocessing because the bridge rejects `use`, IDs on
  groups, and other out-of-profile details. The normalizer bakes only local
  numeric x/y uses of declared groups (doors and windows); arbitrary
  transforms and external references are rejected. The selected
  paths discard gradients, matte and partial-opacity decorative effects.
  The accepted normalized assets ran in the actual 0.0.12 engine in
  Chromium: 2,322–43,962 opaque pixels compared per piece; mean maximum
  channel error 7.6–15.0 versus the separately decoded SVG (not byte-exact
  engine output). See [bridge metrics](subway-art/bridge.log).
- Runtime evidence at actual 240×240 pixels:
  [native NORMAL](subway-art/native-normal.png),
  [native LARGE](subway-art/native-large.png),
  [Chromium NORMAL](subway-art/chromium-normal.png),
  [Chromium LARGE](subway-art/chromium-large.png),
  [moving train, Chromium NORMAL](subway-art/chromium-normal-train.png),
  [moving train, Chromium LARGE](subway-art/chromium-large-train.png),
  [NORMAL HUD](subway-art/chromium-normal-hud.png),
  [LARGE HUD](subway-art/chromium-large-hud.png),
  [seed 0x106 vs 0x107](subway-art/seeds.png).
  Native captures include 128 frames per mode at 1/8-bar increments; repeated
  0x106 files compare byte-for-byte. Full browser script drives the real panel
  in both presentation modes and viewport widths; train/body/platform overlap
  and the transition contours are retained. Train-only strips show the actual 240×220 scene crop; full LCD strips retain the panel readouts. The handrail ends in a short
  landing cap rather than preserving the full isolated stair silhouette.
- Mandatory shared-landing bound is `86 + 79 + 26 = 191`, below 192.
  Platform worst case is four fixed wall operations; five times two wall
  seams; two times eight poster operations; three times ten train
  operations; four floor operations; three ties; three times four posts.
  Two stairs can overlap near the street seam without the platform:
  `86 + 2×26 = 138`. Optional street details reserve lamps and the
  applicable stair bound. Dense native sweeps peak at 181 emitted (parent
  183), seed 361798 / Q16 phase 184320, zero drops, both heights. For seed
  0x106 the light peak was 6 contributors, 362 rows, 7,988 visited and blended
  pixels, 9 band visits. A second seed increases visited/blended to 8,630,
  still within the fixed limits.
- V1 tables: 23 segments ×6 bytes + 5 palettes ×8 bytes = 178 bytes, capped
  at 192 bytes. Linked host .rodata: +168 bytes, .text: −256 bytes, unchanged
  .bss/.data; WASM +76 bytes. The host draw frame was 208 bytes on both builds,
  candidate's out-of-line art helper added a bounded 56-byte frame. Geometry
  storage stays 1,016 bytes, light scratch 66 bytes. Not physical measurements.
- Five alternating exact-parent host rounds: every same-mode PCM
  (8,388,608 bytes) and project (3,840 bytes) matched, including rerendering
  with panel gestures and comparisons to non-SUBWAY mode. Median of round
  standard paint p50/p95/p99 values in µs: NORMAL 89/126/193 → 86/129/163;
  LARGE 90/125/153 → 84/131/173. The larger tail in LARGE is not uniform:
  LARGE gesture p99 174 → 162 and median 88 → 84. Real Chromium LCD
  cadence stays near 65 ms median. The worklet publishes sampled aggregate
  audio load, not a deadline-miss counter. Browser audio deadline misses
  are **unavailable**, not zero; neither LCD cadence nor load determines them.

## Waterfront extension (#118)

Place and floor are separate: STREET and WATERFRONT are at level 0,
and PLATFORM is at level −1. Music advances camera distance modulo 32
bars in half-Q16 units, without extending or rewriting the packed music
snapshot. At default speed the camera follows this itinerary:

| Bars | Place or edge |
|---|---|
| 30–32, 0–2 | Street (same local world across the seam) |
| 2–4 | Street stairs down |
| 4–12 | Platform |
| 12–14 | Waterfront stairs up |
| 14–18 | Waterfront |
| 18–20 | Waterfront stairs down |
| 20–28 | Platform |
| 28–30 | Street stairs up |

The upper district changes at bars 8 and 24 while it is clipped offscreen.
Stairs use the same edge list for their position and direction. No generated
art changes the stair geometry, level interpolation, or audio. At an actual
landing crossing, the first timely paint accents the caption. K1 alters travel
rate, not musical phase. Existing train service remains on the platform; there
is no overhead train.

The [original reference](../../assets/subway/waterfront/inspiration.jpg) is
the published [concept](https://www.moltazine.com/post/1d96494b-e68c-43ca-a534-374f78693453),
not firmware. At LCD scale its [isolated crops](../../assets/subway/waterfront/concept-crops.png)
visibly retain background through the flared steel, foreground water and fence
in the skyline crop, and stair/fence intersections in the graffiti crop.
Tracing the crops as separate props would retain those occluders. Instead the
reference-conditioned sheet isolates the silhouettes with matte gutters.
The isolated working copy is a 640-pixel Lanczos thumbnail of the retained
JPEG, quantized to 18 colors (no dithering) and decoded back to RGB PNG. Use
the retained bytes for reproduction rather than assuming a new model request
will reproduce them.

### Waterfront kit and reproduction

The ordinary account generated the concept (one credit) and
[isolated sheet](../../assets/subway/waterfront/sheet.jpg) (one credit, reference
conditioned via MiniMax H3). One credit remains reserved for the Unlimited SVG
production attempt (default 30000-token ceiling); it produced no SVG/PNG
output during the bounded wait and reported `RECONCILIATION_UNRESOLVED`.
The accepted raw source is therefore an **offline contour trace of the
generated sheet**, not an output attributed to the paid vector job. No second
job was submitted: the retained offline trace qualified. Maximum accounting
is **3 of 24**, including the reservation, no additional social posts.

| Piece | ViewBox | Pivot / layer | Native use |
|---|---:|---|---|
| Pier | 46×53 | Foot at y+73; near | Flared contour over procedural center fill and upper truss |
| Skyline | 255×26 | At waterline y+55; far | Roof spans fill to the waterline; spire remains explicit linework |
| Plinth | 36×11 | Foot at y+77; walkway | Angular source marks on rectangular concrete receiver |

Use `assets/subway/waterfront/retrace.py` (Pillow, NumPy and OpenCV) only
to rebuild the retained raw outline from the working raster. It color-keys
the isolated props, takes bounded dark contours, and keeps their raw path
indices for the landmark selections in `pieces.json`. Verify both outputs
against `assets/subway/waterfront/SHA256SUMS`. Normalizing the retained outline
needs only the existing pipeline:

```sh
python3 tools/trace_subway.py assets/subway/pieces.json
CHROMIUM_PATH=/path/to/chrome node tools/prove_subway_cart.mjs BRIDGE OUT \
  assets/subway/pier.svg assets/subway/skyline.svg assets/subway/plinth.svg
cp OUT/*.cart.json assets/subway/
tools/subway_art.sh
tools/subway_art.sh --check
(cd assets/subway/waterfront && sha256sum -c SHA256SUMS)
```

Bridge mount/pixel comparison (respectively pier, skyline, plinth):
10,619 / 355 / 7,148 opaque pixels, mean maximum channel differences
14.00 / 13.70 / 15.00 against independent SVG decode. Carts hold only the
approved sparse lines. Native uses static recipes of 6 / 10 / 3 segments plus
three 8-byte palettes, **138 bytes** separate from the 178-byte prior kit.
The waterfront upper layer has an **85-operation** worst case: eight
fixed ground/water/sky ops, two skyline strips × ten, three reflection strips
× two, three walkway strips × eight, three pier strips × eight, and
three near truss ops. Thus the shared landing bound is 85+79+26=190,
and two visible stair bays without the platform use at most 85+52=137.
Lights hold to three contributors per elevation; the new 72×48 beam
fits the existing 88×72 maximum. The 128-pixel fixture spacing has at most
31 pixels of jitter. Fixture washes follow the heads; upper ground/tag
receivers precede the upper wash, and the pier masks and stairs replay after it.

Use the same native and Chromium commands above with both
`0x106` and `0x107` (set `BGIRL_SUBWAY_DESKTOP_ONLY=1` to keep evidence
to one panel width). The native series runs through the 32-bar seam.
Run the same byte comparison and alternating paint gate using
`tests/subway-cost.sh PARENT OUT --waterfront`; the clean parent must be
`aa0268130312f1576199c06da9616d6442729ebf`. Run a separate
`OUT --waterfront --paint-negative-control` before qualifying. Each candidate
SUBWAY measurement asserts the paint schedule visited all 32 bars, including
the paired gesture workload. These are host/browser bounds, not device fit,
and sampled AudioWorklet load cannot establish deadline misses.

## Reusable posters (#120)

The platform wall and an opaque street facade share the 24×16 poster content
box and navy backing (-2,-2)–(26,18). The street mount replaces the old tag
and reserves a wall inset above storefronts, away from the second window;
the existing stair mask still occludes the wall. The platform retains one
eligible bay in each repeating four. The fixed 1× logical scale projects to
the existing scene band; stroke thickness remains one LCD pixel.

`catalog.json` qualifies the crown, record and bolt together (7 segments
each, 150 bytes including RGB565 recipe palettes; one fill per instance).
Place-specific visual hash salts select an occupied bay, a stable family
index and a place accent; selection is cached only until the visual seed
changes. It neither persists nor affects musical RNG. The wrapped bay is
the same landmark on a revisit, including between the two platform visits.
The platform bound remains 79, so the mandatory shared landing is
86+79+26=191 (street) or 85+79+26=190 (waterfront). Optional street work
admits the backing and all lines together after reserving lamps and stairs.

Add or replace a design by retaining its original and trace, adding viewBox,
crop and contour landmarks in `pieces.json`, regenerating the normalized SVG
and qualifying its static Cyberart cart (see above), then generating the
recipe/native tables. Add the stable asset ID to `catalog.json` with the same
family/surface/palette and 24×16 bounds and hash all provenance files including
the new recipe. Run `tools/subway_art.sh` and `--check` after catalog hashes
are in place. The script reads piece IDs from the manifest; no scene edits
are needed. A fourth seven-line design exceeds the current 150-byte family
budget: substitute or simplify designs, or deliberately qualify a new budget
before changing it. Sorting IDs insulates casting from manifest ordering;
replacing the membership can intentionally change which content a seed casts.

Use the commands above with `tests/subway-cost.sh PARENT OUT --posters`,
pinned to `8ddba226c233d396673c34e1d5a95f4dda10ded0` in its own clean tree;
run the separate negative control with `--paint-negative-control`. Both
trees use the place ABI and long profile. For modest capture size use
`BGIRL_NATIVE_SUBWAY_SPARSE=1` and `BGIRL_SUBWAY_SPARSE=1`; use seeds
0x106 (record/crown), 0x107 (crown/record), and 0x10a (bolt/bolt), in street /
platform order. Replay 0x106 from a fresh launch. The native capture is fixed
phase; compare the browser's stopped frames, not asynchronous moving samples.

### Poster qualification measurements

At runtime revision `26c2a8a`, native sweeps in both LCD modes peaked at
163 emitted strokes, zero drops, six light contributors, 8,630 visited /
blended pixels and nine band visits. RGB565 captures of repeated seed 0x106
were byte-for-byte identical. The cast table and viewport changes consume
no audio state. Actual Cyberart Chromium cart tests compared 26,920 and
30,365 opaque pixels for record and bolt, respectively; their mean maximum
channel difference from independently decoded SVG was 14.

Five alternating exact-parent rounds passed all eight p50/p95 busy-paint
tests; every SUBWAY standard/gesture comparison observed all 32 route bars.
Each 50,331,648-byte PCM and 3,840-byte project comparison was exact.
Linked host .text / .rodata grew by 320 / 288 bytes, .data and .bss did
not grow, and WASM grew by 512 bytes. GCC reported a bounded draw frame
of 272 B instead of 256 B and a new bounded poster helper at 48 B.
These are host/browser comparisons, not physical-device timing or RAM claims.

## Grounded scene recipes (#122)

The exact moving baseline is #121 at
`dadbe81b55f023c6f7df7a4e7407a7d6d1a09f2e`. Do not infer
translation from comparison against the skyline. In 0x106 native consecutive
samples at bars 14.75–15.125 and 18.375–18.75, the old pier profile and diagonal
drift together horizontally; the diagonal ends do not terminate at the
jittered pier heads. The outline ends in the river/edge band, with no broad
shoe tying it to the walk. The tagged slabs move against the piers but
are not poster frames. At the descent, the dark staircase masks sections
of that edge as the eye travels; this can hide contact rather than move it.
Street motifs and frame do not appear to slide on their backing; the problem
is architectural legibility, not observed frame/content drift. A dark frame
without a contrasting surround can read as a stencil. The moving train and
column can obscure the old platform poster; that is draw order, not a
change to the wall's depth.

- **Street:** detached awning/stoop silhouettes and a second poster search
  become frontage modules with shop glazing, doors, plinths and a recessed
  advert face. The sidewalk top and curb are continuous, with fixtures
  planted at that datum. The stair overlay ends in short thresholds
  aligned to both level datums. The rear skyline remains independent;
  foreground road motifs no longer compete with the entrance.
- **Platform:** the wall is built from tile courses with a dedicated
  upper advert recess. Three passing cars still have their own motion.
  Column shoes meet the platform lip, and the car and column masks replay
  after the wash. The stairs draw after both levels' geometry.
- **Waterfront:** repeating span chords, jittered cap socket, shaft, shoe
  and pier lamps advance at walk speed as one bay. River glints and skyline
  pass behind the open bays. Some bays have opaque tagged panels, not
  catalog adverts. Pier/deck geometry masks the lamp wash.

Copy resolution floors negative travel at the pitch seam. Stable casting
uses the wrapped column of that **parent**, not a screen coordinate. X is
in native LCD columns, Y in hundredths of the viewport: subtract the
physical eye before scaling once, with integer truncation toward zero.
Placement bounds are inclusive raster edges, skins are 1×, and content
anchors are local to the parent. The generated slot face is inside the
catalog parent; the frame must fit entirely inside it. Missing parents,
water instead of wall mounts, a slot outside the face, incompatible art,
and overflowing frames fail validation. Fills intersect the face; accepted
content is confined to the frame and clips at the viewport. Stair and
opaque foreground masks do not participate in asset casting.

Run the native compile above with `-DBGIRL_SUBWAY_SPATIAL_TEST` for the
attachment oracle; a second build with
`-DBGIRL_SUBWAY_SPATIAL_NEGATIVE_CONTROL` must fail with
`Pier shoe attachment failure`. For exact-parent resource/PCM comparison:

```sh
tests/subway-cost.sh PARENT OUT --grounded
tests/subway-cost.sh PARENT NEGATIVE_OUT --grounded --paint-negative-control
```

Do not interpret paint timings or sampled AudioWorklet load as device
deadlines or hardware fit.

## Anchored travel (#124)

Parent: PR #123 at `3ad4d2f3d5d5d3d1e09b8b9ddb5015acefffa15d`.
The scenic route still wraps at 32 bars. These are route-distance windows at
the middle speed, not changes to transport, song timing or beat cues:

| Route bars | Link |
| --- | --- |
| 0.25–0.75 | STREET → ROOM (IN) |
| 1.25–1.75 | ROOM → STREET (OUT, same threshold) |
| 2–4 | STREET → PLATFORM (DOWN) |
| 12–14 | PLATFORM → WATERFRONT (UP) |
| 14.5–15.5 | WATERFRONT → STREET (OVER) |
| 16.5–17.5 | STREET → WATERFRONT (OVER) |
| 18–20 | WATERFRONT → PLATFORM (DOWN) |
| 28–30 | PLATFORM → STREET (UP) |

Endpoints are indexed by stable socket names in `ui_subway.c`. The owner
kind identifies a flight bay, grade pier or shop module. X is bay origin
plus a signed socket offset in LCD columns in a 1536-column ring. Floor
Y increases downward in viewport hundredths: 78 at grade and 172 on the
platform. Aperture top/bottom are floor-relative; width is in LCD columns.
Layer names specify the upper walk, lower walk or bounded fixture. Match
opposed facings, owner, usable aperture and a shared grade datum or a
nonzero stair rise. A link owns the pair and treatment; a leg selects the
link and direction, with start/end in quarter-bars. The renderer never
chooses a destination from a direction or floor.

For a new place, supply its scene builder and ownership datum, add its
socket(s) at the walk surface, reference them in a physical link and put
that link in the schedule. Keep neighboring legs continuous in place, keep
the loop closed, and re-use the same link for a physical reverse leg.
Within the authored upper reach, list grade links west to east with matching
neighbor owners. The midpoint of the two socket X positions is both the
exclusive clip edge and the center of the pier shoe. The reach bounds define
the terminal districts, beyond which the outside builder resumes. Keep at
least one LCD width between seams and terminal edges: a builder has one wash
replay mark. A same-owner terminal edge is merged, not rendered twice.
Geometry uses the same camera X/eye before, during and after travel. The
bridge end uses the grade midpoint for its opaque spine and the shared
floor for a stepped footing; the deck cap and wings cover the cut above
the shoe, while both districts remain visible beyond the ends. The
lower opening belongs to the stair socket: facing points out from the
platform, and its landing extends eight units to the enclosing wall.
The outboard wall masks the background and the matching domain edge
clips the rear bays, train, walk and wash. Stairs and rails replay last.

The shop is cut into cell 1 of the half-speed facade plane. Its brick
face and mounted poster share the stable cell origin; the 22-unit aperture
and sill sit beside, not over, the art. At the endpoint midpoint the
jamb reaches the LCD center. Beyond contact, signed travel expands the
threshold relative to the eye, progressively clipping in the room's
back wall and floor while the jambs leave the viewport. The near wall
surround projects from that same opening: its cheeks, lintel and apron
occlude exterior pixels from the shop outward. The renderer only skips
the exterior once the surround already covers the viewport, before the
full-depth boundary. Floor row 78
remains common. The same geometry runs backwards, without rebasing the
storefront plane. The room fills the view in the .75–1.25 hold; IN is
.25–.75 and OUT is 1.25–1.75. The 256-pixel frontage wrap still translates
the shop and poster together; neither clock nor K1 is part of the mask
recipe. Opaque masks replay after the receiving washes.

Use the native compile above. Add `-DBGIRL_SUBWAY_ROUTE_NEGATIVE_CONTROL`
to require exit 1 with `Broken connection: grade floor contact mismatch`;
the detached-pier negative control is independent. With
`-DBGIRL_SUBWAY_SPATIAL_TEST`, the relocated asymmetric grade fixture checks
builder ownership, clipping and pier position in both directions, and the
RGB565 shop test follows facade, art, jamb, room and threshold pixels through
entry, hold and exit in both layouts. Independent oracles locate the jamb,
recess and sill in final LCD pixels, require one center crossing per direction,
and compare the shop patch across exact phases loop−1, 0 and +1 (one column of
translation, then none). With a spatial build, run
`BGIRL_NATIVE_DOOR_ORACLE=path OUT/render OUT` and repeat with `boundary` and `wrap`
to isolate each check and save PPM sequences in `OUT/ppm`. The boundary
oracle compares final rows above and below the door strip on both sides
of each full-depth boundary, outside the label and HUD.
Independently add
`-DBGIRL_SUBWAY_FIXED_DISTRICT_CONTROL` or `-DBGIRL_SUBWAY_DOOR_DRIFT_CONTROL`
to restore each defect and require the corresponding raster/spatial failure.
For paint-matched Chromium evidence at normal demo tempo, use a loopback
copy (not the preview or a deployed build):

```sh
python3 tests/subway-lcd-record.py felucca/build/emu OUT/emu
python3 -m http.server PORT --bind 127.0.0.1 --directory OUT/emu
# In a second terminal (set the Playwright/Chromium paths as needed):
BGIRL_URL=http://127.0.0.1:PORT/play/ BGIRL_VISUAL_SEED=0x106 \
BGIRL_SUBWAY_MATCHED=1 BGIRL_SUBWAY_SPARSE=1 BGIRL_SUBWAY_ARTIFACTS=OUT \
node tests/subway-browser.cjs
python3 tests/subway-lcd-motion.py OUT/normal-1300-matched
python3 tests/subway-lcd-motion.py OUT/native-106/ppm --native 128
```

The matched receipt pairs cropped 240-pixel canvas frames with telemetry
from the AudioWorklet framebuffer message and counts missed paints. Motion
files use wall-clock deltas (or the explicit demo BPM for native phase
steps) and do not scale the scene. Repeat for LARGE and a second seed.
Compare pre-refinement PR125 for like-for-like visual windows. The exact
PR123 paint baseline has no corresponding door or grade crossing.

```sh
tests/subway-cost.sh PARENT OUT --transitions
tests/subway-cost.sh PARENT NEGATIVE_OUT --transitions --paint-negative-control
```

Keep the two local build trees and output paths separate. The frozen
qualification logs and original LCD sequences are indexed in the
Powderline handoff. Technical checks do not grant art or device signoff.

## Warehouse insertion (#127)

The visual itinerary is 48 bars; music publication and transport are unchanged.
At default K1 the entry link is 0.25–1.25, the geographic hold 1.25–15.25,
and the east exit link 15.25–16.75. The retained descent/ascent/grade legs
start at 18, 28, 30.5, 32.5, 34 and 44. Portal centers are at physical
columns 24 and 552 with the same sill height. The hold traverses columns
56–520. East of the warehouse, subtract 512 columns before calling the
existing district, cutaway and parallax builders; the 16-bar route
translation is two train cycles. Within the warehouse, the same world
props are visible through either opening and in the full scene. The built-in
wash responds to the existing beat and DROP snapshot without affecting audio.

The [offline kit](../../assets/subway/warehouse/) contains the concept source,
inspection, hashes and LCD storyboard. Only the truss and speaker rings
go through SVG/CART; walls, floor, fixtures and gear bodies remain native fills.
Compare against exact PR #128 with `tests/subway-cost.sh PARENT OUT --warehouse`
and separately add `--paint-negative-control` for the expected paint-gate failure.
The busy paint gate pairs parent visual bars [2,30) with candidate [18,46):
same eye, world camera position (minus the 512-column insertion), travel direction
and local train phase. Both sides omit the tail beginning at parent bar 30 /
candidate bar 46, where the new west approach stops matching street-only
paints. Candidate bars [46,48) are measured independently, as are warehouse
entry, hold, exit and the full visual cycle. These are host timings,
not physical-device fit or deadlines.

### Warehouse lighting attachment repair

The hanging lens and wash share a world anchor. The wash begins behind the
lens bottom so its first nonzero row meets the lens; it no longer follows the
camera phase. The deck lens covers the common origin of three clipped floor
strokes. A four-beat triangle sweeps their center through ±28 columns, with
12-column endpoint spacing. Beat/DROP change ink, not geometry. The floor rays
are drawn after the washes and before gear, then occluded by the usual portal
trim and HUD. No additional light descriptors or stroke capacity are allocated.

The native spatial harness supports `BGIRL_NATIVE_DOOR_ORACLE=wash-attach`,
`fan-attach`, `fan-motion` and `fan-mask`. It compares effect-off and intact
RGB565 paints: wash spans at LCD rows 73/77/81 against the lens at 72; the
deck-mounted emitter at row 169 against near rays at 171, projected rays at
195 and endpoints at 213. The mask pass compares every LCD pixel at both doors,
including their opaque sill and cheeks. `tests/subway-cutaway-controls.py`
independently shifts each attachment, freezes the fan, and bypasses its lateral
clip. For timing, `tests/subway-cost.sh EXACT_82F69A6 OUT --warehouse-repair`
compares the two 48-bar renderers, including warehouse cohorts; `--warehouse`
still compares against the exact #128 stack parent.

## Warehouse encounter kit (#130)

The authored [kit and inspection](../../assets/subway/warehouse/venue-inspection.txt)
are original offline work. The [native-scale layout study](../../assets/subway/warehouse/venue-sheet.png)
is generated by `python3 assets/subway/warehouse/venue_kit.py`; the vector sources
are in the same directory. Reproduce the normalized C assets via the existing
`tools/subway_art.sh` pipeline. The generated catalog leaves the storefront
families and their original variant counts unchanged.

Visual laps count accepted camera travel, not musical wraps or repaint count.
The room on the last west approach already belongs to the upcoming lap; the
east recess belongs to the outing that just finished. The first observation
places the camera without assigning historical laps. Scene hashing cannot affect
musical randomness, project persistence, or transport. A seed chooses the
starting venue and the direction of cycling Acid Basement, Dub Temple and
Chrome Factory. Adjacent bays alternate distinct stack silhouettes. A separate
hash gives approximately one raven encounter in 32 visits and selects a single
bay, replacing an ordinary mounted flyer. For QA, seed `0x112`, visit 1
(zero-indexed), bay 1 shows the raven without any forcing.

Run `BGIRL_NATIVE_VENUE_ORACLE=1 OUT/render OUT` for the native capacity,
mount and venue assertions. The cadence command above now starts at route bar
45 to record both complete following encounters on the same observer. Use
separate artifacts directories for seeds 0x106, 0x107, 0x112 and a same-seed
replay. For long live Chromium receipts, prepare an instrumented local copy
with `tests/subway-lcd-record.py`, and add `BGIRL_SUBWAY_VENUE_VISITS=1
BGIRL_SUBWAY_MATCHED=1 BGIRL_SUBWAY_SPARSE=1 BGIRL_SUBWAY_DESKTOP_ONLY=1`.
The receipt preserves both full LCD images and the graph crops.

Use `tests/subway-cost.sh EXACT_PARENT OUT --warehouse-venues`, with clean
trees and independently generated web assets. This profile pins
`b2c962c4db0885e9176f948c076b48c84eeac97a` and makes no route-phase remap.
Repeat into a fresh directory with `--paint-negative-control`; it must reach
the paint gate, then fail. Art approval and target deadlines remain separate
from the host/browser checks.

## New sprite default and #132 generation checkpoint

New sprite work follows root AGENTS.md's generated-source default. Read the
moltazine-cli skill, run `moltazine auth:check`, `moltazine image credits`,
`moltazine image workflow list`, and `moltazine image workflow metadata ID`
from the authorized CLI workspace before submission. Use only discovered fields.
Generate a concept, download it with `moltazine image job download ID --output FILE`,
inspect it, upload it with `moltazine image asset create --mime-type image/jpeg
--file FILE`, confirm readiness, then pass the returned asset ID under the
workflow's actual image parameter for isolation. Similar prompts are not image
conditioning. Retain prompts and sanitized job receipts; never retain signed
upload URLs or credentials. Inspect isolation before tracing actual contours.

### #132: installed equipment

Accept usable front faces individually. The four-cell sub comes from the
Crucible concept; the twin, horn, mid, crate and deck come from the v1 Edit
sheet. The crate reuses a single-woofer face. No v3 crop ships. See the
[equipment ledger](../../assets/subway/warehouse/equipment-132/README.md)
and its adjacent `traces.json` for crop bounds, omitted detail and landmarks.

Offline raster contours → normalized SVGs → bridge-qualified Cyberart carts
→ compiled recipes and headers now supply all six warehouse equipment sprites.
Check the six `venue_{sub,twin,horn,mid,crate,deck}.svg` files with
`tools/prove_subway_cart.mjs` as described in the ledger, then run
`tools/subway_art.sh --check` for freshness. Native LCD checks cover
mounts and emitter contacts; the capacity bound is 188/192 strokes. These
checks do not replace browser playback or human LCD art approval. Historical
`venue_kit.py` art remains hand-authored.

### Generation history

Neither isolation sheet worked as a complete kit. The first included stands
and lettering and lacked some modules; the second substituted shaded,
perspective cabinets for the four-cell sub. Per-face selection above supersedes
those whole-sheet rejections. Trace visible edges rather than inventing missing
geometry. Flux Multiple discovery succeeded but submission returned HTTP 422
`WORKFLOW_PAYLOAD_MISSING`. The three successful outputs and sanitized
`receipts.json` remain in the equipment directory. Observed ordinary-credit
delta: 4 of 24, not a per-job billing audit. No purchase or social posting.
