// Puda: the whole instrument, one sample at a time, no Web Audio nodes.
// Written to be ported to C for the FM-1 (44.1 kHz, float, fixed voices and buffers).
const LAYERS = ['kick', 'tick', 'bass', 'chord', 'mel', 'dust'];
// prog: [bass root, four chord notes], in semitones from the key
const SONGS = [
  { name: 'Mokrý sníh', bpm: 120, key: 5, dust: 45, swing: 57, mist: 50, mem: 70, bars: 4, kick: 'four', stab: 1, pad: 0.7, hats: 0, tone: 0, scale: 0, cut: 1, seed: 11,
    prog: [[0, [3, 7, 10, 14]], [-4, [3, 7, 10, 12]], [0, [3, 7, 10, 14]], [-2, [2, 5, 8, 12]]] },
  { name: 'Ranní tramvaj', bpm: 123, key: 9, dust: 35, swing: 60, mist: 30, mem: 60, bars: 2, kick: 'four', stab: 1, pad: 0.35, hats: 0, tone: 0, scale: 0, cut: 1, seed: 29,
    prog: [[0, [3, 7, 10, 14]], [5, [3, 7, 9, 12]], [0, [2, 3, 7, 10]], [-2, [2, 5, 9, 12]]] },
  { name: 'Skříň po babičce', bpm: 112, key: 2, dust: 70, swing: 62, mist: 60, mem: 75, bars: 2, kick: 'broken', stab: 0.5, pad: 1, hats: 0, tone: 0, scale: 0, cut: 1, seed: 47,
    prog: [[-4, [0, 3, 7, 10]], [-2, [2, 5, 8, 12]], [0, [3, 7, 10, 14]], [0, [2, 3, 7, 10]]] },
  { name: 'Lampa na chodbě', bpm: 118, key: 0, dust: 50, swing: 55, mist: 72, mem: 85, bars: 8, kick: 'four', stab: 1, pad: 0.15, hats: 0, tone: 0, scale: 0, cut: 1, seed: 63,
    prog: [[0, [3, 7, 10, 14]], [0, [3, 5, 10, 14]]] },
  { name: 'Dlouhé pondělí', bpm: 98, key: 7, dust: 60, swing: 64, mist: 55, mem: 65, bars: 2, kick: 'broken', stab: 0.4, pad: 0.9, hats: 0, tone: 0, scale: 0, cut: 1, seed: 88,
    prog: [[0, [3, 7, 10, 14]], [-5, [2, 5, 10, 14]], [-4, [3, 7, 10, 12]], [5, [3, 7, 8, 12]]] },
  { name: 'Prázdný byt', bpm: 116, key: 3, dust: 55, swing: 56, mist: 65, mem: 50, bars: 4, kick: 'none', stab: 0.3, pad: 1, hats: 0, tone: 0, scale: 0, cut: 1, seed: 105,
    prog: [[-4, [3, 7, 10, 14]], [0, [3, 7, 10, 14]], [-2, [2, 5, 10, 14]], [5, [3, 7, 8, 12]]] },
  { name: 'Sníh na kolejích', bpm: 121, key: 1, dust: 50, swing: 58, mist: 58, mem: 72, bars: 4, kick: 'four', stab: 0.9, pad: 0.6, hats: 1, tone: 2, scale: 0, cut: 0.9, seed: 131,
    prog: [[-4, [3, 7, 10, 12]], [3, [2, 5, 7, 10]], [0, [3, 7, 10, 14]], [-2, [3, 5, 8, 12]]] },
  { name: 'Zadní dvůr', bpm: 124, key: 10, dust: 30, swing: 63, mist: 25, mem: 55, bars: 2, kick: 'step', stab: 1, pad: 0.3, hats: 2, tone: 0, scale: 1, cut: 1.3, seed: 158,
    prog: [[0, [3, 7, 10, 14]], [5, [3, 7, 9, 12]]] },
  { name: 'Rozsvícený výtah', bpm: 119, key: 4, dust: 40, swing: 57, mist: 40, mem: 65, bars: 2, kick: 'four', stab: 0.8, pad: 0.8, hats: 0, tone: 1, scale: 0, cut: 1.1, seed: 173,
    prog: [[3, [2, 5, 7, 10]], [-2, [2, 5, 8, 12]], [0, [3, 7, 10, 14]], [-4, [3, 7, 10, 12]]] },
  { name: 'Kino po půlnoci', bpm: 110, key: 8, dust: 75, swing: 61, mist: 62, mem: 78, bars: 4, kick: 'heart', stab: 0.6, pad: 0.9, hats: 1, tone: 2, scale: 0, cut: 0.8, seed: 196,
    prog: [[0, [3, 7, 10, 14]], [5, [3, 7, 8, 12]], [-4, [3, 7, 10, 12]], [-5, [2, 5, 10, 14]]] },
  { name: 'Vlhké zdivo', bpm: 122, key: 2, dust: 55, swing: 54, mist: 80, mem: 88, bars: 8, kick: 'four', stab: 1, pad: 0.25, hats: 1, tone: 3, scale: 2, cut: 0.7, seed: 211,
    prog: [[0, [3, 7, 10, 12]], [1, [3, 5, 8, 12]]] },
  { name: 'Poslední metro', bpm: 125, key: 6, dust: 40, swing: 56, mist: 45, mem: 60, bars: 4, kick: 'four', stab: 1, pad: 0.45, hats: 2, tone: 1, scale: 0, cut: 1, seed: 239,
    prog: [[0, [3, 5, 10, 14]], [-4, [3, 7, 10, 12]]] },
  { name: 'Kaštany', bpm: 104, key: 5, dust: 65, swing: 65, mist: 48, mem: 62, bars: 2, kick: 'broken', stab: 0.6, pad: 0.85, hats: 0, tone: 2, scale: 1, cut: 1, seed: 257,
    prog: [[0, [3, 7, 10, 14]], [2, [5, 9, 12, 14]], [5, [3, 7, 9, 12]], [-2, [2, 5, 9, 12]]] },
  { name: 'Kotelna', bpm: 127, key: 0, dust: 60, swing: 53, mist: 85, mem: 82, bars: 8, kick: 'four', stab: 0.8, pad: 0.1, hats: 2, tone: 3, scale: 2, cut: 0.55, seed: 274,
    prog: [[0, [3, 7, 10, 12]], [0, [0, 5, 7, 10]]] },
  { name: 'Zimní čekárna', bpm: 90, key: 9, dust: 70, swing: 58, mist: 70, mem: 70, bars: 4, kick: 'heart', stab: 0.2, pad: 1, hats: 3, tone: 1, scale: 0, cut: 0.8, seed: 293,
    prog: [[-4, [3, 7, 10, 12]], [-5, [2, 5, 10, 14]], [0, [3, 7, 10, 14]], [3, [2, 5, 7, 10]]] },
  { name: 'Pavučiny', bpm: 117, key: 3, dust: 55, swing: 59, mist: 60, mem: 40, bars: 2, kick: 'broken', stab: 0.7, pad: 0.7, hats: 2, tone: 1, scale: 1, cut: 0.9, seed: 318,
    prog: [[0, [2, 3, 7, 10]], [-2, [2, 5, 9, 12]], [0, [3, 7, 10, 14]], [2, [5, 9, 12, 14]]] },
  { name: 'Telefonní budka', bpm: 122, key: 7, dust: 45, swing: 62, mist: 35, mem: 58, bars: 2, kick: 'step', stab: 0.9, pad: 0.5, hats: 0, tone: 2, scale: 0, cut: 1.2, seed: 337,
    prog: [[5, [3, 7, 8, 12]], [0, [3, 7, 10, 14]], [-2, [2, 5, 8, 12]], [3, [2, 5, 7, 10]]] },
  { name: 'Cizí kabát', bpm: 114, key: 1, dust: 50, swing: 60, mist: 52, mem: 74, bars: 4, kick: 'four', stab: 0.7, pad: 0.9, hats: 1, tone: 0, scale: 1, cut: 1, seed: 352,
    prog: [[5, [3, 7, 9, 12]], [0, [3, 7, 10, 14]]] },
  { name: 'Prádelna', bpm: 126, key: 11, dust: 35, swing: 57, mist: 42, mem: 55, bars: 1, kick: 'four', stab: 1, pad: 0.2, hats: 2, tone: 2, scale: 0, cut: 1.2, seed: 379,
    prog: [[0, [3, 7, 10, 14]], [0, [3, 7, 10, 14]], [-4, [3, 7, 10, 12]], [-2, [2, 5, 8, 12]]] },
  { name: 'Mlha nad Vltavou', bpm: 84, key: 2, dust: 60, swing: 50, mist: 88, mem: 80, bars: 8, kick: 'none', stab: 0, pad: 1, hats: 3, tone: 3, scale: 0, cut: 0.7, seed: 398,
    prog: [[0, [3, 5, 10, 14]], [-4, [3, 7, 10, 12]], [5, [3, 7, 8, 12]], [0, [2, 5, 7, 10]]] },
  { name: 'Okno do dvora', bpm: 108, key: 10, dust: 55, swing: 63, mist: 46, mem: 66, bars: 2, kick: 'step', stab: 0.5, pad: 0.9, hats: 1, tone: 0, scale: 0, cut: 1, seed: 421,
    prog: [[-4, [3, 7, 10, 12]], [-2, [3, 5, 8, 12]], [0, [3, 7, 10, 14]], [0, [3, 5, 10, 14]]] },
  { name: 'Vypnuté rádio', bpm: 100, key: 6, dust: 95, swing: 61, mist: 66, mem: 60, bars: 4, kick: 'heart', stab: 0.5, pad: 0.7, hats: 1, tone: 1, scale: 2, cut: 0.8, seed: 443,
    prog: [[0, [3, 7, 10, 12]], [1, [3, 5, 8, 12]], [0, [3, 7, 10, 12]], [-2, [3, 5, 8, 12]]] },
  { name: 'Půlnoční linka', bpm: 123, key: 8, dust: 45, swing: 56, mist: 68, mem: 84, bars: 4, kick: 'four', stab: 1, pad: 0.5, hats: 0, tone: 3, scale: 0, cut: 0.8, seed: 467,
    prog: [[0, [3, 7, 10, 14]], [-5, [2, 5, 10, 14]]] },
  { name: 'Než se rozední', bpm: 76, key: 4, dust: 50, swing: 50, mist: 75, mem: 45, bars: 8, kick: 'none', stab: 0, pad: 1, hats: 3, tone: 1, scale: 1, cut: 1.1, seed: 489,
    prog: [[0, [3, 7, 10, 14]], [5, [3, 7, 9, 12]], [-2, [2, 5, 9, 12]], [2, [5, 9, 12, 14]]] },
];
const SCALES = [[0, 2, 3, 7, 10], [0, 2, 3, 7, 9], [0, 1, 3, 7, 10]];
// melody: keys, glass, felt, reed: brightness and its decay, bell level, ratio and decay, length, level, attack
const TONES = [[.9, .35, .28, 3.003, .06, 1.1, .19, 220], [.35, .5, .55, 7.013, .3, 1.7, .16, 220], [.5, .09, .14, 2.002, .03, .5, .24, 160], [1.6, 1.2, .12, 1.004, .8, 2.2, .12, 14]];
const TAU = Math.PI * 2;
const hz = n => 440 * Math.pow(2, (n - 69) / 12);
const sat = x => x < -3 ? -1 : x > 3 ? 1 : x * (27 + x * x) / (27 + 9 * x * x);
const clamp = (x, a, b) => x < a ? a : x > b ? b : x;

