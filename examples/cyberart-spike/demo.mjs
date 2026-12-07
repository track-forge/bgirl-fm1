// SPDX-License-Identifier: GPL-3.0-only
import { validateRecipe } from '../../lib/cyberart-fm1-adapter/recipe.mjs';
import { paint } from '../../lib/cyberart-fm1-adapter/canvas.mjs';
import { validSnapshot } from './snapshot.mjs';

const params = new URLSearchParams(location.search);
const seed = Number(params.get('seed') ?? 102) >>> 0;
const timing = params.has('measure') ? [] : null;
const container = document.querySelector('#scene');
const status = document.querySelector('#status');
const frame = document.querySelector('iframe');
const recipe = validateRecipe(await fetch('./street.json').then(response => response.json()));
// An optional, separately obtained local copy of the pinned engine. Canvas fallback
// is explicit and does not pretend to be a CyberArt runtime.
const createRuntime = await (async () => {
  if (!params.has('engine')) return null;
  try {
    return (await import('../../.powderline/cyberart-engine/package/dist/index.js')).createRuntime;
  } catch (error) {
    status.textContent = 'Local engine unavailable. Remove ?engine to use Canvas.';
    throw error;
  }
})();
let epoch = 0, sequence = 0, phase = 0, drop = false;
let dispose, mailbox, paints = 0;

function draw(context, displayPhase, displayDrop) {
  paint(context, recipe, seed, displayPhase, displayDrop);
  paints++;
  container.dataset.paints = paints;
  container.dataset.renderedPhase = displayPhase;
}

function recordTiming(ms) {
  if (timing.length === 120) return;
  timing.push(ms);
  if (timing.length !== 120) return;
  timing.sort((left, right) => left - right);
  container.dataset.timing = JSON.stringify({
    n: timing.length, p50: timing[60], p95: timing[114], p99: timing[118], max: timing[119],
  });
}

function mount() {
  dispose?.();
  if (createRuntime) {
    const runtime = createRuntime({ container, seed, captureKeyboard: false,
      onFrameTiming: timing ? sample => recordTiming(sample.totalMs) : undefined,
    });
    mailbox = runtime.hostChannel;
    runtime.onError = error => { status.textContent = String(error); };
    try {
      const handle = runtime.mount({
        metadata: { id: 'street-signal', name: 'Street Signal', frameRate: 30 },
        getDefaultState: () => ({ phase, drop }),
        update: (_r, _f, _p, _d, state, _k, _pointer, _game, _timing, _features, channel) => {
          for (const event of channel.consume()) {
            if (event.type === 'bgirl.street.sample') return event.payload;
          }
          return state;
        },
        render: (_r, _f, _p, _d, state, context) => draw(context, state.phase, state.drop),
      });
      handle.start().catch(error => { status.textContent = String(error); });
    } catch (error) {
      runtime.destroy();
      throw error;
    }
    dispose = () => { mailbox = undefined; runtime.destroy(); };
  } else {
    const canvas = document.createElement('canvas');
    canvas.width = 768;
    canvas.height = 432;
    container.append(canvas);
    const context = canvas.getContext('2d');
    let frameId;
    function animation() {
      const start = timing ? performance.now() : 0;
      draw(context, phase, drop);
      if (timing) recordTiming(performance.now() - start);
      frameId = requestAnimationFrame(animation);
    }
    animation();
    dispose = () => cancelAnimationFrame(frameId);
  }
}

function reconnect() {
  epoch++;
  sequence = 0;
  status.textContent = 'Waiting for BGIRL';
  frame.src = `../../felucca/build/emu/?street-spike=${epoch}`;
}

function receive(event) {
  if (event.origin !== location.origin || event.source !== frame.contentWindow ||
      !validSnapshot(event.data, epoch, sequence)) return;
  const sample = event.data;
  ({ sequence, phase, drop } = sample);
  if (mailbox) {
    // Absolute state replaces older undrawn state rather than queueing history.
    mailbox.clearInbound();
    mailbox.dispatch({ type: 'bgirl.street.sample', payload: { phase, drop } });
  }
  container.dataset.sample = JSON.stringify(sample);
  status.textContent = `${createRuntime ? 'CyberArt' : 'Canvas'} · ${sample.playing ? 'PLAY' : 'STOP'} · ` +
    `${sample.bpm ?? 'external'} BPM · section ${sample.section === null ? '—' : sample.section + 1}${drop ? ' · DROP' : ''}`;
}

function destroy() {
  dispose?.();
  dispose = undefined;
  container.replaceChildren();
  window.removeEventListener('message', receive);
}

document.querySelector('#mount').onclick = () => {
  destroy();
  mount();
  window.addEventListener('message', receive);
};
document.querySelector('#destroy').onclick = destroy;
document.querySelector('#reconnect').onclick = reconnect;
window.addEventListener('pagehide', destroy, { once: true });
document.querySelector('#mount').click();
reconnect();
