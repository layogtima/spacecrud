// SPDX-License-Identifier: GPL-3.0-only
#include "audio_io.h"
#include <Arduino.h>
#include <driver/i2s_std.h>
#include <esp_heap_caps.h>
#include <esp_timer.h>
#include "../engine/config.h"
#include "pins.h"
AudioStats audioStats;
std::atomic<bool> audioGate{false}, audioRamp{false};
std::atomic<int> audioStallMs{0};
std::atomic<float> audioToneHz{440}, audioToneAmp{0.03f};
namespace { constexpr int kLoopN = 16000; int16_t* loopBuf = nullptr; std::atomic<int> loopAt{kLoopN}; }
namespace {
i2s_chan_handle_t tx, rx;
AudioFn fn;
bool IRAM_ATTR onUnder(i2s_chan_handle_t, i2s_event_data_t*, void*) { audioStats.txUnder.fetch_add(1); return false; }
bool IRAM_ATTR onOver(i2s_chan_handle_t, i2s_event_data_t*, void*) { audioStats.rxOver.fetch_add(1); return false; }
void task(void*) {
  static int16_t in[ws::kBlock * 2], io[ws::kBlock * 2], mic[ws::kBlock];
  static float out[ws::kBlock];
  float ph = 0;
  // Keep the output kLead blocks ahead. Without a lead each block is written just as the DMA starts
  // reading it and its first samples go out as zeros, 500 times a second, with no underrun counted.
  constexpr int kLead = 3;
  auto realign = [&] {
    memset(io, 0, sizeof io);
    for (size_t got = 0; i2s_channel_read(rx, in, sizeof in, &got, 0) == ESP_OK;) {}
    for (int i = 0; i < kLead; ++i) { size_t put; i2s_channel_write(tx, io, sizeof io, &put, portMAX_DELAY); }
  };
  realign();
  uint32_t warm = 0, seen = audioStats.txUnder.load() + audioStats.rxOver.load();
  for (;;) {
    // After any stall the lead is gone; restore it, or the fault above would persist.
    const uint32_t faults = audioStats.txUnder.load() + audioStats.rxOver.load();
    if (faults != seen) { realign(); seen = audioStats.txUnder.load() + audioStats.rxOver.load(); audioStats.realigns.fetch_add(1); }
    if (warm < 50 && ++warm == 50) { audioStats.txUnder = 0; audioStats.rxOver = 0; audioStats.worstUs = 0; audioStats.realigns = 0; seen = 0; }
    size_t got = 0;
    if (i2s_channel_read(rx, in, sizeof in, &got, portMAX_DELAY) != ESP_OK) continue;
    const int64_t t0 = esp_timer_get_time();
    float l = 0, r = 0;
    for (int i = 0; i < ws::kBlock; ++i) {
      l = fmaxf(l, fabsf(in[2 * i])); r = fmaxf(r, fabsf(in[2 * i + 1]));
      mic[i] = int16_t((int(in[2 * i]) + in[2 * i + 1]) / 2);
    }
    static uint16_t ramp = 0;
    if (audioRamp.load()) for (int16_t& m : mic) m = int16_t(ramp++);
    int la = loopAt.load();
    if (la < kLoopN) { for (int i = 0; i < ws::kBlock && la < kLoopN; ++i) loopBuf[la++] = mic[i]; loopAt.store(la); }
    audioStats.micL.store(fmaxf(l, audioStats.micL.load() * 0.98f));
    audioStats.micR.store(fmaxf(r, audioStats.micR.load() * 0.98f));
    fn(mic, out);
    if (audioGate.load()) for (float& s : out) {
      s = audioToneAmp.load() * sinf(ph); ph += 2 * PI * audioToneHz.load() / ws::kSampleRate; if (ph > 2 * PI) ph -= 2 * PI;
    }
    for (int i = 0; i < ws::kBlock; ++i) io[2 * i] = io[2 * i + 1] = int16_t(out[i] * 32767.0f);
    const uint32_t us = uint32_t(esp_timer_get_time() - t0);
    if (us > audioStats.worstUs.load()) audioStats.worstUs.store(us);
    audioStats.sumUs.fetch_add(us); audioStats.n.fetch_add(1); audioStats.blocks.fetch_add(1);
    if (const int ms = audioStallMs.exchange(0)) vTaskDelay(pdMS_TO_TICKS(ms));
    size_t put = 0;
    i2s_channel_write(tx, io, sizeof io, &put, portMAX_DELAY);
  }
}
}  // namespace
bool audioClocksBegin() {
  pinMode(pin::PA, OUTPUT); digitalWrite(pin::PA, LOW);
  i2s_chan_config_t cc = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
  cc.dma_desc_num = 6; cc.dma_frame_num = ws::kBlock; cc.auto_clear = true;
  if (i2s_new_channel(&cc, &tx, &rx) != ESP_OK) return false;
  i2s_std_config_t sc = {
    .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(ws::kSampleRate),
    .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO),
    .gpio_cfg = {.mclk = gpio_num_t(pin::MCLK), .bclk = gpio_num_t(pin::BCLK), .ws = gpio_num_t(pin::WS),
                 .dout = gpio_num_t(pin::DOUT), 
#ifdef WS_DLOOP
                 .din = gpio_num_t(pin::DOUT),   // bench: hear our own output digitally, no codec or air
#else
                 .din = gpio_num_t(pin::DIN),
#endif
                 .invert_flags = {}},
  };
  sc.clk_cfg.mclk_multiple = I2S_MCLK_MULTIPLE_512;
  if (i2s_channel_init_std_mode(tx, &sc) != ESP_OK || i2s_channel_init_std_mode(rx, &sc) != ESP_OK) return false;
  i2s_event_callbacks_t cb = {};
  cb.on_send_q_ovf = onUnder;
  i2s_channel_register_event_callback(tx, &cb, nullptr);
  cb = {}; cb.on_recv_q_ovf = onOver;
  i2s_channel_register_event_callback(rx, &cb, nullptr);
  return i2s_channel_enable(tx) == ESP_OK && i2s_channel_enable(rx) == ESP_OK;
}
void audioStart(AudioFn f) {
  fn = f;
  xTaskCreatePinnedToCore(task, "audio", 8192, nullptr, configMAX_PRIORITIES - 2, nullptr, 1);
}

