#pragma once

// Radar sweep inspired by Aurora PatternRadar (Jason Coon):
// https://github.com/pixelmatix/aurora/blob/master/PatternRadar.h
// Opposing DNA strand phases inspired by ldirko's DNA Spiral, as seen in WLED:
// https://editor.soulmatelights.com/gallery/512-dna-spiral-variation

constexpr uint8_t RADAR_GRID_MAX = 100;
constexpr uint8_t RADAR_GRID_ENABLED = 0x80;
// Version, contact brightness, color mode, contact RGB, grid flags and percent, grid RGB.
const uint8_t defaultRadarSettings[] = {2, 255, 0, 160, 255, 30, RADAR_GRID_ENABLED | 10, 0, 255, 0};
uint8_t radarSettings[sizeof(defaultRadarSettings)];

void loadRadarSettings() {
  memcpy(radarSettings, defaultRadarSettings, sizeof(radarSettings));
  if (!spiffs_ok) return;
  File file = LittleFS.open("/radar.cfg", "r");
  uint8_t options[sizeof(radarSettings)];
  if (!file) return;
  const size_t size = file.size();
  if ((size != 7 && size != sizeof(options)) || file.read(options, size) != size || options[2] > 2) return;
  if (size == 7 && options[0] == 1) {
    const uint8_t oldLevel = options[6] & ~RADAR_GRID_ENABLED;
    if (oldLevel > 26) return;
    memcpy(radarSettings + 1, options + 1, 5);
    radarSettings[6] = (options[6] & RADAR_GRID_ENABLED) | ((oldLevel * 100 + 13) / 26);
  } else if (size == sizeof(options) && options[0] == defaultRadarSettings[0] &&
             (options[6] & ~RADAR_GRID_ENABLED) <= RADAR_GRID_MAX) {
    memcpy(radarSettings, options, sizeof(options));
  }
}

bool saveRadarSettings(const uint8_t* options) {
  if (memcmp(radarSettings, options, sizeof(radarSettings)) == 0) return true;
  if (!spiffs_ok) return false;
  File file = LittleFS.open("/radar.tmp", "w");
  if (!file) return false;
  const bool written = file.write(options, sizeof(radarSettings)) == sizeof(radarSettings);
  file.close();
  if (!written || !LittleFS.rename("/radar.tmp", "/radar.cfg")) {
    LittleFS.remove("/radar.tmp");
    return false;
  }
  memcpy(radarSettings, options, sizeof(radarSettings));
  return true;
}

uint8_t radarMarkCount(uint8_t density) {
  return 1 + (uint16_t(density) * 4 + 127) / 255;
}

uint8_t pinwheelRayCount(uint8_t density) {
  return 5 + min(4, density / 50);
}

// High bits share the existing effect flags, including settings synchronization.
uint8_t referenceEffectOption(uint8_t effect, uint8_t shift) {
  const uint8_t value = (EEPROMread(effectSettingsAddress(effect) + 1) >> shift) & 3;
  return value == 3 ? 0 : value;
}

void setReferenceEffectOption(uint8_t effect, uint8_t shift, uint8_t value) {
  const uint16_t address = effectSettingsAddress(effect) + 1;
  EEPROMwrite(address, (EEPROMread(address) & ~(3 << shift)) | (value << shift));
}

uint8_t galaxyRingCount(uint8_t density) {
  return map8(density, 2, 4);
}

static uint8_t radarAngle(int16_t x, int16_t y) {
  const uint16_t ax = abs(x), ay = abs(y);
  if (!ax && !ay) return 0;
  // Approximate atan in one octant, then reflect into the other octants.
  const unsigned ratio = (unsigned(min(ax, ay)) * 256) / max(ax, ay);
  const uint8_t octant = (ratio * (40 - (ratio >> 5))) >> 8;
  const uint8_t angle = ay > ax ? 64 - octant : octant;
  const uint8_t half = x < 0 ? 128 - angle : angle;
  return y < 0 ? -half : half;
}

static void referencePlot(float x, float y, CRGB color) {
  if (x >= 0 && x < pWIDTH && y >= 0 && y < pHEIGHT) drawPixelXYF(x, y, color);
}

struct RadarContact {
  uint32_t legStarted;
  uint16_t legDuration;
  uint8_t bearing, from, to;
};

