#pragma once
#include "earth_land.h"

// «Куб 3D»: исходная перспективная проекция из v1.16.3.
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

// A square-based pyramid in perspective. A dimmer rear edge shows its depth.
static void renderPyramid3D(uint16_t phase, uint8_t size, uint8_t hue) {
  static const int8_t vertices[5][3] = {
    {-1,-1,-1}, {1,-1,-1}, {1,-1,1}, {-1,-1,1}, {0,1,0}
  };
  struct Point { float x, y, depth; };
  Point points[5];
  const float angle = phase * (6.2831853f / 65536.0f);
  const float sinYaw = sinf(angle), cosYaw = cosf(angle);
  const float sinTilt = 0.30f + 0.12f * sinYaw;
  const float cosTilt = sqrtf(1.0f - sinTilt * sinTilt);
  const float radius = (minDim - 1) * (0.20f + size / 2900.0f);
  const float cx = (pWIDTH - 1) * 0.5f, cy = (pHEIGHT - 1) * 0.5f;
  for (uint8_t i = 0; i < 5; ++i) {
    const auto &v = vertices[i];
    const float x = v[0] * cosYaw - v[2] * sinYaw;
    const float z = v[0] * sinYaw + v[2] * cosYaw;
    const float y = v[1] * cosTilt - z * sinTilt;
    const float depth = v[1] * sinTilt + z * cosTilt;
    const float scale = radius * 4.0f / (4.0f + depth);
    points[i] = {cx + x * scale, cy + y * scale, depth};
  }
  for (uint8_t i = 0; i < 4; ++i) {
    const Point &a = points[i];
    for (uint8_t end : {uint8_t((i + 1) & 3), uint8_t(4)}) {
      const Point &b = points[end];
      const uint8_t light = constrain(int(163 - 28 * (a.depth + b.depth)), 40, 240);
      const CRGB color = CHSV(hue + (end == 4 ? i * 18 : 0), 205, light);
      const uint16_t steps = 1 + uint16_t(2 * max(fabsf(b.x - a.x), fabsf(b.y - a.y)));
      for (uint16_t step = 0; step <= steps; ++step) {
        const float fraction = float(step) / steps;
        drawPixelXYF(a.x + (b.x - a.x) * fraction, a.y + (b.y - a.y) * fraction, color);
      }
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
  const uint8_t brightness = 255;
  FastLED.clear();
  if (mode == MC_CUBE_3D) renderCube3D(phase, brightness, 50, 0);
  else if (mode == MC_PYRAMID_3D) renderPyramid3D(phase, getEffectScaleParamValue(mode), getEffectScaleParamValue2(mode));
  else renderPlanet3D(phase, brightness);
}
