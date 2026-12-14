#pragma once
#include "earth_land.h"

// Perspective projection of eight cube vertices. Depth dims the far edges.
// 116/117 «Куб 3D» (MC_CUBE_3D).
// Каркас вращающегося куба проецируется в перспективе, дальние рёбра темнее.
// P1 — размер между минимальным каркасом и полным вписыванием, P2 — палитра.
static void renderCube3D(uint16_t phase, uint8_t brightness, uint8_t size, uint8_t palette) {
  struct Point { float x, y, depth; };
  Point points[8];
  const float angle = phase * (6.2831853f / 65536.0f);
  const float sa = sinf(angle), ca = cosf(angle);
  const float sb = sinf(angle - 0.6f) * 0.55f;
  const float cb = sqrtf(1.0f - sb * sb);
  float left = 0, right = 0, bottom = 0, top = 0;
  const float cx = (pWIDTH - 1) * 0.5f, cy = (pHEIGHT - 1) * 0.5f;
  for (uint8_t vertex = 0; vertex < 8; ++vertex) {
    const float x = vertex & 1 ? 1 : -1;
    const float y = vertex & 2 ? 1 : -1;
    const float z = vertex & 4 ? 1 : -1;
    const float rx = x * ca - z * sa;
    const float rz = x * sa + z * ca;
    const float ry = y * cb - rz * sb;
    const float depth = y * sb + rz * cb;
    const float perspective = 3.8f / (3.8f + depth);
    points[vertex] = {rx * perspective, ry * perspective, depth};
    left = min(left, points[vertex].x);
    right = max(right, points[vertex].x);
    bottom = min(bottom, points[vertex].y);
    top = max(top, points[vertex].y);
  }
  const float middleX = (left + right) * 0.5f, middleY = (bottom + top) * 0.5f;
  const float extentX = (right - left) * 0.5f, extentY = (top - bottom) * 0.5f;
  const float fit = min(cx / extentX, cy / extentY);
  const float minimum = min(fit, 2.5f / max(extentX, extentY));
  const float scale = minimum + (fit - minimum) * size / 255.0f;
  for (auto &point : points) {
    point.x = constrain(cx + (point.x - middleX) * scale, 0.0f, 2 * cx);
    point.y = constrain(cy + (point.y - middleY) * scale, 0.0f, 2 * cy);
  }
  const uint8_t colorMode = panelEffectFlags() & CUBE_3D_MODE_MASK;
  const uint8_t choice = panelPaletteIndex(palette);
  CRGBPalette16 colors;
  switch (choice) {
    case 1: colors = OceanColors_p; break;
    case 2: colors = HeatColors_p; break;
    case 3: colors = ForestColors_p; break;
    case 4: colors = PartyColors_p; break;
    case 5: colors = CloudColors_p; break;
    default: colors = RainbowColors_p; break;
  }
  const CRGB solid = panelExtraColor(CUBE_3D_RGB, 0x40BFFF);
  struct Edge { uint8_t from, to, axis; float depth; };
  Edge edges[12];
  uint8_t count = 0;
  for (uint8_t vertex = 0; vertex < 8; ++vertex) {
    for (uint8_t axis = 0; axis < 3; ++axis) {
      const uint8_t bit = 1 << axis;
      if (vertex & bit) continue;
      const uint8_t next = vertex | bit;
      const Edge edge = {vertex, next, axis, points[vertex].depth + points[next].depth};
      // Draw the far edges first so nearer edges stay distinct at intersections.
      uint8_t pos = count++;
      while (pos && edges[pos - 1].depth < edge.depth) {
        edges[pos] = edges[pos - 1];
        --pos;
      }
      edges[pos] = edge;
    }
  }
  for (const auto &edge : edges) {
    const Point &a = points[edge.from], &b = points[edge.to];
    const uint8_t depthLight = constrain(int(153 - 46 * edge.depth), 35, 255);
    const uint8_t light = scale8_video(brightness, depthLight);
    CRGB color = colorMode == 1 ? solid :
      (choice == 0 || colorMode == 2 ? CRGB(CHSV(edge.axis * 42 + (colorMode == 2 ? phase >> 8 : 0), 205, 255)) :
                                      ColorFromPalette(colors, edge.axis * 62 + 20));
    color.nscale8_video(light);
    drawLine(lroundf(a.x), lroundf(a.y), lroundf(b.x), lroundf(b.y), color);
  }
}

// A sphere with real land coordinates and fixed lighting.
// 117/118 «Планета 3D» (MC_PLANET_3D).
// Освещённая сфера с картой земной суши. Скорость меняет вращение.
static void renderPlanet3D(uint16_t phase, uint8_t brightness) {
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
      const float lat = asinf(constrain(0.98f * ny + 0.20f * nz, -1.0f, 1.0f));
      const float facing = 0.98f * nz - 0.20f * ny;
      const float tx = nx * ca - facing * sa, tz = nx * sa + facing * ca;
      const uint8_t column = min(95, int((atan2f(tx, tz) + PI) * (96 / (2 * PI))));
      const uint8_t row = min(47, int((lat + PI / 2) * (48 / PI)));
      const bool land = pgm_read_byte(&EARTH_LAND[row][column / 8]) & (128 >> (column % 8));
      const float lit = constrain(-nx * 0.57f + ny * 0.3f + nz * 0.75f, 0.0f, 1.0f);
      const uint8_t light = scale8_video(brightness, uint8_t(38 + lit * 217));
      CRGB color = lat < -1.18f || lat > 1.33f ? CRGB(190, 230, 255) :
        land ? (fabsf(lat) < 0.62f ? CRGB(184, 159, 61) : CRGB(46, 160, 70)) : CRGB(12, 72, 235);
      color.nscale8_video(light);
      drawPixelXY(x, y, color);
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
  else renderPlanet3D(phase, brightness);
}
