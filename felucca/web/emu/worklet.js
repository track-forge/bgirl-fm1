import {fromWire, toWire, errors} from './song-snapshot.mjs';
// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
// Felucca in an AudioWorklet: felucca.wasm is the whole FM-1 firmware against a simulated FM-1
// (web/emu/felucca_web.c). Each render quantum asks it for 128 frames, which runs the device's clock forward;
// between quanta the page's input goes in and, about 30 times a second (4 when the page is hidden), the screen,
// the lights and any changed flash go out. After X0X's web/emu/worklet.js (charlesvestal/fm1-x0x, GPL-3.0).

// The flash the page keeps: storage.c's areas (projects, user presets and their FM6 patches, the user sample
// slots 0x97000..0xDFFFF; the autosave 0xE5000..0xE6FFF (1.2) and FM6's voice bank 0xE7000 (1.4.1); the settings and
// the second FM6 copy 0xFC000..0xFFFFF), only the sectors that hold something (an erased sector is all 0xFF). {offset: bytes}
export const STORE_AREAS = [[0x97000, 0xE0000], [0xE5000, 0xE8000], [0xFC000, 0x100000]];
export function storeSectors(nor) {
  const out = {};
  for (const [a, b] of STORE_AREAS)
    for (let off = a; off < b; off += 4096) {
      const s = nor.subarray(off, off + 4096);
      if (s.some((v) => v !== 0xFF)) out[off] = s.slice();
    }
  return out;
}
export function restoreSectors(nor, sectors) {
  for (const [k, v] of Object.entries(sectors || {})) {
    const off = +k, b = v instanceof Uint8Array ? v : new Uint8Array(v);
    if (STORE_AREAS.some(([a, e]) => off >= a && off + 4096 <= e && off % 4096 === 0) && b.length === 4096)
      nor.set(b, off);
  }
}

export const HOLD_MS = 24;

// The panel's knobs from a MIDI controller (the page's Web MIDI in): CC 20..26 turn SELECT, ALGORITHM, PRESETS,
// KNOB 1..4 (the encoder roles), a detent a step; CC 27 sets MASTER (a pot on the FM-1: absolute in every mode). The
// firmware's CC map (midi_control.c) has none of them, so they stay here. mode, as the controller sends a turn:
//   abs  absolute (the default): by how far the value moves, so it takes over from anywhere without a jump; last:
//        the value each knob CC sent before (the first one only takes its place)
//   bin  relative, 64 +- n (65 = +1, 63 = -1)
//   twos relative, two's complement (1 = +1, 127 = -1)
//   sign relative, sign bit (1 = +1, 65 = -1)
// -> {role, n} | {master: 0..1023} | null (not one of them: on to the firmware)
export const KNOB_CC = 20, MASTER_CC = 27, KNOB_MODES = ["abs", "bin", "twos", "sign"];
export function midiKnob(last, cc, value, mode = "abs") {
  if (cc === MASTER_CC) return { master: Math.round(value * 1023 / 127) };
  const role = cc - KNOB_CC;
  if (role < 0 || role >= 7) return null;
  if (mode === "bin") return { role, n: value - 64 };
  if (mode === "twos") return { role, n: value < 64 ? value : value - 128 };
  if (mode === "sign") return { role, n: value < 64 ? value : 64 - value };
  const was = last[role];
  last[role] = value;
  return { role, n: was === undefined ? 0 : value - was };
}

