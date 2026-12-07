# Street Signal verification

Tested implementation: `a7f78934db5ed80b38e1410ac503a37595b8665c` (stacked on
`802fe5162e37dbb6139fefbfffc87ba2112d0b8e`, PR #100). This documentation
commit does not change the tested runtime. Opt-in web WASM SHA-256:
`be94039fc59ad52601334c996d789834e418ab2de04af29c01e5ad939dfe1736`.
Build: Emscripten 6.0.10, Node 24.22.1, GCC 15.3.1, Python 3.14.5, Chromium for
Testing 149.0.7827.55. Started with 2.8 GiB free in the worktree tmpfs and
4.3 GiB on home; used worktree-local copies of generated inputs and pinned
submodules. No other worktree, cache or live preview altered.

| Verification | Result |
| --- | --- |
| `node examples/cyberart-spike/export.mjs --check` | Positive recipe and generated drift check; 7 negative cases (version, operation, coordinate, role, palette, geometry limit, executable field). |
| `sh examples/cyberart-spike/verify-native.sh` | Actual host LCD 240×122 NORMAL / 240×102 LARGE, both at y=28. Two runs of each 8-frame tape matched; changed seed and DROP changed output; crown/electro pixels and all RGB565 pixels outside the graph asserted. |
| `node examples/cyberart-spike/browser-test.cjs` | Actual 0.0.12 cart mounted and painted in Chromium. Matching replay images on repeat, changed seed different, stale/invalid samples rejected, stopped image stable, fresh restart, 128→129 BPM, sections 0→1, active DROP true then false. Destroy removed canvas, stopped paints and delivery, followed by one mounted canvas and new epoch on reconnect. |
| `./tests/run_stage_full_tests.sh` | 3,052 cases, 376 glyphs; 0 findings/ink/neutral/align/lost. Stage cost's count-in, replacement, clock lifecycle, silent queued jump and terminal STOP checks also ran in each cost case. |
| `node tests/six-browser.cjs` | Six distinct tracks, 8-voice cap, audible demo peak 0.03915, autosave reload/manual save, FULL preserved flash, input release/cancel, zero page errors. |
| `node tests/browser-smoke.cjs` | Actual AudioWorklet, demo peak 0.11337, four distinct track screens, save/reload and device controls, zero page errors. |
| `node tests/block-party-browser.cjs` | Existing BLOCK PARTY persisted; real graph moved and froze at both NORMAL/LARGE and 1300/390 px. |
| `./tests/run_tests.sh` | Exact parent and frozen opt-in leaf both exit 0. No baseline failures on this toolchain. Includes six codec, editor, track, CREW, stage, storage, and snapshot suites. |

## Measured resources

The cost harness reuses `tests/stage-full-cost.c`'s host emulator and phase
lifecycle cases. It boots a fresh NOR, loads the same six-track preset, uses
the same repeatable musical initialization and clocks 8,192 quanta of 128
stereo frames (**1,048,576 frames** per test). Compared control (parent behavior,
no spike exports in this instrumented host build) with candidate compiled but
off, snapshots at roughly 30 Hz, and snapshots plus incremental native paint
at no more than 15 Hz. All four modes, in each of NORMAL and LARGE, produced
byte-identical PCM (each 128-sample left channel block then right), and the
3,840-byte project read back from NOR was identical:

- PCM SHA-256 `abb498035f053a6af7302d5b63cb3543851d31f30051c66650301bf6cb5750dc`
- Persisted project SHA-256 `e0f971d0741d55c85be7f9e0562a864b15cfefb65d6b581351d9042148273581`

Pinned host timestamps from one comparative run; all units are **µs**, rounded.
Callback = emulated firmware half-buffer IRQ only, instrumented on both sides.
The incremental paint is extra work on top of the parent HOME pass, not a
measurement of total UI or FM-1 LCD transfer wall time.

| Layout / mode | IRQ n | IRQ p50 / p95 / p99 / max | Extra UI paint n | Paint p50 / p95 / p99 / max |
| --- | ---: | --- | ---: | --- |
| NORMAL control | 8192 | 11.58 / 17.97 / 26.48 / 137.00 | — | — |
| NORMAL compiled off | 8192 | 11.96 / 18.46 / 27.45 / 73.27 | — | — |
| NORMAL snapshots | 8192 | 12.76 / 25.03 / 33.57 / 402.13 | — | — |
| NORMAL snapshots + paint | 8192 | 12.00 / 22.62 / 31.44 / 85.49 | 191 | 25.23 / 50.95 / 67.13 / 78.16 |
| LARGE control | 8192 | 11.97 / 20.54 / 31.06 / 378.94 | — | — |
| LARGE compiled off | 8192 | 12.12 / 21.75 / 28.72 / 96.57 | — | — |
| LARGE snapshots | 8192 | 12.15 / 18.66 / 26.07 / 501.99 | — | — |
| LARGE snapshots + paint | 8192 | 11.92 / 20.55 / 29.16 / 444.14 | 191 | 21.42 / 38.58 / 68.19 / 83.97 |

The tails vary in both directions; these wall times on a shared host cannot
prove no latency overhead or any device deadline. UI repeats are bounded by
graph/line counts and the sampling cap, rather than by the host wall-time numbers.

| Section | Control (bytes) | Candidate (bytes) | Delta (bytes) |
| --- | ---: | ---: | ---: |
| Linked host .text | 545806 | 547022 | +1216 |
| Linked host .rodata | 543774 | 544046 | +272 |
| Linked host .data | 908 | 908 | 0 |
| Linked host .bss | 2310624 | 2318816 | +8192 |

Linked deltas include the test-only scene timing array (all 8,192 B of the
BSS delta); they are not an FM-1 linker estimate. The generated recipe is
182 bytes (29×6 segment bytes + 4×2 palette bytes). The existing band canvas
is unchanged at 59,520 bytes. No extra renderer heap, framebuffer or
persistent renderer data; GCC `-O2 -fno-inline -fstack-usage` reports 88 B
for `street_draw`, 56 B for `cv_line`, 8 B for `cv_pset` (152 B summed on
that host draw path). No device stack/flash/RAM numbers are inferred.

Default non-opt-in WASM is byte-identical to the rebuilt parent artifact
(SHA-256 `b8a14f284a648f186e9d0138ebd09aab6c7c8fb58c5b1821da8e2832b3a68625`).

Browser payload is separate: opt-in WASM 1,118,705 B vs parent 1,118,887 B
(–182 B raw due to linker layout, +455 B gzip), same initial memory 32 MiB.
The ordinary shell gains 311 B raw HTML source and 551 B worklet source;
the accessors and telemetry emission are opt-in. The example page, recipe
and JS are about 10 KB uncompressed. The optional npm engine browser
bundle is a separately supplied 406,098 B (116,058 B gzip) and not shipped
with BGIRL. A 618×348 RGBA image is ~860 KB before engine/canvas/compositor
overheads; total browser memory was not measured. The 120-frame timing probe
in actual Chromium reported engine runtime update/render/draw total
p50/p95/p99/max of **0.1 / 0.3 / 0.4 / 0.8 ms**. The standalone Canvas
fallback measured paint submission **0.1 / 0.2 / 2.3 / 3.7 ms**; this uses
a different frame cadence and scope, so those rows do not compare runtime
efficiency. Neither measures compositor/GPU time or reliable frame deadlines.

No physical-device build, hardware scope/audio judgment, human art approval,
redistribution approval, or device projection claim. The optional Ableton MCP
was unavailable and was not needed or used.
