// SPDX-License-Identifier: GPL-3.0-only
// Run against an independently installed svg-to-cyberart checkout.
import assert from 'node:assert/strict';
import {execFileSync} from 'node:child_process';
import {mkdir, readFile, writeFile} from 'node:fs/promises';
import {createRequire} from 'node:module';
import {basename, resolve} from 'node:path';

const [checkout, output, ...sources] = process.argv.slice(2);
assert(checkout && output && sources.length,
  'Usage: node tools/prove_subway_cart.mjs BRIDGE OUT SVG...');
const bridge = resolve(checkout);
assert.equal(execFileSync('git', ['-C', bridge, 'rev-parse', 'HEAD'], {encoding: 'utf8'}).trim(),
  'b7d72c66abf8462ad274216e5d629898406dfecb');
const require = createRequire(resolve(bridge, 'package.json'));
const {chromium} = require('playwright');
const {createServer} = await import(require.resolve('vite'));
const server = await createServer({root: bridge, cacheDir: resolve(output, 'vite-cache'),
  server: {host: '127.0.0.1', port: 0}});
await mkdir(output, {recursive: true});
await server.listen();
let browser;
try {
  browser = await chromium.launch({executablePath: process.env.CHROMIUM_PATH});
  const page = await browser.newPage({viewport: {width: 640, height: 480}});
  const url = new URL('consumer', server.resolvedUrls.local[0]).href;
  await page.route(url, route => route.fulfill({
    contentType: 'text/html',
    body: '<body style="margin:0"><div id="art" style="position:relative;width:640px;height:480px"></div></body>',
  }));
  for (const file of sources) {
    await page.goto(url);
    const svg = await readFile(file, 'utf8');
    const cart = await page.evaluate(async source => {
      const {convertSvg} = await import('/lib.js');
      return JSON.stringify(convertSvg(source));
    }, svg);
    await page.evaluate(async serialized => {
      const {readCart, createCart} = await import('/lib.js');
      const {createRuntime} = await import('/node_modules/@cyberart-io/engine/dist/index.js');
      const runtime = createRuntime({container: document.querySelector('#art')});
      await runtime.mount(await createCart(readCart(serialized))).start();
      window.dispose = () => runtime.destroy();
    }, cart);
    await page.waitForFunction(() => {
      const canvas = document.querySelector('#art canvas');
      if (!canvas) return false;
      const data = canvas.getContext('2d').getImageData(0, 0, canvas.width, canvas.height).data;
      const first = data.slice(0, 4);
      return data.some((value, i) => value !== first[i % 4]);
    });
    const pixels = await page.evaluate(async source => {
      const actual = document.querySelector('#art canvas');
      const doc = new DOMParser().parseFromString(source, 'image/svg+xml').documentElement;
      const [, , w, h] = doc.getAttribute('viewBox').split(/[, ]+/).map(Number);
      const scale = 1024 / Math.max(w, h);
      doc.setAttribute('width', Math.max(1, Math.round(w * scale)));
      doc.setAttribute('height', Math.max(1, Math.round(h * scale)));
      const svgUrl = URL.createObjectURL(new Blob([new XMLSerializer().serializeToString(doc)],
        {type: 'image/svg+xml'}));
      const reference = new Image();
      try {
        reference.src = svgUrl;
        await reference.decode();
      } finally {
        URL.revokeObjectURL(svgUrl);
      }
      const canvas = document.createElement('canvas');
      const width = canvas.width = actual.width;
      const height = canvas.height = actual.height;
      const fit = Math.min(width / w, height / h);
      const ctx = canvas.getContext('2d');
      ctx.drawImage(reference, (width - w * fit) / 2, (height - h * fit) / 2, w * fit, h * fit);
      const expected = ctx.getImageData(0, 0, width, height).data;
      const rendered = actual.getContext('2d').getImageData(0, 0, width, height).data;
      let compared = 0, changed = 0, totalError = 0;
      for (let i = 0; i < expected.length; i += 4) {
        if (expected[i + 3] !== 255) continue;
        compared++;
        const error = Math.max(...[0, 1, 2].map(channel => Math.abs(expected[i + channel] - rendered[i + channel])));
        changed += error > 4;
        totalError += error;
      }
      return {compared, changed, meanError: totalError / compared};

    }, svg);
    console.log(JSON.stringify(pixels));
    assert(pixels.compared && pixels.meanError < 20,
      'Engine pixels substantially differ from independently decoded source');
    const name = basename(file, '.svg');
    await page.locator('#art canvas').screenshot({path: resolve(output, name + '.png')});
    await writeFile(resolve(output, name + '.cart.json'), cart + '\n');
    await page.evaluate(() => window.dispose());
    assert.equal(await page.locator('#art canvas').count(), 0);
    console.log('Mounted and rendered ' + name);
  }
} finally {
  await browser?.close();
  await server.close();
}
