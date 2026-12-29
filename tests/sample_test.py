#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""A sample sent from the computer, as web/index.html sends it, to the simulator: python3 tests/sample_test.py"""
import os, struct, sys, zlib
sys.path.insert(0, "base/tools")
import fm1_companion as C
L = C.ServeLink("app/build/host/puda_host --serve app/build/host")
c = C.Client(L)
L.run(900)
h = c.hello()
f = c.files()
assert len(f) == 8 and h["extras"].get("puda") == "1", (h, f)
def smp(n, name): return b"PudaSmp1" + struct.pack("<IB3x16s", n, 2, name) + bytes((i * 7 ^ i >> 3) & 255 for i in range(n))
for i, n in ((0, 64), (4, 5000), (7, 32736)):
    d = smp(n, b"Zkouska")
    c.write(i, d)
    assert c.read(i) == d, i
assert [x["size"] for x in c.files()] == [96, 0, 0, 0, 5032, 0, 0, 32768]
c.delete(4)
bad = bytearray(smp(5000, b"x")); bad[0] ^= 1
for d in (bytes(bad),):                  # not a sample: refused, the slot stays empty
    try: c.write(2, d); ok = False
    except C.CompanionError: ok = True
    assert ok
assert [x["size"] for x in c.files()] == [96, 0, 0, 0, 0, 0, 0, 32768]
L.close()
print("ALL PASS: samples sent, read back, deleted, a bad one refused")
