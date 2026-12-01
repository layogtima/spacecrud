# SpaceCRUD

**Wrist-synth for all ages!**

<img src="site/img/tour.gif" width="205" alt="SpaceCRUD cycling through its scenes"> 

Record your voice, your dog, the rain. Mix them all up. Make music. Built on a
[Waveshare ESP32-S3-Touch-AMOLED-2.06](https://docs.waveshare.com/ESP32-S3-Touch-AMOLED-2.06), at [Synthfarm](https://synthfarm.in/) 2026.

- **Play it without a watch:** [spacecrud.layogtima.com](https://spacecrud.layogtima.com/), or `python3 -m http.server -d site` and http://localhost:8000
- **How it works, from zero:** [docs/how-it-works.md](docs/how-it-works.md)
- **See the real one:** [a 73 second film](site/img/real.mp4)

## Four worlds

| <img src="site/img/drift.gif" width="160" alt="Drift"> | <img src="site/img/grain.gif" width="160" alt="Grain"> | <img src="site/img/mangle.gif" width="160" alt="Mangle"> | <img src="site/img/scrap.gif" width="160" alt="Scrap"> |
|---|---|---|---|
| **Drift** plays itself while you stare at the dunes | **Grain** crumbles your recording into sparks | **Mangle** is your recording after a rough landing | **Scrap** deals a new loop with every click. No going back |

## Playing it

| Do this | Get this |
|---|---|
| Tap record/volume (top button, BOOT) | Start / stop recording (up to 60 s; the speaker hushes meanwhile) |
| **Hold record/volume, slide up / down** | **Volume** (remembered) |
| Tap mod/power (bottom button, PWR) | Next world |
| Hold mod/power, ~6 s | Off (hardware) |
| Drag, in Drift | Sideways: shape of the sound. Up: brighter and busier |
| Drag, in Grain | Sideways: which moment. Up: more crumbs |
| Tilt left / right | Pitch, everywhere (tape speed in Mangle) |
| Tilt forward / back | Filter, everywhere: darker one way, thinner the other |
| Shake | New random pattern (not in Scrap) |

Mangle and Scrap share one console:

| | Mangle | Scrap |
|---|---|---|
| Tap a red plate | Mangled / raw tape | Rhythm / texture, root / random pitch |
| Middle | Slide: crush (sideways) and drive (up). Stays put | Turn the knob: each click deals a new 2 s loop |
| Slide a green meter | Crush, drive, rate | Level of Bed, Beat, Ghost |

<img src="site/img/record.gif" width="140" alt="Recording"> <img src="site/img/volume.gif" width="140" alt="Volume"> <img src="site/img/tilt.gif" width="140" alt="Tilt"> <img src="site/img/raw.gif" width="140" alt="Raw tape">

Good to know: "level" follows how you hold your arm over about 10 s, and about 35 degrees is full tilt. Raw tape
ignores tilt, and touching Mangle's scope or meters leaves it. With nothing recorded, Scrap plays wavetable plucks.
A recording lives in memory only: **it is lost at power-off**, and a new one replaces it. Recording something
audible also reshapes Drift's wavetable. After 45 s without input the screen dims.

## What's inside

| | |
|---|---|
| Sound | 32 kHz, 16 bit, in blocks of 64 samples (2 ms) on core 1. 0.1 to 0.7 ms of work per block on average |
| Engine | Portable C++: wavetable voices, grains, crush and drive, chance looper, echo, reverb, limiter |
| Picture | 205x251, 24 colours, doubled to 410x502, about 30 fps on core 0 |
| Memory | 60 s of recording in PSRAM. Firmware is about 0.5 MB |
| Simulator | The same engine, gestures and screens, compiled to an 80 KB WebAssembly file |

## Build and flash

The step-by-step version, with ports, backups and fixes, is the website's *make* page. Needs PlatformIO; the ESP32
platform (pioarduino 55.03.39) downloads itself. **Save the stock firmware first** (see
[Restoring](#restoring-the-stock-firmware)).

```sh
git clone https://github.com/layogtima/spacecrud && cd spacecrud
pio run -t upload                  # normal build
pio run -e quiet -t upload         # same firmware, nearly silent at boot, for bench tests
./test/host/run.sh                 # engine and gesture checks on the Mac, renders WAVs to test/host/out
./test/host/ui.sh                  # draws every screen to test/host/out/ui.png
python test/device/ser.py PORT 20 --reset            # watch serial (needs pyserial)
python test/device/take.py PORT 60 out.raw --ramp    # gap-check a full take
```

The website and simulator:

```sh
./web/build.sh                     # site/spacecrud.wasm and palette.css (needs Emscripten 4, e.g. emsdk in ~/emsdk)
./test/host/demo.sh                # films every screen: GIFs and stills in site/img (needs ffmpeg)
python tools/font.py               # site font from the firmware's letters (needs fonttools, brotli)
python -I tools/samples.py sanples/samples.zip   # cuts the Synthfarm recordings (raw recordings aren't in the repository)
node tools/art.mjs                 # app icons and link preview, drawn by the page itself (needs Chrome)
node test/web/parity.mjs           # simulator against the native build, sound and pixels
node test/web/browser.mjs          # plays the real page in headless Chrome
```

`site/` is plain static files with everything already built, so Cloudflare Pages needs no build command: set the
output directory to `site`.

Serial keys: `s` scene, `c` record, `m` raw/mangled, `r` reseed, `+`/`-` volume, `t` fake touch,
`n` dial click, `x` texture, `p` root/random, `g` test tone, `f` tone pitch, `a` tone level, `l` measure
distortion through the mics, `D` dump that, `k` mic gain, `w` force a stall, `L` / `K` bypass leveler / knee, `q` counter instead of mic, `d` dump take, `z` zero the counters.

## Layout

- `src/engine/` portable C++ with no Arduino code: voices, grains, effects, generator
- `src/ui/` `gfx.*` and `scenes.*` draw, `control.*` turns hands into engine controls, `view.*` turns engine state
  into a picture. All portable. `ui.cpp` alone pushes pixels to the panel
- `src/board/` codecs, I2S, sensors
- `web/` simulator source, `site/` the website (`main.js` drawers, `ground.js` the playground, `lumps.js` sound to
  lump, `sim.js` the watch, `worklet.js` sound, `icons.js` pictures, `coach.js` the ghost hand, `sounds/` real recordings), `tools/` font, icons and credits, `test/` host, web and device checks
- Both codecs run at 32 kHz with MCLK = 512 fs. The ES7210 has no 32 kHz setting at 256 fs

## Audio timing: read before touching `audio_io.cpp`

The output must stay a few blocks ahead of the hardware. Without that lead, the start of every block goes out
as zeros 500 times a second, which sounds like a rustle on loud notes **and no underrun is counted**. Check with:

```sh
pio run -e dloop -t upload                        # output looped to input inside the chip
python test/device/speaker.py PORT                # "everything else" should be near -65 dB or lower
pio run -t upload                                 # then flash the normal build again
```

On the normal build the same script measures the real speaker.

## Restoring the stock firmware

Before the first flash, save what is on the board. That file may hold settings such as Wi-Fi credentials, so
**do not publish it** (`backup/` is git-ignored for that reason):

```sh
esptool --chip esp32s3 --port PORT read-flash 0 0x2000000 backup/stock_flash_32MB.bin
```

To go back:

```sh
esptool --chip esp32s3 --port PORT write-flash --flash-mode keep --flash-freq keep --flash-size keep 0x0 backup/stock_flash_32MB.bin
```

Waveshare also publishes a factory image (written at 0x0) in the `firmware` folder of
https://github.com/waveshareteam/ESP32-S3-Touch-AMOLED-2.06

## Later

- **Memory card (no card yet):** save takes as WAV. Use SDMMC 1-bit, CLK 2 / CMD 1 / D0 3, FAT32. Waveshare's
  code uses SDMMC although their wiki says SPI. Needs a PSRAM ring buffer and a low-priority writer
  so card stalls cannot glitch audio.
- MIDI over USB / BLE, presets, looper

## Credits

Built at [Synthfarm](https://synthfarm.in/) 2026. Credit goes to the whole 2026 batch.

<!-- CREDITS START -->
Programmed by [@layogtima](https://layogtima.com/).

Co-designed and playtested by [Sidharth Satheesh](https://open.spotify.com/artist/31NwDAgjxEHfJcbzzeM7VE), [Randi Pontoppidan](https://www.randipontoppidan.com/), [Varundo](https://varundo.com/), [Bombie](https://linktr.ee/Bombiee).
<!-- CREDITS END -->

To add people, edit `site/credits.json` (the website reads it directly), then run `node tools/credits.mjs` to
update this list. Please ask people before listing them.

```json
{ "name": "Name or @handle", "url": "https://..." }
```

Put your own link in `by.url`, and the repository link in `links.source`.

Made by [Absurd Industries](https://absurd.industries/). Scrap's idea (one control, chance, no undo) was inspired by
the [Fieldtone Weaver](https://www.fieldtone.uk/products/weaver-modular); the engine, name and art are our own.

## Licence

GPL-3.0, see [LICENSE](LICENSE). Third-party parts are listed in [NOTICE](NOTICE).
