# BGIRL-FM1

**An electro groovebox with opinions.** Start with a Miami bass groove, give a
synth line a voice through the sample-fed vocoder, and punch in a bass patch
shaped by a real SH-01A. Six tracks share eight voices on the M-VAVE FM-1.
The idea isn’t to put every synth in one box. It’s to put the sounds we reach
for when making electro close enough to play with both hands.

**[Play the browser demo](https://track-forge.github.io/bgirl-fm1/)** ·
**[Open the full studio](https://track-forge.github.io/bgirl-fm1/play/)** ·
[Build locally](#run-locally)

[![BGIRL browser preview showing the pink FM-1 panel and the CREW dancer](docs/img/bgirl-browser-preview.png)](https://track-forge.github.io/bgirl-fm1/)

**Hardware installation:** FM-1 firmware is in hardware testing. The public
Pages site is a playable preview, not a firmware installer.
Independent Felucca derivative; see [roots & credits](#roots--credits).

## Portable browser songs

**Export song** captures live unsaved music as readable `.bgirl.json`; edit it
locally/with an agent, then **Import song** and audition without rebuilding.
Stop playback and release controls first. All six sounds, 64-step patterns,
FM6, motion/locks and SONG sources travel together; named saves stay untouched.
Imported sessions checkpoint in browser storage every 2 seconds while stopped;
keep an exported file. Portable arrangements use JSON, not named-slot SAVE.
[Format, offline validate/inspect/diff and refresh policy](docs/SONG_SNAPSHOTS.md).
[Verification and local audition](docs/SONG_SNAPSHOTS_VERIFICATION.md).

Compatible song-data changes need CLI validation/diff and an affected import/play
smoke, **not** a rebuild/full engine suite. UI changes need affected browser checks;
project/bridge/storage code needs the relevant regressions and one final root
host run. [Scoped policy](AGENTS.md#song-snapshots--scoped-validation-budget).

## SH-ISH: five patches from our SH-01A

**Crunchy Bass** comes from patch 1-1. **Velvet Pulse** comes from a saved
patch whose slot we couldn’t confirm. **Noisy Dark Sweep** (T1-6), **Slayer
Bass** (T1-7), and **Electro Droplet** (T2-8) round out the set. These are
BGIRL ANALOG recipes translated from captured settings, not sampled notes or
a Roland emulation.

Choose a track with **ALGORITHM**, then **PRESETS → LIST → SH-ISH**. Loading a
sound keeps the pattern, so you can hear all five against the same groove.
[Capture manifest and recipes](assets/sh-style/manifest.json)

## Play in your browser

**[Launch the live BGIRL synth demo](https://track-forge.github.io/bgirl-fm1/play/)**

Click **Switch on**, then **PLAY** to hear the electro groove with vocoded speech.
No installation needed. The preview updates automatically after successful main
builds; use **Load electro demo** if a previous session's autosave is restored.


## Run locally

Requires Git, Python 3.11+, C compiler/libm, Node 24, Emscripten **6.0.10**.
Pillow must have FreeType/Raqm support (ordinary Linux wheels do).

```sh
git clone https://github.com/track-forge/bgirl-fm1.git
cd bgirl-fm1
git checkout main
git submodule update --init --recursive
python3 -m pip install Pillow==12.1.1 fonttools==4.68.0
# Install/activate Emscripten 6.0.10 using emsdk; then:
source /path/to/emsdk/emsdk_env.sh
./build.sh --web
./tests/run_tests.sh
pages_dir="$(mktemp -d)/site"
tools/stage-hortator-preview.sh "$PWD/felucca/build/emu" "$pages_dir"
python3 -m http.server 8767 --bind 127.0.0.1 --directory "$pages_dir"
```

Open <http://127.0.0.1:8767/> for the playable homepage, or <http://127.0.0.1:8767/play/> and click **Switch on** for the full studio. Audio needs this user gesture.
The wrapper calls Felucca's own asset generators and `web/emu/build.sh`; no JieLi
SDK, device package, installer, paid service or network-fetched sound is needed.
Build-time fonts and sample sources are bundled upstream with their notices.

If Emscripten is not installed, create a separate SDK checkout (do not clone over
an existing installation):

```sh
git clone https://github.com/emscripten-core/emsdk.git /path/to/emsdk
git -C /path/to/emsdk checkout 708dcbcc9ee23bc7d2dad44fc90db377e38b771c
/path/to/emsdk/emsdk install 6.0.10
/path/to/emsdk/emsdk activate 6.0.10
source /path/to/emsdk/emsdk_env.sh
```

## Six full tracks · eight shared voices

ALGORITHM selects **T1–T6** and wraps. T5 carries the Mega Jam CLOUD PAD and T6 is an empty DRUM track; either can use every normal engine, vocals/vocoder,
64 steps, automation, locks, recording and song-chain lanes. The blank template retains the original palette. The shared voice budget is still **eight**, not48.

For levels, select T1–4 or T5–6 with ALGORITHM, then hold **GLO** (or use
MENU → DISPLAY → HOME → LEVELS). K1–4 follow the selected bank: **T1–4**, then
**T5/T6/--/--**. Inactive knobs/solo/mute cells do nothing. GLO's first four white
keys solo and first four black keys mute the bank's tracks; ALL/LEARN/FILL/TAP
retain their keys. The ordinary MIXER still edits the selected track's four
LEVEL/PAN/REV/MUTE controls; its display follows the same bank. Sound-edit pages
still have four parameter knobs. MENU → **CHANS** exposes all six MIDI channels;
MIDI IN → TRACK defaults to channels1–6. Historical four-channel block modes remain.

**Six-track electro audition** loads a stopped, editable four-bar groove using
six Signature sounds. Press PLAY. **Dense save-capacity stress fixture** is an
intentionally oversized editable pattern, useful for overload/full-save checks.
Both ask before replacing current unsaved music and preserve saved slots.

Projects use new **B6S1** with the existing four slots and3840-byte A/B objects.
PROJECT's SAVE card shows bytes/3840 or **FULL**. The audition uses1358 bytes;
an adversarial fixture needs6686 and is refused, never truncated. Full manual
save/export/autosave leaves live music and the last committed copy intact.
Autosave does not retry an unchanged full state.

**No old-project migration.** Old project/autosave formats are rejected; startup
stays stopped on fresh defaults with OLD FORMAT notice. Use **Blank electro
template** or load a new audition, edit, and let normal autosave replace the old
session; explicitly SAVE over an old slot to reuse it. No full-origin reset is
needed. Existing presets/samples/banks/preferences stay; incompatible old learned
MIDI mappings are cleared, not reinterpreted. Agent/editor clients must use the
new **F6** SysEx namespace (`7D 46 36`) and advertised counts.

[Capacity/wire contract](docs/SIX_TRACK_CODEC_SPIKE.md) ·
[Exact host/browser checks, RAM findings, and audition recipe](docs/SIX_TRACK_VERIFICATION.md).
No hardware RAM/deadline/flash-compatibility claim.

## STAGE / LAB / CUT — first-screen review

Working firmware samples now recompose **CREW HOME / STAGE**, **FM operator / LAB**,
**drum STEP / CUT**, and the shared **ENV** cross-check. The four physical knobs,
existing navigation and musical state remain unchanged. New **STUDIO** colors are
an appended palette, chosen only for fresh settings; saved/custom palettes win.
JIANT's face configuration is adapted locally; LARGE retains appropriate enlarged readouts and working charts.

[STUDIO iteration 2: warmer color semantics, crown/LAB/CUT icons and native comparisons](docs/STUDIO_ITERATION_2_VERIFICATION.md).
[Native before/after images, interaction clips, tests and local review recipe](docs/STAGE_LAB_CUT_VERIFICATION.md).
**Doug approved the foundation, LAB, complete CUT and STAGE.** The stacked [STAGE pass](docs/ui/STAGE_VERIFICATION.md) completes HOME SCOPE/TRACKS/LEVELS, MIXER/CLOCK, ARP/ARP2/SCL/CHORD and ARP DANCE framing. The stacked [SYSTEM pass](docs/ui/SYSTEM_VERIFICATION.md) completes SAVE-family browsers, settings menus, naming/confirmations and hold layers with native normal/LARGE comparisons for review. Browser-shell work and hardware gates remain in the [rollout ledger](docs/ui/ROLLOUT.md).
[Design and first-screen implementation plan](docs/STAGE_LAB_CUT_IMPLEMENTATION_PLAN.md) ·
[Implementation handoff](docs/STAGE_LAB_CUT_HANDOFF.md) ·
[Tracking issue #35](https://github.com/track-forge/bgirl-fm1/issues/35).

## Battle Circuit visual identity

The earlier Battle Circuit milestone introduced **CIRCUIT**: crisp mint/near-black display, squared
technical cells, reverse-video focus, and a bone/black browser shell. Existing
saved COLOR / STYLE / LARGE / CUSTOM choices are preserved. To opt in on a saved
session, hold HOME → COLOR → CIRCUIT; HOME exits. No musical behavior changes.

[Before/after screenshots, verification and local demo](docs/BATTLE_CIRCUIT_VERIFICATION.md).

## Live-track vocoder

Select the **modulator** (DRUM, synth, or SLICE), then tap FX slowly until
**VOCODER**. Turn **CARR** to a different track and play the two together.
For a quick audition, loop a drum pattern, hold a sustained chord on another
track, and compare **WET 0** with **127**. Set **MON OFF** to hear only the
processed result; muting the carrier instead removes its feed.

There is one vocoder. On another track the FX pages identify its owner and tell
you which track to select. Set the owner's **CARR** to **OFF** before enabling a
new owner. To clear a dormant route from an imported conflict, select that track
and turn CARR down while the owner is still active.

The modulator tap is mono, after DIST and before INSERT/SLICER; the carrier tap
is mono, after DIST/INSERT/SLICER and before LEVEL/PAN/sends. SPREAD is disabled
on participating tracks. Only one pair is processed, so no chaining or feedback
is possible. Older conflicting routes keep SLICE priority, then lowest track
number within each class. Dormant requests stay saved and can become active
when a higher-priority request is cleared. Sound presets never import routing;
loading a sound resets CARR as before.

## Sample-fed vocoder / early listening demo

Switch on, then **Load dry speech**, **Load8-band vocoder** or **Load12-band
vocoder** below the panel; confirm replacing the current unsaved project. Press
PLAY. The wet setups keep the electro demo drums/bass and use a **track3 TRIO /
FAT BASS** as track4 speech's carrier, with dry carrier monitoring
OFF. The dry-speech
button stays isolated. Saved slots are not erased. The isolated wet buttons retain their prior 12-band arrangement. Fresh startup
and Load electro demo use the four-bar 24-band Mega Jam below; restored autosaves take precedence.

- Track4 chromatic keys select original-speed chops in the demo. The isolated
  dry-speech button still selects the four factory SPEECH phrases.
- Select track3 (ALGORITHM) and play carrier notes without restarting speech.
- Track4 FX pages2–4 (immediately after FX): VOCODER (carrier, bands, wet, dry monitoring), VOC INPUT
  (live HOLD/Freeze, trims, consonants), VOC COLOR (three character groups/release).
  Tap FX **slowly**, or use SELECT after opening FX; quick double-tap locks the
  inherited performance layer, whose FRZ is a different effect.
- MON OFF hides the carrier's direct output/sends while retaining its audio feed.
  Ordinary mute silences the feed. STOP/panic ends speech and live Freeze.
- Expand **reference renders** for dry/8/12/consonant/chorus comparisons.
  These original isolated ANALOG references are not the live TRIO groove.
  Unnormalized levels differ. Doug reports the overall vocoder experiment is a win;
  a final band preference/intelligibility curation decision remains open.
- Save projects normally. B6S1 saves keep
  routing/controls but load unfrozen, including identity-bound VOCALS. Old firmware
  rejects B6S1 and this edition rejects old project formats.
  Sound presets clear project-specific carrier references.

[Contracts](docs/VOCODER_CONTRACTS.md), [verification / exact commands and limits](docs/VOCODER_VERIFICATION.md),
[speech provenance](assets/speech/README.md). No physical-device performance proof.

## Vocoder clarity · 8/12/24 bands

The **Vocoder clarity** lab loads stopped whole-phrase/chopped auditions,
**BG CARR SAW** or factory TRIO / FAT BASS, a fully wet/92.126% blend, and
an editable four-bar electro arrangement. The current startup/electro demo stays
unchanged. Old saved release values retain their meaning; on normal T4 FX →
VOC TIME choose **LOG** for 5–500ms, or **LEGACY** for the existing map. REL now
shows milliseconds; nearest 150ms is 151.107ms. All three bands remain selectable.

For reproducible raw + level-matched comparisons:

```sh
python3 tools/clarity_audition.py  # after web build; optional NumPy required
python3 -m http.server 8794 --bind 127.0.0.1 --directory felucca/build/emu
```

Open <http://127.0.0.1:8794/play/> → **Switch on** → **Clarity whole phrase** → PLAY,
or <http://127.0.0.1:8794/listening/clarity/> for the offline comparison players.
Generated audio stays ignored/local; public builds need no private inputs.
[Exact audition recipe, compatibility, measurements and verification](docs/VOCODER_CLARITY_VERIFICATION.md).
**Human musical approval pending; hardware feasibility unverified.**

## Factory vocal sample packs

**Miami Bass** is the default: 13 ranked one-shots on Track 4. Switch on and
press PLAY for the four-bar electro demo. Saved projects still take precedence;
**Load electro demo** explicitly replaces the working arrangement.

Track 4 → EDIT 1 → SRC **VOCALS** → VIEW **SHOTS**. **START** rotates the entry
on C4; adjacent semitones select entries, not pitches. For dry play, stop and
use **Vocal bank → Load group · dry** (replaces the working project on
confirmation, not saved slots). The normal Track 4 vocoder remains available.

Build with `BGIRL_VOCAL_PACK=fat-boys ./build.sh --web` for legacy G6.
A save for a different bank reports **BANK MISS** and stays silent rather than
substituting audio. [Pack format, selection and cut sheet](docs/VOCAL_BANKS.md).

## Arp Dance — twelve-pose FLOORWORK

Select a track with ALGORITHM; tap **ARP** slowly to cycle **ARP → ARP2 → ARP
DANCE**. **K1 MODE / K2 RATE** edit the existing musical arp; **K3 STYLE** selects
**CRISP / GHOST**, **K4** is unused. ARP2 still owns SWING, PROB, HOLD and ORDER.
Play/hold a key, or enable HOLD on ARP2 and release it. Each accepted arp trigger
advances one pose, once per chord; skipped triggers hold. GHOST keeps exactly the
previous logical pose under the solid current pose. No notes / ARP OFF holds the
picture; internal-clock held arps can dance even with PLAY stopped.

Leave/re-enter or switch tracks: progression follows each track, with no hidden
painting or replay queue. Initialization, project load and inherited all-off/panic
paths reset to pose0/no ghost. STOP resets speech/vocoder tracks through their
existing all-off behavior; other internally clocked held arps keep playing. Style
is session-only, not saved with projects. LARGE preserves the96×96 stage and uses
larger labels. The source has a deliberate hard-cut loop seam, not a seamless video.

[Source, permission,96/64 comparisons, converter and offline preview](assets/dance/README.md) ·
[Implementation plan](docs/ARP_DANCE_IMPLEMENTATION_PLAN.md) ·
[Host/browser evidence and limits](docs/ARP_DANCE_VERIFICATION.md).
No new generation, musical timing/RNG changes or hardware-performance claim.

## Signature Electro · ten original factory sounds

On the normal panel: **PRESETS → LIST (KNOB4) → SIGNATURE**. The collection
appends BG SUB CLEAN, BG SUB DRIVE, BG KICK, BG SNARE, BG CLAP, BG CLSD HAT,
BG OPEN HAT, BG IRON STAB, BG EL CHORD and BG CHIRP; legacy kits/presets and all32 user slots remain available.
The browser's **Signature Electro** section also loads these normal factory
sounds onto the selected track. Factory selection applies curated levels;
subsequent user-preset loads retain the normal track mixer settings.
The normal FM6 preset group lists the five `BG ` originals first, followed by
the inherited presets. Saved preset IDs and MIDI program numbers are unchanged.

- Subs: mono retrigger, MIDI28–52 (24 also tested), no default space/detune/sweep.
- Standalone drums: every key/MIDI/step note plays the selected identity at fixed
  pitch. TUNE spans ±5st (kick/hats), ±3st (snare/clap). Note-off does not cut
  the decay; STOP/panic/sound replacement clear it. A new hit reuses its lane.
- CLAP fires clap+body on one note, using one shared voice. **EDIT → LANES →
  SNARE level** is its body blend (factory32/127); TONE/DECY/SNAP remain useful.
- Hats: **KIT CH G1 / OH G1** opt into shared group1. Closed chokes open across
  tracks, including simultaneous hits; open never kills closed. **CH FREE /
  OH FREE** opts out. Legacy kit choke behavior is unchanged.
- FM6: **MLVL** is modulation brightness, not a resonant filter. **OP ENV** owns
  amplitude/decay/release; common ADSR is not the FM6 amplitude envelope. CHIRP's
  patch pitch envelope falls9semitones to root in139ms. EL CHORD expands one
  live root to minor/+oct (four tones), six voices/track maximum.

**Signature blank template**, **demo A · kit + voices**, **demo B · standalone**
and **hat choke audition** replace the unsaved project only after confirmation,
load stopped, and keep saved slots. PLAY starts the editable demo. Startup and
Load electro demo still use the vocal arrangement; autosave still takes priority.
FM6 MIDI PC0–7 and bank PC8–39 retain their meanings; Signature factory voices
append at40–44. DRUM PC0–8 retains kits;9–15 selects standalone modes.

Standalone projects now use **B6S1** (including vocal fingerprints), and
standalone sound presets use versions7/8. Older firmware rejects them; this edition does not migrate old projects. No manual user-slot installation needed.

[Versioned original recipes](assets/signature/manifest.json) ·
[Implementation contract](docs/SIGNATURE_ELECTRO_BANK_PLAN.md) ·
[Verification, local audition and reproducible recordings](docs/SIGNATURE_ELECTRO_BANK_VERIFICATION.md).
**Doug's listening approval is pending for every family.** Host/browser checks do
not establish musical approval or physical-device fit/performance.

## Starting demo and blank palette

| Track | Sound | Pattern |
| --- | --- | --- |
| 1 | DRUM / TIGHT KIT | Reference snare+clap, hats/rim; kick moved to T6; final-bar turnaround |
| 2 | ANALOG / SQR BASS | Mono SH-01A riff interpretation, A/G/F pitches two octaves lower; original rhythm/accents |
| 3 | ANALOG / BG CARR SAW | A2 then lower G1, four beats each, repeated; dry MON OFF |
| 4 | SLICE / VOCALS | Miami Bass Ayyy and BeleeDat on beat 1 of bars 1 and 3; FX GATE / pattern 3, delay 20%; 24 bands, LOG REL ≈120ms, WET66%; level−15.5dB |
| 5 | FM6 / PAD | D2→C3→E3 (one octave lower); mono; FX GATE/PAT1/1⁄16/depth75%; level−6.5dB |
| 6 | DRUM / BG KICK | T1 kick rhythm/accents on a separate track; final-step breath retained |

Fresh state and explicit demo load this same editable arrangement **stopped at128 BPM**.
A valid last-session autosave takes precedence. Four bars last7.5 seconds.
The source is Doug's bounded Mega Lab MIDI transcription, not imported audio or
an exact recreation of the Ableton rack/external SH-01A. Existing engines and
normal64-step sequences/motion are used; no alternate player or new sample bank.
[Mapping deviations and technical verification](docs/MEGA_JAM_DEMO_VERIFICATION.md).
Musical approval remains Doug's separate listening decision.

**Load electro demo** and **Blank electro template** replace only the current
unsaved project, after confirmation. Both use Felucca's project reset/sound-load
machinery, stop transport, release voices and preserve saved slots/user presets.
The blank template retains the original TIGHT KIT / SQR BASS / FM6 BELL / VOX LEAD
palette with no steps or vocoder routing. Normal Felucca MENU > SYSTEM
> CLEAR ALL retains its original factory defaults; it is not the BGIRL template button.

### Short demo recipe

1. Switch on fresh (or explicitly Load electro demo). Start with low MASTER; press PLAY.
2. Turn **ALGORITHM** (keyboard ←/→) to select each of the six tracks.
3. Play Z–' / Q–O keyboard notes; release them. Drag/scroll the labeled knobs;
   focused knob arrows also work. SELECT browses pages, PRESETS browses sounds.
4. Stop with PLAY. Edit a sound and use Felucca **SAVE**, **OCT+**, **OCT+** to
   confirm a user preset. Use its normal SAVE > PROJECT page to save/load a project.
5. On track4, tap FX slowly twice for VOCODER: CARR=T3,24bands,MON OFF.
   MON ON adds the dry carrier; mute T1/T2/T5 (not T3) for a clearer voice audition.
6. Use Blank electro template, edit or load saved material, then optionally reload
   the demo. Autosave restores changed music after at least 10 quiet seconds and
   the inherited 60-second write-spacing limit; a page reload immediately after an
   unsaved edit is **not** a guaranteed save.
6. Stop, release keys and let effect tails decay. No prototype HOME-panic/ARP-start
   remappings: these are Felucca's normal controls. Read its [manual](https://github.com/hugelton/Felucca/wiki/Home).

Portrait uses upstream's tall responsive panel. Desktop/mobile screenshots and
verification details: [build status](docs/BUILD_STATUS.md).

## Roots & credits

- Active instrument: `felucca/`, ancestry-preserving import of **v1.8.1**. Upstream
  v1.8.2 removed browser support; it is intentionally not this baseline.
- Exact pins, license inventory and small upstream delta: [provenance](docs/UPSTREAM.md).
- Browser flash key `bgirl-felucca-v1-flash` isolates this edition from stock
  Felucca and the retired prototype. B6S1 projects; no legacy project/device/prototype migration.
- Prototype source, original speech, vocoder and tests remain reachable at
  [`4cc1e11`](https://github.com/track-forge/bgirl-fm1/tree/4cc1e11e50ffb1d2a06a50547780b9e828a8b15f).
  [Prototype build evidence](docs/PROTOTYPE_BUILD_STATUS.md) and
  [voice findings](docs/VOICE_SPIKE.md) are historical, not shipping features.
- GPL-3.0-only combined derivative: [LICENSE](LICENSE), upstream
  [credits](felucca/CREDITS.md), [licensing](felucca/LICENSING.md) and
  [component texts](felucca/LICENSES). Engines retain MIT; BSP retains MPL-2.0;
  fonts and CC0/other assets retain their notices. `LICENSE.upstream` is the old
  prototype's MPL notice, **not** the license of this combined application.
- The chrome wordmark has separate [provenance and use terms](assets/branding/README.md).
  It is not covered by the repository GPL license; commercial brand use requires
  separate review/licensing under the originating Qwen Image 2.1 workflow terms.
- Vocoder sound approval/target validation, [silhouette dance page #2](https://github.com/track-forge/bgirl-fm1/issues/2),
  device identity/storage review and physical MIDI/clock/performance testing remain follow-ups.
  The [Arp Dance implementation plan](docs/ARP_DANCE_IMPLEMENTATION_PLAN.md) scopes
  one twelve-pose move and CRISP/GHOST rendering on an arp-owned page; implemented
  with browser/host evidence above, device validation still deferred.

## GitHub Pages preview

The root `host.yml` workflow builds the browser instrument and runs host plus
Chromium AudioWorklet checks on pushes and PRs. After a successful **main** build,
it uploads only `felucca/build/emu` and deploys via GitHub Pages. PRs and other
branches never deploy. Manual Actions runs also deploy only when run on main.
No hardware firmware, installer or release is published.

One-time repository setup: **Settings → Pages → Build and deployment → Source:
GitHub Actions**. The `github-pages` environment must allow main deployments.
Expected URL (unless a custom domain is configured):
https://track-forge.github.io/bgirl-fm1/ . The deployment job reports the actual
URL. HTTPS is required for AudioWorklet outside localhost. No token secret needed;
only the deploy job receives `pages:write` / `id-token:write`.

CI tests the `/bgirl-fm1/` prefix so WASM, worklet, font and listening-file paths
remain project-site-relative. `build.json` records the published commit and source
URL, and `LICENSE` accompanies the build. Check that revision when reporting bugs.
The existing local browser autosave is origin-specific; old saved work on the same
origin remains unchanged after a deployment. Explicitly load a demo to adopt new
demo defaults.

This workflow is a preview deployment, not hardware-performance proof. Imported
upstream workflows under `felucca/.github` remain inactive; do not enable their
release or installer destinations.

## CREW HOME

MENU → DISPLAY → HOME → **CREW** shows only the selected track's dancer. New
settings default to CREW; older saved settings switch to CREW once on upgrade.
Any HOME view you choose afterward stays saved. ALGORITHM
selects T1–T6 and swaps the dancer/move and activity source. Engine knobs, HOME →
MIXER → CLOCK, GLO banks and ARP DANCE are unchanged. Sustained notes keep moving;
one-shots get bounded activity, release settles, mute parks. This is musical
activity, not a sound-level meter. CREW loops play forward then backward without
repeating endpoints; T1/T6 windmill is reframed larger and T4 worm uses seconds1–4.

[Implementation plan](docs/CREW_HOME_IMPLEMENTATION_PLAN.md) ·
[Activity contract](docs/CREW_ACTIVITY_CONTRACT.md) ·
[Asset provenance / offline review](assets/crew/README.md) ·
[Verification and demo](docs/CREW_HOME_VERIFICATION.md) ·
[Animation refinement](docs/CREW_MOTION_REFINEMENT.md).
Browser/host evidence only; human art approval and physical-device fit remain
separate. No project format, demo arrangement, engine/BSP pins or voice budget change.

Browser-shell STUDIO review: [desktop/mobile comparisons, input/accessibility evidence and local recipe](docs/ui/BROWSER_SHELL_VERIFICATION.md). This is browser/host evidence, not physical-device readiness.

## BLOCK PARTY HOME

Choose **MENU → DISPLAY → HOME → BLOCK PARTY** for a procedural crown,
record grooves and skyline. The choice survives reload; CREW and ARP DANCE
remain separate views. Normal and LARGE retain the engine knobs and track
selection.

The scene follows four-quarter bars and four-bar phrases, not SONG rows or
repeats. STOP, the end of a SONG and external clock loss freeze it. Starting
from the top or replacing the project resets the scene; external MIDI Continue
resumes the frozen phase if transport resumes. A count-in does not advance
the scene before playback starts. ANIM IDLE does not animate it while stopped.

## SUBWAY HOME

Choose **MENU → DISPLAY → HOME → SUBWAY**. Play to travel from street level
past scrolling storefronts and stoops, down to a tiled platform with passing
train cars, then back up to street level. Near lamps and posts pass faster
than the facades and skyline. The existing SUBWAY HOME selection stays saved.
The scene uses 240×220 LCD pixels in both NORMAL and LARGE. The remaining
20 rows show transport, the selected track, its current 16-step bank and
the in-bank playhead. The sign shows the route direction and destination.

Turn **K1** left to slow scenery or right to speed it up:
**1/4** (half speed), **1/8** (default), **1/16** (double speed).
Additional detents at an endpoint do nothing. K2–K4 do not edit the
sound here; use the ordinary sound pages to edit it. The small
`SPEED` panel hides one second after the last effective change and
clears immediately when leaving the scene, including for menus and layers.
The choice lasts for the current session, not in settings or projects.

The camera travels only as the sequencer advances. Stop and clock loss hold
the view; Continue, a fresh Start, and returning from another page resume
from that view without jumping or catching up. Beat, DROP and section cues
still follow the music at every scenery rate.

The browser chooses a visual seed at emulator boot. The seed survives menu
and project changes within that session and does not affect the music. The
seed determines landmark variants and placement. The art is original; no
assets are downloaded by the renderer.
