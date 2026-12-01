# How SpaceCRUD works

Start at the top. Each part only needs the one before it. Nothing here assumes you have built a synth.
The website (`site/`) has live versions of most of these pictures.

## 1. Sound is a list of numbers

A microphone measures the air 32,000 times a second and writes each measurement down. One measurement is a
**sample**. Play the list back through a speaker and you hear the room again. Change the list on the way and you
have an instrument.

```
air -> 2 mics -> ES7210 -> ESP32-S3 -> ES8311 -> NS4150B -> speaker -> air
                (measures)  (that's us) (numbers   (amplifier)
                                         to volts)
```

The chips talk over three kinds of wire: **I2S** for sound, **I2C** for settings and sensors, **QSPI** for pixels.

| Chip | Job | Where in the code |
|---|---|---|
| ESP32-S3 | Two cores, 8 MB PSRAM, 32 MB flash | everywhere |
| ES7210 | Microphones in | `src/board/codec.cpp` |
| ES8311 + NS4150B | Speaker out | `src/board/codec.cpp` |
| FT3168 | Touch | `src/board/sensors.cpp` |
| QMI8658 | Tilt and shake (accelerometer only) | `src/board/sensors.cpp` |
| AXP2101 | Battery | `src/board/sensors.cpp` |
| CO5300 | AMOLED, 410x502 | `src/ui/ui.cpp` |

## 2. The engine (`src/engine/`)

Plain C++ that knows nothing about the board. Give it 64 microphone samples and it hands back 64 samples of sound.
That is why the same files run on the watch, in the browser and in the tests.

**Wavetables** (`wavetable.*`, `voice.h`). One wiggle repeated hundreds of times a second is a note. A wavetable
holds six wiggles and slides between them. Each is stored seven times, from detailed to simple, because a wiggle
with more detail than the samples can hold turns into wrong notes (**aliasing**). A **voice** is two slightly
detuned oscillators, a fade in and out, and a filter.

**Drift** (`generator.h`). A random walk picks notes from one of five scales and six voices play them. Shaking
picks a new walk.

**Recording.** Up to 60 seconds go into PSRAM. When it stops, the "Weaving" screen covers three jobs: measure how
loud it was (so a whisper is still usable), find a repeating wiggle in each sixth of it and build a fresh wavetable
for Drift, and note where sounds start, for Scrap. Silence leaves Drift's built-in wavetable alone.

**Grain** (`grains.h`). Crumbs of 0.08 to 0.43 s, up to 16 at once, each faded at both ends so they blur together.
Some are pitched by an octave or a fifth. About one in five plays backwards.

**Mangle** (`fx.h`). *Crush* keeps fewer samples and rounds them off. *Drive* turns it up until it clips, then folds
the peaks back over. Raw tape bypasses both.

**Scrap** (`scrap.*`). Each knob click picks a 2 s window, preferring loud moments, and scatters pieces over 16
steps in three layers: Bed (long), Beat (short), Ghost (shifted or reversed). The random numbers only move forward,
so no loop comes back. *Root* keeps pitches musical, *Random* does not.

After the world comes the same chain for everyone:

```
world -> tilt filter -> echo -> reverb -> high-pass 170 Hz -> leveler -> limiter -> volume
```

The speaker can't play below 170 Hz, so asking it to only makes it rattle. The **limiter** looks one block (2 ms)
ahead and ducks before a peak arrives. An earlier version saturated loud chords instead and measured 40 dB dirtier.

## 3. Two brains, one deadline

| | Core 1, the musician | Core 0, the artist |
|---|---|---|
| Job | 64 samples every 2 ms | touch, buttons and tilt about every 8 ms, screen about 30 times a second |
| If late | you hear a click | nobody minds |
| Measured | 0.1 to 0.7 ms per block on average | 29 to 38 fps |

They share small values through atomics: controls one way, status the other. Nothing on the audio side waits for a
lock, allocates memory or writes to flash. Saving the volume *does* write to flash, which can stall the chip, so the
sound fades out first.

Sound must stay three blocks ahead of the speaker. Without that lead, each block's first samples went out as
silence, 500 times a second: a rustle on loud notes, and **no error counter noticed**. Read the timing section of the
[readme](../readme.md) before touching `audio_io.cpp`.

## 4. The UI framework (`src/ui/`)

Home-made and tiny: about 90 lines of drawing tools (`gfx.*`) and one file of screens (`scenes.cpp`).

