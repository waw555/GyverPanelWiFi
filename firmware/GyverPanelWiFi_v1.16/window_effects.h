#pragma once

// Coverage gives a one-pixel transition without lighting the entire background.
static uint8_t windowCoverage(float distance, float edge) {
  return uint8_t(constrain((edge - distance + 0.5f) * 255.0f, 0.0f, 255.0f));
}

static void renderWindowEffect(uint8_t mode) {
  static uint32_t previous, elapsed;
  const uint32_t now = millis();
  if (loadingFlag) {
    loadingFlag = false;
    previous = now;
    elapsed = 0;
  }
  if (!pWIDTH || !pHEIGHT) return;
  const uint16_t speed = 55 + uint16_t(255 - getEffectSpeedValue(mode)) * 105 / 255;
  elapsed += min<uint32_t>(now - previous, 100) * speed / 100;
  previous = now;

  const float cx = (pWIDTH - 1) * 0.5f, cy = (pHEIGHT - 1) * 0.5f;
  const float radius = max(0.5f, (min(pWIDTH, pHEIGHT) - 2) * 0.5f);
  const uint16_t cycle = elapsed % 3800;
  const uint8_t drift = elapsed / 18;
  const int16_t split = pWIDTH / 2;
  const float glanceX = (int(sin8(drift)) - 128) * (0.95f / 128);
  const float glanceY = (int(sin8(drift / 2 + 192)) - 128) * (0.85f / 128);
  const float blink = constrain(fabsf(float(cycle) - 3450.0f) / 160.0f, 0.12f, 1.0f);
  const float eclipse = (sin8(elapsed / 33 + 64) / 255.0f) * radius * 2.15f;
  const float gate = triwave8(elapsed / 13) * cx / 255.0f;
  const uint8_t signalStage = min(3, int((elapsed % 2800) / 540) + 1);
  const float pulse = 0.84f + 0.16f * max(0.0f, 1.0f - fabsf(float(cycle) - 210) / 190.0f)
                      + 0.12f * max(0.0f, 1.0f - fabsf(float(cycle) - 610) / 160.0f);
  const float waveTravel = float(elapsed % 3300) * (pWIDTH + 12) / 3300 - 4;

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
          const float height = max(0.45f, radius * 0.54f * blink);
          coverage = windowCoverage(sqrtf(px * px + dy * dy * width * width / (height * height)), width);
          const float irisX = px - glanceX, irisY = dy - glanceY;
          const float iris = irisX * irisX + irisY * irisY;
          color = iris < 1.1f ? CRGB(4, 17, 26) : iris < 4.0f ? CRGB(20, 200, 190) : CRGB(180, 218, 210);
          break;
        }
        case MC_WINDOW_ECLIPSE: {
          const uint8_t disc = windowCoverage(sqrtf(dx * dx + dy * dy), radius);
          const float shadowX = dx - eclipse;
          const uint8_t shadow = windowCoverage(sqrtf(shadowX * shadowX + (dy - 0.4f) * (dy - 0.4f)), radius);
          coverage = scale8_video(disc, 255 - shadow);
          color = CRGB(247, 185, 78);
          break;
        }
        case MC_WINDOW_GATES: {
          coverage = windowCoverage(fabsf(fabsf(dx) - gate), 0.95f);
          color = dx < 0 ? CRGB(13, 184, 255) : CRGB(201, 49, 255);
          break;
        }
        case MC_WINDOW_SIGNAL: {
          const float height = y - (cy - radius * 0.55f);
          const float distance = sqrtf(dx * dx + height * height);
          coverage = windowCoverage(distance, 0.85f);
          if (height >= fabsf(dx) * 0.43f) {
            for (uint8_t ring = 1; ring <= signalStage; ++ring) {
              coverage = max(coverage, windowCoverage(fabsf(distance - ring * radius * 0.31f), 0.67f));
            }
          }
          if (elapsed % 2800 > 2100) coverage = scale8_video(coverage, 98);
          color = CRGB(24, 231, 207);
          break;
        }
        case MC_WINDOW_HEART: {
          const float scale = radius * pulse;
          const float nx = fabsf(dx) / scale, ny = dy / scale;
          const float lobeX = nx - 0.47f, lobeY = ny - 0.32f;
          const float circle = (0.52f - sqrtf(lobeX * lobeX + lobeY * lobeY)) * scale;
          const float tip = min(-ny, 0.92f + ny - nx) * scale;
          coverage = windowCoverage(0, max(circle, tip));
          color = CRGB(255, 18, 54);
          break;
        }
        case MC_WINDOW_WAVE: {
          const float bend = (int(sin8(y * 17 + drift)) - 128) / 100.0f;
          const float distance = x - waveTravel - bend;
          const uint8_t front = windowCoverage(fabsf(distance), 1.4f);
          const uint8_t following = windowCoverage(fabsf(distance + 4.0f), 1.25f);
          coverage = max(front, following);
          color = front >= following ? CRGB(20, 198, 250) : CRGB(198, 43, 251);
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
