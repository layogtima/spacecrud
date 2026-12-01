#!/usr/bin/env python3
"""Talk to the board: ser.py PORT SECONDS [AT:CMD ...]  e.g. ser.py /dev/cu.usbmodem1101 20 5:s 10:c
--reset restarts it first so boot messages are seen."""
import sys, time, serial
reset = '--reset' in sys.argv
a = [x for x in sys.argv[1:] if x != '--reset']
port, secs = a[0], float(a[1])
cmds = sorted((float(x.split(':')[0]), x.split(':')[1]) for x in a[2:])
s = serial.Serial(port, 115200, timeout=0.1)
if reset:
    s.dtr = False; s.rts = True; time.sleep(0.2); s.rts = False
t0 = time.time()
while time.time() - t0 < secs:
    while cmds and time.time() - t0 >= cmds[0][0]:
        c = cmds[0][1]
        try: s.write(c.encode())
        except (serial.SerialException, OSError):
            print('!!! port lost, reopening'); time.sleep(0.5)
            try: s = serial.Serial(port, 115200, timeout=0.1)
            except Exception: pass
            break
        cmds.pop(0); print(f'>>> {c}')
    try:
        d = s.read(4096)
    except (serial.SerialException, OSError):
        print('!!! port lost, reopening'); time.sleep(0.5)
        try: s = serial.Serial(port, 115200, timeout=0.1)
        except Exception: pass
        continue
    if d: sys.stdout.write(d.decode(errors='replace')); sys.stdout.flush()
