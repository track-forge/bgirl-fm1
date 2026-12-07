# Street Signal: one scene, two targets (#102)

**Recommendation: conditional hybrid.** Author a bounded declarative recipe first; generate immutable
native tables offline, and use a separately acquired CyberArt runtime for the authored projector piece
where its license permits. Do not put a JS/Canvas engine in firmware, make BGIRL a general cart host,
or declare FM-1 compatibility based on the browser WASM test. This spike does not ship a new HOME
mode. [#101](https://github.com/track-forge/bgirl-fm1/issues/101) owns the full street → alley → warehouse
journey; [#92](https://github.com/track-forge/bgirl-fm1/issues/92) owns physical projection and transport.

![Paired replay of the same seed and musical samples](paired-replay.gif)

These eight replay frames are captured from Chromium running the original cart through
CyberArt 0.0.12 and from the host RGB565 UI harness (both real LCD layouts). They are not
a recording of device performance or a capture of the live bus. The browser scales fine,
antialiased strokes to the projector surface; the LCD uses single-pixel RGB565 lines
and keeps the existing header, readout and knobs. The crown stays put, the city moves
each sample, and the electro trace changes ink after the beat onset. No figures or
borrowed graphics. [Live Chromium screen with BGIRL](live-browser.png).

## Verified inputs and portability

| Source (pinned or named) | What it establishes | Boundary |
| --- | --- | --- |
| [npm registry: engine 0.0.12](https://registry.npmjs.org/@cyberart-io%2fengine/0.0.12), `dist/index.d.ts` | Runtime `createRuntime → mount → start/destroy`, seeded `Random`, `HostChannel`, custom Canvas render callback; `applyCueEasing` is exported. | Type/docs inspection and the local original-cart execution are separate evidence. No public seeded noise primitive/export contract established; a cue easing function is not a spatial noise API. |
| Published `docs/{normalized-geometry,capability-manifest,presentation-adapter}.md` | Unit geometry, required features/managers, host-owned models and presentation lifecycle. | Geometry contracts do not constrain draw-command count or translate Canvas. Adapter exists; this piece uses the smaller mailbox. |
| Published `docs/{deterministic-mode,events,snapshots,executable-modules}.md` | Virtual clock, deterministic step/advance, routed or mailbox events, snapshots/migrations and registered JS modules with capability/limit diagnostics. | Not a native codec or safe-to-translate restricted-language definition. Registered modules are cooperative, not a general native sandbox. |
| Historical Adventure Kit `233cd32:src/CyberartProof.tsx`; local Dungeon Rogue Platformer snippets (inspected, not executed) | External runtime integration precedent; snippets divide init/update/render/cart logic and draw using JS Canvas, dimensions, mutable state and Math. | Historical version is not 0.0.12 proof; no reuse rights verified for those carts, modules, art or assets. No code/asset copied from them. |

The engine package `LICENSE` §§1–3,5 is **source-available**, not an OSI license or
a general distributable SDK grant. It provides for standalone original Creative Works,
with notices for permitted bundled distribution, and excludes general hosts/platforms.
This repository includes only original scene, adapters, tests and captures, not the engine,
dependencies, private preview URLs or a general-purpose CyberArt-compatible runtime.
The local mount is for this one original piece; review rights, attribution, packaging and
the separation from GPL BGIRL with humans before any distribution of a bundled work.
Unknown module/cart rights mean reference only; never imply endorsement.

## Contract and hard bounds

- `street.json` v1: exactly four RGB565 palette roles (background, skyline, crown,
  electro accent), 1–32 ordered line segments, integer endpoints 0–255, known
  operations `line` or horizontally wrapped `scroll`. Scale endpoints to the
  current surface; clip at its edges. Scroll draws the second copy across the
  seam, not a chord across the screen. Later lines cover earlier ones.
- Seed is unsigned 32-bit. Compute the high byte of
  `(seed × 1664525 + 1013904223) mod 2^32`. Add `floor(phase / 1024)`, wrap
  mod 256 and subtract that offset from scroll x coordinates. Phase is Q16
  bars (64-bar cycle); a quarter-note accent uses `phase mod 16384 < 2048`.
  DROP also selects accent ink. This rule does not assume SONG loops equal bars.
  State is a fixed seed and absolute sample, not cumulative integration or an RNG stream.
- Validate before rendering/export; reject unknown schema/version/operation, extra
  keys such as executable modules, invalid roles or endpoints, and excess geometry.
  No gradients, fonts, arbitrary noise, audio, image/network assets, script or state migration
  in the recipe. JS validates the same authored file; the native build reads the
  emitted constant table and checks its regeneration byte for byte.
- Host LCD uses `graph_y()/graph_h()`, `cv_band/cv_line/cv_blit`. Both layouts fit
  one existing 59,520 B band; no extra framebuffer, heap allocation, or dirty state
  in the render routine. Worst-case per band: 64 line calls with at most 240 pixel
  steps per line on these dimensions; one graph transfer, at most 58,560 bytes.
  The host cost fixture caps updates at 15 Hz and skips identical published words.
  A production UI integration would also need visibility/force/resize/palette invalidation;
  the harness adds a paint, not a production scheduling change.
- The two read-only emulator exports only exist in a `BGIRL_CYBERART_SPIKE` web build.
  After `web_render` returns, the worklet samples on its existing frame publication cadence
  (up to 30 Hz, 4 Hz where the page reports hidden), on the same worker as the emulated
  UI/audio, not inside the firmware IRQ. Fields: v1, connection epoch, monotonic
  sequence, running bit from `block_party_state`, finer Q16 phase from the
  same producer, internal BPM 40–240 (`null` for external or unavailable), zero-based active section
  (`null` when none), active DROP boolean. The native cost harness uses the existing
  coarser 1/16-bar atomic snapshot; the paired visual harness deliberately feeds both
  renders the **same** finer replay tape, not a claim of equal live LCD cadence.
- The parent checks same origin and the exact emulator frame plus epoch and
  increasing sequence. It sends at most one undrawn sample to the cart mailbox
  (replace, not append). Rendering holds between real samples; no independent
  ticking musical clock and no extrapolation across drops in delivery. STOP freezes
  phase; a restart, remake, wrap or resync uses absolute source phase. Destroy
  removes listener/runtime, remount resubscribes once, reconnect creates a new
  epoch. Only the visual envelope flows out; art cannot initiate a music edit.
  This local same-origin test is not a security isolation boundary for untrusted carts.

## Alternatives

| Approach | Decision |
| --- | --- |
| Browser runtime only | Useful for a projector now, if licensed and separated; no LCD result. |
| Restricted executable cart subset | Defer. Bounding the syntax alone does not enforce pixel work, allocation, or determinism. |
| Declarative recipe only | Smallest native ABI. Independent Canvas rendering is possible without any external engine. |
| Offline code generation | Use it for validated immutable tables; do not transpile arbitrary Canvas/JS. |
| Hybrid | Adopt only as an authoring experiment: one portable source, separate target renderers, optional licensed original CyberArt piece. |
| No-go | For generic carts, firmware runtime, or projector distribution if licensing/physical capacity gates fail. |

## Physical-device companion (proposal, not tested)

The pinned BSP supports USB MIDI and a nonblocking outbound event ring; BGIRL
`seq.c` / `ui_input.c` call it for note on/off, channel pressure and modulation.
`seq.c`, `midi_clock.c`, and `midi_uart.c` receive realtime clock/start/continue/stop.
No BGIRL emitter of F8/FA/FB/FC was found in the current transmit call sites; the
physical unit should not be assumed to broadcast its internal beat. Notes alone reveal
neither exact phase nor SONG/DROP. The smallest transport experiment is the same
external master feeding both the unit and projector (24 pulses per quarter, START
reset, STOP hold; CONTINUE can only preserve already known position). Wait for the
next authoritative sync after clock loss; do not manufacture section, DROP, or position
from observed notes. If internal-master support is needed, #92 should specify an
opt-in, versioned read-only absolute telemetry packet over a verified USB route,
with rate cap, drop-on-full, reconnect epoch, and independent device performance.
No USB host, TRS, Web MIDI permission, drift, latency or disconnect tests on a physical
unit were performed here. Web-side estimates do not establish LCD transfer, flash/RAM
fit, inter-core scheduling or deadlines on device.

## Reproduce locally

The reusable recipe, exporter and renderers now live in the
[standalone adapter](../../lib/cyberart-fm1-adapter/README.md) (#104).
Street Signal still owns its BGIRL controls, layout and music-state bridge.

Use the exact stacked parent `802fe5162e37dbb6139fefbfffc87ba2112d0b8e` (#100)
and the checked-out spike head. Initialize pinned submodules and use the usual web
dependencies in README. Commands below do not build or flash the device:

```sh
EMU_CFLAGS=-DBGIRL_CYBERART_SPIKE ./build.sh --web
sh lib/cyberart-fm1-adapter/check.sh
node lib/cyberart-fm1-adapter/export.mjs --check \
  examples/cyberart-spike/street.json examples/cyberart-spike/street.h street
sh examples/cyberart-spike/verify-native.sh local/cyberart-spike/native
sh examples/cyberart-spike/verify-cost.sh local/cyberart-spike/cost
python3 -m http.server 18902 --bind 127.0.0.1
```

Open `http://127.0.0.1:18902/examples/cyberart-spike/`, power on the iframe,
and use its normal panel. The default renders with Canvas. For the optional engine
run, obtain the exact distribution under its published license; keep it worktree-local
and ignored (for a fresh clone, add `.powderline/` to the local Git info/exclude). Verify the npm registry's SHA-512 before extracting:

```sh
mkdir -p .powderline/cyberart-engine
curl -fsSL https://registry.npmjs.org/@cyberart-io/engine/-/engine-0.0.12.tgz \
  -o .powderline/engine-0.0.12.tgz
python3 -c 'import base64, hashlib, pathlib, sys
print(base64.b64encode(hashlib.sha512(pathlib.Path(sys.argv[1]).read_bytes()).digest()).decode())' \
  .powderline/engine-0.0.12.tgz
# Match 3e4FB3sJd0iptRHFctQfys+QEARQJ3esHaCLg4q8P/ovYAG42A5mORNOCi4MqzxlAg84I6/lbyW9oIA5IUkvjw==
tar xzf .powderline/engine-0.0.12.tgz -C .powderline/cyberart-engine
node examples/cyberart-spike/browser-test.cjs
python3 examples/cyberart-spike/pair-captures.py \
  local/cyberart-spike/native local/cyberart-spike/browser local/cyberart-spike/paired-replay.gif
```

Use `?engine` for the original engine cart and `&measure` (or `?measure` for Canvas)
for bounded 120-frame browser timing (`#scene.dataset.timing`, milliseconds).
The silent cart did not need the package's optional Tone peer. Set
`PLAYWRIGHT_MODULE` and `CHROMIUM_PATH` if not installed on the standard path.
The Playwright test replays the tape before starting the emulator, then separately
uses real panel buttons, select knob and a normal import of Rock the Block:
128→129 BPM, PLAY/STOP/restart, SONG section 0→1, DROP false→true→false,
old/malformed sample rejection and destroy/remount/reconnect.

See [verification](verification.md) for exact resources/results and
[upstream register](upstream-issues.md) for the distinct authoring follow-ups.