static void renderRadarContacts(uint8_t phase, uint8_t brightness, uint8_t trail,
                                float centerX, float centerY, int16_t radius, uint8_t count, bool entering) {
  static RadarContact contacts[5];
  static uint8_t previousCount;
  static uint8_t randomHue;
  const uint32_t now = millis();
  constexpr uint8_t radarRange = 160;
  if (entering) randomHue = random8();
  for (uint8_t i = 0; i < count; ++i) {
    RadarContact& contact = contacts[i];
    if (entering || i >= previousCount || !contact.legDuration) {
      contact = {now, random16(1800, 5500), random8(), random8(45, 154), random8(170, 241)};
    } else if (now - contact.legStarted >= contact.legDuration) {
      const bool approaching = contact.to < contact.from;
      contact.from = contact.to;
      contact.to = approaching ? random8(130, 241) : random8(30, 138);
      if (contact.from > radarRange) {
        contact.bearing = random8();
      }
      contact.legStarted = now;
      contact.legDuration = random16(1800, 5500);
    }
    const float progress = float(now - contact.legStarted) / contact.legDuration;
    const float distance = contact.from + (int16_t(contact.to) - contact.from) * progress;
    if (distance > radarRange) continue;

    const float range = distance * radius / (2.0f * radarRange);
    const float x = centerX + (int16_t(cos8(contact.bearing)) - 128) * range / 128.0f;
    const float y = centerY + (int16_t(sin8(contact.bearing)) - 128) * range / 128.0f;
    const uint8_t age = phase - contact.bearing;
    const uint8_t flash = age < trail ? uint16_t(trail - age) * 155 / trail : 0;
    const uint8_t intensity = scale8_video(100 + flash, brightness);
    CRGB color(radarSettings[3], radarSettings[4], radarSettings[5]);
    if (radarSettings[2] == 1) color = CHSV(randomHue, 210, 255);
    if (radarSettings[2] == 2) color = CHSV(i * 51, 210, 255);
    color.nscale8_video(intensity);
    if (intensity) referencePlot(x, y, color);
  }
  previousCount = count;
}

// «Зелёный радар» (MC_GREEN_RADAR). Цели меняют дистанцию и выходят за пределы сектора.
// P1 — 1–5 отметок. P2 — послесвечение. Отдельно регулируются цвет и яркость отметок и сетка.
static void renderGreenRadar(uint8_t phase, uint8_t brightness, uint8_t density, uint8_t style, bool entering) {
  // Radar coordinates are doubled around the center. Inset the sweep by one LED.
  const int16_t radius = max(1, min(pWIDTH, pHEIGHT) - 3);
  // On even matrices the center falls between pixels, one doubled unit from either axis.
  const int32_t radiusSquared = int32_t(radius) * radius + 1;
  const int16_t innerRadius = max(0, radius - 2);
  const int32_t rimStart = int32_t(innerRadius) * innerRadius;
  const uint8_t trail = map8(style, 150, 252);
  const int16_t spacing = max(3, radius / 3);
  const uint8_t gridLevel = radarSettings[6] & RADAR_GRID_ENABLED ? radarSettings[6] & ~RADAR_GRID_ENABLED : 0;
  const uint8_t gridLight = scale8_video(uint16_t(gridLevel) * 192 / RADAR_GRID_MAX, brightness);
  CRGB gridColor(radarSettings[7], radarSettings[8], radarSettings[9]);
  gridColor.nscale8_video(gridLight);
  for (int16_t y = 0; y < pHEIGHT; ++y) {
    const int16_t dy = 2 * y - (pHEIGHT - 1);
    for (int16_t x = 0; x < pWIDTH; ++x) {
      const int16_t dx = 2 * x - (pWIDTH - 1);
      const int32_t distance = int32_t(dx) * dx + int32_t(dy) * dy;
      bool grid = gridLight && (dx == (pWIDTH % 2 == 0) || dy == (pHEIGHT % 2 == 0));
      for (int16_t ring = spacing; gridLight && !grid && int32_t(ring - 1) * (ring - 1) <= distance; ring += spacing) {
        grid = distance <= int32_t(ring) * ring;
      }
      uint8_t fade = 0;
      if (distance <= radiusSquared) {
        const uint8_t age = phase - radarAngle(dx, dy);
        fade = age < trail ? 255U * (trail - age) / trail : 0;
      } else if (!grid) {
        continue;
      }
      // Keep the outer pixel of the moving sector visible through the trail.
      const bool outerSweep = distance > rimStart && distance <= radiusSquared;
      const uint8_t level = outerSweep ? fade : scale8_video(fade, fade);
      const uint8_t green = scale8_video(level, brightness);
      CRGB color(0, green, green >> 4);
      if (grid) color += gridColor;
      drawPixelXY(x, y, color);
    }
  }

  renderRadarContacts(phase, scale8_video(brightness, radarSettings[1]), trail,
                      (pWIDTH - 1) * 0.5f, (pHEIGHT - 1) * 0.5f, radius, radarMarkCount(density), entering);
}

