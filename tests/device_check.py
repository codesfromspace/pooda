#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""The built package in the FM-1 emulator (fm1-live): does every song sound, does the chip keep up (and how far from its
limit), is a saved song there after a power cycle.
  device_check.py PACKAGE.fwsc FM1_LIVE"""
import array, json, math, os, re, subprocess, sys, tempfile
pkg, live = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
fails = 0
def check(ok, what):
    global fails
    fails += not ok
    print(("  ok    " if ok else "  FAIL  ") + what, flush=True)

def turn(t, n):                          # PRESET by n clicks, a few at a time: a big jump at once loses some in the emulator
    out = []
    while n:
        d = max(-4, min(4, n))
        out.append(f"{t}:e6:{d:+d}")
        n, t = n - d, t + 60
    return ",".join(out) or f"{t}:e6:+0"
def bench(keys, ms, chip="p25q80", mhz=360, flash=None):
    with tempfile.TemporaryDirectory() as d:
        env = dict(os.environ, FM1_BENCH_KEYS=keys, FM1_BENCH_JSON=d + "/j", FM1_BENCH_WAV=d + "/w")
        r = subprocess.run([live, "--fwsc", pkg, "--flash-chip", chip, "--mhz", str(mhz), *(["--flash", flash] if flash else []),
                            "--bench", str(ms)], env=env, cwd=d, capture_output=True, text=True, timeout=900)
        if r.returncode or not os.path.exists(d + "/j"):
            print((r.stdout + r.stderr)[-1500:])
            return None
        a = array.array("h", open(d + "/w", "rb").read())
        return json.load(open(d + "/j")) | {"pcm": a}

def late(a, half=256):                   # audio halves played a second time: the render had not refilled them
    fr = memoryview(a.tobytes()).cast("i")                # stereo frames
    n, run, i = 0, 0, 2 * half
    while i < len(fr):
        run = run + 1 if fr[i] == fr[i - 2 * half] else 0
        if run == half:
            b = a[2 * (i - half + 1):2 * (i + 1)]
            n += max(b) - min(b) > 8                      # silence repeats itself honestly
            run = 0
        i += 1
    return n

def level(a, t0):                        # peak and rms from t0 s on, of 1.0
    b = a[int(t0 * 88200):]
    return max(map(abs, b), default=0) / 32768, math.sqrt(sum(x * x for x in b) / max(1, len(b))) / 32768


def screen(keys, ms, chip="p25q80", flash=None, keep=None):     # the LCD: rows of RGB bytes
    with tempfile.TemporaryDirectory() as d:
        os.mkdir(d + "/work")
        r = subprocess.run([live, "--fwsc", pkg, "--flash-chip", chip, "--mhz", "360", *(["--flash", flash] if flash else []),
                            "--lcd-only", "--shot", str(ms)], env=dict(os.environ, FM1_BENCH_KEYS=keys), cwd=d,
                           capture_output=True, text=True, timeout=900)
        if not os.path.exists(d + "/work/lcd.ppm"):
            print((r.stdout + r.stderr)[-1500:])
            return []
        raw = open(d + "/work/lcd.ppm", "rb").read()
    if keep:
        os.makedirs(os.path.dirname(keep), exist_ok=True)
        open(keep, "wb").write(raw)
    m = re.match(rb"P6\s+(\d+)\s+(\d+)\s+255\s", raw)
    w, px = int(m[1]), raw[m.end():]
    return [px[3 * w * y:3 * w * (y + 1)] for y in range(int(m[2]))]
title = lambda s: b"".join(r[:3 * 110] for r in s[:22])      # the song's name

SONGS = int(re.search(r"PD_NSONG (\d+)", open("app/core/puda.h").read())[1])
print("== every song plays, at the FM-1's 360 MHz")
for i in range(SONGS):
    r = bench(f"300:pot:1023,{turn(700, i)},1500:PLAY,1600:PLAY^", 24000)
    if not r:
        check(False, f"song {i + 1}")
        continue
    p, q = level(r["pcm"], 12)
    l, sec = late(r["pcm"]), len(r["pcm"]) / 88200
    check(l == 0 and q > 0.02 and p < 1 and sec > 20, f"song {i + 1}: peak {p:.2f}, rms {q:.3f}, {l} audio blocks late, {sec:.1f} s of sound")
print("== the busiest: 150 BPM, all dust and fog, the echo held, chords on the keys, on a slower and slower chip")
limit = None
busy = "300:pot:1023," + ",".join(f"{700 + 40 * i}:e{e}:+20" for i, e in enumerate([0, 0, 3, 3, 3, 5, 5, 5])) + ",1500:PLAY,1600:PLAY^,9000:ARP," + ",".join(f"{10000 + 150 * i}:n{(i * 7) % 27},{10070 + 150 * i}:n{(i * 7) % 27}^" for i in range(40))
for mhz in (360, 300, 240, 192, 160, 120, 96, 72, 48):
    r = bench(busy, 17000, mhz=mhz)
    l = late(r["pcm"]) if r else -1
    print(f"        {mhz} MHz: {l} audio blocks late, {len(r['pcm']) / 88200 if r else 0:.1f} s of sound", flush=True)
    if l == 0:
        limit = mhz
    else:
        break
check(limit is not None and 48 < limit <= 300, f"it keeps up down to {limit} MHz; the FM-1 runs at 360 (and a chip too slow is noticed)")
factory = title(screen("100:pot:1023", 1500, keep="app/build/screens/start.ppm"))
for chip in ("p25q80", "uc25hq80"):
    print(f"== saved, switched off and on: {chip}")
    with tempfile.TemporaryDirectory() as d:
        f = d + "/flash.bin"
        keys = "700:e5:+9,1000:FX,1100:FX^,1200:HOME,1300:HOME^,1500:SAVE,1600:SAVE^"
        a = title(screen(keys, 3200, chip))
        check(bool(a) and a != factory, "SAVE makes a song of one's own")
        r = bench(keys, 3500, chip, flash=f)
        b = title(screen("100:pot:1023", 2500, chip, f, f"app/build/screens/saved-{chip}.ppm"))
        check(bool(r) and b == a, "after the power cycle it is there")
print("== everything at once: every layer with its heavier sound, filter, drive and LFO, a long bright room, on a slower and slower chip")
at, k, first = 1700, [], True
def seq(*ev, gap=60):                    # events one after another
    global at
    for e in ev:
        k.append(f"{at}:{e}")
        at += gap
for b, algo in (("FX", 6), ("SEL", 10), ("ENV", 11), ("LFO", 9), ("EDIT", 12), ("GLO", 8)):      # each layer: one of the oscillator's sounds
    seq(b, b + "^", *["e1:+2"] * (algo // 2), *(["e1:+1"] if algo % 2 else []))
    seq(*(["e0:+1"] * 3 if first else ["e0:-1"]), "e2:-6", "e3:+10", "e4:+8", "e0:+1", "e3:+15")  # Filtr, then Pohyb (e2 to e5: KNOB 1 to 4, e6: PRESET)
    first = False
all_on = "300:pot:1023,1500:PLAY,1600:PLAY^," + ",".join(k) + f",{at}:HOME,{at + 60}:HOME^,{at + 200}:HOME,{at + 260}:HOME^,{at + 320}:SEQ,{at + 380}:SEQ^," + ",".join(f"{at + 600 + 150 * i}:n{(i * 7) % 27},{at + 670 + 150 * i}:n{(i * 7) % 27}^" for i in range(50))
limit = None
cold_at, cold = at + 5000, f",{at + 2500}:OCTUP,{at + 6000}:OCTUP^"      # and the freeze held over it
for mhz in (360, 300, 240, 192):
    r = bench(all_on + cold, at + 9000, mhz=mhz)
    l = late(r["pcm"]) if r else -1
    print(f"        {mhz} MHz: {l} audio blocks late", flush=True)
    if l == 0:
        limit = mhz
    else:
        break
check(limit is not None and limit <= 300, f"everything at once keeps up down to {limit} MHz")
print("== a sample taken while it plays, stored, and played by the melody; it is there after the power cycle")
for chip in ("p25q80", "uc25hq80"):
    with tempfile.TemporaryDirectory() as d:
        f = d + "/flash.bin"
        at, k = 4000, []
        seq("HOME", "HOME^", "e0:-1", "n2", "n2^", "e4:+1")
        at += 7000
        seq("EDIT", "EDIT^", *["e1:+4"] * 8, "SAVE", "SAVE^")
        r = bench("300:pot:1023,1500:PLAY,1600:PLAY^," + ",".join(k), at + 4000, chip, flash=f)
        l = late(r["pcm"]) if r else -1
        check(0 <= l <= 8, f"{chip}: {l} audio blocks late while it is stored")
        q = level(r["pcm"], (at + 1000) / 1000) if r else (0, 0)
        check(q[1] > .02, f"it plays on: rms {q[1]:.3f}")
        raw = open(f, "rb").read()
        at_ = [m.start() for m in re.finditer(b"PudaSmp1", raw)]
        good = [a for a in at_ if raw[a + 8:a + 12] == (32736).to_bytes(4, "little")]
        check(len(good) == 1, f"the sample is whole in the flash: {[hex(a) for a in at_]} in {len(raw):#x} B")
        body = raw[good[0] + 32:good[0] + 32768] if good else b""
        check(len(set(body)) > 60 and body.count(0xFF) < 8000, f"and it is sound: {len(set(body))} different bytes")
        s = screen("100:pot:1023,900:HOME,1000:HOME^,1200:e0:-1", 3200, chip, f, f"app/build/screens/sample-{chip}.ppm")
        check(len(s) == 240, "the samples' page after the power cycle")
s = screen(all_on + cold, cold_at, keep="app/build/screens/hand.ppm")
cold_px = lambda s: sum(r[i + 2] > r[i] + 40 for r in s for i in range(0, 720, 3))
check(cold_px(s) > 1500, f"the screen is cold while the freeze is held: {cold_px(s)} pixels")
print("== a knob's way, taken with REC held, saved, and there after the power cycle")
with tempfile.TemporaryDirectory() as d:
    f = d + "/flash.bin"
    keys = "300:pot:1023,1500:PLAY,1600:PLAY^,4000:REC,4300:e2:+4,4700:e2:+4,5100:e2:+4,5500:REC^,6200:SAVE,6300:SAVE^"
    bench(keys, 8500, flash=f)
    raw = open(f, "rb").read()[0xD8000:0xDA000]
    ways = re.findall(rb"\xc2([\x01\x02])([\x00-\x64]{64})", raw)          # dust: MOT_PAR + P_DUST
    check(len(ways) == 1 and len(set(ways[0][1])) > 2, f"the way is in the flash: {[w[1].hex() for w in ways]}")
    screen("100:pot:1023", 5500, "p25q80", f, "app/build/screens/ways.ppm")
s = screen("300:pot:1023,1500:PLAY,1600:PLAY^", 12000, keep="app/build/screens/playing.ppm")
check(len(s) == 240, "the screen while it plays")
print(f"{fails} FAILED" if fails else "ALL PASS")
sys.exit(fails != 0)
