# SPDX-License-Identifier: GPL-3.0-only
"""Cuts the Synthfarm field recordings into the lumps on the website, and measures every one of them.
Usage: python -I tools/samples.py sanples/samples.zip   (needs numpy, scipy, ffmpeg)
Writes site/sounds/{start,bag}.mp3, site/sounds/sounds.json and docs/samples.md."""
import io, json, os, subprocess, sys, wave, zipfile
import numpy as np
from scipy import signal
R, ROOT = 32000, os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
# pad: (kind, start s, length s, high-pass Hz, gate). Kinds pick the little picture. Change a kind or a time here, run again.
START = {'C02': ('hen', 3.80, .95, 200, 2), 'D02': ('bell', 2.69, 1.41, 200, 1.5), 'C09': ('knock', 11.77, .34, 60, 1.2), 'D10': ('glass', 6.50, 1.05, 200, 2), 'A11': ('crackle', 19.23, .88, 200, 2),
         'D14': ('squeak', 11.58, 1.38, 200, 2), 'D06': ('hum', 11.0, 1.7, 45, 0), 'B06': ('snap', 5.84, .40, 200, 2), 'D11': ('coin', 9.0, 1.0, 200, 2), 'C15': ('scrape', 8.40, 1.2, 200, 2)}
BAG = {'C01': ('hen', 19.77, .66, 200, 2), 'B14': ('hen', 6.6, 1.0, 200, 2), 'B16': ('hen', 2.30, 1.13, 200, 2), 'A01': ('bird', 1.53, 1.26, 500, 2.5), 'D03': ('bell', 3.60, 1.29, 200, 2), 'D01': ('bell', 8.0, 1.2, 250, 2),
       'C04': ('glass', 2.30, .60, 200, 2), 'D13': ('coin', 1.79, 1.33, 200, 2), 'C05': ('knock', 2.06, .34, 60, 1.2), 'C06': ('knock', 2.72, .34, 60, 1.2), 'D07': ('knock', 8.15, .34, 60, 1.2), 'B08': ('knock', 6.24, .34, 60, 1.2),
       'D04': ('knock', 5.60, .60, 60, 1.2), 'A08': ('crackle', 4.07, 1.21, 200, 2), 'A13': ('crackle', 13.47, 1.2, 200, 2), 'B11': ('crackle', 5.83, .59, 200, 2), 'B13': ('crackle', 4.76, 1.41, 200, 2), 'C13': ('crackle', 2.79, .54, 200, 2),
       'D05': ('crackle', 14.3, 1.2, 200, 2), 'D15': ('crackle', 2.83, 1.13, 200, 2), 'D16': ('crackle', 4.53, 1.25, 200, 2), 'D12': ('zip', 5.30, .7, 200, 2), 'A10': ('zip', 4.80, .55, 200, 2), 'D09': ('zip', 1.72, .55, 200, 2),
       'A15': ('squeak', 15.88, .66, 200, 2), 'C14': ('snap', 4.42, .40, 200, 2), 'A16': ('scrape', 10.4, 1.1, 200, 2), 'B05': ('bird', 3.76, 1.2, 300, 2),
       'C11': ('horn', .56, 1.35, 120, 1.5), 'C10': ('horn', 4.4, 1.4, 60, 0), 'B10': ('hum', .96, 1.4, 45, 0), 'C03': ('hum', 1.6, 1.4, 60, 1)}
