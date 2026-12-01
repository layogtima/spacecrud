#!/usr/bin/env python3
"""speaker.py PORT: sweep tone level and pitch, print distortion as heard by the mics."""
import sys, time, re, serial
s = serial.Serial(sys.argv[1], 115200, timeout=0.2)
def cmd(c, pat=None, t=5):
    s.reset_input_buffer(); s.write(c.encode()); b = b''; e = time.time() + t
    while pat and time.time() < e:
        b += s.read(512); m = re.search(pat, b)
        if m: return m.group(0).decode(errors='replace').strip()
    if pat: return 'no reply to ' + c
    time.sleep(0.15)
for _ in range(10): cmd('-')
for want in range(2):
    r = cmd('k', rb'\[mic\][^\n]*dB'); print(r)
    if '0 dB' in r and '30' not in r: break
for a in range(5):
    for f in range(5):
        cmd('f', rb'\[tone\][^\n]*Hz'); print(cmd('l', rb'\[loop\][^\n]*\n'), flush=True)
    print(cmd('a', rb'\[tone\] amp[^\n]*\n'))
print(cmd('k', rb'\[mic\][^\n]*dB'))
for _ in range(9): cmd('+')
