# Brooklyn cutaway kit (#126)

Original offline procedural concept and hand-authored extraction by the BGIRL
project (LineRipper); GPL-3.0-only. No external art or generation service.
`concept.py` uses no RNG; camera parameters are literal in its frame table.
Entry, midpoint and departure at 240 px width were inspected before firmware
work; ascent reverses the sequence. See `inspection.txt`. The concept is
composition reference, not an LCD bitmap or evidence from the renderer.

The extracted contours are the repeatable staggered tile joints and reflected
landing returns/posts. Broad masonry, slab and foundation are native clipped
fills rather than thousands of traced pixels. The stair profile and diagonal
rail share the route sockets; each replay is a placement of the same kit.
The catalog verifies provenance but does not assign these structural pieces
to poster mounts.

From the repository root, using the pinned bridge and dependencies in
`docs/ui/SUBWAY_ART_RUNBOOK.md`:

    python3 assets/subway/cutaway/concept.py
    python3 tools/trace_subway.py assets/subway/pieces.json
    CHROMIUM_PATH=/path/to/chrome node tools/prove_subway_cart.mjs BRIDGE OUT assets/subway/cutaway_{tile,post}.svg
    cp OUT/cutaway_*.cart.json assets/subway/
    tools/subway_art.sh
    tools/subway_art.sh --check

For intentional source edits update the changed catalog SHA256 entries after
recipe generation; the existing check rejects stale source or recipe hashes.
