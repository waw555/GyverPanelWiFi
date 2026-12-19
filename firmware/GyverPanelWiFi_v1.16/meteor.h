#pragma once

// Метеорит. Огненный след тянется за ускоряющимся ядром. У земли
// ядро распадается на осколки, которые летят по дугам и остывают.
// Скорость управляет всем циклом. Яркость задаётся общим регулятором эффекта.
static void renderMeteor() {
  struct Fragment {
    int8_t vx;
    uint8_t vy;
    uint8_t heat;
  };
  static Fragment fragments[12];
  static uint32_t previous;
  static uint16_t age, fallTime;
  static int16_t startX, impactX;

  const uint32_t now = millis();
  const uint16_t elapsed = min<uint32_t>(now - previous, 100) *
                           (55 + uint16_t(255 - getEffectSpeedValue(MC_METEOR))) / 150;
  previous = now;
  if (loadingFlag || age >= fallTime + 1700) {
    loadingFlag = false;
    age = 0;
    fallTime = 650 + uint16_t(pHEIGHT) * 12;
    impactX = random8(1, pWIDTH - 1);
    const int16_t drift = max(1, int(pWIDTH) / 3);
    startX = impactX + (random8(2) ? drift : -drift);
    for (uint8_t i = 0; i < sizeof(fragments) / sizeof(*fragments); ++i) {
      const int8_t spread = random8(35, 115);
      fragments[i] = {int8_t(i & 1 ? spread : -spread), random8(76, 142), random8(165, 255)};
    }
  } else {
    age += elapsed;
  }

  FastLED.clear();
  const auto plot = [](int16_t x, int16_t y, const CRGB &color) {
    if (x >= 0 && x < pWIDTH && y >= 0 && y < pHEIGHT) drawPixelXY(x, y, color);
  };
  for (uint8_t x = 0; x < pWIDTH; ++x) plot(x, 0, CRGB(19, 9, 3));

  if (age < fallTime) {
    const uint16_t t = uint32_t(age) * 256 / fallTime;
    const uint16_t progress = uint32_t(t) * (256 + t) / 512;
    const int16_t altitude = pHEIGHT + 1;
    const int16_t y = 1 + (int32_t(altitude) * (256 - progress) + 128) / 256;
    const auto xAt = [&](int16_t height) {
      return startX + int32_t(impactX - startX) * (altitude + 1 - height) / altitude;
    };
    const uint8_t tail = min<uint8_t>(7, pHEIGHT - 1);
    for (uint8_t i = tail; i > 0; --i) {
      const uint8_t heat = 225 - i * 175 / tail;
      plot(xAt(y + i), y + i, CRGB(heat, heat / 4, heat / 24));
    }
    plot(xAt(y), y, CRGB(255, 242, 188));
    return;
  }

  const uint16_t sinceImpact = age - fallTime;
  if (sinceImpact < 360) {
    const uint8_t glow = 255 - uint32_t(sinceImpact) * 255 / 360;
    const int16_t radius = 1 + sinceImpact / 120;
    for (int16_t dx = -radius; dx <= radius; ++dx) {
      plot(impactX + dx, 0, CRGB(glow, glow / 3, 0));
    }
    plot(impactX, 1, CRGB(glow, glow * 2 / 3, glow / 3));
  }

  const int16_t tick = sinceImpact / 25;
  for (const Fragment &fragment : fragments) {
    const int32_t height = 256 + int32_t(fragment.vy) * tick - int32_t(3) * tick * tick;
    if (height < 256) continue;
    const int16_t x = impactX + int32_t(fragment.vx) * tick / 256;
    const int16_t y = height / 256;
    const uint8_t heat = max(0, int(fragment.heat) - tick * 4);
    plot(x, y, CRGB(heat, heat / 2, heat / 9));
  }
}
