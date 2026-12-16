#pragma once

// Ёлочка. P1 — густота гирлянды, P2 — смещение её цветов.
static void renderChristmasTree(uint16_t phase, uint8_t light, uint8_t density, uint8_t palette) {
  const int h = min(int(pHEIGHT), max(1, int(pWIDTH) * 3 / 2));
  const int bottom = (pHEIGHT - h) / 2;
  const int centerLeft = (pWIDTH - 1) / 2;
  const int centerRight = pWIDTH / 2;
  const int spread = min(centerLeft, max(1, h * 2 / 5));
  const int crown = max(1, h - 3);
  const uint8_t sparkle = uint8_t(phase >> 6);
  for (int fromTop = 0; fromTop < crown; ++fromTop) {
    const int tier = fromTop * 3 / crown;
    const int first = (tier * crown + 2) / 3;
    const int last = ((tier + 1) * crown + 2) / 3 - 1;
    const int tierWidth = (spread * (tier + 2) + 2) / 4;
    const int radius = ((fromTop - first) * tierWidth + (last - first) / 2) / max(1, last - first);
    const int row = crown - fromTop;
    for (int dx = -radius; dx <= radius + centerRight - centerLeft; ++dx) {
      const uint8_t seed = uint8_t((dx + spread) * 67 + row * 109 + dx * row * 13);
      CRGB color(2, dx >= 0 && dx <= centerRight - centerLeft ? 108 : 63 + (seed & 31), 27);
      if (seed < map8(density, 30, 190)) {
        const uint8_t glow = sin8(sparkle + seed * 9);
        if (glow > 96) color = CHSV(palette + seed * 23, 205, glow);
      }
      color.nscale8_video(light);
      drawPixelXY(centerLeft + dx, bottom + row + 1, color);
    }
  }
  const CRGB trunk(scale8(145, light), scale8(52, light), scale8(10, light));
  const int starY = bottom + h - 1;
  const CRGB star = CHSV(35, 155, scale8_video(light, 200 + sin8(sparkle) / 5));
  for (int x = centerLeft; x <= centerRight; ++x) {
    for (int y = 0; y < 2 && y < h; ++y) drawPixelXY(x, bottom + y, trunk);
    drawPixelXY(x, starY, star);
  }
  if (minDim >= 10) {
    const CRGB glow = CHSV(33, 180, scale8_video(light, 112));
    drawPixelXY(centerLeft - 1, starY, glow);
    drawPixelXY(centerRight + 1, starY, glow);
  }
}

// Теннис. Автоматический розыгрыш с ракетками у боковых границ.
// P1 — высота ракеток, P2 — оттенок левого игрока.
static void renderTennis(uint8_t light, uint8_t size, uint8_t palette, uint8_t speed) {
  struct Rally { float x, y, vx, vy, left, right; };
  static Rally ball;
  if (pWIDTH < 5 || pHEIGHT < 4) return;
  const float top = pHEIGHT - 1;
  const float right = pWIDTH - 2;
  const float half = min(top * 0.45f, 1 + size / 128.0f);
  if (loadingFlag) ball = {right * 0.5f, top * 0.5f, 1, 0.58f, top * 0.5f, top * 0.5f};
  const float step = 0.12f + (255 - speed) * 0.0015f;
  auto track = [=](float &paddle, bool receiving, float idle) {
    const float desired = constrain(receiving ? ball.y : idle, half, top - half);
    paddle += constrain(desired - paddle, -step * 0.75f, step * 0.75f);
  };
  track(ball.left, ball.vx < 0, top * 0.55f);
  if (gameDemo) track(ball.right, ball.vx > 0, top * 0.45f);
  else {
    if (buttons == 0) ball.right = min(top - half, ball.right + 1);
    if (buttons == 2) ball.right = max(half, ball.right - 1);
    buttons = 4;
  }
  if (gameDemo || !gamePaused) {
    ball.x += step * ball.vx;
    ball.y += step * ball.vy;
    if (ball.y < 0 || ball.y > top) {
      ball.y = ball.y < 0 ? -ball.y : 2 * top - ball.y;
      ball.vy = -ball.vy;
    }
    if (ball.x <= 1 || ball.x >= right) {
      const bool left = ball.x <= 1;
      const float offset = ball.y - (left ? ball.left : ball.right);
      if (fabsf(offset) <= half + 0.45f) {
        ball.x = left ? 1 : right;
        ball.vx = left ? 1 : -1;
        ball.vy = constrain(ball.vy * 0.72f + offset * 0.40f, -1.15f, 1.15f);
        if (fabsf(ball.vy) < 0.25f) ball.vy = ball.vy < 0 ? -0.43f : 0.43f;
      } else {
        ball.x = right * 0.5f;
        ball.y = top * 0.5f;
        ball.vx = left ? 1 : -1;
        ball.vy = random8(2) ? 0.67f : -0.67f;
      }
    }
  }
  for (int y = 0; y < pHEIGHT; ++y) {
    if (y % 3 == 1) drawPixelXY(pWIDTH / 2, y, CHSV(155, 110, scale8(light, 46)));
    if (fabsf(y - ball.left) <= half) drawPixelXY(0, y, CHSV(palette, 208, light));
    if (fabsf(y - ball.right) <= half) drawPixelXY(pWIDTH - 1, y, CHSV(palette + 96, 208, light));
  }
  drawPixelXYF(ball.x, ball.y, CRGB(light, light, light));
}

