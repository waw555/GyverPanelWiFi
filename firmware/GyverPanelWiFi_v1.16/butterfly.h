#pragma once

// Бабочка. Скорость задаёт период взмаха крыльев от 2,4 до 0,3 секунды.
static void renderButterfly() {
  static uint32_t previous, motionTime;
  static uint16_t wingPhase;
  const uint32_t now = millis();
  if (loadingFlag) {
    loadingFlag = false;
    previous = now;
    motionTime = 0;
    wingPhase = 16384;  // Start with the wings open.
  }
  const uint32_t elapsed = min<uint32_t>(now - previous, 100);
  previous = now;
  motionTime += elapsed;
  const uint16_t flapPeriod = 300 + uint32_t(getEffectSpeedValue(MC_BUTTERFLY)) * 2100 / 255;
  wingPhase += elapsed * 65536UL / flapPeriod;
  const float cx = (pWIDTH - 1) * 0.5f;
  const float cy = (pHEIGHT - 1) * 0.5f + (int(sin8(motionTime / 9)) - 128) / 220.0f;
  const float spread = 0.30f + 0.70f * sin8(wingPhase >> 8) / 255.0f;
  const float scaleX = max(0.5f, cx * spread);
  const float scaleY = max(0.5f, (pHEIGHT - 1) * 0.5f);
  const uint8_t hue = 190 + motionTime / 55;
  FastLED.clear();
  for (uint8_t y = 0; y < pHEIGHT; ++y) {
    const float dy = (y - cy) / scaleY;
    for (uint8_t x = 0; x < pWIDTH; ++x) {
      const float dx = fabsf(x - cx) / scaleX;
      const float upperX = (dx - 0.44f) * 1.9f;
      const float upperY = (dy - 0.34f - 0.3f * dx) * 2.45f;
      const float lowerX = (dx - 0.35f) * 2.35f;
      const float lowerY = (dy + 0.33f) * 2.65f;
      const float upper = upperX * upperX + upperY * upperY;
      const float lower = lowerX * lowerX + lowerY * lowerY;
      if (fabsf(x - cx) <= 0.5f && fabsf(dy) < 0.63f) {
        drawPixelXY(x, y, CRGB(240, 165, 55));
      } else if (min(upper, lower) < 1.0f) {
        const bool tip = dx > 0.59f;
        const uint8_t wingHue = hue + (upper < lower ? 0 : 30) + (tip ? 22 : 0);
        drawPixelXY(x, y, CHSV(wingHue, 235, tip ? 255 : 195));
      }
    }
  }
}