BACK = {'D14', 'B16', 'D03'}                             # these face the wrong way
# What each one probably is: macOS's built-in sound classifier plus reading the spectrogram. Nobody has corrected these by ear yet.
GUESS = dict(A01='birds, over a low hum', A02='low honks or a brassy drone; maybe a voice', A03='a far-off horn or train, and hum', A04='a quiet room, a buzz', A05='room hum, faint chirps', A06='room hum, one soft knock', A07='room hum',
  A08='crumpling, then tearing', A09='crumpling over a steady whine', A10='four big rips or puffs', A11='crumpling, close to fire crackle', A12='low thumps, something hooting', A13='long dry crumpling, a crow?', A14='the quietest room, faint hiss',
  A15='scraping or sawing with a squeak', A16='sawing or writing, rhythmic', B01='a passing plane or engine', B02='crumpling, and probably somebody talking', B03='breathing or a door, far off', B04='a zip, and maybe somebody talking', B05='soft ticking, then bubbling',
  B06='two thumps, a sliding squeak, a finger snap', B07='an engine hum, a small clink', B08='steady knocks', B09='bumps on the mic, low', B10='a deep drone near 105 Hz', B11='crisp crackles in bursts', B12='a rush like a flush, then rumble', B13='stomping on leaves or gravel',
  B14='a hen', B15='the same file as B12', B16='a hen, then a bump', C01='a hen, loud and close', C02='a hen: ten clucks and a shout', C03='wind or a low pipe', C04='cutlery or a pan, three hits', C05='wooden knocks', C06='wooden knocks, fading', C07='a long horn, or a quack, or somebody',
  C08='clanks and oinks; maybe a voice', C09='a run of wooden knocks', C10='a motorbike or truck', C11='a vehicle horn', C12='a vehicle horn, short', C13='snapping twigs', C14='snaps and a horn far off', C15='rhythmic scraping', C16='a horn and a door, far off', D01='a chime near the mic',
  D02='a bell, ringing', D03='a small bell, plucked', D04='a drawer or lid, heavy', D05='long paper tearing', D06='a huge low drone', D07='eight single knocks', D08='squeaks like a pump or a bird, or laughter', D09='thumps and tearing', D10='glasses clinking', D11='coins, then a crash of cutlery',
  D12='a zip, back and forth', D13='coins or keys rattling', D14='a singing squeak', D15='snapping and typing', D16='tearing, steady')

def load(z, p):
    w = wave.open(io.BytesIO(z.read(p + '.wav'))); b = np.frombuffer(w.readframes(w.getnframes()), np.uint8).reshape(-1, 3)
    x = ((b[:, 0].astype(np.int32) << 8 | b[:, 1].astype(np.int32) << 16 | b[:, 2].astype(np.int32) << 24) >> 8).reshape(-1, w.getnchannels()) / 2**23
    return x[:, 0], bool((x == x[:, :1]).all()), w.getframerate()
def clean(x, hp, gate):
    y = signal.sosfiltfilt(signal.butter(4, hp, 'hp', fs=R, output='sos'), x)
    if not gate: return y
    _, _, S = signal.stft(y, R, nperseg=1024, noverlap=768); A = abs(S); N = np.percentile(A, 20, axis=1, keepdims=True)
    G = signal.convolve2d(np.clip(1 - gate * N / (A + 1e-9), .06, 1), np.ones((3, 3)) / 9, mode='same', boundary='symm')
    return signal.istft(S * G, R, nperseg=1024, noverlap=768)[1][:len(x)]