class Puda {
  constructor(sr) {
    this.sr = sr;
    this.on = false; this.live = 0; this.mute = [0, 0, 0, 0, 0, 0];
    this.nz = 22222; this.q = []; this.now = 0;
    this.k = { t: 9, v: 0, p: 0, lp: 0 };
    this.h = { e: 0, d: .999, x1: 0, y1: 0, x2: 0, y2: 0, v: 0 };
    this.c = { t: 9, v: 0, b: 0, l: 0 };
    this.w = { t: 9, v: 0, p: 0, f: 600 };
    this.b = { f: 50, tf: 50, e: 0, g: 0, v: 0, p: 0 };
    this.st = this.group(); this.pd = this.group();
    this.m = Array.from({ length: 6 }, () => ({ t: 99, p: 0, q: 0, f: 0, v: 0, pan: 0 })); this.mi = 0;
    this.cr = { b: 0, l: 0, b2: 0, l2: 0, pink: 0, hum: 0, next: 0, a: 0, a2: 0 };
    this.dl = [new Float32Array(sr * 2 | 0), new Float32Array(sr * 2 | 0)]; this.di = 0;
    this.df = [0, 0]; this.dh = [0, 0]; this.dt = sr * .37;
    this.ap = [241, 557, 379, 443].map(n => ({ b: new Float32Array(n * sr / 44100 | 0), i: 0 }));
    this.fd = [2473, 3119, 3673, 4447].map(n => ({ b: new Float32Array((n * sr / 44100 | 0) + 40), n: n * sr / 44100 | 0, i: 0, lp: 0 }));
    this.wow = 0; this.wp = 0; this.fp = 0; this.duckT = 9; this.thr = 0; this.brk = 0; this.brkF = 0;
    this.ml = [0, 0]; this.sh = [0, 0]; this.sc = 0; this.hp = [0, 0];
    this.lv = new Float32Array(6); this.pk = new Float32Array(6);
    this.dc = [0, 0, 0, 0]; this.gain = 0;
    this.load(0);
  }
  group() { return { f: [0, 0, 0, 0], p: new Float64Array(8), e: 0, fe: 0, a: 0, hold: 0, v: 0, l: [0, 0], b: [0, 0] }; }
  rnd() { let t = this.seed = (this.seed + 0x6D2B79F5) | 0; t = Math.imul(t ^ t >>> 15, 1 | t); t = t + Math.imul(t ^ t >>> 7, 61 | t) ^ t; return ((t ^ t >>> 14) >>> 0) / 4294967296; }
  noise() { this.nz = Math.imul(this.nz, 1664525) + 1013904223 | 0; return this.nz / 2147483648; }

