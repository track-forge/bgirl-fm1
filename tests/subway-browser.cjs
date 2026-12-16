// SPDX-License-Identifier: GPL-3.0-only
// Live AudioWorklet, real panel and unscaled LCD canvas, also used on PR #107.
const {chromium} = require(process.env.PLAYWRIGHT_MODULE || 'playwright');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const seed = Number(process.env.BGIRL_VISUAL_SEED || 0x106);
const out = process.env.BGIRL_SUBWAY_ARTIFACTS || 'local/subway-browser';
const stress = process.env.BGIRL_SUBWAY_STRESS === '1';
const matched = stress || process.env.BGIRL_SUBWAY_MATCHED === '1';
const sparse = process.env.BGIRL_SUBWAY_SPARSE === '1';
const widths = process.env.BGIRL_SUBWAY_DESKTOP_ONLY ? [1300] : [1300,390];
// Quarter-bar authored leg schedule (docs/ui/SUBWAY_ART_RUNBOOK.md).
const warehouse = process.env.BGIRL_SUBWAY_PARENT !== '1';
const routeBars = warehouse ? 48 : 32;
const venueVisits = process.env.BGIRL_SUBWAY_VENUE_VISITS === '1';
const captureBars = warehouse ? (venueVisits ? 113.3 : 65.2) : 32.6;
const legacyLegs = [[.25,.75,'door-in'],[1.25,1.75,'door-out'],[2,4,'stairs-down'],
  [12,14,'stairs-up'],[14.5,15.5,'over-to-street'],[16.5,17.5,'over-to-waterfront'],
  [18,20,'waterfront-down'],[28,30,'street-up']];
const legs = warehouse ? [[.25,1.25,'door-in'],[15.25,16.75,'door-out'],
  ...legacyLegs.slice(2).map(([lo,hi,name])=>[lo+16,hi+16,name])] : legacyLegs;
const url = process.env.BGIRL_URL || 'http://127.0.0.1:8767/play/';
const distribution = samples => {
  const a = [...samples].sort((x,y) => x-y);
  return {n:a.length,p50:a[Math.floor(a.length*.5)],p95:a[Math.floor(a.length*.95)],
    p99:a[Math.floor(a.length*.99)],max:a.at(-1)};
};

