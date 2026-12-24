// TESSERA sound engine: plays the board's JSON messages with WebAudio. No libraries, no samples.
// Five packs share one set of effects (a short echo and a generated reverb).
export const PACKS = ["tick", "chip", "glass", "tape", "wood"];

const hz = (m) => 440 * Math.pow(2, (m - 69) / 12);

export class Synth {
  constructor() { this.ctx = null; this.pack = 0; this.air = null; this.pad = null; this.sample = null; this.voices = 0; }

  async start() {
    if (this.ctx) { await this.ctx.resume(); return; }
    const c = (this.ctx = new AudioContext({ latencyHint: "interactive" }));
    this.out = c.createGain(); this.out.gain.value = 0.8;
    const comp = c.createDynamicsCompressor();
    comp.threshold.value = -16; comp.ratio.value = 5; comp.attack.value = 0.003; comp.release.value = 0.2;
    this.analyser = c.createAnalyser(); this.analyser.fftSize = 1024;
    this.out.connect(comp).connect(this.analyser).connect(c.destination);

    this.verb = c.createConvolver();
    const len = Math.floor(c.sampleRate * 2.2), ir = c.createBuffer(2, len, c.sampleRate);
    for (let ch = 0; ch < 2; ch++) {
      const d = ir.getChannelData(ch);
      for (let i = 0; i < len; i++) d[i] = (Math.random() * 2 - 1) * Math.pow(1 - i / len, 3.2);
    }
    this.verb.buffer = ir;
    this.verbSend = c.createGain(); this.verbSend.gain.value = 0.32;
    this.verbSend.connect(this.verb).connect(this.out);

    this.echoSend = c.createGain(); this.echoSend.gain.value = 0.22;
    const delay = c.createDelay(1); delay.delayTime.value = 0.27;
    const fb = c.createGain(); fb.gain.value = 0.34;
    const lp = c.createBiquadFilter(); lp.type = "lowpass"; lp.frequency.value = 2600;
    this.echoSend.connect(delay); delay.connect(lp).connect(fb).connect(delay); lp.connect(this.out);

    this.noise = c.createBuffer(1, c.sampleRate, c.sampleRate);
    const n = this.noise.getChannelData(0);
    for (let i = 0; i < n.length; i++) n[i] = Math.random() * 2 - 1;

    // "chip" colour: coarse amplitude steps
    const curve = new Float32Array(1024);
    for (let i = 0; i < 1024; i++) curve[i] = Math.round((i / 512 - 1) * 6) / 6;
    this.crush = c.createWaveShaper(); this.crush.curve = curve; this.crush.connect(this.out);
    await c.resume();
  }

  get running() { return !!this.ctx && this.ctx.state === "running"; }

  setVolume(v) { if (this.ctx) this.out.gain.setTargetAtTime(v, this.ctx.currentTime, 0.05); }

  // ---- building blocks -------------------------------------------------
  env(peak, attack, decay, { dest = this.out, verb = 0, echo = 0, t = this.ctx.currentTime } = {}) {
    const g = this.ctx.createGain();
    g.gain.setValueAtTime(0.0001, t);
    g.gain.exponentialRampToValueAtTime(Math.max(peak, 0.0002), t + attack);
    g.gain.exponentialRampToValueAtTime(0.0001, t + attack + decay);
    g.connect(dest);
    for (const [amt, bus] of [[verb, this.verbSend], [echo, this.echoSend]]) {
      if (!amt) continue;
      const s = this.ctx.createGain(); s.gain.value = amt; g.connect(s).connect(bus);
    }
    return g;
  }

  osc(type, f, dur, dest, { to = 0, sweep = 0.08, detune = 0, t = this.ctx.currentTime } = {}) {
    if (this.voices > 90) return null;                        // keep a shake from piling up
    const o = this.ctx.createOscillator();
    o.type = type; o.detune.value = detune;
    o.frequency.setValueAtTime(f, t);
    if (to) o.frequency.exponentialRampToValueAtTime(to, t + sweep);
    o.connect(dest); o.start(t); o.stop(t + dur + 0.05);
    this.voices++; o.onended = () => this.voices--;
    return o;
  }

