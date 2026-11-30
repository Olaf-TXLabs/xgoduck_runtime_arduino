#pragma once

#include <Arduino_LED_Matrix.h>
#include <stdint.h>

// TXLabs Status Matrix V0.1
// Display-only estimates; never used for motor or battery protection.
// Caller owns the initialized matrix and supplies fresh voltage samples.
namespace txlabs {

constexpr uint16_t EMPTY_MV = 6500;
constexpr uint16_t FULL_MV = 8400;
constexpr uint16_t WARN_MV = 6800;

inline uint8_t batteryBars(uint16_t mv) {
  if (mv <= EMPTY_MV) return 0;
  if (mv >= FULL_MV) return 8;
  return static_cast<uint8_t>((uint32_t(mv - EMPTY_MV) * 8 + (FULL_MV - EMPTY_MV) - 1) / (FULL_MV - EMPTY_MV));
}

inline void renderBattery(Arduino_LED_Matrix& matrix, uint8_t bars,
                          bool valid, bool visible) {
  uint8_t pixels[8][13] = {};
  if (!valid) {
    constexpr uint8_t question[7] = {14, 17, 1, 2, 4, 0, 4};
    for (int y = 0; y < 7; ++y)
      for (int x = 0; x < 5; ++x)
        pixels[y][x + 4] = (question[y] >> (4 - x)) & 1;
  } else if (visible) {
    for (int x = 1; x <= 10; ++x)
      pixels[1][x] = pixels[6][x] = 1;
    for (int y = 1; y <= 6; ++y)
      pixels[y][1] = pixels[y][10] = 1;
    pixels[3][11] = pixels[4][11] = 1;
    for (int y = 2; y <= 5; ++y)
      for (int x = 0; x < bars && x < 8; ++x)
        pixels[y][x + 2] = 1;
  }
  uint32_t frame[4] = {};
  Arduino_LED_Matrix::loadPixelsToBuffer(&pixels[0][0], sizeof(pixels), frame);
  matrix.loadFrame(frame);
}

class BatteryDisplay {
  uint32_t lastSampleMs_ = 0;
  uint32_t filteredMv_ = 0;
  bool valid_ = false;
  bool sampled_ = false;
  int lastFrame_ = -1;

public:
  // Call from the non-real-time Arduino loop only.
  // fresh=false must be supplied for missing or stale telemetry.
  void service(Arduino_LED_Matrix& matrix, uint32_t nowMs,
               uint16_t mv, bool fresh) {
    if (!fresh || mv == 0 || mv == 25500) {
      valid_ = false;
      sampled_ = false;
      filteredMv_ = 0;
    } else if (!sampled_ || uint32_t(nowMs - lastSampleMs_) >= 1000u) {
      filteredMv_ = valid_ ? (3u * filteredMv_ + mv + 2u) / 4u : mv;
      lastSampleMs_ = nowMs;
      sampled_ = valid_ = true;
    }
    const uint8_t bars = batteryBars(static_cast<uint16_t>(filteredMv_));
    const bool visible = !valid_ || mv > WARN_MV || ((nowMs / 500u) % 2u == 0);
    const int frame = !valid_ ? 9 : (visible ? bars : 10);
    if (frame != lastFrame_) {
      renderBattery(matrix, bars, valid_, visible);
      lastFrame_ = frame;
    }
  }
};

} // namespace txlabs