(async () => {
  fs.mkdirSync(out,{recursive:true});
  const browser = await chromium.launch({headless:true,args:['--no-sandbox'],
    executablePath:process.env.CHROMIUM_PATH});
  try {
    const page = await browser.newPage({viewport:{width:1300,height:1000}});
    const errors = [];
    page.on('pageerror', e => errors.push(e.message));
    page.on('console', m => { if (m.type() === 'error') errors.push(m.text()); });
    await page.addInitScript(({seed,matched,venueVisits,stress}) => {
      const AW = AudioWorkletNode;
      window.AudioWorkletNode = class extends AW {
        constructor(...args) {
          super(...args);
          window.testNode = this;
          window.audioLoad = [];
          this.port.addEventListener('message', e => {
            if (matched && e.data.lcd) {
              window.lcdMeta = e.data.lcd;
              window.lcdLive = e.data.lcdLive;
            }
            if (e.data.load !== undefined) audioLoad.push(e.data.load);
          });
          const send = this.port.postMessage.bind(this.port);
          this.port.postMessage = (m,...rest) => {
            if (m.type === 'load') m.visualSeed = seed;
            return send(m,...rest);
          };
        }
      };
      const put = CanvasRenderingContext2D.prototype.putImageData;
      window.paintTimes = [];
      CanvasRenderingContext2D.prototype.putImageData = function (...args) {
        if (this.canvas.id === 'screen' && window.paintTimes.length < 5000)
          window.paintTimes.push(performance.now());
        const result = put.apply(this,args);
        if (this.canvas.id === 'screen' && window.lcdRecording && window.lcdMeta) {
          const [playing,phase,paint,y,h,distance,rate,bpm,lap,world,visit] = window.lcdMeta;
          if ((playing || stress) && h && window.lcdRecording.at(-1)?.paint !== paint) {
            const lcd = window.lcdCrop ||= document.createElement('canvas');
            if (lcd.width !== 240 || lcd.height !== h) { lcd.width=240; lcd.height=h; }
            lcd.getContext('2d').drawImage(this.canvas,0,y,240,h,0,0,240,h);
            window.lcdRecording.push({phase:(phase&0x3fffff)/65536,paint,route:distance/131072,
              rate,bpm,lap,world,visit,ms:performance.now(),
              ...(stress ? {playing,word:phase,y,h,live:window.lcdLive} : {}),
              full:venueVisits || stress ? this.canvas.toDataURL().split(',')[1] : undefined,png:lcd.toDataURL().split(',')[1]});
          }
        }
        return result;
      };
    },{seed,matched,venueVisits,stress});
    const screen = page.locator('#screen');
    const boot = async () => {
      await page.locator('#go').click();
      await page.waitForFunction(() => document.querySelector('#start').hidden && window.testNode);
      await page.waitForTimeout(1300);
    };
    const info = () => page.evaluate(() => new Promise(resolve => {
      const receive = e => {
        if (e.data.type !== 'crew-info') return;
        testNode.port.removeEventListener('message',receive);
        resolve(e.data.values);
      };
      testNode.port.addEventListener('message',receive);
      testNode.port.postMessage({type:'crew-info'});
    }));
    const tap = async (name,delay=90) => {
      await page.getByRole('button',{name,exact:true}).click({delay});
      await page.waitForTimeout(260);
    };
    const turn = async (name,n) => {
      for (let i=0;i<Math.abs(n);i++) {
        await page.getByRole('slider',{name,exact:true}).press(n>0?'ArrowUp':'ArrowDown');
        await page.waitForTimeout(65);
      }
    };
    const display = async (row,n) => {
      await tap('HOME',900);
      await turn('PRESETS',row-(await info())[9]);
      await turn('KNOB 1',n);
      await tap('HOME');
    };
    const capture = async (name,crop) => {
      const data = await screen.evaluate((c,crop) => {
        if (!crop) return c.toDataURL();
        const [y,h] = crop;
        const lcd = document.createElement('canvas');
        lcd.width = 240; lcd.height = h;
        lcd.getContext('2d').drawImage(c,0,y,240,h,0,0,240,h);
        return lcd.toDataURL();
      },crop);
      fs.writeFileSync(`${out}/${name}.png`,Buffer.from(data.split(',')[1],'base64'));
    };
    const graph = (y,h) => screen.evaluate((c,[y,h]) => {
      const data = c.getContext('2d').getImageData(0,y,240,h).data;
      let hash = 2166136261;
      for (let i=0;i<data.length;i+=4) {
        hash = Math.imul(hash ^ (data[i]<<16 | data[i+1]<<8 | data[i+2]),16777619);
      }
      return hash;
    },[y,h]);

    await page.goto(url);
    await boot();
    assert.equal((await info())[0],3);
    await display(7,2);
    assert.equal((await info())[0],5);
    await tap('ENV'); await tap('HOME');
    if (stress) {
      await require('./subway-venue-stress.cjs')({page,info,tap,turn,display,out,seed});
      assert.deepEqual(errors,[]);
      return;
    }
    let viewport;
    for (const large of [0,1]) {
      if (large) await display(2,1);
      assert.equal((await info())[10],large);
      for (const width of widths) {
        await page.setViewportSize({width,height:width===390?844:1000});
        const name = `${large?'large':'normal'}-${width}`;
        const current = await info();
        viewport ??= current[29] === 220;
        assert.deepEqual(current.slice(28,30), viewport ? [0,220] : [28,large ? 102 : 122]);
        if (viewport && (large || width === 390)) {
          // Each journey starts at street level on a fresh boot, not on transport restart.
          await page.reload(); await boot();
          assert.equal((await info())[10],large);
          await tap('ENV'); await tap('HOME');
        }
        await turn('ALGORITHM',1);
        if (viewport) {
          const frozen = await graph(0,220);
          await capture(name+'-before-speed');
          await page.setViewportSize({width:width === 390 ? 1300 : 390,height:1000});
          assert.equal(await graph(0,220),frozen);
          await page.setViewportSize({width,height:width===390?844:1000});
          await turn('KNOB 2',1); await turn('KNOB 3',-1); await turn('KNOB 4',1);
          assert.equal(await graph(0,220),frozen);
          await turn('KNOB 1',1);
          assert.notEqual(await graph(0,220),frozen);
          await capture(name+'-speed-stopped');
          await page.waitForFunction(frozen => {
            const data = document.querySelector('#screen').getContext('2d').getImageData(0,0,240,220).data;
            let hash = 2166136261;
            for (let i=0;i<data.length;i+=4)
              hash = Math.imul(hash ^ (data[i]<<16 | data[i+1]<<8 | data[i+2]),16777619);
            return hash === frozen;
          },frozen,{timeout:1600});
          await capture(name+'-after-speed');
          await turn('KNOB 1',-1);
          await tap('ENV'); await tap('HOME');
          assert.equal(await graph(0,220),frozen);
          await capture(name+'-returned');
        } else {
          await turn('KNOB 1',1);
        }
        if (matched) await page.evaluate(() => { window.lcdRecording = []; });
        await tap('PLAY / STOP');
        const started = await info();
        assert.equal(started[6],1);
        const [,y,h] = started.slice(27);
        let milestones = [[0,'street'],[2.5,'descending'],[3.5,'descent-landing'],
          [4.5,'platform'],[5,'train-a'],[5.5,'train-b'],[7,'train-c'],
          [12.15,'waterfront-up-approach'],[13,'waterfront-up-mid'],[13.55,'waterfront-up-exit'],
          [14.3,'waterfront-a'],[15.2,'waterfront-b'],[16.4,'waterfront-c'],[17.45,'waterfront-d'],
          [18.15,'waterfront-down-approach'],[19,'waterfront-down-mid'],[19.55,'waterfront-down-exit'],
          [20.3,'platform-return'],[28.15,'street-up-approach'],[29,'street-up-mid'],
          [29.55,'street-up-exit'],[30.3,'street-return'],[31.75,'before-seam'],[32.2,'after-seam']];
        if (warehouse) milestones = [[0,'street'],[.65,'live-entry'],[4,'warehouse'],
          [12,'warehouse-far'],[16,'live-exit'],
          ...milestones.slice(1).map(([t,name])=>[t+16,name]),[64,'publish-wrap']];
        await page.evaluate(() => { window.paintTimes = []; window.audioLoad = []; });
        const deadline = Date.now()+(venueVisits ? 300000 : 170000);
        const moving = new Set(), captures = new Set();
        const authored = started.length >= 33;
        const crossed = new Set();
        const series = [];
        const firstTime = Date.now();
        let end = started, wraps = 0, lastPhase = 0;
        while (Date.now()<deadline) {
          end = await info();
          assert.equal(end[6],1);
          {
            const raw = (end[26]&0x3fffff)/65536;
            if (raw+32<lastPhase) wraps++;
            lastPhase=raw;
            const phase=raw+64*wraps;
            const route = authored ? end[30]/131072 : undefined;
            const leg = authored ? legs.find(([a,b]) => route>=a && route<b) : undefined;
            if (leg) crossed.add(leg[2]);
            const frame = `${name}-frames/${String(series.length).padStart(3,'0')}.png`;
            if (!sparse) {
              fs.mkdirSync(`${out}/${name}-frames`,{recursive:true});
              await capture(frame.slice(0,-4),[y,h]);
            }
            series.push({frame:sparse ? undefined : frame,phase,route,leg:leg?.[2],ms:Date.now()-firstTime,paint:end[27]});
            for (const [at,stage] of milestones) {
              if (phase>=at && phase<at+.4 && !captures.has(stage)) {
                await capture(`${name}-${stage}-${phase.toFixed(3)}`);
                captures.add(stage);
              }
            }
            moving.add(await graph(y,h));
            if (phase>=captureBars) break;
          }
          await page.waitForTimeout(110);
        }
        let stoppedAtCaptureEnd = false;
        if (matched) {
          const dir = `${out}/${name}-matched`;
          fs.mkdirSync(dir,{recursive:true});
          const n = await page.evaluate(() => {
            window.lcdReceipt = window.lcdRecording;
            window.lcdRecording = null;
            return window.lcdReceipt.length;
          });
          // Exporting two full visits can take several seconds. Do not drift
          // past the stairs before the stop/resume probe starts.
          if (venueVisits) {
            await tap('PLAY / STOP');
            stoppedAtCaptureEnd = true;
          }
          const frames = [];
          for (let i=0;i<n;i+=40) {
            for (const {png,full,...row} of await page.evaluate(i => window.lcdReceipt.slice(i,i+40),i)) {
              row.frame = `${String(frames.length).padStart(4,'0')}.png`;
              fs.writeFileSync(`${dir}/${row.frame}`,Buffer.from(png,'base64'));
              if (full) fs.writeFileSync(`${dir}/full-${row.frame}`,Buffer.from(full,'base64'));
              frames.push(row);
            }
          }
          assert.ok(frames.length>200 && frames.every(f=>f.rate===1 && f.bpm===frames[0].bpm),
            `Expected instrumented AudioWorklet at K1 rate 1: ${frames.length} frames; rates=${[...new Set(frames.map(f=>f.rate))]}`);
          let turn=0, last=0;
          for (const frame of frames) {
            if (frame.phase+32<last) turn++;
            last=frame.phase;
            frame.musicBar=last+64*turn;
          }
          if (venueVisits) {
            for (const visit of [1,2]) {
              const before = frames.filter(f=>f.lap===visit-1 && f.route>=46);
              const during = frames.filter(f=>f.lap===visit && f.route<17.25);
              assert.ok(before.length && during.length>100 && [...before,...during].every(f=>f.visit===visit),
                `Visit ${visit} did not stay stable across the west fold and east exit`);
            }
          }
          const missed = frames.slice(1).reduce((n,f,i)=>n+Math.max(0,f.paint-frames[i].paint-1),0);
          fs.writeFileSync(`${dir}/receipt.json`,JSON.stringify({version:warehouse?3:2,seed,width:240,height:h,layout:large?'large':'normal',
            routeBars,missed,frames,windows:warehouse?{'entry':[0,1.4],'hold':[1.4,15],
              'exit':[15,17.2],'visual-seam':[47.6,48.4],'publish-wrap':[63.6,64.4]}:undefined}));
        }
        const times = await page.evaluate(() => window.paintTimes);
        const intervals = times.slice(1).map((t,i)=>t-times[i]);
        console.log(name,JSON.stringify({lcdFrames:times.length,interval:distribution(intervals),
          sampledAudioLoad:distribution(await page.evaluate(() => window.audioLoad)),
          audioDeadlineMisses:{status:'unavailable',reason:'AudioWorklet reports aggregate load, not deadline misses'},
          subwayDraws:end[27]-started[27],uniqueGraphs:moving.size,scene:[y,h]}));
        fs.writeFileSync(`${out}/${name}-frames.json`,JSON.stringify({seed,width:240,height:h,series}));
        {
          assert.equal(captures.size,milestones.length,JSON.stringify([...captures]));
          if (authored) assert.equal(crossed.size,legs.length,JSON.stringify([...crossed]));
          assert.ok(moving.size>40);
          assert.ok(end[27]-started[27]>200);
        }
        if (!stoppedAtCaptureEnd) await tap('PLAY / STOP');
        const stopped = await info();
        assert.equal(stopped[6],0);
        {
          const frozen = await graph(y,h);
          await page.waitForTimeout(400);
          assert.equal((await info())[27],stopped[27]);
          assert.equal(await graph(y,h),frozen);
          await capture(name+'-stopped');
          await page.screenshot({path:`${out}/${name}-panel.png`,fullPage:true});
        }
        if (viewport && started.length >= 33) {
          if (matched && !warehouse) {
            const door = await info();
            assert.ok(door[30]/131072 > .5 && door[30]/131072 < 1.25);
            const edges = {hold:door};
            await turn('KNOB 1',1);
            edges.slow = await info();
            await turn('KNOB 1',-2);
            edges.fast = await info();
            assert.equal(edges.slow[31],2);
            assert.equal(edges.fast[31],0);
            for (const snapshot of Object.values(edges)) {
              assert.equal(snapshot[30],door[30]);
              assert.equal(snapshot[32],door[32]);
            }
            await tap('PLAY / STOP',30);
            edges.resume = await info();
            assert.equal(edges.resume[6],1);
            assert.ok(edges.resume[30]>door[30]);
            await tap('PLAY / STOP',30);
            await turn('KNOB 1',1);
            fs.writeFileSync(`${out}/${name}-door-controls.json`,JSON.stringify(edges));
          }
          const events = [];
          await turn('KNOB 1',1); // slow before the probe, making the leg window longer
          await tap('PLAY / STOP');
          const down = warehouse ? 18 : 2;
          const untilLeg = Date.now()+16000;
          let approach;
          do {
            approach = await info();
            if (approach[30]/131072 >= down+.12 && approach[30]/131072 < down+.65) break;
            await page.waitForTimeout(35);
          } while (Date.now()<untilLeg);
          assert.ok(approach[30]/131072 >= down+.12 && approach[30]/131072 < down+.65,
            `Stairs probe: stopped at ${stopped[30]/131072}, ended at ${approach[30]/131072}, expected ${down+.12}–${down+.65}`);
          const event = async label => {
            const a = await info();
            events.push({label,running:a[6],phase:a[26]&0x3fffff,route:a[30]/131072,rate:a[31],bpm:a[32]});
            await capture(name+'-'+label,[y,h]);
            return a;
          };
          await event('crossing-play');
          await tap('PLAY / STOP');
          const stoppedInFlight = await event('crossing-stop');
          assert.equal(stoppedInFlight[6],0);
          assert.ok(stoppedInFlight[30]/131072 < down+2);
          await turn('KNOB 1',-2);
          const fast = await event('crossing-fast-stopped');
          assert.equal(fast[30],stoppedInFlight[30]);
          assert.equal(fast[32],stoppedInFlight[32]);
          assert.equal(fast[31],0);
          await tap('PLAY / STOP',30);
          const resumed = await event('crossing-resume');
          assert.equal(resumed[6],1);
          assert.ok(resumed[30]>fast[30] && resumed[30]/131072<down+2);
          await turn('KNOB 1',2);
          const slow = await event('crossing-slow-playing');
          assert.equal(slow[31],2);
          assert.equal(slow[32],fast[32]);
          assert.ok(slow[30]>=resumed[30]);
          fs.writeFileSync(`${out}/${name}-controls.json`,JSON.stringify(events));
          await tap('PLAY / STOP');
          await turn('KNOB 1',-1);
        } else if (viewport) {
          await tap('PLAY / STOP');
          await turn('KNOB 1',-1);
          await capture(name+'-speed-playing');
          await page.waitForTimeout(1100);
          await capture(name+'-expired-playing');
          await tap('PLAY / STOP');
        }
        assert.equal(await page.evaluate(()=>document.documentElement.scrollWidth>innerWidth),false);
      }
    }
    await tap('HOME',900);
    await tap('HOME');
    await page.waitForTimeout(1200);
    await page.reload();
    await boot();
    assert.equal((await info())[0],5);
    {
      // Select USB clock on the real HOME > MIXER > CLOCK page.
      await tap('HOME'); await tap('HOME');
      await turn('KNOB 3',1);
      await tap('ENV'); await tap('HOME');
      const midi = status => page.evaluate(status => testNode.port.postMessage({type:'midi',data:[status,0,0]}),status);
      const pulses = () => page.evaluate(async () => {
        for(let n=0;n<20;n++) {
          testNode.port.postMessage({type:'midi',data:[0xf8,0,0]});
          await new Promise(resolve=>setTimeout(resolve,22));
        }
      });
      await midi(0xfa); await page.waitForTimeout(165);
      const start = await info();
      assert.equal(start[6],1);
      assert.equal(start[26]&0x3fffff,0);
      await pulses(); await page.waitForTimeout(130);
      const first = await info();
      assert.ok((first[26]&0x3fffff)>0);
      await page.waitForTimeout(580);
      const lost = await info();
      assert.equal(lost[6],0);
      // A transient clock-loss notice can expire while the camera remains stalled.
      if (viewport) await page.waitForTimeout(1800);
      const stationary = await info();
      const held = await graph(lost[28],lost[29]);
      await capture('clock-loss');
      await page.waitForTimeout(250);
      assert.equal(await graph(lost[28],lost[29]),held);
      assert.equal((await info())[27],stationary[27]);
      await midi(0xfb); await page.waitForTimeout(160);
      const cont = await info();
      assert.equal(cont[6],1);
      assert.equal(cont[26]&0x3fffff,lost[26]&0x3fffff);
      await pulses(); await page.waitForTimeout(125);
      assert.ok(((await info())[26]&0x3fffff)>(cont[26]&0x3fffff));
      await midi(0xfa); await page.waitForTimeout(160);
      assert.equal((await info())[26]&0x3fffff,0);
      console.log('Actual Chromium USB clock START/pulses/loss/freeze/CONTINUE/restart PASS');
    }
    assert.deepEqual(errors,[]);
    console.log('Panel HOME selection, transport, layout, navigation and persisted reboot PASS');
  } finally { await browser.close(); }
})().catch(e=>{console.error(e);process.exitCode=1;});