  load(i, s) {
    const g = SONGS[i]; this.song = i; this.g = g;
    this.par = { bpm: g.bpm, key: g.key, dust: g.dust, swing: g.swing, mist: g.mist, mem: g.mem };
    this.oct = 0; this.rec = false; this.mute = [0, 0, 0, 0, 0, 0];
    this.fresh(g.seed);
    if (s) { Object.assign(this.par, s.par); this.pat = JSON.parse(JSON.stringify(s.pat)); this.seed = s.seed | 0; this.mute = s.mute.slice(); this.oct = s.oct; this.here = [1, 1, 1, 1, 1, 1]; this.intro = false; }
    this.rewind();
  }
  rewind() { this.step = 0; this.bar = 0; this.next = this.now + 200; this.q.length = 0; this.sinceKick = 0; }
  fresh(seed) {
    this.seed = seed | 0; const p = this.pat = {};
    p.kick = this.mkKick(); p.hat = this.mkHat(); p.clap = this.mkClap(); p.wood = this.mkWood();
    p.bass = this.mkBass(); p.stab = this.mkStab(); p.mel = this.mkMel();
    this.here = [0, 0, 0, 1, 0, 1]; this.intro = true;
  }
  mkKick() {
    const a = Array(32).fill(0), t = this.g.kick;
    if (t === 'four') { for (let i = 0; i < 32; i += 4) a[i] = 1; if (this.rnd() < .6) a[31 - (this.rnd() * 2 | 0)] = .35; }
    if (t === 'broken') { for (const i of [0, 10, 16, 23, 26]) a[i] = i % 16 ? .75 : 1; if (this.rnd() < .5) a[7] = .4; }
    if (t === 'step') { a[0] = a[16] = 1; a[10] = a[26] = .85; if (this.rnd() < .6) a[23] = .4; }
    if (t === 'heart') { a[0] = a[16] = .9; a[3] = a[19] = .55; }
    return a;
  }
  mkHat() {
    const h = this.g.hats;
    if (h === 1) return Array.from({ length: 32 }, (_, i) => i % 4 === 2 ? .5 + this.rnd() * .2 : this.rnd() < .12 ? .15 : 0);
    if (h === 2) return Array.from({ length: 32 }, (_, i) => (i % 4 === 2 ? .6 : i % 2 ? .2 : .32) + this.rnd() * .15);
    if (h === 3) return Array(32).fill(0);
    return Array.from({ length: 32 }, (_, i) => i % 4 === 2 ? .7 + this.rnd() * .25 : this.rnd() < .5 ? .12 + this.rnd() * .25 : 0);
  }
  mkClap() { const a = Array(32).fill(0); a[4] = a[12] = a[20] = a[28] = .6; if (this.g.kick === 'none' || this.g.hats === 3) a.fill(0); else if (this.rnd() < .5) a[15 + 16 * (this.rnd() * 2 | 0)] = .25; return a; }
  mkWood() { const a = Array(32).fill(0), n = (this.g.hats === 3 ? 2 : 5) + (this.rnd() * 3 | 0), r = this.rnd() * 16 | 0; for (let i = 0; i < n; i++) a[((i * 32 / n | 0) + r) % 32] = .25 + this.rnd() * .4; return a; }
  mkBass() {
    const a = Array(32).fill(0), s = [2, 3, 6, 7, 10, 11, 14, 18, 19, 22, 23, 26, 27, 30], n = 4 + (this.rnd() * 3 | 0);
    if (this.g.kick !== 'four') a[0] = [0, 5, .9];
    for (let i = 0; i < n; i++) a[s[this.rnd() * s.length | 0]] = [this.rnd() < .7 ? 0 : this.rnd() < .5 ? 7 : 12, 1 + (this.rnd() * 3 | 0), .6 + this.rnd() * .4];
    return a;
  }
  mkStab() {
    const T = [[3, 10, 19, 26], [2, 9, 18, 27], [6, 19, 22], [3, 6, 19, 28], [10, 13, 26]], a = Array(32).fill(0);
    for (const i of T[this.rnd() * T.length | 0]) a[i] = .55 + this.rnd() * .45;
    return a;
  }
  mkMel() { // a two-bar question, repeated with its ending changed
    const a = Array(64).fill(0); let d = 5 + (this.rnd() * 3 | 0), s = this.rnd() * 5 | 0;
    while (s < 28) { a[s] = [d, .5 + this.rnd() * .4]; if (s < 20) a[s + 32] = a[s].slice(); d = clamp(d + (this.rnd() * 5 | 0) - 2, 2, 10); s += [3, 3, 5, 6, 8][this.rnd() * 5 | 0]; }
    a[54 + (this.rnd() * 4 | 0)] = [clamp(d - 1, 2, 10), .6];
    return a;
  }
  mutate() {
    const r = () => this.rnd(), p = this.pat, w = r() * 6 | 0;
    if (w === 0) p.hat[r() * 32 | 0] = r() < .5 ? 0 : .15 + r() * .3;
    if (w === 1) p.wood = p.wood.map((_, i) => p.wood[(i + 31) % 32]);
    if (w === 2) { const i = [3, 6, 11, 14, 19, 22, 27, 30][r() * 8 | 0]; p.bass[i] = p.bass[i] ? 0 : [r() < .7 ? 0 : 7, 1 + (r() * 2 | 0), .7]; }
    if (w === 3) { const n = p.stab.filter(Boolean).length, i = r() * 32 | 0; if (n > 4 || (p.stab[i] && n > 2)) p.stab[p.stab.findIndex(Boolean)] = 0; else p.stab[i] = .4 + r() * .4; }
    if (w > 3) { const on = p.mel.map((x, i) => x ? i : -1).filter(i => i >= 0), i = on[r() * on.length | 0]; if (i !== undefined) { if (r() < .6) p.mel[i][0] = clamp(p.mel[i][0] + (r() < .5 ? -1 : 1), 2, 11); else { const n = p.mel[i]; p.mel[i] = 0; p.mel[(i + (r() < .5 ? 1 : 63)) % 64] = n; } } }
  }
  arrange() { // every four bars
    const b = this.bar / 4 | 0;
    if (this.par.mem >= 100) return; // full memory: nothing changes any more
    if (this.intro) {
      if (b === 1) { this.here[1] = 1; this.here[0] = 1; }
      if (b === 2) this.here[2] = 1;
      if (b === 3) { this.here[4] = 1; this.intro = false; }
    } else {
      this.sinceKick++;
      if (!this.here[0]) { this.here[0] = 1; this.here[2] = 1; this.sinceKick = 0; }
      else if (this.sinceKick > 6 && this.rnd() < .4) { this.here[0] = 0; this.here[2] = this.rnd() < .5 ? 1 : 0; this.here[3] = 1; }
      for (const i of [1, 3, 4]) this.here[i] = this.here[i] ? (this.rnd() < (i === 4 ? .3 : .1) ? 0 : 1) : (this.rnd() < .65 ? 1 : 0);
      if (!this.here[3] && !this.here[4]) this.here[3] = 1;
    }
    const n = Math.round((100 - this.par.mem) / 100 * 6 + this.rnd() * .6);
    for (let i = 0; i < n; i++) this.mutate();
  }
  act(i) { return this.here[i] && !this.mute[i]; }
  at(ms, f) { this.q.push([this.now + ms * this.sr / 1000 | 0, f]); }