void audioLoopBegin() { loopBuf = static_cast<int16_t*>(heap_caps_malloc(kLoopN * 2, MALLOC_CAP_SPIRAM)); if (!loopBuf) loopAt = kLoopN; }
void audioLoopback() {
  if (!loopBuf) return;
  const bool was = audioGate.load();
  audioGate.store(true); vTaskDelay(pdMS_TO_TICKS(400));
  loopAt.store(0);
  while (loopAt.load() < kLoopN) vTaskDelay(pdMS_TO_TICKS(10));
  audioGate.store(was);
  // Power at the tone and its harmonics, by correlation. 16000 samples: 2 Hz bins, so tones are exact.
  auto power = [&](float hz) {
    double re = 0, im = 0;
    for (int i = 0; i < kLoopN; ++i) { const float w = 2 * PI * fmodf(hz * i / ws::kSampleRate, 1.0f); re += loopBuf[i] * cosf(w); im += loopBuf[i] * sinf(w); }
    return 2 * (re * re + im * im) / kLoopN;
  };
  double tot = 0, mean = 0, harm = 0; int pk = 0;
  for (int i = 0; i < kLoopN; ++i) { mean += loopBuf[i]; pk = max(pk, abs(int(loopBuf[i]))); }
  mean /= kLoopN;
  for (int i = 0; i < kLoopN; ++i) tot += (loopBuf[i] - mean) * (loopBuf[i] - mean);
  const float hz = audioToneHz.load(); const double f = power(hz);
  for (int h = 2; h <= 6; ++h) harm += power(hz * h);
  Serial.printf("[loop] %.0f Hz amp %.2f: mic peak %d, harmonics %.1f dB, everything else %.1f dB\n", hz, audioToneAmp.load(), pk,
                10 * log10(harm / f + 1e-9), 10 * log10((tot - f - harm) / f + 1e-9));
}

const int16_t* audioLoopData(int* n) { *n = kLoopN; return loopBuf; }