// 111/112 «ДНК — двойная спираль» (MC_VERTICAL_DNA).
// Две вертикальные цветные спирали вращаются с видимыми перемычками.
// P1 — частота витков. P2 — шаг перемычек; скорость меняет вращение.
static void renderVerticalDna(uint8_t phase, uint8_t brightness, uint8_t density, uint8_t style) {
  const float center = (pWIDTH - 1) * 0.5f;
  const float radius = center * 0.86f;
  const uint16_t twist = 130 + uint16_t(density) * 420 / 255;
  const uint8_t rungStep = map8(style, 2, 5);
  for (int16_t y = 0; y < pHEIGHT; ++y) {
    const uint8_t angle = phase + uint32_t(y) * twist / max(1, pHEIGHT - 1);
    const float offset = (sin8(angle) - 128) * radius / 128.0f;
    const float firstX = center + offset, secondX = center - offset;
    const uint8_t depth = cos8(angle);
    const uint8_t firstLight = scale8_video(84 + scale8(depth, 171), brightness);
    const uint8_t secondLight = scale8_video(84 + scale8(255 - depth, 171), brightness);

    if (y % rungStep == 0) {
      const uint8_t light = scale8_video(84, brightness);
      drawLine(int(firstX + 0.5f), y, int(secondX + 0.5f), y, CRGB(light / 3, light / 2, light));
    }
    const CRGB front(firstLight, scale8(firstLight, 224), scale8(firstLight, 195));
    const CRGB back(scale8(secondLight, 200), scale8(secondLight, 217), secondLight);
    referencePlot(firstX, y, front);
    referencePlot(secondX, y, back);
    if ((y & 1) == 0) {
      const CRGB red(firstLight / 2, firstLight / 12, 0);
      const CRGB gold(secondLight / 2, secondLight / 3, 0);
      referencePlot(firstX + (offset >= 0 ? 0.65f : -0.65f), y, red);
      referencePlot(secondX + (offset >= 0 ? -0.65f : 0.65f), y, gold);
    }
  }
}

// The SmartMatrix stills guide the palette and shape of these procedural effects.
// 112/113 «Радужная восьмёрка» (MC_RAINBOW_RIBBON).
// Радужная лента проходит по траектории восьмёрки.
// P1 — длина ленты. P2 — ширина ленты; скорость меняет движение.
static void renderRainbowRibbon(uint8_t phase, uint8_t brightness, uint8_t density, uint8_t style,
                               bool vertical, bool reverse) {
  const float cx = (pWIDTH - 1) * 0.5f, cy = (pHEIGHT - 1) * 0.5f;
  const uint8_t length = map8(density, 200, 255);
  const float spread = 0.35f + style / 255.0f;
  for (uint16_t tail = 0; tail < length; tail += 3) {
    const uint8_t angle = reverse ? tail - phase : phase - tail;
    const float x = (sin8(angle) - 128) / 128.0f;
    const float y = (sin8(angle * 2 + 16) - 128) / 128.0f;
    const float along = 0.72f * x - 0.12f * y;
    const float across = 0.58f * y + 0.25f * x;
    const float px = cx + cx * (vertical ? -across : along);
    const float py = cy + cy * (vertical ? along : across);
    const uint8_t light = scale8_video(brightness, 100 + 155UL * (length - tail) / length);
    const CRGB color = CHSV(angle + phase, 240, light);
    referencePlot(px, py, color);
    referencePlot(px + (vertical ? 0 : spread), py + (vertical ? spread : 0), color);
    referencePlot(px - (vertical ? 0 : spread), py - (vertical ? spread : 0), color);
  }
}

