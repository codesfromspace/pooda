// The firmware's sound against the browser prototype: the same layers, bars and level in every band, within 1.5 dB.
require('./prototype/engine.js'); const { execFileSync } = require('child_process'), fs = require('fs'), SR = 44100, SEC = 48;
const bands = x => { const c = [120, 500, 2000, 7000].map(f => 1 - Math.exp(-2 * Math.PI * f / SR)), y = [0, 0, 0, 0], e = [0, 0, 0, 0, 0]; for (const v of x) { let p = 0; for (let k = 0; k < 4; k++) { y[k] += c[k] * (v - y[k]); e[k] += (y[k] - p) ** 2; p = y[k]; } e[4] += (v - p) ** 2; } return e.map(z => 10 * Math.log10(z / x.length + 1e-12)); };
let bad = 0;
for (let s = 0; s < PUDA_SONGS.length; s++) {
  const out = execFileSync(process.argv[2], [s, SEC, '/tmp/c.f32']).toString().trim(), raw = fs.readFileSync('/tmp/c.f32'), c = new Float32Array(raw.buffer, raw.byteOffset, raw.length / 4);
  const e = new Puda(SR); e.msg({ t: 'load', v: s }); e.msg({ t: 'play', v: true }); const n = SR * SEC, L = new Float32Array(n), R = new Float32Array(n); for (let i = 0; i < n; i += 256) e.process(L.subarray(i, i + 256), R.subarray(i, i + 256));
  const d = [L, R].map((x, ch) => { const a = bands(x), b = bands(Float32Array.from({ length: n }, (_, i) => c[2 * i + ch])); return a.map((v, k) => +(b[k] - v).toFixed(1)); });
  const ok = d.flat().every(v => Math.abs(v) < 1.5) && out.endsWith(e.here.join('')) && out.includes('bars ' + e.bar + ' '); bad += !ok;
  console.log(ok ? 'ok  ' : 'FAIL', out, '| dB L', d[0].join(' '), '| R', d[1].join(' '), '| proto', e.bar, e.here.join(''));
}
process.exit(bad ? 1 : 0);
