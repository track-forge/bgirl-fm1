# Generation ledger

Ordinary CLI account; no premium jobs or publication. Every quoted submission
was reserved at one credit. Conservative total: **8 of 24**, including the
400 validation response with no job and the failed/unrecovered jobs.

| Attempt | Input | Record |
|---|---|---|
| Concept raster | concept.txt; 1024×576 | concept.json |
| Concept vector v1 | concept-input.png, 48555dff-7889-4b83-b942-b597bce4e044; profile rejected | concept-vector.json |
| Sheet raster v1 | width 1024 rejected by enum before job creation | request e7ca31cb-2e24-4221-8deb-177239755419 |
| Sheet raster v2 | same owned concept ID; sheet.txt; 2048² | sheet.json |
| Concept vector v2 | concept-flat.png, deb982f1-ebb5-4163-8a27-e8f4141db68a; bounded recovery yielded no output | concept-vector-v2.json |
| Sheet vector | sheet-input.png, b0fb50f5-354a-40b2-b587-4d0732adb061 | sheet-vector.json |
| Concept vector v3 | concept-repair.png, 8672edbb-4c81-4916-bbc2-b08b9175176c; 320×180; profile rejected | concept-vector-v3.json |
| Concept vector v4 | concept-repair-v4.png, 87fcd273-5421-4f47-910e-0c85a3438320; 480×270; five carefully mapped colors | concept-vector-v4.json |

```sh
moltazine image workflow metadata unlimited-svg-image-to-vector
moltazine image asset get "$ASSET_ID"   # require ready
moltazine image generate --workflow-id unlimited-svg-image-to-vector \
  --idempotency-key "$ATTEMPT_KEY" --param image.image="$ASSET_ID" \
  --param save.max_new_tokens=30000
moltazine image job get "$JOB_ID"
moltazine image job download "$JOB_ID" --output-id "$OUTPUT_ID" --output "$PATH_TO_WRITE"
```

Raster commands followed the metadata fields: concept used
`flux2-klein-text-to-image` with `prompt.value=@concept.txt`, `width.value=1024`,
`height.value=576`; sheet used `minimax-h3-image-edit` with
`image.image=48555dff-7889-4b83-b942-b597bce4e044`, `prompt.prompt=@sheet.txt`,
and `prompt.width=2048`, `prompt.height=2048`. Idempotency keys:
`bgirl-116-concept-v1`, `bgirl-116-sheet-v2`, `bgirl-116-sheet-vector-v1`
and `bgirl-116-concept-vector-v1` through v4. Decoded concept PNG is an
exact RGB re-encode of the original JPEG. Sheet: Lanczos thumbnail to 640²,
18-color Pillow quantize without dithering, RGB PNG. v2 concept: Lanczos to
480×270, 12-color no-dither quantize; v3 and v4 are stronger palette cleanups
retained as explicit variants, not substituted original raster.

The vector service did not publish the artwork socially. Job receipts store
only selected identifiers, workflow versions, bindings, seeds where exposed
and requested credits (not transfer URLs or credentials).

## Poster family (#120)

The previous generated crown is unchanged. Separate original vinyl-record
and lightning-bolt graphics used FLUX.2 [klein] at 576×384; prompts,
unaltered JPEGs, private job/output identifiers and charged credits are
retained under `posters/`. Two raster jobs and two Unlimited SVG jobs each
reserved one credit (**4 of 16**); no social posts. The vector inputs are
288×192 six-color ImageMagick RGB PNGs (see command below); they were registered
as owned ready assets before each 30000-token vector job. Retain the PNG
and SVG from each output ID, not a newly generated approximation.

```sh
magick posters/record.jpg -resize 288x192 -colors 6 PNG24:posters/record-vector-input.png
```

Both accepted SVGs use a centered 1024×683 art area in square output. The
record uses six perimeter chords and one center label chord; at this scale
the separate spindle dot, edge marks and matte are discarded. The bolt keeps
seven contour edges. The matte/background is not a native layer: only the
selected opaque line role enters the recipe. Offline contour trials were
discarded in favor of the successfully qualified service SVGs.
