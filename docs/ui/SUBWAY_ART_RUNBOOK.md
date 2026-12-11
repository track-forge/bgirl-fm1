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
| crown | 24×16 | Top left of poster or 16 units above street tag baseline; stable seed-dependent accent/bay | Dark poster backing; no model lettering |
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
for alternating parent/candidate rounds and byte comparisons.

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