  hiss(dur, dest, type, freq, q = 1, t = this.ctx.currentTime) {
    const s = this.ctx.createBufferSource(); s.buffer = this.noise;
    const f = this.ctx.createBiquadFilter(); f.type = type; f.frequency.value = freq; f.Q.value = q;
    s.connect(f).connect(dest);
    s.start(t, Math.random() * 0.5); s.stop(t + dur + 0.05);
    return f;
  }

  // ---- notes ------------------------------------------------------------
  note(m, v = 0.8, d = 0.25, inst = "pluck") {
    if (!this.running) return;
    const f = hz(m), t = this.ctx.currentTime;
    if (inst === "sample" && this.sample) {
      const s = this.ctx.createBufferSource(); s.buffer = this.sample;
      s.playbackRate.value = Math.pow(2, (m - 60) / 12);
      s.connect(this.env(v, 0.004, this.sample.duration / s.playbackRate.value, { verb: 0.3, echo: 0.3 }));
      s.start(t);
      return;
    }
    switch (PACKS[this.pack]) {
      case "tick": {                       // a tactile key: hard click, short body
        const g = this.env(0.34 * v, 0.002, d * 0.7, { verb: 0.2, echo: 0.35 });
        this.osc("sine", f * 1.02, d, g, { to: f, sweep: 0.02 });
        this.osc("triangle", f * 2, d * 0.4, this.env(0.12 * v, 0.001, 0.05));
        this.hiss(0.02, this.env(0.22 * v, 0.001, 0.014), "bandpass", 3800, 3);
        break;
      }
      case "chip": {
        const g = this.env(0.16 * v, 0.002, d, { dest: this.crush, echo: 0.3 });
        this.osc("square", f * 2, d, g, { to: f, sweep: 0.025 });
        this.osc("square", f, d * 0.6, this.env(0.07 * v, 0.002, d * 0.6, { dest: this.crush }), { t: t + 0.05 });
        break;
      }
      case "glass": {                      // two-operator FM bell
        const g = this.env(0.22 * v, 0.003, d * 4 + 0.5, { verb: 0.7, echo: 0.2 });
        const car = this.osc("sine", f, d * 4 + 0.6, g);
        const mg = this.ctx.createGain();
        mg.gain.setValueAtTime(f * 2.2 * v, t);
        mg.gain.exponentialRampToValueAtTime(1, t + d * 2 + 0.2);
        const mod = this.osc("sine", f * 3.5, d * 4 + 0.6, mg);
        if (car && mod) mg.connect(car.frequency);
        break;
      }
      case "tape": {                       // detuned saws through a closing filter
        const lp = this.ctx.createBiquadFilter();
        lp.type = "lowpass"; lp.Q.value = 6;
        lp.frequency.setValueAtTime(Math.min(f * 9, 9000), t);
        lp.frequency.exponentialRampToValueAtTime(Math.max(f, 120), t + d * 1.8);
        lp.connect(this.env(0.2 * v, 0.008, d * 2 + 0.15, { verb: 0.3, echo: 0.4 }));
        this.osc("sawtooth", f, d * 2.3, lp, { detune: -9 });
        this.osc("sawtooth", f, d * 2.3, lp, { detune: 11 });
        this.osc("sine", f / 2, d * 2.3, lp);
        break;
      }
      default: {                           // wood: marimba partials
        for (const [ratio, amp, dec] of [[1, 0.34, d * 1.8 + 0.2], [3.93, 0.09, 0.09], [9.5, 0.03, 0.04]]) {
          this.osc("sine", f * ratio, dec, this.env(amp * v, 0.002, dec, { verb: 0.25 }));
        }
        this.hiss(0.02, this.env(0.08 * v, 0.001, 0.012), "lowpass", 1800);
      }
    }
  }

