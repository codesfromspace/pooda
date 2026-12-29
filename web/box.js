// The FM-1's program in a box: buttons, keys and encoders in; sound, lights and a 240 x 240 screen out.
class PudaBox {
  constructor(store, osc, smp, mot) {
    const raw = typeof atob === 'function' ? Uint8Array.from(atob(PUDA_WASM), c => c.charCodeAt(0)) : PudaBox.b64(PUDA_WASM);
    this.x = new WebAssembly.Instance(new WebAssembly.Module(raw), {}).exports;
    this.t = 0; this.n = this.x.w_store_size();
    if (store && store.length <= this.n) this.mem(this.x.w_store(), store.length).set(store);
    if (osc && osc.length === this.x.w_osc_size()) this.mem(this.x.w_osc(), osc.length).set(osc);
    if (mot && mot.length === this.x.w_mot_size()) this.mem(this.x.w_mot(), mot.length).set(mot);
    (smp || []).forEach((d, i) => d && this.sample(i, d));
    this.x.w_start(store ? store.length : -1);
  }
  static b64(s) { // an AudioWorklet may have no atob
    const A = 'ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/', o = new Uint8Array(s.replace(/=/g, '').length * 3 >> 2); let b = 0, n = 0, k = 0;
    const R = new Uint8Array(128); for (let i = 0; i < 64; i++) R[A.charCodeAt(i)] = i;
    for (let i = 0; i < s.length && s[i] !== '='; i++) { b = b << 6 | R[s.charCodeAt(i)]; n += 6; if (n >= 8) { n -= 8; o[k++] = b >> n & 255; } }
    return o;
  }
  mem(p, n) { return new Uint8Array(this.x.memory.buffer, p, n); }
  sample(i, d) { const m = this.mem(this.x.w_smp(i), 32768); if (d) m.set(d); else m[0] = 0; this.x.w_smp_set(i); }
  msg([k, a, b]) { const x = this.x, t = this.t | 0; if (k === 'b') x.w_button(a, b, t); else if (k === 'k') x.w_key(a); else if (k === 'e') x.w_enc(a, b, t); else if (k === 's') this.sample(a, b); else if (k === 't') x.w_try(a); }
  sound(L, R) { const n = L.length, f = new Float32Array(this.x.memory.buffer, this.x.w_audio(n), 2 * n); for (let i = 0; i < n; i++) { L[i] = f[2 * i]; R[i] = f[2 * i + 1]; } }
  taken(i) { const m = this.mem(this.x.w_smp(i), 32768); return { i, d: m[0] ? m.slice(0, 32 + (m[8] | m[9] << 8)) : null }; }
  view(ms, all) { // the time in ms; answers with copies
    this.t = ms; const x = this.x, s = x.w_tick(ms | 0), p = x.w_screen(all ? 1 : 0);
    const m = new Uint8Array(x.memory.buffer), names = []; for (let i = 0; i < 28; i++) { let q = x.w_name(i), e = q; while (m[e]) e++; names.push(Array.from(m.subarray(q, e))); }
    return { names, px: new Uint16Array(this.x.memory.buffer.slice(p, p + 115200)), b: x.w_lit_buttons(), k: x.w_lit_keys() >>> 0, page: x.w_page(), on: x.w_on(), store: s === 1 ? this.mem(x.w_store(), this.n).slice() : null, osc: s === 1 ? this.mem(x.w_osc(), x.w_osc_size()).slice() : null, mot: s === 1 ? this.mem(x.w_mot(), x.w_mot_size()).slice() : null, smp: s > 15 ? this.taken(s - 16) : null };
  }
}
if (typeof registerProcessor === 'function') registerProcessor('puda', class extends AudioWorkletProcessor {
  constructor(o) { super(); this.x = new PudaBox(o.processorOptions.store, o.processorOptions.osc, o.processorOptions.smp, o.processorOptions.mot); this.f = 0; this.n = 0; this.last = -1e9; this.t0 = o.processorOptions.ms || 0; this.port.onmessage = e => { this.x.t = this.ms(); this.x.msg(e.data); }; }
  ms() { return this.t0 + this.n / sampleRate * 1000; }
  process(_, o) {
    const c = o[0]; this.x.sound(c[0], c[1] || c[0]); this.n += c[0].length;
    if (this.n - this.last > sampleRate / 40) { this.last = this.n; const v = this.x.view(this.ms(), !this.f++); this.port.postMessage(v, [v.px.buffer]); }
    return true;
  }
});
globalThis.PudaBox = PudaBox;
