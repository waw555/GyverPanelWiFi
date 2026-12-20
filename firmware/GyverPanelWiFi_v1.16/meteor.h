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
  struct Meteor {
    Fragment fragments[12];
    int16_t startX, impactX;
    uint16_t startAt;
  };
  static Meteor meteors[5];
  static uint32_t previous;
  static uint16_t age;
  static uint8_t count, lastSetting;
  const uint8_t rawSetting = getEffectScaleParamValue(MC_METEOR);
  const uint8_t setting = rawSetting <= 5 ? rawSetting : 0;
  const uint16_t fallTime = 650 + uint16_t(pHEIGHT) * 12;
  constexpr uint16_t afterImpact = 1700;

  const uint32_t now = millis();
  const uint16_t elapsed = min<uint32_t>(now - previous, 100) *
                           (55 + uint16_t(255 - getEffectSpeedValue(MC_METEOR))) / 150;
  previous = now;
  if (loadingFlag || !count || setting != lastSetting || age >= meteors[count - 1].startAt + fallTime + afterImpact) {
    loadingFlag = false;
    lastSetting = setting;
    age = 0;
    count = setting == 5 ? random8(1, 6) : setting + 1;
    const int16_t drift = max(1, int(pWIDTH) / 3);
    uint8_t sectors[] = {0, 1, 2, 3, 4};
    uint16_t startAt = 0;
    for (uint8_t i = 0; i < count; ++i) {
      auto &meteor = meteors[i];
      const uint8_t draw = random8(i, count);
      const uint8_t sector = sectors[draw];
      sectors[draw] = sectors[i];
      const uint8_t first = 1 + uint16_t(sector) * (pWIDTH - 2) / count;
      const uint8_t end = max(int(first) + 1, 1 + (sector + 1) * (pWIDTH - 2) / count);
      meteor.startAt = startAt;
      startAt += random16(260, 1001);
      meteor.impactX = random8(first, end);
      meteor.startX = meteor.impactX + (random8(2) ? drift : -drift);
      uint8_t fragmentIndex = 0;
      for (auto &fragment : meteor.fragments) {
        const int8_t spread = random8(35, 115);
        fragment = {int8_t(fragmentIndex++ & 1 ? spread : -spread), random8(76, 142), random8(165, 255)};
      }
    }
  } else {
    age += elapsed;
  }

  FastLED.clear();
  const auto plot = [](int16_t x, int16_t y, const CRGB &color) {
    importedAddPixel(x, y, color);
  };
  for (uint8_t x = 0; x < pWIDTH; ++x) plot(x, 0, CRGB(19, 9, 3));

  for (uint8_t i = 0; i < count; ++i) {
    const auto &meteor = meteors[i];
    if (age < meteor.startAt) break;
    const uint16_t flightAge = age - meteor.startAt;
    if (flightAge >= fallTime + afterImpact) continue;
    const int16_t startX = meteor.startX, impactX = meteor.impactX;
    if (flightAge < fallTime) {
      const uint16_t t = uint32_t(flightAge) * 256 / fallTime;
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
      continue;
    }

    const uint16_t sinceImpact = flightAge - fallTime;
    if (sinceImpact < 360) {
      const uint8_t glow = 255 - uint32_t(sinceImpact) * 255 / 360;
      const int16_t radius = 1 + sinceImpact / 120;
      for (int16_t dx = -radius; dx <= radius; ++dx) {
        plot(impactX + dx, 0, CRGB(glow, glow / 3, 0));
      }
      plot(impactX, 1, CRGB(glow, glow * 2 / 3, glow / 3));
    }

    const int16_t tick = sinceImpact / 25;
    for (const Fragment &fragment : meteor.fragments) {
      const int32_t height = 256 + int32_t(fragment.vy) * tick - int32_t(3) * tick * tick;
      if (height < 256) continue;
      const int16_t x = impactX + int32_t(fragment.vx) * tick / 256;
      const int16_t y = height / 256;
      const uint8_t heat = max(0, int(fragment.heat) - tick * 4);
      plot(x, y, CRGB(heat, heat / 2, heat / 9));
    }
  }
}
