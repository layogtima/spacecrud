// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// Waveshare ESP32-S3-Touch-AMOLED-2.06
namespace pin {
constexpr int SDA = 15, SCL = 14;
constexpr int MCLK = 16, BCLK = 41, WS = 45, DOUT = 40, DIN = 42, PA = 46;
constexpr int LCD_D0 = 4, LCD_D1 = 5, LCD_D2 = 6, LCD_D3 = 7, LCD_CLK = 11, LCD_CS = 12, LCD_RST = 8;
constexpr int TP_INT = 38, TP_RST = 9;
constexpr int BOOT = 0, PWR = 10;   // BOOT low = pressed, PWR high = pressed
}  // namespace pin