```
Control (hands) -> Engine (sound) -> fillView (state) -> scenes::draw (picture) -> panel / browser / GIF
```

**A small canvas.** 205x251 pixels, one byte each, 51 KB, in fast internal memory. A byte is a colour *number*.

**24 colours.** `kRgb` in `gfx.h`. Black is off on an AMOLED, so it vanishes into the watch. Please keep edges black
or fully covered by a scene: no bars.

**Dither.** `bayer(x, y)` is a 4x4 pattern of thresholds. Comparing a smooth value with it mixes two colours into a
blend. The planet, the haze and the knob use it.

**Letters.** One 5x7 alphabet, capitals only. `text`, `center`, `centerInk` (outlined). The website's headings are
the same letters turned into a font by `tools/font.py`.

**The kit.**

| Piece | Call | For |
|---|---|---|
| Panel | `cham`, `chamLine` | Rectangle with cut corners: the shape behind everything |
| Console | `console` | Bezel, rivets, window. Shared by Mangle and Scrap |
| Plate | `plate` | Button that says what it is; tap to flip |
| Meter | `meter` | Name plus ten lamps; slide sideways |
| Knob | `knob` | Eight flat faces, light fixed at top left |
| Iris | `octa` | Stacked octagons, opens with the mics |

**On to the glass.** `ui.cpp` looks each byte up in a table holding *two* ready-made pixels, writes each row twice,
and so turns 205x251 into 410x502. The whole screen is sent every frame, because panel memory that is never written
isn't black.

**Rounded corners.** The glass hides the corners, so keep text about 20 pixels in. The previews mask them with a
50 pixel radius, which is our estimate.

**Hands.** `control.cpp` decides what a touch means. In Mangle and Scrap a touch belongs to whatever it landed on
until it lifts, so you can slide off a meter without poking something else. Positions come from the layout constants
in `scenes.h`, so picture and touch can't disagree.

### Add your own screen

1. Write `void myscene(Cv& c, const View& v)` in `scenes.cpp` and call it from `draw`.
2. Need new state? Add it to `View` and fill it in `view.cpp`.
3. Needs sound? Add to `enum class Scene` in `engine.h`, and a case in `Engine::process`.
4. Needs touch? Handle it in `Control::step`.
5. Add it to `test/host/ui.cpp` and run `./test/host/ui.sh`. You never need the watch to see it.

## 5. The simulator (`web/`)

`web/sim.cpp` wraps the engine, gestures and screens in a few C calls and compiles to one 80 KB WebAssembly file with
no imports. The page runs one copy for hands and picture. The browser's audio thread runs another for sound, and they
swap small messages. Browsers rarely run at 32 kHz, so a windowed-sinc resampler sits at the edge.

Different from the watch: the speaker's character, the tilt direction on phones, a made-up battery level, a "Weaving"
screen that lingers on purpose, and recording: a tap on BOOT asks for the browser's microphone, and only starts once
it is really open. The microphone is let go when the recording stops.

## 6. The playground (`site/`)

The website is a table of found things. Only the watch on it runs the firmware; the playground is the website's own toy.

- **A sound becomes a lump** (`lumps.js`). Its outline is the loudness, walked once around. Rough sounds make rough
  lumps, and sudden moments leave craters. Lit from one side, drawn in the watch's 24 colours and dither.
- **Near is big and low, far is tiny and high.** One drag sets size and pitch, snapped to a five-note scale.
- **Lumps that touch are a band.** Small ones play often, big ones rarely, on a 16 step loop.
- **Backwards lumps** are lit from the other side, so their shadow points the wrong way.
- **The ear** comes after the sound. With permission, the page remembers the last five seconds, draws them on the
  button, and a press cuts out the last thing that happened. Nothing is sent or saved.
- **The lumps you start with** were recorded at Synthfarm 2026, and the bag holds 32 more. See [samples.md](samples.md).
- **Hardly any words** (`icons.js`, `coach.js`). Pictures are 12 by 12 pixels, typed as text. A ghost hand shows the
  next thing to try and leaves once you have done it. Screen readers still get words.
- **Thumps.** Android buzzes through `navigator.vibrate`. iPhones don't have it, so a hidden switch is flipped for its
  tick, best effort. Nothing buzzes while the microphone is open.
- **Feed the watch** by dropping a lump on it. It becomes the tape, through the same weaving step as a recording.
