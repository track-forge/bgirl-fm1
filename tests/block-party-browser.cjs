// SPDX-License-Identifier: GPL-3.0-only
// Actual panel, AudioWorklet and unscaled RGB canvas readback.
const { chromium } = require(process.env.PLAYWRIGHT_MODULE || 'playwright');
const assert = require('node:assert/strict');
const fs = require('node:fs');

(async () => {
  const dir = process.env.BGIRL_BLOCK_PARTY_ARTIFACTS || 'tmp/block-party-browser';
  fs.mkdirSync(dir, { recursive: true });
  const browser = await chromium.launch({
    headless: true, args: ['--no-sandbox'], executablePath: process.env.CHROMIUM_PATH
  });
  try {
    const page = await browser.newPage({ viewport: { width: 1300, height: 1000 } });
    const errors = [];
    page.on('pageerror', e => errors.push(e.message));
    await page.addInitScript(() => {
      const AW = AudioWorkletNode;
      window.AudioWorkletNode = class extends AW {
        constructor(...args) { super(...args); window.testNode = this; }
      };
    });
    const screen = page.locator('#screen');
    const boot = async () => {
      await page.locator('#go').click();
      await page.waitForFunction(() => document.querySelector('#start').hidden && window.testNode);
      await page.waitForTimeout(1300);
    };
    const info = () => page.evaluate(() => new Promise(resolve => {
      const receive = e => {
        if (e.data.type !== 'crew-info') return;
        testNode.port.removeEventListener('message', receive);
        resolve(e.data.values);
      };
      testNode.port.addEventListener('message', receive);
      testNode.port.postMessage({ type: 'crew-info' });
    }));
    const tap = async (name, delay = 90) => {
      await page.getByRole('button', { name, exact: true }).click({ delay });
      await page.waitForTimeout(260);
    };
    const turn = async (name, n) => {
      for (let i = 0; i < Math.abs(n); i++) {
        await page.getByRole('slider', { name, exact: true }).press(n > 0 ? 'ArrowUp' : 'ArrowDown');
        await page.waitForTimeout(65);
      }
    };
    const display = async (row, n) => {
      await tap('HOME', 900);
      await turn('PRESETS', row - (await info())[9]);
      await turn('KNOB 1', n);
      await tap('HOME');
    };
    const canvas = () => screen.evaluate(c => c.toDataURL());
    const art = () => screen.evaluate(c => {
      const ctx = c.getContext('2d');
      const data = ctx.getImageData(20, 28, 202, 100).data;
      // Fingerprint only the pink/mint graph ink, ignoring other panel regions.
      let hash = 2166136261, pixels = 0;
      for (let p = 0; p < data.length; p += 4) {
        const [r,g,b] = data.subarray(p,p+3);
        if (!((r > 245 && g >= 125 && g <= 135 && b >= 190 && b <= 205) ||
              (r >= 125 && r <= 140 && g > 245 && b >= 170 && b <= 185))) continue;
        hash = Math.imul(hash ^ p, 16777619);
        pixels++;
      }
      return {hash, pixels};
    });
    const capture = async (name, viewport = false) => {
      fs.writeFileSync(dir + '/' + name + '-canvas.png', Buffer.from((await canvas()).split(',')[1], 'base64'));
      if (viewport) await page.screenshot({ path: dir + '/' + name + '-viewport.png', fullPage: true });
    };

    await page.goto(process.env.BGIRL_URL || 'http://127.0.0.1:8767/play/');
    await boot();
    assert.equal((await info())[0], 3);
    await display(7, 1);
    assert.equal((await info())[0], 4);
    await tap('ENV'); await tap('HOME');
    for (const large of [0, 1]) {
      if (large) await display(2, 1);
      assert.equal((await info())[10], large);
      for (const width of [1300, 390]) {
        await page.setViewportSize({ width, height: width === 390 ? 844 : 1000 });
        const name = (large ? 'large' : 'normal') + '-' + width;
        await turn('ALGORITHM', 1);
        await turn('KNOB 1', 1);
        await tap('PLAY / STOP');
        assert.equal((await info())[6], 1);
        await capture(name + '-running', true);
        const first = await art();
        assert(first.pixels > 100, JSON.stringify(first));
        const states = new Set([first.hash]);
        // Let the real audio transport cross multiple bars/phrases.
        const until = Date.now() + (large || width === 390 ? 2200 : 18000);
        while (Date.now() < until) {
          await page.waitForTimeout(170);
          const {hash} = await art();
          if (!states.has(hash) && states.size < 4) await capture(name + '-state-' + states.size);
          states.add(hash);
        }
        assert(states.size > 1);
        await tap('PLAY / STOP');
        assert.equal((await info())[6], 0);
        const frozen = await art();
        await capture(name + '-frozen', true);
        await page.waitForTimeout(390);
        assert.deepEqual(await art(), frozen);
        assert.equal(await page.evaluate(() => document.documentElement.scrollWidth > innerWidth), false);
      }
    }
    await tap('HOME', 900);
    await capture('covered-menu', true);
    await tap('HOME');
    await capture('returned', true);
    await page.waitForTimeout(2400);
    await page.reload();
    await boot();
    assert.equal((await info())[0], 4);
    assert.deepEqual(errors, []);
    console.log('BLOCK PARTY persisted; graph pixels changed and froze in normal/LARGE at 1300/390px');
  } finally { await browser.close(); }
})().catch(e => { console.error(e); process.exitCode = 1; });