  tick() {
    const s = this.step, s32 = s % 32, p = this.pat, g = this.g, j = () => this.noise() * .5 + .5, lo = (this.par.swing - 50) / 25;
    if (s % 16 === 0) { if (s) this.bar++; if (this.bar && this.bar % 4 === 0) this.arrange(); }
    const ci = (this.bar / g.bars | 0) % g.prog.length; this.ch = g.prog[ci]; this.ci = ci;
    const key = this.par.key, brk = this.brk;
    if (this.act(0) && p.kick[s32] && !brk) this.at(0, () => { const k = this.k; k.t = 0; k.p = 0; k.v = p.kick[s32]; if (k.v > .5) this.duckT = 0; this.pk[0] = 1; });
    if (this.act(1)) {
      if (p.hat[s32]) this.at(2 + lo * 9 * j(), () => { const h = this.h; h.v = p.hat[s32] * (.8 + .2 * j()); h.e = 1; h.d = Math.exp(-1 / (this.sr * (s32 % 16 === 14 ? .09 : .012 + .03 * h.v))); this.pk[1] = 1; });
      if (p.clap[s32]) this.at(6 + lo * 8 * j(), () => { this.c.t = 0; this.c.v = p.clap[s32]; this.pk[1] = 1; });
      if (p.wood[s32]) this.at(lo * 12 * j(), () => { this.w.t = 0; this.w.p = 0; this.w.v = p.wood[s32]; this.w.f = s32 % 3 ? 610 : 455; this.pk[1] = 1; });
    }
    const bs = p.bass[s32];
    if (bs && this.act(2) && !brk) this.at(4, () => { const b = this.b; b.tf = hz(36 + key + this.ch[0] + bs[0] - (key + this.ch[0] + bs[0] > 9 ? 12 : 0)); if (b.e < .05) b.f = b.tf; b.g = bs[1] * this.sd * .85; b.v = bs[2]; this.pk[2] = 1; });
    if (this.act(3)) {
      const set = (G, up) => { for (let i = 0; i < 4; i++) G.f[i] = hz(48 + key + this.ch[1][i] + up - (key > 6 ? 12 : 0)); };
      if (p.stab[s32] && g.stab) this.at(3 + lo * 10 * j(), () => { set(this.st, 0); this.st.hold = this.sr * .05; this.st.v = p.stab[s32] * g.stab; this.st.fe = 1; this.pk[3] = 1; });
      if (s % (16 * Math.min(2, g.bars)) === 0) { set(this.pd, 0); this.pd.hold = this.sd * (16 * Math.min(2, g.bars) - 5); this.pd.v = g.pad; this.pd.fe = 1; this.pk[3] = 1; }
    }
    const mm = p.mel[s % 64];
    if (mm && this.act(4)) this.at(8 + lo * 22 * j(), () => this.note(mm[0], mm[1]));
    this.step++;
  }
  deg(d) { return 60 + this.par.key - (this.par.key > 6 ? 12 : 0) + SCALES[this.g.scale][((d % 5) + 5) % 5] + 12 * Math.floor(d / 5) + 12 * this.oct; }
  note(d, v) { const m = this.m[this.mi = (this.mi + 1) % 6]; m.t = 0; m.p = m.q = 0; m.f = hz(this.deg(d)); m.v = v; m.pan = .3 + .4 * (((d * 7) % 5) / 4); this.pk[4] = 1; }