  drum(kind, v = 1) {
    if (!this.running) return;
    const chip = PACKS[this.pack] === "chip", soft = PACKS[this.pack] === "wood" || PACKS[this.pack] === "glass";
    const dest = chip ? this.crush : this.out, t = this.ctx.currentTime;
    if (kind === "kick") {
      this.osc("sine", soft ? 110 : 170, 0.3, this.env(0.85 * v, 0.002, soft ? 0.18 : 0.28, { dest }), { to: 45, sweep: 0.12 });
      this.hiss(0.01, this.env(0.1 * v, 0.001, 0.008), "highpass", 2500);
    } else if (kind === "snare") {
      this.hiss(0.18, this.env(0.32 * v, 0.001, 0.16, { dest, verb: 0.2 }), "bandpass", soft ? 1400 : 2100, 0.8);
      this.osc(chip ? "square" : "triangle", 210, 0.1, this.env(0.2 * v, 0.001, 0.09, { dest }), { to: 140 });
    } else if (kind === "hat") {
      this.hiss(0.05, this.env(0.2 * v, 0.001, 0.04, { dest }), "highpass", soft ? 6000 : 8500);
    } else if (kind === "clap") {
      for (const off of [0, 0.012, 0.026]) {
        this.hiss(0.12, this.env(0.24 * v, 0.001, off ? 0.11 : 0.02, { dest, verb: 0.3, t: t + off }), "bandpass", 1500, 1.4, t + off);
      }
    } else if (kind === "thud") {
      this.osc("sine", 120, 0.12, this.env(0.4 * v, 0.002, 0.1), { to: 60, sweep: 0.08 });
      this.hiss(0.03, this.env(0.12 * v, 0.001, 0.025), "lowpass", 900);
    } else if (kind === "swell") {
      const f = this.hiss(2.2, this.env(0.16 * v, 1.1, 1.1, { verb: 1 }), "bandpass", 500, 2);
      f.frequency.exponentialRampToValueAtTime(5000, t + 1.4);
      for (const m of [72, 79, 84, 91]) this.osc("sine", hz(m), 2.3, this.env(0.035, 0.9, 1.4, { verb: 1 }));
    }
  }

  ui(kind, v = 1) {
    if (!this.running) return;
    const t = this.ctx.currentTime;
    if (kind === "tick") {
      this.hiss(0.012, this.env(0.2 * v, 0.0008, 0.01), "bandpass", 4200, 5);
      this.osc("sine", 2100, 0.015, this.env(0.07 * v, 0.001, 0.012));
    } else if (kind === "toggle") {
      for (const [off, f] of [[0, 660], [0.055, 990]]) {
        this.osc("square", f, 0.04, this.env(0.09 * v, 0.001, 0.035, { echo: 0.2, t: t + off }), { t: t + off });
      }
      this.hiss(0.01, this.env(0.16 * v, 0.001, 0.008), "highpass", 3000);
    } else if (kind === "swoosh") {
      const f = this.hiss(0.3, this.env(0.2 * v, 0.08, 0.22, { verb: 0.3 }), "bandpass", 600, 3);
      f.frequency.exponentialRampToValueAtTime(4800, t + 0.28);
    } else {                                   // scene change: a heavy switch
      this.hiss(0.03, this.env(0.3 * v, 0.001, 0.025), "bandpass", 1700, 2);
      this.osc("triangle", 180, 0.09, this.env(0.3 * v, 0.001, 0.08), { to: 90 });
      this.osc("sine", 1320, 0.12, this.env(0.08 * v, 0.002, 0.11, { echo: 0.5, t: t + 0.05 }), { t: t + 0.05 });
    }
  }

  // ---- held voices: radar theremin and ambient chord ----------------------
  airSet(on, m = 60, tone = 0.5, amp = 0.8, depth = 0.3) {
    if (!this.running) return;
    const c = this.ctx, t = c.currentTime;
    if (!this.air) {
      if (!on) return;
      const a = this.air = { o1: c.createOscillator(), o2: c.createOscillator(), f: c.createBiquadFilter(), g: c.createGain(), v: c.createGain() };
      a.f.type = "lowpass"; a.f.Q.value = 7; a.g.gain.value = 0; a.v.gain.value = 0.2;
      a.o1.connect(a.f); a.o2.connect(a.f); a.f.connect(a.g).connect(this.out); a.g.connect(a.v).connect(this.verbSend);
      a.o1.start(); a.o2.start();
    }
    const a = this.air;
    clearTimeout(this.airTimer);
    if (on) {
      const wave = ["triangle", "square", "sine", "sawtooth", "sine"][this.pack];
      a.o1.type = wave; a.o2.type = this.pack === 2 ? "triangle" : wave;
      a.o1.frequency.setTargetAtTime(hz(m), t, 0.025);
      a.o2.frequency.setTargetAtTime(hz(m) * (this.pack === 2 ? 2 : 1), t, 0.025);
      a.o2.detune.setTargetAtTime(8 + depth * 14, t, 0.1);
      a.f.frequency.setTargetAtTime(250 * Math.pow(24, tone), t, 0.04);
      a.g.gain.setTargetAtTime(amp * (this.pack === 1 ? 0.08 : 0.17), t, 0.04);
      a.v.gain.setTargetAtTime(0.1 + depth * 0.9, t, 0.1);
      this.airTimer = setTimeout(() => this.airSet(false), 250);
    } else {
      a.g.gain.setTargetAtTime(0, t, 0.08);
    }
  }

