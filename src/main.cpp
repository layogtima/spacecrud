// SPDX-License-Identifier: GPL-3.0-only
#include <Arduino.h>
#include <Wire.h>
#include <esp_heap_caps.h>
#include "board/audio_io.h"
#include "board/codec.h"
#include "board/pins.h"
#include "board/sensors.h"
#include <Preferences.h>
#include "engine/engine.h"
#include "ui/ui.h"
#ifndef WS_BOOT_VOLUME
#define WS_BOOT_VOLUME 0.8f
#endif
// Core 1: audio, plus low-priority wavetable building while audio is muted.
// Core 0: control (sole I2C owner after setup) and display.
static ws::Engine eng;
static ui::Control ctl(eng.c, eng.st);
static std::atomic<uint32_t> frames{0};

static void audioCb(const int16_t* mic, float* out) { eng.process(mic, out); }

static void buildTask(void*) {            // low priority: turn a finished take into a wavetable
  for (;;) {
    if (ctl.cap() == ws::Cap::Building) {
      const uint32_t t = millis();
      eng.finishTake();
      Serial.printf("[take] %d samples, wavetable in %lu ms\n", eng.st.takeLen.load(), millis() - t);
    }
    vTaskDelay(pdMS_TO_TICKS(20));
  }
}
static void displayTask(void*) {
  int shown = -1;
  for (;;) {
    const int want = millis() - ctl.lastInput.load() > 45000 ? 45 : 150;
    if (want != shown) { shown = want; ui::brightness(want); }   // only this task touches the panel
    ui::frame(eng, ctl.info); frames.fetch_add(1); vTaskDelay(1);
  }
}

// Volume lives in flash. Flash writes can stall audio, so fade out, write, fade back.
static void saveVolume() {
#ifndef WS_QUIET
  eng.c.mute.store(true);
  for (int i = 0; i < 30 && eng.st.gain.load() > 0.002f; ++i) vTaskDelay(pdMS_TO_TICKS(5));
  Preferences p;
  if (p.begin("wavesynth")) { if (fabsf(p.getFloat("vol", -1) - ctl.volPos) > 0.004f) p.putFloat("vol", ctl.volPos); p.end(); }
  eng.c.mute.store(false);
#endif
}

static void serialCommands() {
  while (Serial.available()) {
    switch (Serial.read()) {
      case 's': ctl.nextScene(); break;
      case 'c': ctl.toggleCapture(); break;
      case 'm': eng.c.raw.store(!eng.c.raw.load()); break;
      case 'r': eng.c.seed.store(esp_random()); break;
      case 'n': eng.c.dial.fetch_add(1); ctl.info.dial += 1 / 24.0f; break;
      case 'x': eng.c.texture.store(!eng.c.texture.load()); break;
      case 'p': eng.c.root.store(!eng.c.root.load()); break;
      case 'L': eng.master().bypassLevel = !eng.master().bypassLevel; break;
      case 'K': eng.master().bypassKnee = !eng.master().bypassKnee; break;
      case 'f': audioToneHz.store(audioToneHz.load() >= 1760 ? 110 : audioToneHz.load() * 2); Serial.printf("[tone] %.0f Hz\n", audioToneHz.load()); break;
      case 'a': audioToneAmp.store(audioToneAmp.load() >= 0.8f ? 0.03f : audioToneAmp.load() * 2); Serial.printf("[tone] amp %.2f\n", audioToneAmp.load()); break;
      case 'l': audioLoopback(); break;
      case 'w': audioStallMs.store(40); break;
      case 'k': { static bool low = false; low = !low; codecMicGain(low ? 0 : 10); Serial.printf("[mic] gain %s\n", low ? "0 dB" : "30 dB"); break; }
      case 'q': audioRamp.store(!audioRamp.load()); break;
      case 'g': audioGate.store(!audioGate.load()); break;
      case 't': ctl.benchTouch = !ctl.benchTouch; eng.c.touched.store(ctl.benchTouch); eng.c.x.store(0.9f); eng.c.y.store(0.95f); break;
      case '+': eng.c.volume.store(min(1.0f, eng.c.volume.load() + 0.1f)); break;
      case '-': eng.c.volume.store(max(0.0f, eng.c.volume.load() - 0.1f)); break;
      case 'z': audioStats.worstUs = 0; audioStats.txUnder = 0; audioStats.rxOver = 0; audioStats.realigns = 0; audioStats.blocks = 0; break;
      case 'D': {                          // dump the loopback buffer
        int n = 0; const uint8_t* p = reinterpret_cast<const uint8_t*>(audioLoopData(&n));
        if (!p) break;
        Serial.printf("\nTAKE %d\n", n);
        for (int left = n * 2; left > 0;) { const int k = Serial.write(p, min(left, 1024)); if (k > 0) { p += k; left -= k; } else vTaskDelay(1); }
        Serial.print("\nEND\n");
        break;
      }
      case 'd':                            // dump the take as raw int16
        if (ctl.cap() == ws::Cap::Idle) {
          const int n = eng.st.takeLen.load();
          Serial.printf("\nTAKE %d\n", n);
          const uint8_t* p = reinterpret_cast<const uint8_t*>(eng.take());
          for (int left = n * 2; left > 0;) {
            const int k = Serial.write(p, min(left, 1024));
            if (k > 0) { p += k; left -= k; } else vTaskDelay(1);
          }
          Serial.print("\nEND\n");
        }
        break;
    }
  }
}
static void report() {
  static uint32_t lastF = 0, lastT = 0;
  const uint32_t now = millis(), f = frames.load();
  const uint32_t n = audioStats.n.exchange(0), sum = audioStats.sumUs.exchange(0);
  Serial.printf("[stat] t=%lus scene=%d cap=%d blocks=%lu under=%lu over=%lu realign=%lu avg=%luus worst=%luus micL=%.0f micR=%.0f "
                "level=%.3f notes=%lu take=%d fps=%.1f draw=%luus push=%luus heap=%u psram=%u bat=%d usb=%d tperr=%lu tprst=%lu rst=%d vol=%.2f tilt=%.2f,%.2f raw=%d\n",
                now / 1000, eng.c.scene.load(), eng.st.cap.load(), audioStats.blocks.load(), audioStats.txUnder.load(),
                audioStats.rxOver.load(), audioStats.realigns.load(), n ? sum / n : 0, audioStats.worstUs.load(), audioStats.micL.load(),
                audioStats.micR.load(), eng.st.level.load(), eng.st.notes.load(), eng.st.takeLen.load(),
                (f - lastF) * 1000.0f / max<uint32_t>(1, now - lastT), ui::lastDrawUs, ui::lastPushUs,
                heap_caps_get_free_size(MALLOC_CAP_INTERNAL), heap_caps_get_free_size(MALLOC_CAP_SPIRAM),
                ctl.info.battery, ctl.info.usb, touchErrors, touchResets, int(esp_reset_reason()), eng.c.volume.load(), eng.c.tiltX.load(), eng.c.tiltY.load(), eng.c.raw.load());
  lastF = f; lastT = now;
}