  msg(c) {
    const a = c.v;
    if (c.t === 'key' || c.t === 'stab') this.live = this.sr * 5;
    switch (c.t) {
      case 'play': this.on = a; if (a) this.rewind(); else this.q.length = 0; break;
      case 'par': this.par[c.k] = a; break;
      case 'mute': this.mute[a] ^= 1; if (!this.mute[a]) this.here[a] = 1; break;
      case 'load': this.load(a, c.s); break;
      case 'fresh': { const h = this.here; this.fresh(a); this.here = h; this.intro = false; break; }
      case 'throw': this.thr = a; if (a) this.st.fe = 1; break;
      case 'brk': this.brk = a; if (!a) this.here[0] = this.here[2] = 1; break;
      case 'stab': { const G = this.st, c = this.ch || this.g.prog[0], K = this.par.key; for (let i = 0; i < 4; i++) G.f[i] = hz(48 + K + c[1][i] - (K > 6 ? 12 : 0)); G.hold = this.sr * .06; G.v = .8; G.fe = .3 + a * 1.4; this.pk[3] = 1; break; }
      case 'rec': this.rec = !this.rec; break;
      case 'clear': this.pat.mel.fill(0); break;
      case 'oct': this.oct = clamp(this.oct + a, -2, 1); break;
      case 'key': this.note(a, .8);
        if (this.rec && this.on) { const f = 1 - (this.next - this.now) / this.sd; this.pat.mel[(this.step - 1 + (f > .5 ? 1 : 0) + 64) % 64] = [a, .8]; this.here[4] = 1; } break;
    }
  }
  view() {
    const p = this.pat, w = (this.step ? this.step - 1 : 0) % 32 & 16, r = i => i + w, s = this.step ? (this.step - 1) % 16 : 0, h = (this.step ? this.step - 1 : 0) % 64 & 48;
    const row = f => Array.from({ length: 16 }, (_, i) => +f(i) || 0);
    const o = { step: s, bar: this.bar, ci: this.ci || 0, on: this.on, song: this.song, par: { ...this.par }, mute: this.mute.slice(), here: this.here.slice(), rec: this.rec, oct: this.oct, thr: this.thr, brk: this.brk, pk: Array.from(this.pk),
      rows: [row(i => p.kick[r(i)]), row(i => Math.max(p.hat[r(i)], p.clap[r(i)], p.wood[r(i)])), row(i => p.bass[r(i)] ? p.bass[r(i)][2] : 0), row(i => p.stab[r(i)]), row(i => p.mel[i + h] ? p.mel[i + h][1] : 0)],
      save: { par: this.par, pat: p, seed: this.seed, mute: this.mute, oct: this.oct } };
    this.pk.fill(0); return o;
  }

