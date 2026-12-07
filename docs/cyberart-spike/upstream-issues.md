# Upstream gap register: CyberArt 0.0.12

Investigation only. No issue, comment, PR, or message submitted to CyberArt.
The published npm metadata names [cyberart-io/cyberart.io/issues](https://github.com/cyberart-io/cyberart.io/issues);
the repo API was 404, including the coordinator's authenticated check. The public
[WIP docs index](https://dgadsuq3fvhh4.cloudfront.net/docs/agent/index.json) responds 200
but does not establish a tracker route. The notebook references a Linear trial,
not a verified intake endpoint. Candidates are compared to shipped docs and the
available backlog, not deduplicated against inaccessible trackers. Confirm with the
maintainer before filing. No reproduced engine defect is asserted below.

## CA-1: declare an enforceable portable target and complexity budget

**Classification:** capability/profile proposal, P1 for constrained targets, prospective
owners CyberArt authoring/manifest and one constrained-target maintainer.

**Pinned source/repro:** npm `@cyberart-io/engine@0.0.12`,
`docs/capability-manifest.md`, `dist/index.js`. With the local copy installed per
[architecture](architecture.md), paste into the local demo browser console:

```js
const {defineCapabilityManifest, validateCapabilityManifest} =
  await import('/.powderline/cyberart-engine/package/dist/index.js');
const manifest = {
  id: 'street.signal', runtime: {minContractVersion: 1, features: ['line-recipe-v1']},
  phases: [], managers: [], assets: {kinds: [], declarations: []},
  acceptedEvents: [], emittedEvents: [], permissions: {emit: [], subscribe: []}, integrations: [],
};
const defined = defineCapabilityManifest(manifest);
validateCapabilityManifest(defined.manifest, {
  contractVersion: 1, features: ['line-recipe-v1'], integrations: [],
});
defineCapabilityManifest({...manifest, geometryBudget: {segments: 32}});
```

**Actual:** matching feature tag validates without examining geometry; the second
definition reports `unknown-field` at `geometryBudget`. Correct for the current
schema. **Desired:** a versioned profile reference with typed, enforceable numbers
and validation of the actual recipe, not just an artist claim; known named target
capabilities, unsupported op diagnostics, explicit fallback, separate source/package
hashes. **Impact:** constrained-device artists and other firmware authors cannot
treat a matching feature string as portable proof. **Workaround:** BGIRL's
independent fixed schema and exporter. **Acceptance:** under a versioned profile,
the validated recipe reports exact role/segment/asset requirements, refuses a 33rd
segment and unsupported gradients/modules before execution, and keeps existing
browser-only manifests compatible. No general-JS conversion requirement.

## CA-2: normalized recipe authoring/export round trip

**Classification:** authoring/interchange proposal, P2 after CA-1, prospective owners
CyberArt authoring and a target exporter maintainer. Distinct from CA-1: the profile
specifies what is allowed; this is how an artist makes and exports it.

**Pinned source/repro:** 0.0.12 `docs/normalized-geometry.md`,
`docs/presentation-adapter.md`, `AnimationCart.render` in `dist/index.d.ts`.
Mount this spike's cart and inspect its render callback; it receives a
`CanvasRenderingContext2D`. Run `node examples/cyberart-spike/export.mjs --check`
to reproduce the separate native table export. **Actual:** normalized geometry
helps map regions and points, but does not serialize a cart's imperative draw
calls or emit a portable data recipe; the native export here uses the original
JSON data, not the JS cart. **Desired:** a documented asset-free authoring path
that edits a small portable recipe, auditions it without platform calls, and exports
canonical data plus provenance; compiler inputs remain target-owned.
**Impact:** creative coders otherwise maintain two source scenes or discover
incompatibility late. **Workaround:** author bounded JSON independent of the
engine, mount just the artist's cart locally, generate C from the same recipe.
**Acceptance:** one checked-in neutral recipe and exact seed/tape audition in a
browser and independent target validator; compatible round trip preserves bytes
or documented canonical form; executable-only art gets a helpful unsupported
result. No automatic export of arbitrary legacy art.

## Already supplied, partial, or BGIRL-owned

| Historical request / ownership | Current disposition |
| --- | --- |
| Lifecycle and multi-cart coordination | `createRuntime`, cart pause/resume/destroy, `runtime-group.md`, presentation lifecycle exist. This spike exercises actual local mount, start, destroy and remount; it does not independently certify multi-cart scheduling or all failure cleanup. |
| Determinism and test harness | `deterministic-mode.md` (injectable/virtual clock, step/advance, scripted inputs, seed/RNG), `browser-harness.md`, `headless-harness.md`, `replay-inspector.md`. Do not refile these as missing. Transferable native phase is a separate problem. |
| Versioned snapshots/migration | `snapshots.md`: schema v2, migration registry, cart state, assets/modules/provenance, host-owned persistence. A recipe-only target needs its own bounded semantics, not snapshot format copying. |
| Events/router controls | `events.md`: thin mailbox and typed envelope/router with ordering, permissions, hop/storm controls. This single-source cart uses a one-sample mailbox; no request for a second router. |
| Manifest / asset resolution | `capability-manifest.md`, `asset-resolver.md` document requirements/resolver/preloader/fallback. CA-1 is quantitative target enforcement. |
| Registered modules and isolation | `executable-modules.md` documents versioned references, limits and capabilities; this is not hard isolation or a way to run arbitrary JS on constrained firmware. No module is needed by the spike. |
| Presentation adapter | `presentation-adapter.md` documents versioned host-model-driven mounting, intended lifecycle, and events. Historical Adventure Kit proof does not need to be re-extracted for this spike. |
| Searchable primitive catalog / CLI packaging | Related to CA-2 but broader. Shipped `Random`, `applyCueEasing`, geometry and runtime timing are verified APIs; no stable noise export or module license was established. CLI/dashboard status and private backlog dedup remain unverified. |
| Internal BPM, section/DROP, USB handoff | BGIRL/#92 owns absolute authoritative musical telemetry, reconnect semantics and physical test. Not an engine bug. The full art journey is BGIRL/#101. |
| Redistribution/provenance | Human rights/packaging review against the pinned license; not an implementation bug. Do not propose distributing a generic host based on this spike. |

## #106: bounded perspective primitive

The static V1 ±scroll line recipe does not carry depth or a clipped camera
segment. The standalone adapter now offers one integer camera primitive with
native/JS parity, not a V2 scene format. If other carts need native perspective,
consider documenting this primitive boundary (inclusive depth limits, rounding,
and caller-owned draw order) before proposing a new recipe encoding.

No verifiable Tono repository, version or license was identified in the
available checkout or pinned Cyberart distribution. No Tono code or art was
used. The BGIRL station, train and stairs use original lines, simple perspective
scaling, depth recycling and separate camera/carriage travel.
