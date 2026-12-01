#!/usr/bin/env python3
"""take.py PORT SECONDS OUT.raw [--ramp]: record on the board, download the take, check it.
--ramp swaps the mic for a sample counter so any lost or repeated sample shows up exactly."""
import sys, time, re, struct, serial
port, secs, out = sys.argv[1], float(sys.argv[2]), sys.argv[3]; ramp = '--ramp' in sys.argv
s = serial.Serial(port, 115200, timeout=0.2)
def send(c): s.write(c.encode())
def drain(t):
    b = b''; e = time.time() + t
    while time.time() < e: b += s.read(4096)
    return b
if ramp: send('q')
send('c'); log = drain(secs + 1.0)
if secs < 60: send('c')
log += drain(3); m = re.search(rb'\[take\] (\d+) samples', log)
print(m.group(0).decode() if m else 'no [take] line seen')
s.reset_input_buffer(); send('d'); buf = b''; end = time.time() + 120
while time.time() < end:
    buf += s.read(65536); m = re.search(rb'\nTAKE (\d+)\r?\n', buf)
    if m and len(buf) >= m.end() + int(m.group(1)) * 2 + 4: break
if not m: sys.exit('no dump header')
n = int(m.group(1)); d = buf[m.end():m.end() + n * 2]; open(out, 'wb').write(d)
print('samples', n, 'bytes', len(d))
v = struct.unpack(f'<{len(d)//2}h', d); print('peak', max(map(abs, v)))
if ramp:
    send('q'); bad = sum(1 for a, b in zip(v, v[1:]) if (b - a) & 0xFFFF != 1); print('discontinuities', bad)