struct SceneVector { float x, y, z; };

static SceneVector rotateScene(SceneVector p, float sa, float ca, float sb, float cb) {
  const float depth = sa * p.x + ca * p.z;
  return {ca * p.x - sa * p.z, cb * p.y - sb * depth, sb * p.y + cb * depth};
}

// Неоновый тор 3D. P1 — толщина кольца, P2 — сдвиг оттенка.
// Буфер глубины ограничен 24×24 независимо от размера панели.
static void renderNeonTorus(uint16_t phase, uint8_t light, uint8_t thickness, uint8_t palette) {
  constexpr int limit = 24;
  static uint8_t depth[limit][limit];
  const int size = min(int(minDim), limit);
  memset(depth, 0, sizeof(depth));
  const float angle = phase * (6.2831853f / 65536.0f);
  const float sa = sinf(angle), ca = cosf(angle);
  const float tilt = 0.52f + 0.45f * sinf(angle * 2);
  const float sb = sinf(tilt), cb = cosf(tilt);
  const float tube = 0.26f + thickness / 1500.0f;
  const float center = (size - 1) * 0.5f;
  const float radius = (size - 1) * 0.30f;
  for (int u = 0; u < 64; ++u) {
    const uint16_t a = u * 1024;
    const float ux = cos16(a) / 32768.0f, uy = sin16(a) / 32768.0f;
    for (int v = 0; v < 16; ++v) {
      const uint16_t b = v * 4096;
      const float c = cos16(b) / 32768.0f, s = sin16(b) / 32768.0f;
      const SceneVector p = rotateScene({ux * (1 + tube * c), uy * (1 + tube * c), tube * s}, sa, ca, sb, cb);
      const float scale = radius * 4 / (4 + p.z);
      const int x = lroundf(center + p.x * scale), y = lroundf(center + p.y * scale);
      if (x < 0 || x >= size || y < 0 || y >= size) continue;
      const uint8_t close = 128 - int(p.z * 70);
      if (close <= depth[y][x]) continue;
      depth[y][x] = close;
      const SceneVector n = rotateScene({ux * c, uy * c, s}, sa, ca, sb, cb);
      const float illumination = constrain(-n.x * 0.4f + n.y * 0.35f - n.z * 0.84f, 0.0f, 1.0f);
      const uint8_t brightness = scale8_video(light, 45 + int(illumination * 210));
      drawPixelXY((pWIDTH - size) / 2 + x, (pHEIGHT - size) / 2 + y,
                  CHSV(palette + 135 + u * 3 + v * 2, 220 - int(illumination * 75), brightness));
    }
  }
}

static void renderNewPanelEffect(uint8_t mode) {
  static uint16_t phase;
  const uint8_t speed = getEffectSpeedValue(mode);
  constexpr uint8_t light = 255;
  const uint8_t shape = getEffectScaleParamValue(mode), hue = getEffectScaleParamValue2(mode);
  if (loadingFlag) phase = 0;
  phase += 72 + 3 * uint16_t(255 - speed);
  FastLED.clear();
  switch (mode) {
    case MC_CHRISTMAS_TREE: renderChristmasTree(phase, light, shape, hue); break;
    case MC_TENNIS_DEMO: renderTennis(light, shape, hue, speed); break;
    case MC_NEON_TORUS: renderNeonTorus(phase, light, shape, hue); break;
  }
  loadingFlag = false;
}
