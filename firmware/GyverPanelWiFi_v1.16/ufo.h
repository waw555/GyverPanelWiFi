#pragma once

// НЛО летит вдоль всего полотна, разворачиваясь за краем.
// Скорость управляет движением тарелки, яркость применяется ко всему кадру.
template <typename Plot>
static void renderUfo(uint8_t width, const Plot &plot) {
  static constexpr char sprite[][10] = {
    "   CCC   ",
    "  CWWWC  ",
    " BBBBBBB ",
    "LBSBSBSBL",
    "  BBBBB  "
  };
  constexpr uint8_t spriteWidth = sizeof(sprite[0]) - 1;
  constexpr uint8_t spriteHeight = sizeof(sprite) / sizeof(*sprite);
  static uint32_t previous, phase;
  static uint8_t previousWidth;
  const uint32_t now = millis();
  if (loadingFlag || width != previousWidth) {
    loadingFlag = false;
    previousWidth = width;
    previous = now;
    phase = 0;
  }
  const uint16_t speed = 3 + (255 - getEffectSpeedValue(MC_UFO)) / 18;
  phase += min<uint32_t>(now - previous, 100) * speed;
  previous = now;
  const uint16_t span = width + spriteWidth + 2;
  const uint16_t travel = (phase / 1000) % (2 * span);
  const int16_t left = travel < span ? int16_t(travel) - spriteWidth
                                     : width + 1 - int16_t(travel - span);
  const int16_t middle = left + spriteWidth / 2;
  const int16_t bottom = max(0, int(pHEIGHT) / 2 - 1) + int(sin8(phase / 140) >> 6) - 1;
  const uint8_t lamps = phase / 1100;

  if ((phase / 12500) % 3 == 1) {
    for (int16_t y = 0; y < bottom && y < pHEIGHT; ++y) {
      const int16_t halfBeam = (bottom - y) / 3;
      const uint8_t light = 30 + y * 4;
      for (int16_t x = max(0, middle - halfBeam); x < width && x <= middle + halfBeam; ++x) {
        plot(x, y, CRGB(0, light, light / 2));
      }
    }
  }
  for (uint8_t row = 0; row < spriteHeight; ++row) {
    const int16_t y = bottom + spriteHeight - 1 - row;
    if (y < 0 || y >= pHEIGHT) continue;
    for (uint8_t column = 0; column < spriteWidth; ++column) {
      const int16_t x = left + column;
      if (x < 0 || x >= width) continue;
      CRGB color;
      switch (sprite[row][column]) {
        case 'C': color = CRGB(58, 181, 255); break;
        case 'W': color = CRGB(180, 236, 255); break;
        case 'B': color = CRGB(87, 67, 151); break;
        case 'S': color = (column + lamps) % 4 < 2 ? CRGB(160, 255, 74) : CRGB(33, 134, 87); break;
        case 'L': color = CRGB(255, 90, 43); break;
        default: continue;
      }
      plot(x, y, color);
    }
  }
}