  // chord voices: two detuned band-limited saws a note, one to each side
  chord(G, soft, cut, att, rel, wow, out) {
    const sr = this.sr;
    if (G.hold > 0) { G.hold--; G.e += (1 - G.e) * att; } else G.e *= rel;
    if (G.e < 1e-4 && G.hold <= 0) { out[0] = out[1] = 0; return; }
    G.fe *= soft ? .999985 : .99985;
    for (let c = 0; c < 2; c++) {
      let x = 0;
      for (let i = 0; i < 4; i++) {
        const k = i * 2 + c, d = G.f[i] * wow * (c ? 1.0035 : .9965) / sr; let p = G.p[k] + d; if (p >= 1) p -= 1; G.p[k] = p;
        let y = 2 * p - 1; if (p < d) { const t = p / d; y -= t + t - t * t - 1; } else if (p > 1 - d) { const t = (p - 1) / d; y -= t * t + t + t + 1; }
        x += y;
      }
      const f = Math.min(.9, TAU * cut * (soft ? .7 + .5 * G.fe : .35 + 1.5 * G.fe) / sr);
      G.l[c] += f * G.b[c]; const h = x * .25 - G.l[c] - (soft ? 1.2 : .75) * G.b[c]; G.b[c] += f * h;
      out[c] = G.l[c] * G.e * G.v;
    }
  }

