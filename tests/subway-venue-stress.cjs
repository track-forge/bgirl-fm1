// SPDX-License-Identifier: GPL-3.0-only
// Real panel/AudioWorklet stress; invoked by BGIRL_SUBWAY_STRESS=1.
const assert = require('node:assert/strict');
const fs = require('node:fs');

module.exports = async ({page,info,tap,turn,display,out,seed}) => {
  const pause = ms => page.waitForTimeout(ms);
  const route = a => a[30]/131072;
  const phase = a => (a[26]&0x3fffff)/65536;
  const epoch = a => a[26]>>>25;
  const wait = async (label, accept, ms=5000) => {
    const deadline = Date.now()+ms;
    let a;
    do {
      a = await info();
      if (accept(a)) return a;
      await pause(25);
    } while (Date.now()<deadline);
    assert.fail(label+': '+JSON.stringify(a));
  };
  const large = Number(process.env.BGIRL_SUBWAY_STRESS_LARGE || 0);
  if (large) await display(2,1);
  assert.equal((await info())[10],large);
  const mark = () => page.evaluate(() => window.lcdRecording.length-1);
  const events = {};
  const event = async (label, action) => {
    const before = await mark();
    await action();
    const after = await mark();
    assert.ok(after > before,label+' produced no LCD paint');
    events[label] = {before,after};
    console.log(label,events[label]);
  };

  await page.evaluate(() => { window.lcdRecording = []; });
  await tap('PLAY / STOP');
  await wait('west approach',a=>a[30]/131072>=46,100000);
  await event('visual-wrap',async () => {
    await wait('fold to next lap',a=>route(a)<.15);
  });
  await wait('entry completed',a=>route(a)>=2);
  await event('k1-slow-playing',async () => {
    await turn('KNOB 1',-1);
    await wait('slow',a=>a[31]===0);
  });
  await wait('before musical wrap',a=>phase(a)>63.8,35000);
  await event('music-wrap',async () => {
    await wait('music wrapped in warehouse',a=>phase(a)<.08 && route(a)>6 && route(a)<12);
  });
  let stopped;
  await event('terminal-stop',async () => {
    const running = await info();
    assert.equal(running[6],1);
    await tap('PLAY / STOP',30);
    stopped = await wait('terminal STOP',a=>!a[6]);
    assert.ok(route(stopped)>route(running),'STOP must include forward motion after the last running snapshot');
    await pause(1100);
    assert.equal(route(await info()),route(stopped));
  });
  await event('k1-fast-stopped',async () => {
    await turn('KNOB 1',2);
    const fast = await wait('fast',a=>a[31]===2);
    assert.equal(route(fast),route(stopped));
  });
  await event('resume',async () => {
    await tap('PLAY / STOP',30);
    await wait('resume movement',a=>a[6] && route(a)>route(stopped));
  });
  await event('hidden-reentry',async () => {
    await tap('ENV');
    const hidden = await info();
    await pause(1500);
    const held = await info();
    assert.equal(held[27],hidden[27],'hidden view must not draw SUBWAY');
    assert.equal(route(held),route(hidden));
    await tap('HOME',30);
    const back = await info();
    assert.ok(phase(back)-phase(hidden)>.75,'music must advance significantly while hidden');
    assert.ok(route(back)-route(hidden)<2*(phase(back)-phase(hidden)-.60),
      'hidden movement must not be integrated on reentry');
  });
  await event('forced-repaint',async () => {
    await tap('PLAY / STOP',30);
    await wait('stopped for force',a=>!a[6]);
    await pause(1100);
    const held = await info();
    await tap('ENV');
    await page.setViewportSize({width:390,height:844});
    await tap('HOME',30);
    const back = await info();
    assert.equal(route(back),route(held));
    assert.ok(back[27]>held[27]);
  });
  await page.setViewportSize({width:1300,height:1000});
  await turn('KNOB 1',-1);

  // Use the real HOME > MIXER > CLOCK path; no observer or raster state injection.
  await tap('HOME'); await tap('HOME');
  await turn('KNOB 3',1);
  await tap('ENV'); await tap('HOME');
  const midi = status => page.evaluate(status => testNode.port.postMessage({type:'midi',data:[status,0,0]}),status);
  const pulses = () => page.evaluate(async () => {
    for (let n=0;n<24;n++) {
      testNode.port.postMessage({type:'midi',data:[0xf8,0,0]});
      await new Promise(resolve=>setTimeout(resolve,20));
    }
  });
  await midi(0xfa);
  await wait('USB START',a=>a[6] && phase(a)===0);
  await pulses();
  let lost;
  await event('usb-loss',async () => {
    lost = await wait('USB loss stops transport',a=>!a[6]);
    assert.ok(phase(lost)>0);
    await pause(1300);
    assert.equal(route(await info()),route(lost));
  });
  await event('usb-continue',async () => {
    await midi(0xfb);
    const continued = await wait('USB CONTINUE',a=>a[6]);
    assert.equal(phase(continued),phase(lost));
    await pulses();
    await wait('USB CONTINUE moves',a=>route(a)>route(lost));
  });
  // Let the final MIDI tick settle, but restart before the clock-loss timeout.
  // This isolates the epoch change from legitimate old-epoch terminal movement.
  await pause(130);
  await event('epoch-start',async () => {
    const before = await mark();
    const old = await info();
    assert.ok(old[6] && phase(old)>0);
    await midi(0xfa);
    const reset = await wait('USB START changed epoch',a=>a[6] && epoch(a)!==epoch(old));
    assert.equal(phase(reset),0);
    assert.equal(route(reset),route(old),'epoch must rebase without walking the reset delta');
    // crew-info can observe the worker before its next frame message
    // delivers the LCD. Bracket the epoch with a real matching paint, not an
    // immediate recording-length snapshot or a synthetic frame. Keep this well
    // inside the USB loss interval: phase/route must still be the reset values.
    await page.waitForFunction(({before,word,position}) => {
      const frames = window.lcdRecording;
      const f = frames.at(-1);
      return frames.length-1 > before && f.word >>> 25 === word >>> 25 &&
        f.phase === 0 && f.route === position;
    }, {before,word:reset[26],position:route(reset)}, {timeout:750});
  });
  // Advance through the receding east portal using external pulses. Keep those
  // paints too; the raster oracle checks continuously through visible clipping.
  await page.evaluate(async () => {
    // Batch ticks at the same rate as a short burst from a USB sender.
    for(let n=0;n<1200;n++) {
      testNode.port.postMessage({type:'midi',data:[0xf8,0,0]});
      await new Promise(resolve=>setTimeout(resolve,7));
    }
  });
  const end = await info();
  assert.ok(route(end)>17.65,'stress trace must outlast east clipping: '+route(end));

  const n = await page.evaluate(() => {
    window.lcdReceipt = window.lcdRecording;
    window.lcdRecording = null;
    return window.lcdReceipt.length;
  });
  const frames = [];
  for(let i=0;i<n;i+=40) {
    for(const {png,full,...row} of await page.evaluate(i=>window.lcdReceipt.slice(i,i+40),i)) {
      row.frame = String(frames.length).padStart(4,'0')+'.png';
      fs.writeFileSync(out+'/'+row.frame,Buffer.from(png,'base64'));
      fs.writeFileSync(out+'/full-'+row.frame,Buffer.from(full,'base64'));
      frames.push(row);
    }
  }
  fs.writeFileSync(out+'/receipt.json',JSON.stringify({seed,large,height:frames[0].h,frames,events}));
  console.log('Chromium warehouse stress state PASS', {large,seed,n,route:route(end)});
};
