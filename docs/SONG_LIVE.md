# SONG live transitions

The [Rock the Block example](../examples/rock-the-block.bgirl.json) uses the
existing [browser song snapshot v1](SONG_SNAPSHOTS.md), not a second player.

## Play the example

1. Stop playback, import the file with **Import song** and confirm. The bundled
   source is used before any same-letter named slot; import does not write A–D.
2. Open **GLO → SONG** and press **PLAY/STOP**. Leave K1 alone to hear seven
   loops of kick and bass, then all six lanes on bar eight. The full section
   runs for four loops, followed by a two-loop kick/bass/drum outro.
3. Try again: turn **K1 QUEUE** clockwise to select a later row or
   counterclockwise to go back. Further turns move from the queued row, clamped
   to the arranged rows; turn back to **NOW** to cancel. A/– cells and the
   playhead still describe the arrangement, not the queue.
4. **NEXT LOOP: …** takes precedence at the next clock-lane wrap, even
   within a repeated row or on the final row. **AUTO … ROW END** waits out
   the repeats, and **STOP END OF ROW** stops at the end without a queue.
   A change restarts the destination lanes together. PLAY after STOP starts
   again at row 1. STOP, replacement or MIDI clock loss cancels any queue.
5. In the full section (row 2), turn **K4 DROP** clockwise during loop 1.
   **DROP / ARMED / NEXT** starts the strip-back on the next clock-lane wrap
   (loop 2). Turn K4 counterclockwise before that wrap to cancel. During
   **DROP / ACTIVE / BACK**, either turn is ignored: the top lanes return
   at the next wrap (loop 3). A queued row change still happens on time.
6. Stop, **Export song**, and import that download to replay. Neither the runtime queue
   nor DROP is exported. Use `node tools/song-snapshots/song.mjs diff BEFORE AFTER`
   to compare the musical contents.

At 120 BPM, the straight 16-step 1/16 T1 loop is one 4/4 bar (two seconds).
The 32-step T2 bass loop spans two bars, but T1 is the clock, so tops enter on
bar eight (14 seconds after the opening downbeat). If the 32-step pattern were
the clock lane, seven loops would take **14 bars**. A repeat is one loop of the
first non-silent lane, not necessarily a bar. An entirely silent row uses a
4/4 clock made of sixteen 1/16 steps.

DROP suppresses arranged notes, drum hits and step automation on T3–T6
for one loop. It leaves T1–T2, live keys and arpeggios alone and lets
one-shot and effect tails decay. This is not a MIXER mute: saved mutes
stay in place, the lanes keep advancing, and their next naturally eligible
steps play when DROP ends. **DROP / N/A** means the song would stop instead
of entering another loop; a queued destination can make DROP available.
**DROP / ACTIVE / STOP** means the active loop ends at the song's STOP.
External clock advances the same boundaries; STOP or clock loss clears DROP.

## Saved-slot setup and control audit

On the native panel, recreate the dependency `BLOCK A` using the file as a
track/step reference: T1 and T6 drums, T2 bass, T3 synth stab, T4 factory vocal,
T5 FM6 motif. Set T2 LEN to 32, other LENs to 16, DIV to 1/16, swing to zero
and tempo to 120. Save these working patterns to **PROJECT SAVE → A** using
the normal overwrite confirmation. No native JSON import is required.

In stopped **GLO → SONG**, K1 selects the section or **+ ADD**. K3 on + ADD
copies the preceding section (first section starts with A); alternatively the
A3/B3/C4/D4 keys select slots A/B/C/D on the selected lane, adding a row if
needed. K2 selects T1–T6, K3 selects A–D or dash (silent), and K4 sets the
repeat count. Set up:

| Row | T1 | T2 | T3 | T4 | T5 | T6 | Repeats |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 1 | A | A | – | – | – | – | 7 |
| 2 | A | A | A | A | A | A | 4 |
| 3 | A | A | – | – | – | A | 2 |

To delete the selected section or clear the order, use SEQ TOOLS' respective
actions and confirm with OCT+. Save the working arrangement as a project
(e.g. in B so it won't replace source A); load B to recall the order. The
arrangement is an order of lane references, not a copy of A's music. Use
PLAY/STOP or SONG's OCT+ transport action normally. Armed external-clock
playback is not a live queue; wait for it to start before queueing.

SONG takes steps, LEN/DIV, swing, gate, quantize, and playable motion/locks
from the referenced source's corresponding track. It keeps the **current
sounds**: engine-specific motion is omitted when the source and current
engines differ. Stop restores working timing/quantize and recording state.
K2/K3, stopped K4, modified gestures and overlays retain their existing behavior.
