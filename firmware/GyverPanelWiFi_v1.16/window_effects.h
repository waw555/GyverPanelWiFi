#pragma once

// Coverage gives a one-pixel transition without lighting the entire background.
static uint8_t windowCoverage(float distance, float edge) {
  return uint8_t(constrain((edge - distance + 0.5f) * 255.0f, 0.0f, 255.0f));
}

static void renderWindowEffect(uint8_t mode) {
  static uint32_t previous, elapsed;
  const uint32_t now = millis();
  static uint32_t lookAt, blinkAt;
  static uint8_t glance, blinkMask;
  static float fromX, fromY, toX, toY;
  const bool starting = loadingFlag;
  if (loadingFlag) {
    loadingFlag = false;
    previous = now;
    elapsed = 0;
  }
  if (!pWIDTH || !pHEIGHT) return;
  const uint16_t speed = 30 + uint16_t(255 - getEffectSpeedValue(mode)) * 155 / 255;
  elapsed += min<uint32_t>(now - previous, 100) * speed / 100;
  previous = now;

  const float cx = (pWIDTH - 1) * 0.5f, cy = (pHEIGHT - 1) * 0.5f;
  const float radius = max(0.5f, (min(pWIDTH, pHEIGHT) - 2) * 0.5f);
  const int16_t split = pWIDTH / 2;
  float glanceX = 0, glanceY = 0, eyeOpen[2] = {1, 1};
  if (mode == MC_WINDOW_EYES) {
    constexpr uint16_t blinkDuration = 260;
    if (starting) {
      lookAt = 0;
      blinkAt = now + random16(5000, 11001);
      blinkMask = random8(4) == 0 ? 1 << random8(2) : 3;
      glance = 0;
      fromX = toX = 0;
      fromY = toY = -0.85f;
    }
    const uint32_t lookAge = elapsed - lookAt;
    const float progress = min<uint32_t>(lookAge, 240) / 240.0f;
    glanceX = fromX + (toX - fromX) * progress;
    glanceY = fromY + (toY - fromY) * progress;
    if (lookAge >= 1550) {
      lookAt = elapsed;
      glance = (glance + random8(1, 3)) % 3;
      fromX = glanceX;
      fromY = glanceY;
      toX = glance == 1 ? -0.95f : glance == 2 ? 0.95f : 0;
      toY = glance == 0 ? -0.85f : 0;
    }
    if (int32_t(now - blinkAt) >= 0) {
      const uint32_t blinkAge = now - blinkAt;
      if (blinkAge >= blinkDuration) {
        blinkAt = now + random16(5000, 11001);
        blinkMask = random8(4) == 0 ? 1 << random8(2) : 3;
      } else {
        const float opening = max(0.10f, fabsf(float(blinkAge) - blinkDuration / 2) / (blinkDuration / 2));
        for (uint8_t eye = 0; eye < 2; ++eye) {
          if (blinkMask & (1 << eye)) eyeOpen[eye] = opening;
        }
      }
    }
  }
  // Световые ворота. Каждое возвращение створок в центр начинает новый цветовой цикл.
  CRGB gateColors[2];
  float gate = 0;
  if (mode == MC_WINDOW_GATES) {
    constexpr uint16_t gatePeriod = 13 * 256;
    static const CRGB palette[][2] = {
      {CRGB(13, 184, 255), CRGB(201, 49, 255)},
      {CRGB(255, 54, 18), CRGB(255, 180, 16)},
      {CRGB(30, 230, 64), CRGB(22, 234, 183)},
      {CRGB(255, 51, 142), CRGB(82, 110, 255)}
    };
    const uint8_t pair = (elapsed / gatePeriod) % (sizeof(palette) / sizeof(*palette));
    gate = triwave8((elapsed % gatePeriod) / 13) * cx / 255.0f;
    gateColors[0] = palette[pair][0];
    gateColors[1] = palette[pair][1];
  }

  FastLED.clear();
  for (int16_t y = 0; y < pHEIGHT; ++y) {
    for (int16_t x = 0; x < pWIDTH; ++x) {
      const float dx = x - cx, dy = y - cy;
      uint8_t coverage = 0;
      CRGB color;
      switch (mode) {
        case MC_WINDOW_EYES: {
          const bool left = x < split;
          const float halfWidth = left ? split : pWIDTH - split;
          const float eyeX = (left ? 0 : split) + (halfWidth - 1) * 0.5f;
          const float px = x - eyeX;
          const float width = max(0.8f, halfWidth * 0.44f);
          const float height = max(0.45f, radius * 0.54f * eyeOpen[left ? 0 : 1]);
          coverage = windowCoverage(sqrtf(px * px + dy * dy * width * width / (height * height)), width);
          const float irisX = px - glanceX, irisY = dy - glanceY;
          const float iris = irisX * irisX + irisY * irisY;
          color = iris < 1.85f ? CRGB(0, 1, 4) : iris < 4.0f ? CRGB(13, 118, 100) : CRGB(180, 218, 210);
          break;
        }
        case MC_WINDOW_GATES: {
          coverage = windowCoverage(fabsf(fabsf(dx) - gate), 0.95f);
          color = gateColors[dx < 0 ? 0 : 1];
          break;
        }
        default: return;
      }
      if (coverage) {
        color.nscale8_video(coverage);
        drawPixelXY(x, y, color);
      }
    }
  }
}
