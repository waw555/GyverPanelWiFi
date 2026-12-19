#pragma once

// A ring expands as it approaches the viewer. Subpixel rendering keeps its
// leading edge moving even when it travels by less than one LED per frame.
static void drawTunnelRing(uint16_t depth, uint8_t phase, uint8_t hue, uint8_t light) {
  const float cx = (pWIDTH - 1) * 0.5f, cy = (pHEIGHT - 1) * 0.5f;
  const float progress = depth / 1024.0f;
  const float radius = 0.08f + 0.92f * progress * progress;
  const uint8_t edgeFade = min(255, min(int(depth) * 4, (1024 - depth) * 4));
  const uint8_t value = scale8_video(light, edgeFade);
  const uint8_t tilt = phase + depth / 12;
  const float ca = cos16(uint16_t(tilt) << 8) / 32768.0f;
  const float sa = sin16(uint16_t(tilt) << 8) / 32768.0f;
  const CRGB color = CHSV(hue, 235, value);
  for (uint8_t vertex = 0; vertex < 6; ++vertex) {
    for (uint8_t step = 0; step < 8; ++step) {
      const uint16_t angle = uint32_t(vertex) * 65536 / 6;
      const uint16_t next = uint32_t(vertex + 1) * 65536 / 6;
      const float blend = step / 8.0f;
      const float x = (cos16(angle) * (1 - blend) + cos16(next) * blend) / 32768.0f;
      const float y = (sin16(angle) * (1 - blend) + sin16(next) * blend) * (0.77f / 32768.0f);
      drawPixelXYF(cx + cx * radius * (x * ca - y * sa),
                   cy + cy * radius * (x * sa + y * ca), color);
    }
  }
}

static void renderHoloTunnel(uint32_t time) {
  for (uint8_t index = 0; index < 3; ++index) {
    const uint16_t depth = (time / 3 + index * 341) & 1023;
    const uint8_t hue = 136 + index * 35 + time / 44;
    if (depth >= 26) drawTunnelRing(depth - 26, time / 28, hue, 37);
    drawTunnelRing(depth, time / 28, hue, 147);
  }
}

static void renderOpticalEffect() {
  static uint32_t previous, time;
  const uint32_t now = millis();
  if (loadingFlag) {
    loadingFlag = false;
    previous = now;
    time = 0;
  }
  if (!pWIDTH || !pHEIGHT) return;
  const uint16_t speed = 55 + uint16_t(255 - getEffectSpeedValue(MC_HOLO_TUNNEL)) * 105 / 255;
  time += min<uint32_t>(now - previous, 100) * speed / 100;
  previous = now;
  FastLED.clear();
  renderHoloTunnel(time);
}