static void controlTask(void*) {
  uint32_t lastImu = 0, lastBat = 0, lastRep = 0, quietAt = 0;
  bool ampOn = false;
  for (;;) {
    ui::Input in;
    const uint32_t now = in.now = millis();
    const Touch t = touchRead();
    in.down = t.down; in.x = t.x; in.y = t.y;
    in.boot = digitalRead(pin::BOOT) == LOW; in.pwr = digitalRead(pin::PWR) == HIGH;
    if (now - lastImu >= 20) { lastImu = now; in.imu = imuRead(in.a); }
    in.rnd = esp_random();
    ctl.step(in);
    if (ctl.saveVolume) { ctl.saveVolume = false; saveVolume(); }
    // The amp goes off while the mics are live, after the engine has faded out.
    const bool rec = ctl.cap() == ws::Cap::Recording || ctl.cap() == ws::Cap::Building;
    if (rec) quietAt = now;
    const bool want = !rec && (quietAt == 0 || now - quietAt > 60) && now > 400;
    if (want != ampOn) { ampOn = want; digitalWrite(pin::PA, want ? HIGH : LOW); }
    if (now - lastBat > 4000 || !lastBat) { lastBat = now; ctl.info.battery = batteryPercent(); ctl.info.usb = onUsbPower(); }
    if (now - lastRep > 5000) { lastRep = now; report(); }
    serialCommands();
    vTaskDelay(pdMS_TO_TICKS(8));
  }
}

void setup() {
  Serial.begin(115200);
  Serial.setTxTimeoutMs(5);                // never stall when nobody is listening
  delay(300);
  pinMode(pin::BOOT, INPUT_PULLUP); pinMode(pin::PWR, INPUT);
  Serial.printf("\n[boot] SpaceCRUD, reset reason %d, flash %lu MB, psram %lu KB\n", int(esp_reset_reason()), ESP.getFlashChipSize() >> 20, ESP.getPsramSize() >> 10);
  auto* take = static_cast<int16_t*>(heap_caps_malloc(ws::kTakeSamples * 2, MALLOC_CAP_SPIRAM));
  auto* delayBuf = static_cast<float*>(heap_caps_malloc(ws::kDelaySamples * 4, MALLOC_CAP_SPIRAM));
  Serial.printf("[mem] take=%s delay=%s\n", take ? "ok" : "FAIL", delayBuf ? "ok" : "FAIL");
  Wire.begin(pin::SDA, pin::SCL, 400000);
  sensorsBegin();
  Serial.printf("[audio] i2s=%s\n", audioClocksBegin() ? "ok" : "FAIL");
  codecBegin();
  Serial.printf("[display] %s\n", ui::begin() ? "ok" : "FAIL");
  ctl.setVolume(sqrtf(WS_BOOT_VOLUME));
#ifndef WS_QUIET
  { Preferences p; if (p.begin("wavesynth", true)) { const float v = p.getFloat("vol", -1); if (v >= 0.05f && v <= 1) ctl.setVolume(v); p.end(); } }
#endif
  eng.c.seed.store(esp_random());
  const uint32_t t = millis();
  eng.init(take, take ? ws::kTakeSamples : 0, delayBuf, ws::kDelaySamples);
  audioLoopBegin();
  Serial.printf("[engine] tables in %lu ms, engine %u bytes\n", millis() - t, sizeof(eng));
  audioStart(audioCb);
  xTaskCreatePinnedToCore(controlTask, "control", 8192, nullptr, 5, nullptr, 0);
  xTaskCreatePinnedToCore(buildTask, "build", 6144, nullptr, 1, nullptr, 1);   // core 0 is busy pushing pixels
  xTaskCreatePinnedToCore(displayTask, "display", 8192, nullptr, 2, nullptr, 0);
}
void loop() { vTaskDelay(portMAX_DELAY); }
