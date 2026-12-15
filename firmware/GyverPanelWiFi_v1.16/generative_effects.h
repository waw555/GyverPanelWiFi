#pragma once

// Each animation has its own field, while the coordinate and palette logic
// is shared. Logical XY works for every controller wiring orientation.
static uint8_t orbitPlanetCount(uint8_t density) {
  return 1 + (uint16_t(density) * 4 + 127) / 255;
}

static void renderGenerativeEffect(uint8_t mode) {
  static uint16_t phase;
  if (loadingFlag) {
    loadingFlag = false;
    phase = 0;
  }
  const uint8_t speed = getEffectSpeedValue(mode);
  const uint8_t style = getEffectScaleParamValue2(mode);
  const uint8_t brightness = getBrightnessCalculated(globalBrightness, getEffectContrastValue(mode));
  phase += 1 + (255 - speed) / 32;
  const uint8_t variant = mode - MC_GENERATIVE_FIRST;
  const uint8_t planets = mode == MC_PLANET_ORBITS ? orbitPlanetCount(getEffectScaleParamValue(mode)) : 0;
  int16_t orbitX[5], orbitY[5];
  for (uint8_t orbit = 0; orbit < planets; ++orbit) {
    const uint8_t angle = phase / (orbit + 1) + orbit * 83;
    orbitX[orbit] = (cos8(angle) - 128) * (orbit + 2) / 7;
    orbitY[orbit] = (sin8(angle) - 128) * (orbit + 2) / 10;
  }
  for (int16_t y = 0; y < pHEIGHT; ++y) {
    const int16_t py = int32_t(y) * 256 / pHEIGHT - 128;
    for (int16_t x = 0; x < pWIDTH; ++x) {
      const int16_t px = int32_t(x) * 256 / pWIDTH - 128;
      const uint16_t r = sqrtf(int32_t(px) * px + int32_t(py) * py);
      const uint8_t grain = planets ? 0 : inoise8(px * 2, py * 2, phase * 3);
      uint8_t hue = 0, light = 0, saturation = 255;
      switch (variant) {
        // 100/101 «Гравитационная линза» (MC_GENERATIVE_FIRST).
        // Движущееся кольцо искажает окружающее звёздное поле.
        // P2 — сдвиг оттенков. Скорость меняет шаг фазы.
        case 0: { // A moving ring bends the surrounding star field.
          const uint8_t ring = 66 + sin8(phase / 2) / 8;
          const uint8_t distance = abs(int(r) - ring);
          light = qadd8(qsub8(230, qmul8(distance, 22)), qsub8(grain, 208));
          hue = 155 + grain / 3;
          saturation = 155;
          break;
        }
        // 103/104 «Ледяной разлом» (MC_GENERATIVE_FIRST + 3).
        // Изломы шумового поля образуют светящиеся ледяные трещины.
        // P2 — сдвиг палитры; скорость меняет шаг фазы.
        case 3: { // Crevasses follow the moving contour of a noise field.
          const uint8_t fissure = abs(int(grain) - 131);
          light = qadd8(15, qsub8(220, qmul8(fissure, 20)));
          hue = 142 + grain / 6;
          saturation = 140 + fissure;
          break;
        }
        // 104/105 «Орбиты планет» (MC_GENERATIVE_FIRST + 4).
        // Несколько планет движутся по наклонным эллипсам.
        // P2 — сдвиг оттенков; скорость меняет шаг фазы.
        case 4: { // Planets travel around tilted ellipses.
          if (r < 16) { light = 255; hue = 31; }
          for (uint8_t orbit = 0; orbit < planets; ++orbit) {
            const int16_t dx = px - orbitX[orbit], dy = py - orbitY[orbit];
            const int32_t distance = int32_t(dx) * dx + int32_t(dy) * dy;
            if (distance < 450 && 250 - distance / 3 > light) {
              light = 250 - distance / 3;
              hue = 22 + orbit * 51;
            }
          }
          break;
        }
        // 105/106 «Коралловый риф» (MC_GENERATIVE_FIRST + 5).
        // Мягкие силуэты кораллов с мерцающими верхушками.
        // P2 — сдвиг оттенков; скорость меняет шаг фазы.
        case 5: { // Soft coral silhouettes and shimmering tips.
          const uint8_t canopy = inoise8(x * 104, phase * 2);
          const int16_t depth = int16_t(canopy) - (py + 128);
          light = depth < 0 ? grain / 12 : qsub8(225, min(225, depth * 2));
          hue = 201 + px / 4 + grain / 5;
          break;
        }
        // 106/107 «Врата гиперпространства» (MC_GENERATIVE_FIRST + 6).
        // Расширяющиеся кольца распадаются на радиальные ворота.
        // P2 — сдвиг оттенков; скорость меняет шаг фазы.
        case 6: { // Expanding rings break into radial gates.
          const uint8_t angle = uint8_t(int16_t(atan2f(py, px) * (128.0f / PI)));
          light = scale8(qsub8(sin8(r * 4 - phase * 3), 78), sin8(angle * 6 + phase));
          hue = angle / 2 + phase / 3;
          break;
        }
        // 107/108 «Магнитные дуги» (MC_GENERATIVE_FIRST + 7).
        // Между двумя полюсами изгибаются магнитные линии.
        // P2 — сдвиг оттенков; скорость меняет шаг фазы.
        case 7: { // Animated magnetic field lines around two poles.
          const int32_t field = int32_t(px) * px * 2 - int32_t(py) * py;
          light = qsub8(sin8(field / 95 + phase * 2), 145);
          hue = px < 0 ? 160 + grain / 8 : 231 + grain / 8;
          break;
        }
        // 108/109 «Песчаный прилив» (MC_GENERATIVE_FIRST + 8).
        // Полосы ряби перекатываются по песчаным гребням.
        // P2 — сдвиг оттенков; скорость меняет шаг фазы.
        case 8: { // Wind ripples roll across sand ridges.
          const uint8_t ridge = sin8(py * 3 + grain / 2 + phase * 2);
          light = scale8(ridge, 110 + grain / 2);
          hue = 18 + ridge / 14;
          break;
        }
        // 109/110 «Реактор» (MC_GENERATIVE_FIRST + 9).
        // Светящееся ядро пульсирует за четырьмя вращающимися лопастями.
        // P2 — сдвиг оттенков; скорость меняет шаг фазы.
        case 9: { // The core pulses behind four rotating shielding vanes.
          const uint8_t angle = uint8_t(int16_t(atan2f(py, px) * (128.0f / PI)));
          light = r < 33 ? 155 + sin8(phase * 2) / 3
                         : scale8(qsub8(220, min(255, abs(int(r) - 72) * 3)), sin8(angle * 4 - phase));
          hue = r < 33 ? 88 : 119 + (r & 31);
          break;
        }
      }
      drawPixelXY(x, y, CHSV(hue + style, saturation, scale8(light, brightness)));
    }
  }
}