// 113/114 «Цветная вертушка» (MC_COLOR_PINWHEEL).
// Цветные лучи вращаются вокруг центра.
// P1 — число лучей. P2 — ширина луча; скорость меняет вращение.
static void renderColorPinwheel(uint16_t rotation, uint8_t brightness, uint8_t count, uint8_t style) {
  const uint8_t phase = rotation >> 4;
  const uint8_t huePhase = rotation >> 6;
  const float cx = (pWIDTH - 1) * 0.5f, cy = (pHEIGHT - 1) * 0.5f;
  const float radius = min(cx, cy);
  const float width = 0.28f + style / 255.0f;
  for (uint8_t ray = 0; ray < count; ++ray) {
    const uint8_t angle = phase + 256U * ray / count;
    const float dx = (cos8(angle) - 128) / 128.0f, dy = (sin8(angle) - 128) / 128.0f;
    const float end = radius * (0.80f + sin8(phase * 2 + ray * 37) / 2000.0f);
    const CRGB color = CHSV(256U * ray / count + huePhase, 225, scale8_video(brightness, 165));
    for (float r = radius * 0.35f; r <= end; r += 0.45f) {
      const float x = cx + r * dx, y = cy + r * dy;
      referencePlot(x, y, color);
      referencePlot(x - dy * width, y + dx * width, color);
      referencePlot(x + dy * width, y - dx * width, color);
    }
  }
}

// 114/115 «Синяя галактика» (MC_BLUE_GALAXY).
// Синие кольца колеблются вокруг светящегося ядра.
// P1 — 2–4 кольца. P2 — неровность колец; скорость меняет фазу.
static void renderBlueGalaxy(uint8_t phase, uint8_t brightness, uint8_t density, uint8_t style) {
  const float cx = (pWIDTH - 1) * 0.5f, cy = (pHEIGHT - 1) * 0.5f;
  const uint8_t rings = galaxyRingCount(density);
  const float wobble = 0.055f + style / 2000.0f;
  for (uint8_t ring = 0; ring < rings; ++ring) {
    for (uint16_t t = 0; t < 256; t += 4) {
      const uint8_t angle = t + phase;
      const float ripple = (sin8(angle * 5 + phase * 2 + ring * 37) - 128) / 128.0f;
      const float radius = 0.92f - ring * 0.21f + wobble * ripple;
      const float dx = (cos8(angle) - 128) / 128.0f, dy = (sin8(angle) - 128) / 128.0f;
      const uint8_t light = scale8_video(brightness, 27 + sin8(angle - phase * 3 + ring * 41) / 3);
      referencePlot(cx + cx * radius * dx, cy + cy * radius * dy, CRGB(light / 3, light / 2, light));
    }
  }
  const float x = cx + cx * (cos8(phase) - 128) / 410.0f;
  const float y = cy + cy * (sin8(phase) - 128) / 410.0f;
  const CRGB halo(brightness / 5, brightness / 3, brightness / 2);
  referencePlot(x - 0.6f, y, halo);
  referencePlot(x + 0.6f, y, halo);
  referencePlot(x, y - 0.6f, halo);
  referencePlot(x, y + 0.6f, halo);
  referencePlot(x, y, CRGB(brightness / 2, brightness * 3 / 4, brightness));
}

static void renderReferenceEffect(uint8_t mode) {
  static uint16_t phase;
  const bool entering = loadingFlag;
  if (entering) {
    loadingFlag = false;
    phase = 0;
  }
  if (pWIDTH < 1 || pHEIGHT < 1) return;
  const uint8_t step = 12 + (255 - getEffectSpeedValue(mode)) / 3;
  phase += step;
  const uint8_t brightness = 255;
  const uint8_t density = getEffectScaleParamValue(mode);
  const uint8_t style = getEffectScaleParamValue2(mode);
  FastLED.clear();
  switch (mode) {
    case MC_GREEN_RADAR: renderGreenRadar(phase >> 4, brightness, density, style, entering); break;
    case MC_VERTICAL_DNA: renderVerticalDna(phase >> 4, brightness, density, style); break;
    case MC_RAINBOW_RIBBON: {
      static bool autoVertical, autoReverse;
      if (entering) {
        autoVertical = random8(2);
        autoReverse = random8(2);
      }
      const uint8_t orientation = referenceEffectOption(mode, 3);
      const uint8_t movement = referenceEffectOption(mode, 5);
      renderRainbowRibbon(phase >> 4, brightness, density, style,
                          orientation == 2 ? autoVertical : orientation == 1,
                          movement == 2 ? autoReverse : movement == 1);
      break;
    }
    case MC_COLOR_PINWHEEL: {
      static uint8_t autoRays = 5;
      if (entering) autoRays = random8(5, 10);
      renderColorPinwheel(phase, brightness,
                          referenceEffectOption(mode, 3) ? autoRays : pinwheelRayCount(density), style);
      break;
    }
    case MC_BLUE_GALAXY: renderBlueGalaxy(phase >> 4, brightness, density, style); break;
  }
}