if (typeof registerProcessor === "function") {
  const clock = globalThis.performance ? () => globalThis.performance.now() : () => Date.now();
  class Felucca extends AudioWorkletProcessor {
    constructor(options) {
      super();
      this.ex = null;
      this.spikeEpoch = options?.processorOptions?.spikeEpoch;
      this.spikeSequence = 0;
      this.sentDraws = -1;
      this.sentWrites = -1;
      this.sentLeds = "";
      this.lastFrame = 0;
      this.period = 1 / 30;
      this.busy = 0;
      this.frames = 0;
      this.queue = [];                                // button / key changes, each held >= HOLD_MS of device time
      this.nextOk = 0;
      this.port.onmessage = (e) => this.onMessage(e.data);
    }

    vocalBank(ex) {
      if (!ex.web_bgirl_vocal_pack_name) return null; // archived firmware has no pack metadata
      const memory = new Uint8Array(ex.memory.buffer);
      const read = ptr => String.fromCharCode(...memory.subarray(ptr, memory.indexOf(0, ptr)));
      const groups = ex.web_bgirl_vocal_groups();
      return {
        groups, packV1:!!ex.web_bgirl_vocal_pack_v1(), name:read(ex.web_bgirl_vocal_pack_name()),
        views:Array.from({length:groups+1},(_,i)=>({name:read(ex.web_bgirl_vocal_view(i)), count:ex.web_bgirl_vocal_count(i)})),
        groupNumbers:Array.from({length:groups},(_,i)=>ex.web_bgirl_vocal_group_number(i+1)),
        id:Array.from(memory.subarray(ex.web_bgirl_vocal_id(), ex.web_bgirl_vocal_id()+8)).map(x=>x.toString(16).padStart(2,"0")).join("")};
    }

    loadSnapshot(ex, doc, apply) {
      const wire = toWire(doc);
      if (wire.length > ex.web_snapshot_capacity()) throw new Error("Logical snapshot capacity exceeded.");
      new Int32Array(ex.memory.buffer, ex.web_snapshot_buffer(), wire.length).set(wire);
      const err = apply ? ex.web_snapshot_apply(wire.length) : ex.web_snapshot_validate(wire.length);
      if (err) throw new Error(errors[err] || "Snapshot rejected");
      if (apply) {
        this.queue.length = 0;
        this.nextOk = 0;
        this.songTitle = doc.title;
        this.songMetadata = doc.metadata || {};
      }
    }

    async onMessage(m) {
      if (m.type === "load") {
        try {
          const { instance } = await WebAssembly.instantiate(m.wasm, {});
          const ex = instance.exports;
          ex._initialize();
          ex.web_nor_erase();
          restoreSectors(new Uint8Array(ex.memory.buffer, ex.web_nor(), ex.web_nor_size()), m.sectors);
          ex.web_master(m.master ?? 700);
          ex.web_subway_seed(m.visualSeed >>> 0);
          ex.web_boot();
          if (m.disposable && m.featuredSong) this.loadSnapshot(ex, m.featuredSong, true);
          this.ex = ex;
          this.disposable = m.disposable === true;
          this.sentWrites = ex.web_flash_writes_count();
          this.port.postMessage({ type: "ready", rate: ex.web_sample_rate(), restoreSong:!!ex.web_snapshot_restore_allowed(), vocalBank:this.vocalBank(ex) });
        } catch (err) {
          this.port.postMessage({ type: "error", message: String(err && err.message || err) });
        }
        return;
      }
      const ex = this.ex;
      if (!ex) return;
      if (m.type === "song-capture" || m.type === "song-validate" || m.type === "song-import" || m.type === "song-checkpoint") {
        const result={type:"song-result",id:m.id};
        try {
          if (Date.now()>m.deadline) throw new Error("Snapshot request expired; no changes applied.");
          if (m.type==="song-capture" || m.type==="song-checkpoint") {
            result.active=!!ex.web_snapshot_active();
            if(m.type!=="song-checkpoint" || result.active) {
              if(this.queue.length)throw new Error("Release controls and wait for queued edits, then retry.");
              const n=ex.web_snapshot_capture();
              if(!n)throw new Error("Stop playback, release controls and close transfers before exporting/checkpointing. A referenced saved pattern may be missing.");
              result.doc=fromWire(new Int32Array(ex.memory.buffer,ex.web_snapshot_buffer(),n).slice(),{build:"@BUILD_SHA@"});
              if(result.active && this.songTitle!==undefined) {
                result.doc.title=this.songTitle;
                result.doc.metadata={...this.songMetadata,producer:result.doc.metadata.producer};
              }
              result.bytes=ex.web_snapshot_bytes();
            }
          } else {
            this.loadSnapshot(ex, m.doc, m.type === "song-import");
            result.bytes=ex.web_snapshot_bytes();result.active=!!ex.web_snapshot_active();
          }
        } catch(err) { result.error=String(err.message||err); }
        this.port.postMessage(result);
      }
      else if (m.type === "flyer") {
        this.port.postMessage({type:"flyer-result",id:m.id,action:m.action,ok:ex.web_bgirl_flyer(m.action)===0});
      }
      else if (m.type === "crew-info") {
        this.port.postMessage({type:"crew-info",values:Array.from({length:30},(_,i)=>ex.web_bgirl_crew_info(i))});
      }
      else if (m.type === "dance-info") {
        this.port.postMessage({type:"dance-info",values:Array.from({length:10},(_,i)=>ex.web_bgirl_dance_info(i))});
      }
      else if (m.type === "vocal-info") {
        this.port.postMessage({type:"vocal-info", state:ex.web_bgirl_vocal_state(), ...this.vocalBank(ex)});
      }
      else if (m.type === "buttons" || m.type === "keys") this.queue.push(m);
      else if (m.type === "enc") ex.web_enc(m.role, m.n | 0);
      else if (m.type === "master") ex.web_master(m.value | 0);
      else if (m.type === "midi") ex.web_midi(m.data[0] | 0, m.data[1] | 0, m.data[2] | 0);
      else if (m.type === "bgirl-vocals") {
        this.queue.length=0; ex.web_keys(0); ex.web_buttons(0);
        this.port.postMessage({type:"bgirl-project-result",ok:ex.web_bgirl_vocals(m.mode|0,m.group|0)===0});
      }
      else if (m.type === "bgirl-vocoder") {
        this.queue.length=0; ex.web_keys(0); ex.web_buttons(0);
        this.port.postMessage({type:"bgirl-project-result",ok:ex.web_bgirl_vocoder(m.mode|0)===0});
      }
      else if (m.type === "clarity-project") {
        this.queue.length=0; ex.web_keys(0); ex.web_buttons(0);
        this.port.postMessage({type:"bgirl-project-result",ok:ex.web_bgirl_clarity(m.mode|0,m.bands|0,m.release|0,m.carrier|0,m.wet|0)===0});
      }
      else if (m.type === "clarity-info") {
        this.port.postMessage({type:"clarity-info",values:Array.from({length:10},(_,f)=>ex.web_bgirl_clarity_info(f))});
      }
      else if (m.type === "six-info") {
        this.port.postMessage({type:"six-info",values:Array.from({length:14},(_,f)=>Array.from({length:6},(_,t)=>ex.web_bgirl_six_info(f,t)))});
      }
      else if (m.type === "six-project") {
        this.queue.length=0; ex.web_keys(0); ex.web_buttons(0);
        const ok=ex.web_bgirl_six_project(m.dense?1:0)===0;
        this.port.postMessage({type:"bgirl-project-result",ok});
      }
      else if (m.type === "sh-style-sound") {
        this.queue.length=0; ex.web_keys(0); ex.web_buttons(0);
        this.port.postMessage({type:"bgirl-project-result",ok:ex.web_bgirl_sh_style_sound(m.sound|0)===0});
      }
      else if (m.type === "sh-style-info") {
        this.port.postMessage({type:"sh-style-info",tracks:Array.from({length:6},(_,t)=>Array.from({length:12},(_,f)=>ex.web_bgirl_sh_style_info(t,f)))});
      }
      else if (m.type === "signature-info") {
        this.port.postMessage({type:"signature-info",tracks:[0,1,2,3,4,5].map(t=>[0,1,2,3,4,5,6].map(f=>ex.web_bgirl_signature_info(t,f)))});
      }
      else if (m.type === "signature-project" || m.type === "signature-sound") {
        this.queue.length=0; ex.web_keys(0); ex.web_buttons(0);
        const result=m.type==="signature-project" ? ex.web_bgirl_signature(m.mode|0) : ex.web_bgirl_signature_sound(m.sound|0);
        this.port.postMessage({type:"bgirl-project-result",ok:result===0});
      }
      else if (m.type === "bgirl-project") {
        // Do not let queued note-ons reappear after the project panic.
        this.queue.length = 0;
        ex.web_keys(0); ex.web_buttons(0);
        this.port.postMessage({ type: "bgirl-project-result", ok: ex.web_bgirl_project(m.demo ? 1 : 0) === 0 });
      }
      else if (m.type === "visible") this.period = m.on ? 1 / 30 : 1 / 4;
    }

    publish() {
      const ex = this.ex, mem = ex.memory.buffer;
      const msg = { type: "frame", portable: !!ex.web_snapshot_active() };
      const leds = [ex.web_lit_buttons(), ex.web_lit_keys(), ex.web_dim_buttons(), ex.web_dim_keys(), ex.web_dim_level(),
                    ex.web_breath_buttons(), ex.web_breath_keys(), ex.web_mid_keys ? ex.web_mid_keys() : 0];
      const an = ex.web_anim_levels ? ex.web_anim_levels() : 0;   // the power-on sweep: each LED's level
      const anim = an ? Array.from(new Uint8Array(mem, an, 41)) : null;
      const key = leds.join(",") + (anim ? ";" + anim.join(",") : "");
      if (key !== this.sentLeds) {
        this.sentLeds = key;
        msg.leds = leds;
        msg.anim = anim;
      }
      if (this.frames >= 44100) {                     // the share of real time spent running the device
        msg.load = this.busy / (this.frames / 44.1);
        this.busy = this.frames = 0;
      }
      const transfer = [];
      const draws = ex.web_screen_draws();
      if (draws !== this.sentDraws) {
        this.sentDraws = draws;
        msg.fb = new Uint16Array(mem, ex.web_screen(), 240 * 240).slice();
        transfer.push(msg.fb.buffer);
      }
      const writes = ex.web_flash_writes_count();
      if (!this.disposable && writes !== this.sentWrites) {               // a save is done within one main-loop pass: whole here
        this.sentWrites = writes;
        msg.sectors = storeSectors(new Uint8Array(mem, ex.web_nor(), ex.web_nor_size()));
      }
      if (Number.isSafeInteger(this.spikeEpoch) && ex.web_spike_status) {
        const status = ex.web_spike_status(), section = (status >>> 10) - 1;
        msg.spike = {
          version: 1, epoch: this.spikeEpoch, sequence: ++this.spikeSequence,
          playing: !!(status & 256), phase: ex.web_spike_phase(), bpm: (status & 255) || null,
          section: section < 0 ? null : section, drop: !!(status & 512),
        };
      }
      if (msg.leds || msg.fb || msg.sectors || msg.load !== undefined || msg.spike) this.port.postMessage(msg, transfer);
    }

    // A click's down and up can arrive within one render quantum, but the FM-1's contacts never close for less than
    // its debounce, and the UI reads them once a frame: each change of the buttons or the keys stays HOLD_MS of the
    // device's time before the next one goes in (a tap: down for a frame and more, then up).
    input() {
      const ex = this.ex, now = ex.web_now_ms();
      while (this.queue.length && now - this.nextOk >= 0) {
        const m = this.queue.shift();
        if (m.type === "buttons") ex.web_buttons(m.mask >>> 0);
        else ex.web_keys(m.mask >>> 0);
        this.nextOk = now + HOLD_MS;
      }
    }

    process(inputs, outputs) {
      const ex = this.ex;
      if (!ex) return true;
      if (this.queue.length) this.input();
      const out = outputs[0], n = out[0].length;
      const t0 = clock();
      ex.web_render(n);
      this.busy += clock() - t0;
      this.frames += n;
      out[0].set(new Float32Array(ex.memory.buffer, ex.web_out_l(), n));
      if (out[1]) out[1].set(new Float32Array(ex.memory.buffer, ex.web_out_r(), n));
      if (currentTime - this.lastFrame >= this.period) {
        this.lastFrame = currentTime;
        this.publish();
      }
      return true;
    }
  }
  registerProcessor("felucca", Felucca);
}