  process(L, R) {
    const sr = this.sr, P = this.par, N = L.length, dust = P.dust / 100, mist = P.mist / 100;
    const sd = this.sd = sr * 60 / P.bpm / 4, a = [0, 0], b = [0, 0];
    const cut = 2600 * this.g.cut * Math.pow(.17, mist), T = TONES[this.g.tone], fb = this.thr ? .86 : .34 + .28 * mist, ds = this.thr ? 1 : .22 + .25 * mist, rs = .12 + .4 * mist;
    const mlp = 1 - Math.exp(-TAU * (17000 * Math.pow(.3, mist * .6 + dust * .5)) / sr), klp = 1 - Math.exp(-TAU * (5000 * Math.pow(.05, mist)) / sr);
    const d1 = 1 - Math.exp(-TAU * 2300 / sr), d2 = 1 - Math.exp(-TAU * 260 / sr);
    for (let n = 0; n < N; n++) {
      this.now++;
      if (this.on && this.now >= this.next) {
        this.tick(); const w = P.swing / 50; this.next += this.step % 2 ? sd * w : sd * (2 - w);
      }
      for (let i = this.q.length - 1; i >= 0; i--) if (this.now >= this.q[i][0]) { const f = this.q[i][1]; this.q.splice(i, 1); f(); }
      if (this.live > 0) this.live--;
      this.gain += ((this.on || this.live > 0 ? 1 : 0) - this.gain) * .0004;
      this.wp += .55 / sr; if (this.wp > 1) this.wp--; this.fp += 5.3 / sr; if (this.fp > 1) this.fp--;
      if ((n & 15) === 0) this.wow = 1 + dust * (.0045 * Math.sin(TAU * this.wp) + .0007 * Math.sin(TAU * this.fp));
      const wow = this.wow, nz = this.noise(), dtm = 1 / sr;
      this.duckT += dtm; const duck = 1 - .62 * Math.min(1, this.duckT * 250) * Math.exp(-this.duckT / .13);
      this.brkF += ((this.brk ? 1 : 0) - this.brkF) * .00006;

      // kick
      const k = this.k; let kick = 0;
      if (k.t < .7) { k.t += dtm; k.p += (47 + 125 * Math.exp(-k.t / .016) + 24 * Math.exp(-k.t / .07)) / sr; kick = sat(Math.sin(TAU * k.p) * 1.5) * Math.exp(-k.t / .16) * Math.min(1, k.t * 1500) * k.v + nz * .12 * Math.exp(-k.t / .003) * k.v; }
      k.lp += klp * (kick - k.lp); kick = k.lp * .64;
      // hats, clap, wood
      const h = this.h; h.e *= h.d; let y = nz - h.x1 + .62 * h.y1; h.x1 = nz; h.y1 = y; let y2 = y - h.x2 + .62 * h.y2; h.x2 = y; h.y2 = y2;
      const hat = y2 * h.e * h.v * .15 * (1 - mist * .55);
      const c = this.c; let clap = 0;
      if (c.t < .5) { c.t += dtm; const f = TAU * 1150 / sr; c.l += f * c.b; c.b += f * (nz - c.l - .7 * c.b); clap = c.b * c.v * .6 * (c.t < .021 ? Math.exp(-(c.t % .0105) / .003) : Math.exp(-(c.t - .021) / .055)); }
      const w = this.w; let wood = 0; if (w.t < .2) { w.t += dtm; w.p += w.f / sr; wood = Math.sin(TAU * w.p + 1.1 * Math.sin(TAU * w.p * 1.52) * Math.exp(-w.t / .01)) * Math.exp(-w.t / .022) * w.v * .2; }
      // bass
      const B = this.b; B.f += (B.tf - B.f) * .002; B.g > 0 ? (B.g--, B.e += (1 - B.e) * .006) : B.e *= .9992; B.p += B.f / sr; if (B.p > 1) B.p--;
      const bass = sat((Math.sin(TAU * B.p) + .22 * Math.sin(TAU * 2 * B.p) + .06 * Math.sin(TAU * 3 * B.p)) * 1.2) * B.e * B.v * .4 * duck;
      // chords
      this.chord(this.st, false, cut, .02, .99975, wow, a); this.chord(this.pd, true, cut * .75, .00006, .99995, 2 - wow, b);
      const cl = (a[0] * .8 + b[0] * .52) * duck, cr = (a[1] * .8 + b[1] * .52) * duck;
      // melody: soft two-operator keys
      let ml = 0, mr = 0;
      for (const m of this.m) if (m.t < 5) { m.t += dtm; const f = m.f * wow / sr; m.p += f; m.q += f * T[3]; const e = Math.exp(-m.t / T[5]) * Math.min(1, m.t * T[7]); const o = Math.sin(TAU * m.p + (T[0] * m.v * Math.exp(-m.t / T[1])) * Math.sin(TAU * m.p) + T[2] * m.v * Math.exp(-m.t / T[4]) * Math.sin(TAU * m.q)) * e * m.v * T[6]; ml += o * (1 - m.pan); mr += o * m.pan; }
      ml *= 1.5; mr *= 1.5;
      // dust: crackle, hiss, the bump of a record going round
      const D = this.cr; let dl = 0, dr = 0;
      if (this.on && this.act(5)) {
        const u = this.noise() * .5 + .5; let i1 = 0, i2 = 0;
        if (u < (3 + 42 * dust * dust) / sr) { const z = Math.pow(this.noise() * .5 + .5, 5); (this.nz & 64 ? (i1 = z) : (i2 = z)); if (z > .3) this.pk[5] = 1; }
        const f = .34, f2 = .22; D.l += f * D.b; D.b += f * (i1 * 5 - D.l - .5 * D.b); D.l2 += f2 * D.b2; D.b2 += f2 * (i2 * 6 - D.l2 - .4 * D.b2);
        D.pink += .09 * (nz - D.pink); D.hum += .0018 * (this.noise() - D.hum);
        const his = (D.pink * .035 + nz * .0035) * dust, bmp = D.hum * .25 * dust * (.6 + .4 * Math.sin(TAU * this.wp));
        dl = (D.b * .7 + D.b2 * .25) * dust + his * 1.6 + bmp; dr = (D.b2 * .7 + D.b * .25) * dust + his * 1.3 + bmp; dl *= .55 + .45 * duck; dr *= .55 + .45 * duck;
      }
      // tape delay, dotted eighth
      this.dt += (sd * 3 - this.dt) * .0002; const len = this.dl[0].length, dt = Math.min(len - 4, this.dt * wow);
      let rp = this.di - dt; if (rp < 0) rp += len; const ri = rp | 0, fr = rp - ri, rj = ri + 1 < len ? ri + 1 : 0;
      let el = this.dl[0][ri] * (1 - fr) + this.dl[0][rj] * fr, er = this.dl[1][ri] * (1 - fr) + this.dl[1][rj] * fr;
      this.df[0] += d1 * (el - this.df[0]); this.df[1] += d1 * (er - this.df[1]); this.dh[0] += d2 * (this.df[0] - this.dh[0]); this.dh[1] += d2 * (this.df[1] - this.dh[1]);
      el = this.df[0] - this.dh[0]; er = this.df[1] - this.dh[1];
      this.dl[0][this.di] = sat(cl * ds + ml * (.25 + mist * .3) + wood * .5 + er * fb); this.dl[1][this.di] = sat(cr * ds * .7 + mr * (.25 + mist * .3) + clap * .15 + el * fb);
      if (++this.di >= len) this.di = 0;
      // reverb: four allpasses into a four-line network
      let x = (cl + cr) * .4 * rs + (ml + mr) * .9 * rs + clap * (.35 + rs) + hat * .4 * rs + wood * rs + (el + er) * .35 * rs;
      for (const p of this.ap) { const z = p.b[p.i], v = x + z * .6; p.b[p.i] = v; x = z - v * .6; if (++p.i >= p.b.length) p.i = 0; }
      const F = this.fd, o = [0, 0, 0, 0]; let sum = 0; const g = .8 + .13 * mist, dm = .45 - .22 * mist;
      for (let i = 0; i < 4; i++) { const q = F[i], bl = q.b.length; let r = q.i - q.n; if (r < 0) r += bl; q.lp += dm * (q.b[r] - q.lp); o[i] = q.lp * g; sum += o[i]; }
      for (let i = 0; i < 4; i++) { const q = F[i]; q.b[q.i] = x * .5 + o[i] - sum * .5; if (++q.i >= q.b.length) q.i = 0; }
      const vl = (o[0] - o[2]) * 1.1 * duck, vr = (o[1] - o[3]) * 1.1 * duck;
      // master: tone, thinning in the break, old-sampler grain, soft limit
      let l = cl + ml + dl + el * .8 * duck + vl + hat * .9 + clap * .6 + wood * .7 + bass, r = cr + mr + dr + er * .8 * duck + vr + hat * 1.1 + clap * .6 + wood * .5 + bass;
      this.hp[0] += .035 * (l - this.hp[0]); this.hp[1] += .035 * (r - this.hp[1]); l -= this.hp[0] * this.brkF; r -= this.hp[1] * this.brkF; l += kick; r += kick;
      this.sc += .42 + .58 * (1 - dust * .6); if (this.sc >= 1) { this.sc -= 1; const qn = 2048 * Math.pow(.06, dust); this.sh[0] = Math.round(l * qn) / qn; this.sh[1] = Math.round(r * qn) / qn; }
      const mix = dust * .7; l += (this.sh[0] - l) * mix; r += (this.sh[1] - r) * mix;
      this.ml[0] += mlp * (l - this.ml[0]); this.ml[1] += mlp * (r - this.ml[1]);
      L[n] = sat(this.ml[0] * 1.25) * .9 * this.gain; R[n] = sat(this.ml[1] * 1.25) * .9 * this.gain;
    }
  }
}

if (typeof registerProcessor === 'function') {
  registerProcessor('puda', class extends AudioWorkletProcessor {
    constructor() { super(); this.e = new Puda(sampleRate); this.c = 0; this.port.onmessage = m => { this.e.msg(m.data); this.c = 99; }; }
    process(_, o) { const c = o[0]; this.e.process(c[0], c[1] || c[0]); if (++this.c > 10) { this.c = 0; this.port.postMessage(this.e.view()); } return true; }
  });
}
globalThis.Puda = Puda; globalThis.PUDA_SONGS = SONGS;
