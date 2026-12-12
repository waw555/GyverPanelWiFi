#pragma once

// Perspective projection of eight cube vertices. Depth dims the far edges.
// 116/117 «Куб 3D» (MC_CUBE_3D).
// Каркас вращающегося куба проецируется в перспективе, дальние рёбра темнее.
// P1 — размер куба, P2 — цветовой сдвиг. Скорость меняет угловой шаг.
static void renderCube3D(uint16_t phase, uint8_t brightness, uint8_t size, uint8_t palette) {
  struct Point { float x, y, depth; };
  Point points[8];
  const float angle = phase * (6.2831853f / 65536.0f);
  const float sa = sinf(angle), ca = cosf(angle);
  const float sb = sinf(angle - 0.6f) * 0.55f;
  const float cb = sqrtf(1.0f - sb * sb);
  const float radius = (minDim - 1) * (0.25f + size / 1600.0f);
  const float cx = (pWIDTH - 1) * 0.5f, cy = (pHEIGHT - 1) * 0.5f;
  for (uint8_t vertex = 0; vertex < 8; ++vertex) {
    const float x = vertex & 1 ? 1 : -1;
    const float y = vertex & 2 ? 1 : -1;
    const float z = vertex & 4 ? 1 : -1;
    const float rx = x * ca - z * sa;
    const float rz = x * sa + z * ca;
    const float ry = y * cb - rz * sb;
    const float depth = y * sb + rz * cb;
    const float perspective = radius * 3.8f / (3.8f + depth);
    points[vertex] = {cx + rx * perspective, cy + ry * perspective, depth};
  }
  for (uint8_t vertex = 0; vertex < 8; ++vertex) {
    for (uint8_t axis = 0; axis < 3; ++axis) {
      if (vertex & (1 << axis)) continue;
      const Point &a = points[vertex], &b = points[vertex | (1 << axis)];
      const uint8_t light = scale8_video(brightness, uint8_t(176 - 22 * (a.depth + b.depth)));
      const CRGB color = CHSV(palette + axis * 42, 205, light);
      const uint16_t steps = 1 + uint16_t(2 * max(fabsf(b.x - a.x), fabsf(b.y - a.y)));
      for (uint16_t step = 0; step <= steps; ++step) {
        const float fraction = float(step) / steps;
        drawPixelXYF(a.x + (b.x - a.x) * fraction, a.y + (b.y - a.y) * fraction, color);
      }
    }
  }
}

// A sphere facing the viewer with rotating procedural terrain and fixed lighting.
// 117/118 «Планета 3D» (MC_PLANET_3D).
// Проекция освещённой сферы с вращающимися процедурными континентами.
// P1 — доля суши, P2 — цветовой сдвиг. Скорость меняет вращение.
static void renderPlanet3D(uint16_t phase, uint8_t brightness, uint8_t coverage, uint8_t palette) {
  const float cx = (pWIDTH - 1) * 0.5f, cy = (pHEIGHT - 1) * 0.5f;
  const float radius = minDim * 0.46f;
  const float angle = phase * (6.2831853f / 65536.0f);
  const float sa = sinf(angle), ca = cosf(angle);
  for (uint8_t y = 0; y < pHEIGHT; ++y) {
    const float ny = (y - cy) / radius;
    for (uint8_t x = 0; x < pWIDTH; ++x) {
      const float nx = (x - cx) / radius;
      const float r2 = nx * nx + ny * ny;
      if (r2 > 1.0f) continue;
      const float nz = sqrtf(1.0f - r2);
      const float tx = nx * ca - nz * sa, tz = nx * sa + nz * ca;
      const uint8_t terrain = inoise8(uint16_t(500 + tx * 300), uint16_t(500 + ny * 290), uint16_t(500 + tz * 300));
      const bool land = terrain > 174 - coverage / 3;
      const float lit = constrain(-nx * 0.57f + ny * 0.3f + nz * 0.75f, 0.0f, 1.0f);
      const uint8_t light = scale8_video(brightness, uint8_t(38 + lit * 217));
      const uint8_t hue = land ? palette + 83 : palette + 148;
      const uint8_t saturation = fabsf(ny) > 0.84f ? 55 : (land ? 188 : 235);
      drawPixelXY(x, y, CHSV(hue, saturation, light));
    }
  }
}

static void renderProjection(uint8_t mode) {
  static uint16_t phase;
  if (loadingFlag) {
    loadingFlag = false;
    phase = 0;
  }
  if (minDim < 2) return;
  phase += 72 + 3 * uint16_t(255 - getEffectSpeedValue(mode));
  const uint8_t brightness = getBrightnessCalculated(globalBrightness, getEffectContrastValue(mode));
  const uint8_t density = getEffectScaleParamValue(mode);
  const uint8_t palette = getEffectScaleParamValue2(mode);
  FastLED.clear();
  if (mode == MC_CUBE_3D) renderCube3D(phase, brightness, density, palette);
  else renderPlanet3D(phase, brightness, density, palette);
}