  padSet(notes, tone = 0.5, amp = 0.5, shimmer = 0) {
    if (!this.running) return;
    const c = this.ctx, t = c.currentTime;
    if (!this.pad) {
      const f = c.createBiquadFilter(); f.type = "lowpass"; f.Q.value = 1;
      const g = c.createGain(); g.gain.value = 0;
      f.connect(g).connect(this.out);
      const send = c.createGain(); send.gain.value = 0.8; g.connect(send).connect(this.verbSend);
      const hi = c.createGain(); hi.gain.value = 0; hi.connect(g);
      const make = (type, dest, detune) => { const o = c.createOscillator(); o.type = type; o.detune.value = detune; o.connect(dest); o.start(); return o; };
      this.pad = { f, g, hi, low: notes.map((_, i) => make("sawtooth", f, (i - 1.5) * 6)), top: notes.map((_, i) => make("sine", hi, (i - 1.5) * 9)) };
    }
    const p = this.pad;
    notes.forEach((m, i) => {
      if (!p.low[i]) return;
      p.low[i].type = ["triangle", "square", "sine", "sawtooth", "triangle"][this.pack];
      p.low[i].frequency.setTargetAtTime(hz(m), t, 0.3);
      p.top[i].frequency.setTargetAtTime(hz(m + 24), t, 0.3);
    });
    p.f.frequency.setTargetAtTime(200 * Math.pow(20, tone), t, 0.15);
    p.g.gain.setTargetAtTime(amp * (this.pack === 1 ? 0.035 : 0.07), t, 0.4);
    p.hi.gain.setTargetAtTime(shimmer * 0.9, t, 0.2);
    clearTimeout(this.padTimer);
    this.padTimer = setTimeout(() => this.padOff(), 600);
  }

  padOff() { if (this.pad) this.pad.g.gain.setTargetAtTime(0, this.ctx.currentTime, 0.25); }

  allOff() { this.airSet(false); this.padOff(); }

  // ---- board-mic sample: G.711 mu-law bytes, 16 kHz -------------------------
  loadSample(bytes) {
    if (!this.ctx) return null;
    const buf = this.ctx.createBuffer(1, bytes.length, 16000), d = buf.getChannelData(0);
    let peak = 1;
    for (let i = 0; i < bytes.length; i++) {
      const u = ~bytes[i] & 0xff;
      let v = (((u & 0x0f) << 3) + 132) << ((u >> 4) & 7);
      v = (u & 0x80) ? 132 - v : v - 132;
      d[i] = v; peak = Math.max(peak, Math.abs(v));
    }
    const fade = 160;
    for (let i = 0; i < d.length; i++) d[i] *= (0.85 / peak) * Math.min(1, i / fade, (d.length - i) / fade);
    this.sample = buf;
    return buf;
  }

  play(msg) {
    switch (msg.e) {
      case "n": this.note(msg.m, msg.v, msg.d, msg.i); break;
      case "d": this.drum(msg.k, msg.v); break;
      case "ui": this.ui(msg.k, msg.v); break;
      case "air": msg.on ? this.airSet(true, msg.m, msg.c, msg.a, msg.r) : this.airSet(false); break;
      case "pad": this.padSet(msg.m, msg.c, msg.a, msg.s); break;
      case "off": this.allOff(); break;
      case "st": this.pack = msg.pack; if (msg.mute) this.allOff(); break;
    }
  }
}