def cut(x, spec):
    kind, t, s, hp, gate = spec; y = clean(x, hp, gate); z = y[int(t * R):int((t + s) * R)].copy()
    if gate: z = np.tanh(z / np.sqrt((np.sort(abs(z))[-len(z) // 3:] ** 2).mean()) * (.35 if kind != 'crackle' else .5))      # lift the body, keep the snap
    z *= .8 / abs(z).max(); a, m = 96 if gate else 800, min(len(z) // 3, 2400); z[:a] *= np.linspace(0, 1, a); z[-m:] *= np.linspace(1, 0, m) ** 2
    return z
def pitch(z):                                            # strongest steady pitch between 55 and 1200 Hz, or None
    best = []
    for i in range(0, max(1, len(z) - 2048), 512):
        s = z[i:i + 2048] * np.hanning(len(z[i:i + 2048]))
        if np.sqrt((s**2).mean()) < .05: continue
        ac = np.fft.irfft(abs(np.fft.rfft(s, 8192)) ** 2); ac /= ac[0]; k0 = int(np.argmax(ac[:600] < 0)) or 600
        if k0 >= 560: continue
        k = max(26, k0); k += int(np.argmax(ac[k:600])); best.append((ac[k], R / k))
    g = [h for c, h in best if c > .7]
    return np.median(g) if len(g) >= max(3, len(best) * .4) and np.median(g) < 1180 else None
def note(hz): m = round(69 + 12 * np.log2(hz / 440)); return f"{'C C# D D# E F F# G G# A A# B'.split()[m % 12]}{m // 12 - 1}"

z = zipfile.ZipFile(sys.argv[1]); pads = sorted(n[:-4] for n in z.namelist() if n.endswith('.wav') and '/' not in n); raw, rows, clips = {}, [], {}
for p in pads:
    x, mono, sr = load(z, p); raw[p] = x; y = signal.resample_poly(x, 2, 3) if sr == 48000 else signal.resample_poly(x, R, sr)
    v = signal.sosfiltfilt(signal.butter(4, 120, 'hp', fs=R, output='sos'), y); H = 320; n = len(v) // H; e = np.sqrt((v[:n * H].reshape(n, H) ** 2).mean(1)); db = lambda q: 20 * np.log10(q + 1e-9)
    lo = np.sqrt(((y - v) ** 2).mean()); f, P = signal.welch(v, R, nperseg=4096); spec = START.get(p) or BAG.get(p); tone = ''
    if spec: clips[p] = c = cut(y, spec); h = pitch(c); tone = f'{h:.0f} Hz ({note(h)})' if h else ''
    rows.append((p, len(x) / sr, db(abs(x).max()), db(np.sqrt((y ** 2).mean())), db(np.percentile(e, 10)), db(np.percentile(e, 99)) - db(np.percentile(e, 10)), (f * P).sum() / P.sum(), db(lo) - db(np.sqrt((v ** 2).mean())), tone, spec, mono))
def sprite(name, specs):
    at, out, meta = .3, [np.zeros(int(.3 * R))], []; out[0][int(.1 * R):int(.1 * R) + 16] = .95      # a tick to line up with, since MP3 decoders disagree about where a file starts
    for p, s in specs.items():
        c = clips[p]; meta.append({'pad': p, 'kind': s[0], 'at': round(at - .1, 5), 'len': round(len(c) / R, 5), **({'back': True} if p in BACK else {})}); out += [c, np.zeros(int(.15 * R))]; at += (len(c) + int(.15 * R)) / R
    a = (np.concatenate(out) * 32767).astype(np.int16).tobytes()
    subprocess.run(['ffmpeg', '-v', 'error', '-y', '-f', 's16le', '-ar', str(R), '-ac', '1', '-i', '-', '-b:a', '96k', f'{ROOT}/site/sounds/{name}.mp3'], input=a, check=True); return meta
info = {'start': sprite('start', START), 'bag': sprite('bag', BAG)}; json.dump(info, open(f'{ROOT}/site/sounds/sounds.json', 'w'), separators=(',', ':'))
same = {}; [same.setdefault(raw[p].tobytes(), []).append(p) for p in pads]; dup = [' = '.join(v) for v in same.values() if len(v) > 1]
with open(f'{ROOT}/docs/samples.md', 'w') as o:
    o.write(f"""# The Synthfarm recordings

{len(pads)} recordings made at [Synthfarm](https://synthfarm.in/) 2026, {sum(r[1] for r in rows) / 60:.0f} minutes in all. {len(START)} of them start on the website's playground and {len(BAG)} more are in the bag.
Made by `tools/samples.py`; change a picture or a cut there and run it again.

- **Format:** 48 kHz, 24 bit, stereo. {'Left and right are identical in every file, so they are really mono.' if all(r[10] for r in rows) else 'Some are true stereo.'} Same file twice: {', '.join(dup) or 'none'}.
- **What it probably is** is a guess from macOS's built-in sound classifier (offline) plus the spectrograms. Nobody has corrected it by ear yet.
- **Stands out by** is how far the loudest moments rise above the background. Under 12 dB there is more room than sound.
- **Rumble** is everything under 120 Hz compared with the rest. Above 0 dB, rumble wins.
- **For the site** each clip was trimmed, high-passed, cleaned against its own quietest moments (not the hums) and levelled.
- **Left out:** B02 and B04 because the classifier heard talking, A02, C07, C08 and D08 because it half heard a voice or a laugh, the rest because they are mostly room. Nobody's voice was used on purpose; a human should still listen before publishing.

| Pad | Seconds | Peak dB | Average dB | Stands out by dB | Centre Hz | Rumble dB | Probably | On the site as | Pitch of the cut |
|---|---|---|---|---|---|---|---|---|---|
""")
    for p, s, pk, rms, fl, st, cen, rum, tone, spec, _ in rows: o.write(f"| {p} | {s:.1f} | {pk:.0f} | {rms:.0f} | {st:.0f} | {cen:.0f} | {rum:+.0f} | {GUESS.get(p, '')} | {(spec[0] + (' (start)' if p in START else '')) if spec else ''} | {tone} |\n")
print(len(START), len(BAG), [(p, note_) for p, *_, note_, s, m in rows if note_])
