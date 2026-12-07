// SPDX-License-Identifier: GPL-3.0-only
const { chromium } = require(process.env.PLAYWRIGHT_MODULE || 'playwright');
const assert = require('node:assert/strict');
const fs = require('node:fs');

(async () => {
  const out = process.env.SPIKE_OUTPUT || 'local/cyberart-spike/browser';
  const url = process.env.SPIKE_URL || 'http://127.0.0.1:18902/examples/cyberart-spike/';
  fs.mkdirSync(out, { recursive: true });
  const browser = await chromium.launch({
    headless: true, args: ['--no-sandbox'], executablePath: process.env.CHROMIUM_PATH,
  });
  try {
    const page = await browser.newPage({ viewport: { width: 1300, height: 860 } });
    const errors = [];
    page.on('pageerror', error => errors.push(error.message));
    const iframe = page.frameLocator('iframe');
    const sample = () => page.locator('#scene').evaluate(node => JSON.parse(node.dataset.sample || 'null'));
    const canvas = page.locator('#scene canvas[data-cyberart-canvas]');
    const image = () => canvas.evaluate(c => c.toDataURL());
    const awaitSample = (predicate, value) => page.waitForFunction(predicate, value);
    const tap = name => iframe.getByRole('button', { name, exact: true }).click({ delay: 100 });
    const turn = (name, key = 'ArrowUp') => iframe.getByRole('slider', { name, exact: true }).press(key);
    async function boot() {
      await iframe.locator('#go').click();
      await awaitSample(() => document.querySelector('#status').textContent.startsWith('CyberArt · STOP'));
      await page.waitForTimeout(1300);
    }
    async function waitPaint(count) {
      await awaitSample(count => +document.querySelector('#scene').dataset.paints > count, count);
    }
    const paints = () => page.locator('#scene').evaluate(node => +node.dataset.paints);
    const post = (fields) => iframe.locator('body').evaluate((_, fields) => {
      parent.postMessage({ version: 1, epoch: 1, playing: true, bpm: 120,
        section: null, drop: false, ...fields }, location.origin);
    }, fields);
    async function replay(seed, save = false) {
      await page.goto(url + '?engine&seed=' + seed);
      await canvas.waitFor();
      const frames = [];
      for (let i = 0; i < 8; i++) {
        const n = await paints();
        await post({ sequence: i + 1, phase: i * 1024 });
        await awaitSample(sequence => JSON.parse(document.querySelector('#scene').dataset.sample || 'null')?.sequence === sequence, i + 1);
        await waitPaint(n);
        await awaitSample(phase => +document.querySelector("#scene").dataset.renderedPhase === phase, i * 1024);
        const data = await image();
        if (save) fs.writeFileSync(`${out}/replay-${i}.png`, Buffer.from(data.split(',')[1], 'base64'));
        frames.push(data);
      }
      await post({ sequence: 7, phase: 1 });
      await post({ sequence: 99, phase: 1, epoch: 0 });
      await post({ sequence: 99, phase: -1 });
      await page.waitForTimeout(90);
      assert.equal((await sample()).sequence, 8);
      assert.equal(await image(), frames[7]);
      assert.equal(new Set(frames).size, 8);
      return frames;
    }
    const reference = await replay(102, true);
    assert.deepEqual(await replay(102), reference);
    assert.notEqual((await replay(2048))[0], reference[0]);

    await page.goto(url + '?engine');
    await boot();
    const bpm = (await sample()).bpm;
    await turn('SELECT');
    await awaitSample(bpm => JSON.parse(document.querySelector('#scene').dataset.sample).bpm !== bpm, bpm);
    const changedBpm = (await sample()).bpm;
    await tap('PLAY / STOP');
    await awaitSample(() => JSON.parse(document.querySelector('#scene').dataset.sample).playing);
    const start = await sample();
    const first = await image();
    await awaitSample(phase => JSON.parse(document.querySelector('#scene').dataset.sample).phase > phase + 2048, start.phase);
    assert.notEqual(await image(), first);
    await page.screenshot({ path: out + '/live.png' });
    await tap('PLAY / STOP');
    await awaitSample(() => !JSON.parse(document.querySelector('#scene').dataset.sample).playing);
    await waitPaint(await paints());
    const stopped = await image();
    await page.waitForTimeout(200);
    assert.equal(await image(), stopped);
    await tap('PLAY / STOP');
    await awaitSample(() => JSON.parse(document.querySelector('#scene').dataset.sample).playing);
    assert((await sample()).phase < 10000);
    await tap('PLAY / STOP');
    await awaitSample(() => !JSON.parse(document.querySelector('#scene').dataset.sample).playing);

    page.once('dialog', dialog => dialog.accept());
    await iframe.locator('#song-file').setInputFiles('examples/rock-the-block.bgirl.json');
    await iframe.locator('#song-status').filter({ hasText: /Imported, stopped/ }).waitFor();
    await tap('GLO');
    await tap('PLAY / STOP');
    const section = (row, drop) => awaitSample(([row, drop]) => {
      const s = JSON.parse(document.querySelector('#scene').dataset.sample);
      return s.playing && s.section === row && s.drop === drop;
    }, [row, drop]);
    await section(0, false);
    await turn('KNOB 1');
    await section(1, false);
    await turn('KNOB 4');
    await section(1, true);
    await section(1, false);
    await tap('PLAY / STOP');
    await awaitSample(() => !JSON.parse(document.querySelector('#scene').dataset.sample).playing);

    await page.locator('#destroy').click();
    const count = await paints(), last = await sample();
    await page.waitForTimeout(200);
    assert.equal(await canvas.count(), 0);
    assert.equal(await paints(), count);
    assert.deepEqual(await sample(), last);
    await page.locator('#mount').click();
    await waitPaint(count);
    assert.equal(await canvas.count(), 1);
    await awaitSample(seq => JSON.parse(document.querySelector('#scene').dataset.sample).sequence > seq, last.sequence);
    await page.locator('#reconnect').click();
    await boot();
    assert.equal((await sample()).epoch, 2);
    assert.deepEqual(errors, []);
    console.log(JSON.stringify({ chromium: browser.version(), seed: 102, replayFrames: 8,
      bpm, changedBpm, section: '0→1', drop: 'false→true→false',
      startStopRestart: true, rejectedStale: true, destroyRemountReconnect: true }));
  } finally {
    await browser.close();
  }
})().catch(error => { console.error(error); process.exitCode = 1; });
