#pragma once

// Adapted from the supplied FastLED examples by Mark Kriegsman.
// All drawing uses the firmware's LED buffer and frame scheduler.

// 63/64 «Цирковая вывеска» (MC_CIRCUS_MARQUEE).
// Движущиеся разноцветные полосы как огни вывески.
// Скорость меняет интервал кадров; цветовой цикл задан кодом. P1/P2 отсутствуют.
void circusMarqueeRoutine() {
  if (loadingFlag) {
    loadingFlag = false;
    FastLED.clear();
  }
  fadeUsingColor(leds, NUM_LEDS, CRGB(200, 185, 150));
  const uint8_t step = (millis() / 252) % 3;
  for (uint16_t i = 0; i < NUM_LEDS; ++i) {
    if ((i + 1) % 3 != step) leds[i] += CRGB(80, 50, 20);
  }
}

static uint8_t* mapTwinkleStates = nullptr;

void mapTwinkleRoutineRelease() {
  delete[] mapTwinkleStates;
  mapTwinkleStates = nullptr;
}

// 69/70 «Карта мерцания» (MC_MAP_TWINKLE).
// Случайные пиксели мерцают в координатах матрицы.
// Скорость меняет шаг обновления; отдельного регулятора плотности нет.
void mapTwinkleRoutine() {
  if (loadingFlag) {
    mapTwinkleRoutineRelease();
    mapTwinkleStates = new uint8_t[NUM_LEDS]();
    if (!mapTwinkleStates) return;
    fill_solid(leds, NUM_LEDS, CRGB(32, 0, 32));
    loadingFlag = false;
  }
  for (uint16_t i = 0; i < NUM_LEDS; ++i) {
    if (mapTwinkleStates[i] == 0) {
      if (random8() < 1) mapTwinkleStates[i] = 1;
    } else if (mapTwinkleStates[i] == 1) {
      if (leds[i].r >= 64) mapTwinkleStates[i] = 2;
      else leds[i] += CRGB(4, 0, 4);
    } else if (leds[i].r <= 32) {
      leds[i] = CRGB(32, 0, 32);
      mapTwinkleStates[i] = 0;
    } else {
      leds[i] -= CRGB(1, 0, 1);
    }
  }
}

// 71/72 «Пульс палитр» (MC_PALETTE_BEAT).
// Цвета палитры пульсируют в разных местах полосы.
// Скорость меняет интервал кадров; частоты пульсации встроены.
void paletteBeatRoutine() {
  loadingFlag = false;
  const CRGBPalette16 rainbow(RainbowColors_p);
  const CRGBPalette16 red(CRGB::Red);
  CRGBPalette16 mixed;
  const uint8_t amount = cubicwave8(beat8(60));
  for (uint8_t i = 0; i < 16; ++i) mixed[i] = blend(rainbow[i], red[i], amount);
  fill_palette(leds, NUM_LEDS, millis() / 2, 7, mixed, 255, LINEARBLEND);
}

// 72/73 «Переход палитр» (MC_PALETTE_CROSSFADE).
// Текущая палитра плавно переходит в следующую.
// Скорость меняет обновление; последовательность палитр задана кодом.
void paletteCrossfadeRoutine() {
  static CRGBPalette16 current;
  static CRGBPalette16 target;
  static uint32_t started;
  static uint8_t previous, hue;
  if (loadingFlag) {
    loadingFlag = false;
    current = CRGBPalette16(CRGB::Black);
    started = millis();
    previous = 255;
    hue = 0;
  }
  const uint8_t phase = ((millis() - started) / 10000) % 6;
  if (phase != previous) {
    previous = phase;
    const CRGB green(CRGB::Green), purple(CHSV(HUE_PURPLE, 255, 255));
    const CRGB black(CRGB::Black), white(CRGB::White);
    switch (phase) {
      case 0: target = RainbowColors_p; break;
      case 1: target = CRGBPalette16(green, green, black, black, purple, purple, black, black,
                                     green, green, black, black, purple, purple, black, black); break;
      case 2: target = CRGBPalette16(black, black, black, white, black, black, black, white,
                                     black, black, black, white, black, black, black, white); break;
      case 3: target = LavaColors_p; break;
      case 4: target = CloudColors_p; break;
      case 5: target = PartyColors_p; break;
    }
  }
  nblendPaletteTowardPalette(current, target, 24);
  uint8_t index = ++hue;
  for (uint16_t i = 0; i < NUM_LEDS; ++i, index += 3) {
    leds[i] = ColorFromPalette(current, index + sin8(i * 16));
  }
}

// 67/68 «Диско-стробоскоп» (MC_DISCO_STROBE).
// Резкие вспышки цветных полос из палитры.
// Скорость меняет интервал кадров. P1/P2 отсутствуют; автосмена по умолчанию выключена.
void discoPaletteRoutine() {
  const CRGB purple(0x6611FF), orange(0xFF6600), green(0x00FF11), white(0xCCCCCC);
  const CRGBPalette16 palette(purple, purple, purple, purple, orange, orange, orange, orange,
                              purple, purple, purple, purple, green, green, green, white);
  static uint8_t phase, hue;
  static int8_t start;
  if (loadingFlag) {
    loadingFlag = false;
    phase = hue = start = 0;
  }
  FastLED.clear();
  phase = (phase + 1) % 4;
  if (phase != 0) return;
  const uint8_t period = beatsin8(8, 4, 10);
  const uint8_t width = period / 4 + 1;
  int8_t speed = beatsin8(30, 1, period);
  if (speed >= period / 2) speed -= period;
  const uint8_t step = scale8(cubicwave8(ease8InOutCubic(ease8InOutCubic(beat8(2)))), 130);
  ++hue;
  start += speed;
  while (start >= period) { start -= period; hue -= step; }
  while (start < 0) { start += period; hue += step; }
  uint8_t color = hue;
  for (uint16_t i = start; i < NUM_LEDS; i += period, color += step) {
    fill_solid(leds + i, min(uint32_t(width), NUM_LEDS - i),
               ColorFromPalette(palette, color, 255, NOBLEND));
  }
}

static void importedAddPixel(int x, int y, const CRGB& color) {
  if (x < 0 || y < 0 || x >= pWIDTH || y >= pHEIGHT) return;
  const int16_t index = getPixelNumber(x, y);
  if (index >= 0 && uint32_t(index) < NUM_LEDS) leds[index] += color;
}

// 76/77 «Салют 2025» (MC_FIREWORKS_2025).
// Разноцветные залпы со следами и расходящимися частицами.
// Скорость меняет шаг симуляции; отдельного ползунка залпов нет.
void matrix2025FireworksRoutine() {
  if (loadingFlag) {
    loadingFlag = false;
    FastLED.clear();
  }
  fadeToBlackBy(leds, NUM_LEDS, 25);
  const int x = random8(pWIDTH), y = random8(pHEIGHT);
  const CRGB color = CHSV(random8(), 255, 255);
  importedAddPixel(x, y, color);
  for (uint8_t i = 0; i < 6; ++i) importedAddPixel(x + random8(3) - 1, y + random8(3) - 1, color);
}

// Q8.8 coordinates in matrix space, including the fractional plotting weights.
struct ImportedParticle {
  int32_t x, y;
  int16_t vx, vy;
  CRGB color;
  bool active;

  void plot() const {
    if (!active || x < 0 || y < 0) return;
    const int ix = x >> 8, iy = y >> 8;
    const uint8_t fx = x, fy = y;
    for (uint8_t dx = 0; dx < 2; ++dx) {
      for (uint8_t dy = 0; dy < 2; ++dy) {
        const uint8_t weight = scale8(dx ? fx : 255 - fx, dy ? fy : 255 - fy);
        CRGB pixel = color;
        pixel.nscale8_video(weight);
        importedAddPixel(ix + dx, iy + dy, pixel);
      }
    }
  }
};

// 68/69 «Салют XY» (MC_FIREWORKS_XY).
// Салют с запуском и разлётом искр по логическим координатам.
// Скорость меняет шаг кадров; траектория, сила и цвет задаются алгоритмом.
void fireworksXYRoutine() {
  static ImportedParticle shell;
  static ImportedParticle sparks[12];
  static uint16_t launchCountdown;
  if (loadingFlag) {
    loadingFlag = false;
    shell.active = false;
    for (auto& spark : sparks) spark.active = false;
    launchCountdown = 0;
  }

  fill_solid(leds, NUM_LEDS, CRGB(0, 0, 2));
  leds[random16(NUM_LEDS)] = CRGB(2, 0, 2);
  if (shell.active) {
    shell.x += shell.vx;
    shell.y += shell.vy;
    shell.vy -= 3;
    if (shell.vy <= 0) {
      shell.active = false;
      const uint8_t count = random8(6, 13);
      for (uint8_t i = 0; i < count; ++i) {
        sparks[i] = {shell.x, shell.y, int16_t(random16(301) - 150),
                     int16_t(random16(241) - 80), shell.color, true};
      }
    }
    shell.plot();
  } else if (launchCountdown != 0) {
    --launchCountdown;
  } else {
    shell = {int32_t(pWIDTH - 1) * 128, 0, int16_t(random8(25) - 12),
             int16_t(sqrtf(6.0f * 256 * max(1, pHEIGHT - 2)) * (random8(78, 99) / 100.0f)),
             CHSV(random8(), 240, 200), true};
    launchCountdown = random16(60, 200);
  }
  for (auto& spark : sparks) {
    if (!spark.active) continue;
    spark.x += spark.vx;
    spark.y += spark.vy;
    spark.vy -= 3;
    spark.color.nscale8(247);
    if (!spark.color || spark.y < 0 || spark.x < 0 || spark.x >= int32_t(pWIDTH) * 256) {
      spark.active = false;
    }
    spark.plot();
  }
}

// 75/76 «Радуга и конфетти» (MC_SIMULTANEOUS_PATTERNS).
// Радужный фон и конфетти работают одновременно.
// Скорость меняет шаг кадров; параметры слоёв встроены.
void simultaneousPatternsRoutine() {
  static uint8_t hue;
  if (loadingFlag) {
    loadingFlag = false;
    hue = 0;
    FastLED.clear();
  }
  const uint16_t left = NUM_LEDS / 4;
  if (left != 0) {
    fadeToBlackBy(leds, left, 30);
    leds[random16(left)] += CHSV(hue - 32 + random8(64), 200, 255);
  }
  const uint16_t right = min(NUM_LEDS, uint32_t(left + 2));
  fill_rainbow(leds + right, NUM_LEDS - right, hue--, 17);
}

// 70/71 «Сегментная вывеска» (MC_MARQUEE_OVERLAY).
// Движущаяся многосегментная цветная вывеска.
// Скорость меняет интервал кадров; P1/P2 отсутствуют. Автосмена по умолчанию выключена.
void marqueeOverlayRoutine() {
  static const char* const sequences[] = {" 123", "123456", "112233", "123 456 ", "1 * 2 * 3 ",
                                          "* ", "1 2 3 ", "14253625", "123", "*  "};
  static uint32_t started, previousStep, cycle;
  static uint8_t sequence, position, overlay, hue;
  if (loadingFlag) {
    loadingFlag = false;
    started = previousStep = millis();
    cycle = UINT32_MAX;
    hue = 0;
  }
  uint8_t color = --hue;
  for (uint16_t i = 0; i < NUM_LEDS; ++i, color += 3) leds[i] = CHSV(color, 240, 192);
  const uint32_t now = millis(), elapsed = now - started;
  if (elapsed / 10000 != cycle) {
    cycle = elapsed / 10000;
    sequence = cycle % (sizeof(sequences) / sizeof(*sequences));
    position = 0;
    overlay = random8(13);
    previousStep = now;
  }
  if (elapsed % 10000 >= 3000) return;
  const char* pattern = sequences[sequence];
  if (now - previousStep >= beatsin88(555, 50, 450)) {
    position = (position + 1) % strlen(pattern);
    previousStep = now;
  }
  const char selected = pattern[position];
  if (selected == ' ') return;
  uint8_t named = 1;
  for (const char* ch = pattern; *ch; ++ch) {
    if (*ch >= '1' && *ch <= '6') named = max(named, uint8_t(*ch - '0'));
  }
  const CRGB colors[] = {CRGB(120, 120, 160), CRGB::Black, CHSV(now / 16, 200, 255)};
  for (uint8_t segment = 0; segment < 6; ++segment) {
    if (selected != '*' && segment % named != selected - '1') continue;
    const uint16_t first = NUM_LEDS * segment / 6;
    const uint16_t last = NUM_LEDS * (segment + 1) / 6;
    for (uint16_t i = first; i < last; ++i) {
      if (overlay < 3) {
        if (random8(3) == 0) leds[i] = colors[overlay];
      } else if (overlay < 6) {
        if (((i - first + (now >> 5)) & 3) < 2) leds[i] = colors[overlay - 3];
      } else if (overlay < 9) {
        leds[i] = colors[overlay - 6];
      } else if (overlay < 12) {
        if (now & 0x20) leds[i] = colors[overlay - 9];
      } else {
        CRGB& pixel = leds[i];
        pixel = CRGB(pixel.g, pixel.b, pixel.r);
      }
    }
  }
}

namespace ImportedWavePalettes {
// Gradient Color Palette definitions for 33 different cpt-city color palettes.
//    956 bytes of PROGMEM for all of the palettes together,
//   +618 bytes of PROGMEM for gradient palette code (AVR).
//  1,494 bytes total for all 34 color palettes and associated code.

// Gradient palette "ib_jul01_gp", originally from
// http://soliton.vm.bytemark.co.uk/pub/cpt-city/ing/xmas/tn/ib_jul01.png.index.html
// converted for FastLED with gammas (2.6, 2.2, 2.5)
// Size: 16 bytes of program space.

DEFINE_GRADIENT_PALETTE( ib_jul01_gp ) {
    0, 194,  1,  1,
   94,   1, 29, 18,
  132,  57,131, 28,
  255, 113,  1,  1};

// Gradient palette "es_vintage_57_gp", originally from
// http://soliton.vm.bytemark.co.uk/pub/cpt-city/es/vintage/tn/es_vintage_57.png.index.html
// converted for FastLED with gammas (2.6, 2.2, 2.5)
// Size: 20 bytes of program space.

DEFINE_GRADIENT_PALETTE( es_vintage_57_gp ) {
    0,   2,  1,  1,
   53,  18,  1,  0,
  104,  69, 29,  1,
  153, 167,135, 10,
  255,  46, 56,  4};

// Gradient palette "es_vintage_01_gp", originally from
// http://soliton.vm.bytemark.co.uk/pub/cpt-city/es/vintage/tn/es_vintage_01.png.index.html
// converted for FastLED with gammas (2.6, 2.2, 2.5)
// Size: 32 bytes of program space.

DEFINE_GRADIENT_PALETTE( es_vintage_01_gp ) {
    0,   4,  1,  1,
   51,  16,  0,  1,
   76,  97,104,  3,
  101, 255,131, 19,
  127,  67,  9,  4,
  153,  16,  0,  1,
  229,   4,  1,  1,
  255,   4,  1,  1};

// Gradient palette "es_rivendell_15_gp", originally from
// http://soliton.vm.bytemark.co.uk/pub/cpt-city/es/rivendell/tn/es_rivendell_15.png.index.html
// converted for FastLED with gammas (2.6, 2.2, 2.5)
// Size: 20 bytes of program space.

DEFINE_GRADIENT_PALETTE( es_rivendell_15_gp ) {
    0,   1, 14,  5,
  101,  16, 36, 14,
  165,  56, 68, 30,
  242, 150,156, 99,
  255, 150,156, 99};

// Gradient palette "rgi_15_gp", originally from
// http://soliton.vm.bytemark.co.uk/pub/cpt-city/ds/rgi/tn/rgi_15.png.index.html
// converted for FastLED with gammas (2.6, 2.2, 2.5)
// Size: 36 bytes of program space.

DEFINE_GRADIENT_PALETTE( rgi_15_gp ) {
    0,   4,  1, 31,
   31,  55,  1, 16,
   63, 197,  3,  7,
   95,  59,  2, 17,
  127,   6,  2, 34,
  159,  39,  6, 33,
  191, 112, 13, 32,
  223,  56,  9, 35,
  255,  22,  6, 38};

// Gradient palette "retro2_16_gp", originally from
// http://soliton.vm.bytemark.co.uk/pub/cpt-city/ma/retro2/tn/retro2_16.png.index.html
// converted for FastLED with gammas (2.6, 2.2, 2.5)
// Size: 8 bytes of program space.

DEFINE_GRADIENT_PALETTE( retro2_16_gp ) {
    0, 188,135,  1,
  255,  46,  7,  1};

// Gradient palette "Analogous_1_gp", originally from
// http://soliton.vm.bytemark.co.uk/pub/cpt-city/nd/red/tn/Analogous_1.png.index.html
// converted for FastLED with gammas (2.6, 2.2, 2.5)
// Size: 20 bytes of program space.

DEFINE_GRADIENT_PALETTE( Analogous_1_gp ) {
    0,   3,  0,255,
   63,  23,  0,255,
  127,  67,  0,255,
  191, 142,  0, 45,
  255, 255,  0,  0};

// Gradient palette "es_pinksplash_08_gp", originally from
// http://soliton.vm.bytemark.co.uk/pub/cpt-city/es/pink_splash/tn/es_pinksplash_08.png.index.html
// converted for FastLED with gammas (2.6, 2.2, 2.5)
// Size: 20 bytes of program space.

DEFINE_GRADIENT_PALETTE( es_pinksplash_08_gp ) {
    0, 126, 11,255,
  127, 197,  1, 22,
  175, 210,157,172,
  221, 157,  3,112,
  255, 157,  3,112};

// Gradient palette "es_pinksplash_07_gp", originally from
// http://soliton.vm.bytemark.co.uk/pub/cpt-city/es/pink_splash/tn/es_pinksplash_07.png.index.html
// converted for FastLED with gammas (2.6, 2.2, 2.5)
// Size: 28 bytes of program space.

DEFINE_GRADIENT_PALETTE( es_pinksplash_07_gp ) {
    0, 229,  1,  1,
   61, 242,  4, 63,
  101, 255, 12,255,
  127, 249, 81,252,
  153, 255, 11,235,
  193, 244,  5, 68,
  255, 232,  1,  5};

// Gradient palette "Coral_reef_gp", originally from
// http://soliton.vm.bytemark.co.uk/pub/cpt-city/nd/other/tn/Coral_reef.png.index.html
// converted for FastLED with gammas (2.6, 2.2, 2.5)
// Size: 24 bytes of program space.

DEFINE_GRADIENT_PALETTE( Coral_reef_gp ) {
    0,  40,199,197,
   50,  10,152,155,
   96,   1,111,120,
   96,  43,127,162,
  139,  10, 73,111,
  255,   1, 34, 71};

// Gradient palette "es_ocean_breeze_068_gp", originally from
// http://soliton.vm.bytemark.co.uk/pub/cpt-city/es/ocean_breeze/tn/es_ocean_breeze_068.png.index.html
// converted for FastLED with gammas (2.6, 2.2, 2.5)
// Size: 24 bytes of program space.

DEFINE_GRADIENT_PALETTE( es_ocean_breeze_068_gp ) {
    0, 100,156,153,
   51,   1, 99,137,
  101,   1, 68, 84,
  104,  35,142,168,
  178,   0, 63,117,
  255,   1, 10, 10};

// Gradient palette "es_ocean_breeze_036_gp", originally from
// http://soliton.vm.bytemark.co.uk/pub/cpt-city/es/ocean_breeze/tn/es_ocean_breeze_036.png.index.html
// converted for FastLED with gammas (2.6, 2.2, 2.5)
// Size: 16 bytes of program space.

DEFINE_GRADIENT_PALETTE( es_ocean_breeze_036_gp ) {
    0,   1,  6,  7,
   89,   1, 99,111,
  153, 144,209,255,
  255,   0, 73, 82};

// Gradient palette "departure_gp", originally from
// http://soliton.vm.bytemark.co.uk/pub/cpt-city/mjf/tn/departure.png.index.html
// converted for FastLED with gammas (2.6, 2.2, 2.5)
// Size: 88 bytes of program space.

DEFINE_GRADIENT_PALETTE( departure_gp ) {
    0,   8,  3,  0,
   42,  23,  7,  0,
   63,  75, 38,  6,
   84, 169, 99, 38,
  106, 213,169,119,
  116, 255,255,255,
  138, 135,255,138,
  148,  22,255, 24,
  170,   0,255,  0,
  191,   0,136,  0,
  212,   0, 55,  0,
  255,   0, 55,  0};

// Gradient palette "es_landscape_64_gp", originally from
// http://soliton.vm.bytemark.co.uk/pub/cpt-city/es/landscape/tn/es_landscape_64.png.index.html
// converted for FastLED with gammas (2.6, 2.2, 2.5)
// Size: 36 bytes of program space.

DEFINE_GRADIENT_PALETTE( es_landscape_64_gp ) {
    0,   0,  0,  0,
   37,   2, 25,  1,
   76,  15,115,  5,
  127,  79,213,  1,
  128, 126,211, 47,
  130, 188,209,247,
  153, 144,182,205,
  204,  59,117,250,
  255,   1, 37,192};

// Gradient palette "es_landscape_33_gp", originally from
// http://soliton.vm.bytemark.co.uk/pub/cpt-city/es/landscape/tn/es_landscape_33.png.index.html
// converted for FastLED with gammas (2.6, 2.2, 2.5)
// Size: 24 bytes of program space.

DEFINE_GRADIENT_PALETTE( es_landscape_33_gp ) {
    0,   1,  5,  0,
   19,  32, 23,  1,
   38, 161, 55,  1,
   63, 229,144,  1,
   66,  39,142, 74,
  255,   1,  4,  1};

// Gradient palette "rainbowsherbet_gp", originally from
// http://soliton.vm.bytemark.co.uk/pub/cpt-city/ma/icecream/tn/rainbowsherbet.png.index.html
// converted for FastLED with gammas (2.6, 2.2, 2.5)
// Size: 28 bytes of program space.

DEFINE_GRADIENT_PALETTE( rainbowsherbet_gp ) {
    0, 255, 33,  4,
   43, 255, 68, 25,
   86, 255,  7, 25,
  127, 255, 82,103,
  170, 255,255,242,
  209,  42,255, 22,
  255,  87,255, 65};

// Gradient palette "gr65_hult_gp", originally from
// http://soliton.vm.bytemark.co.uk/pub/cpt-city/hult/tn/gr65_hult.png.index.html
// converted for FastLED with gammas (2.6, 2.2, 2.5)
// Size: 24 bytes of program space.

DEFINE_GRADIENT_PALETTE( gr65_hult_gp ) {
    0, 247,176,247,
   48, 255,136,255,
   89, 220, 29,226,
  160,   7, 82,178,
  216,   1,124,109,
  255,   1,124,109};

// Gradient palette "gr64_hult_gp", originally from
// http://soliton.vm.bytemark.co.uk/pub/cpt-city/hult/tn/gr64_hult.png.index.html
// converted for FastLED with gammas (2.6, 2.2, 2.5)
// Size: 32 bytes of program space.

DEFINE_GRADIENT_PALETTE( gr64_hult_gp ) {
    0,   1,124,109,
   66,   1, 93, 79,
  104,  52, 65,  1,
  130, 115,127,  1,
  150,  52, 65,  1,
  201,   1, 86, 72,
  239,   0, 55, 45,
  255,   0, 55, 45};

// Gradient palette "GMT_drywet_gp", originally from
// http://soliton.vm.bytemark.co.uk/pub/cpt-city/gmt/tn/GMT_drywet.png.index.html
// converted for FastLED with gammas (2.6, 2.2, 2.5)
// Size: 28 bytes of program space.

DEFINE_GRADIENT_PALETTE( GMT_drywet_gp ) {
    0,  47, 30,  2,
   42, 213,147, 24,
   84, 103,219, 52,
  127,   3,219,207,
  170,   1, 48,214,
  212,   1,  1,111,
  255,   1,  7, 33};

// Gradient palette "ib15_gp", originally from
// http://soliton.vm.bytemark.co.uk/pub/cpt-city/ing/general/tn/ib15.png.index.html
// converted for FastLED with gammas (2.6, 2.2, 2.5)
// Size: 24 bytes of program space.

DEFINE_GRADIENT_PALETTE( ib15_gp ) {
    0, 113, 91,147,
   72, 157, 88, 78,
   89, 208, 85, 33,
  107, 255, 29, 11,
  141, 137, 31, 39,
  255,  59, 33, 89};

// Gradient palette "Fuschia_7_gp", originally from
// http://soliton.vm.bytemark.co.uk/pub/cpt-city/ds/fuschia/tn/Fuschia-7.png.index.html
// converted for FastLED with gammas (2.6, 2.2, 2.5)
// Size: 20 bytes of program space.

DEFINE_GRADIENT_PALETTE( Fuschia_7_gp ) {
    0,  43,  3,153,
   63, 100,  4,103,
  127, 188,  5, 66,
  191, 161, 11,115,
  255, 135, 20,182};

// Gradient palette "es_emerald_dragon_08_gp", originally from
// http://soliton.vm.bytemark.co.uk/pub/cpt-city/es/emerald_dragon/tn/es_emerald_dragon_08.png.index.html
// converted for FastLED with gammas (2.6, 2.2, 2.5)
// Size: 16 bytes of program space.

DEFINE_GRADIENT_PALETTE( es_emerald_dragon_08_gp ) {
    0,  97,255,  1,
  101,  47,133,  1,
  178,  13, 43,  1,
  255,   2, 10,  1};

// Gradient palette "lava_gp", originally from
// http://soliton.vm.bytemark.co.uk/pub/cpt-city/neota/elem/tn/lava.png.index.html
// converted for FastLED with gammas (2.6, 2.2, 2.5)
// Size: 52 bytes of program space.

DEFINE_GRADIENT_PALETTE( lava_gp ) {
    0,   0,  0,  0,
   46,  18,  0,  0,
   96, 113,  0,  0,
  108, 142,  3,  1,
  119, 175, 17,  1,
  146, 213, 44,  2,
  174, 255, 82,  4,
  188, 255,115,  4,
  202, 255,156,  4,
  218, 255,203,  4,
  234, 255,255,  4,
  244, 255,255, 71,
  255, 255,255,255};

// Gradient palette "fire_gp", originally from
// http://soliton.vm.bytemark.co.uk/pub/cpt-city/neota/elem/tn/fire.png.index.html
// converted for FastLED with gammas (2.6, 2.2, 2.5)
// Size: 28 bytes of program space.

DEFINE_GRADIENT_PALETTE( fire_gp ) {
    0,   1,  1,  0,
   76,  32,  5,  0,
  146, 192, 24,  0,
  197, 220,105,  5,
  240, 252,255, 31,
  250, 252,255,111,
  255, 255,255,255};

// Gradient palette "Colorfull_gp", originally from
// http://soliton.vm.bytemark.co.uk/pub/cpt-city/nd/atmospheric/tn/Colorfull.png.index.html
// converted for FastLED with gammas (2.6, 2.2, 2.5)
// Size: 44 bytes of program space.

DEFINE_GRADIENT_PALETTE( Colorfull_gp ) {
    0,  10, 85,  5,
   25,  29,109, 18,
   60,  59,138, 42,
   93,  83, 99, 52,
  106, 110, 66, 64,
  109, 123, 49, 65,
  113, 139, 35, 66,
  116, 192,117, 98,
  124, 255,255,137,
  168, 100,180,155,
  255,  22,121,174};

// Gradient palette "Magenta_Evening_gp", originally from
// http://soliton.vm.bytemark.co.uk/pub/cpt-city/nd/atmospheric/tn/Magenta_Evening.png.index.html
// converted for FastLED with gammas (2.6, 2.2, 2.5)
// Size: 28 bytes of program space.

DEFINE_GRADIENT_PALETTE( Magenta_Evening_gp ) {
    0,  71, 27, 39,
   31, 130, 11, 51,
   63, 213,  2, 64,
   70, 232,  1, 66,
   76, 252,  1, 69,
  108, 123,  2, 51,
  255,  46,  9, 35};

// Gradient palette "Pink_Purple_gp", originally from
// http://soliton.vm.bytemark.co.uk/pub/cpt-city/nd/atmospheric/tn/Pink_Purple.png.index.html
// converted for FastLED with gammas (2.6, 2.2, 2.5)
// Size: 44 bytes of program space.

DEFINE_GRADIENT_PALETTE( Pink_Purple_gp ) {
    0,  19,  2, 39,
   25,  26,  4, 45,
   51,  33,  6, 52,
   76,  68, 62,125,
  102, 118,187,240,
  109, 163,215,247,
  114, 217,244,255,
  122, 159,149,221,
  149, 113, 78,188,
  183, 128, 57,155,
  255, 146, 40,123};

// Gradient palette "Sunset_Real_gp", originally from
// http://soliton.vm.bytemark.co.uk/pub/cpt-city/nd/atmospheric/tn/Sunset_Real.png.index.html
// converted for FastLED with gammas (2.6, 2.2, 2.5)
// Size: 28 bytes of program space.

DEFINE_GRADIENT_PALETTE( Sunset_Real_gp ) {
    0, 120,  0,  0,
   22, 179, 22,  0,
   51, 255,104,  0,
   85, 167, 22, 18,
  135, 100,  0,103,
  198,  16,  0,130,
  255,   0,  0,160};

// Gradient palette "es_autumn_19_gp", originally from
// http://soliton.vm.bytemark.co.uk/pub/cpt-city/es/autumn/tn/es_autumn_19.png.index.html
// converted for FastLED with gammas (2.6, 2.2, 2.5)
// Size: 52 bytes of program space.

DEFINE_GRADIENT_PALETTE( es_autumn_19_gp ) {
    0,  26,  1,  1,
   51,  67,  4,  1,
   84, 118, 14,  1,
  104, 137,152, 52,
  112, 113, 65,  1,
  122, 133,149, 59,
  124, 137,152, 52,
  135, 113, 65,  1,
  142, 139,154, 46,
  163, 113, 13,  1,
  204,  55,  3,  1,
  249,  17,  1,  1,
  255,  17,  1,  1};

// Gradient palette "BlacK_Blue_Magenta_White_gp", originally from
// http://soliton.vm.bytemark.co.uk/pub/cpt-city/nd/basic/tn/BlacK_Blue_Magenta_White.png.index.html
// converted for FastLED with gammas (2.6, 2.2, 2.5)
// Size: 28 bytes of program space.

DEFINE_GRADIENT_PALETTE( BlacK_Blue_Magenta_White_gp ) {
    0,   0,  0,  0,
   42,   0,  0, 45,
   84,   0,  0,255,
  127,  42,  0,255,
  170, 255,  0,255,
  212, 255, 55,255,
  255, 255,255,255};

// Gradient palette "BlacK_Magenta_Red_gp", originally from
// http://soliton.vm.bytemark.co.uk/pub/cpt-city/nd/basic/tn/BlacK_Magenta_Red.png.index.html
// converted for FastLED with gammas (2.6, 2.2, 2.5)
// Size: 20 bytes of program space.

DEFINE_GRADIENT_PALETTE( BlacK_Magenta_Red_gp ) {
    0,   0,  0,  0,
   63,  42,  0, 45,
  127, 255,  0,255,
  191, 255,  0, 45,
  255, 255,  0,  0};

// Gradient palette "BlacK_Red_Magenta_Yellow_gp", originally from
// http://soliton.vm.bytemark.co.uk/pub/cpt-city/nd/basic/tn/BlacK_Red_Magenta_Yellow.png.index.html
// converted for FastLED with gammas (2.6, 2.2, 2.5)
// Size: 28 bytes of program space.

DEFINE_GRADIENT_PALETTE( BlacK_Red_Magenta_Yellow_gp ) {
    0,   0,  0,  0,
   42,  42,  0,  0,
   84, 255,  0,  0,
  127, 255,  0, 45,
  170, 255,  0,255,
  212, 255, 55, 45,
  255, 255,255,  0};

// Gradient palette "Blue_Cyan_Yellow_gp", originally from
// http://soliton.vm.bytemark.co.uk/pub/cpt-city/nd/basic/tn/Blue_Cyan_Yellow.png.index.html
// converted for FastLED with gammas (2.6, 2.2, 2.5)
// Size: 20 bytes of program space.

DEFINE_GRADIENT_PALETTE( Blue_Cyan_Yellow_gp ) {
    0,   0,  0,255,
   63,   0, 55,255,
  127,   0,255,255,
  191,  42,255, 45,
  255, 255,255,  0};


// Single array of defined cpt-city color palettes.
// This will let us programmatically choose one based on
// a number, rather than having to activate each explicitly
// by name every time.
// Since it is const, this array could also be moved
// into PROGMEM to save SRAM, but for simplicity of illustration
// we'll keep it in a regular SRAM array.
//
// This list of color palettes acts as a "playlist"; you can
// add or delete, or re-arrange as you wish.
const uint8_t* const gGradientPalettes[] = {
  Sunset_Real_gp,
  es_rivendell_15_gp,
  es_ocean_breeze_036_gp,
  rgi_15_gp,
  retro2_16_gp,
  Analogous_1_gp,
  es_pinksplash_08_gp,
  Coral_reef_gp,
  es_ocean_breeze_068_gp,
  es_pinksplash_07_gp,
  es_vintage_01_gp,
  departure_gp,
  es_landscape_64_gp,
  es_landscape_33_gp,
  rainbowsherbet_gp,
  gr65_hult_gp,
  gr64_hult_gp,
  GMT_drywet_gp,
  ib_jul01_gp,
  es_vintage_57_gp,
  ib15_gp,
  Fuschia_7_gp,
  es_emerald_dragon_08_gp,
  lava_gp,
  fire_gp,
  Colorfull_gp,
  Magenta_Evening_gp,
  Pink_Purple_gp,
  es_autumn_19_gp,
  BlacK_Blue_Magenta_White_gp,
  BlacK_Magenta_Red_gp,
  BlacK_Red_Magenta_Yellow_gp,
  Blue_Cyan_Yellow_gp };


// Count of how many cpt-city gradients are defined:
const uint8_t gGradientPaletteCount =
  sizeof(gGradientPalettes) / sizeof(gGradientPalettes[0]);
}

static void importedColorWaves( CRGB* ledarray, uint16_t numleds, CRGBPalette16& palette, bool reset)
{
  static uint16_t sPseudotime = 0;
  static uint16_t sLastMillis = 0;
  static uint16_t sHue16 = 0;

  if (reset) {
    sPseudotime = sHue16 = 0;
    sLastMillis = millis();
  }
  uint8_t brightdepth = beatsin88( 341, 96, 224);
  uint16_t brightnessthetainc16 = beatsin88( 203, (25 * 256), (40 * 256));
  uint8_t msmultiplier = beatsin88(147, 23, 60);

  uint16_t hue16 = sHue16;//gHue * 256;
  uint16_t hueinc16 = beatsin88(113, 300, 1500);

  uint16_t ms = millis();
  uint16_t deltams = ms - sLastMillis ;
  sLastMillis  = ms;
  sPseudotime += deltams * msmultiplier;
  sHue16 += deltams * beatsin88( 400, 5,9);
  uint16_t brightnesstheta16 = sPseudotime;

  for( uint16_t i = 0 ; i < numleds; i++) {
    hue16 += hueinc16;
    uint8_t hue8 = hue16 / 256;
    uint16_t h16_128 = hue16 >> 7;
    if( h16_128 & 0x100) {
      hue8 = 255 - (h16_128 >> 1);
    } else {
      hue8 = h16_128 >> 1;
    }

    brightnesstheta16  += brightnessthetainc16;
    uint16_t b16 = sin16( brightnesstheta16  ) + 32768;

    uint16_t bri16 = (uint32_t)((uint32_t)b16 * (uint32_t)b16) / 65536;
    uint8_t bri8 = (uint32_t)(((uint32_t)bri16) * brightdepth) / 65536;
    bri8 += (255 - brightdepth);

    uint8_t index = hue8;
    //index = triwave8( index);
    index = scale8( index, 240);

    CRGB newcolor = ColorFromPalette( palette, index, bri8);

    uint16_t pixelnumber = i;
    pixelnumber = (numleds-1) - pixelnumber;

    nblend( ledarray[pixelnumber], newcolor, 128);
  }
}

// 64/65 «Цветовые волны» (MC_COLOR_WAVES).
// Цветовые волны с плавной сменой палитр.
// Скорость меняет интервал кадров, палитры выбираются автоматически.
void paletteWavesRoutine() {
  using namespace ImportedWavePalettes;
  static CRGBPalette16 current;
  static uint32_t start;
  const bool reset = loadingFlag;
  if (reset) {
    loadingFlag = false;
    start = millis();
    current = gGradientPalettes[0];
    FastLED.clear();
  }
  CRGBPalette16 target(gGradientPalettes[((millis() - start) / 10000) % gGradientPaletteCount]);
  nblendPaletteTowardPalette(current, target, 16);
  importedColorWaves(leds, NUM_LEDS, current, reset);
}

enum class ImportedPattern : uint8_t { Rainbow, Glitter, Confetti, Sinelon, Juggle, Beat, Applause, Fade };

static void renderImportedPattern(ImportedPattern pattern, uint8_t hue, uint8_t arg1, uint8_t arg2) {
  switch (pattern) {
    case ImportedPattern::Rainbow:
    case ImportedPattern::Glitter:
      fill_rainbow(leds, NUM_LEDS, hue, arg1);
      if (random8() < arg2) leds[random16(NUM_LEDS)] += CRGB::White;
      break;
    case ImportedPattern::Confetti:
      fadeToBlackBy(leds, NUM_LEDS, arg2);
      leds[random16(NUM_LEDS)] += CHSV(hue + random8(arg1), 200, 255);
      break;
    case ImportedPattern::Sinelon:
      fadeToBlackBy(leds, NUM_LEDS, arg2);
      leds[beatsin16(arg1, 0, NUM_LEDS - 1)] += CHSV(hue, 255, 192);
      break;
    case ImportedPattern::Juggle: {
      fadeToBlackBy(leds, NUM_LEDS, arg1 == 8 && arg2 == 7 ? 20 : 100);
      uint8_t color = 0;
      for (uint8_t i = 0; i < arg1; ++i, color += 256 / arg1) {
        leds[beatsin16(arg2 + i, 0, NUM_LEDS - 1)] |= CHSV(color, 200, 255);
      }
      break;
    }
    case ImportedPattern::Beat: {
      const CRGBPalette16 palette(PartyColors_p);
      const uint8_t beat = beatsin8(arg1, 64, 255);
      for (uint16_t i = 0; i < NUM_LEDS; ++i) {
        const uint8_t level = arg2 == 0 ? beat - hue + i * 10 : beat;
        leds[i] = ColorFromPalette(palette, hue + i * (arg2 ? arg2 : 2), level);
      }
      break;
    }
    case ImportedPattern::Applause: {
      fadeToBlackBy(leds, NUM_LEDS, 32);
      CRGB blue = CHSV(random8(HUE_BLUE, HUE_PURPLE), 255, arg1);
      leds[random16(NUM_LEDS)] = blue;
      leds[random16(NUM_LEDS)] = CRGB(arg1, arg1, arg1);
      break;
    }
    case ImportedPattern::Fade:
      fadeToBlackBy(leds, NUM_LEDS, arg1);
      break;
  }
}

struct ImportedCue {
  uint32_t endMs;
  ImportedPattern pattern;
  uint8_t arg1;
  uint8_t arg2;
};

static const ImportedCue demo100Cues[] = {
  {10000, ImportedPattern::Rainbow, 7, 0}, {20000, ImportedPattern::Glitter, 7, 80},
  {30000, ImportedPattern::Confetti, 64, 10}, {40000, ImportedPattern::Sinelon, 13, 20},
  {50000, ImportedPattern::Juggle, 8, 7}, {60000, ImportedPattern::Beat, 62, 0},
};

static const ImportedCue demo2ArgCues[] = {
  {8000, ImportedPattern::Rainbow, 5, 0}, {16000, ImportedPattern::Glitter, 10, 80},
  {24000, ImportedPattern::Sinelon, 13, 10}, {32000, ImportedPattern::Sinelon, 7, 1},
  {40000, ImportedPattern::Beat, 62, 3}, {48000, ImportedPattern::Beat, 125, 7},
  {56000, ImportedPattern::Beat, 15, 1}, {64000, ImportedPattern::Confetti, 96, 30},
  {72000, ImportedPattern::Confetti, 16, 3}, {80000, ImportedPattern::Juggle, 3, 7},
  {88000, ImportedPattern::Juggle, 8, 13},
};

static const ImportedCue timedCues[] = {
  {5000, ImportedPattern::Confetti, 64, 10}, {15000, ImportedPattern::Juggle, 8, 7},
  {25000, ImportedPattern::Beat, 62, 0}, {30000, ImportedPattern::Glitter, 7, 80},
  {35000, ImportedPattern::Juggle, 8, 7}, {45000, ImportedPattern::Applause, 255, 0},
  {48000, ImportedPattern::Fade, 10, 0},
};

template <size_t Count>
static void runImportedPlaylist(const ImportedCue (&cues)[Count], uint32_t elapsed, uint8_t hue) {
  const uint32_t position = elapsed % cues[Count - 1].endMs;
  for (const auto& cue : cues) {
    if (position < cue.endMs) {
      renderImportedPattern(cue.pattern, hue, cue.arg1, cue.arg2);
      return;
    }
  }
}

void importedShowRoutine(uint8_t mode) {
  static uint32_t started;
  static uint8_t frameHue, index;
  if (loadingFlag) {
    loadingFlag = false;
    started = millis();
    frameHue = index = 0;
    FastLED.clear();
  }
  const uint32_t elapsed = millis() - started;
  const uint8_t hue = elapsed / 20;
  // 66/67 «Демо Reel 100» (MC_DEMO100).
  // Карусель анимаций из Demo Reel 100.
  // Скорость влияет на частоту кадров; длительности сцен заданы кодом.
  if (mode == MC_DEMO100) {
    runImportedPlaylist(demo100Cues, elapsed, hue);
  // 65/66 «Демо 2Arg» (MC_DEMO2ARG).
  // Последовательность сцен FastLED с аргументами шаблонов.
  // Скорость влияет на частоту кадров, сцены и аргументы заданы таблицей.
  } else if (mode == MC_DEMO2ARG) {
    runImportedPlaylist(demo2ArgCues, elapsed, ++frameHue);
  // 74/75 «Плейлист по времени» (MC_TIMED_PLAYLIST).
  // Плейлист рисует разные шаблоны через заданные интервалы.
  // Настройки сцен находятся в таблице; скорость меняет частоту кадров.
  } else if (mode == MC_TIMED_PLAYLIST) {
    runImportedPlaylist(timedCues, elapsed, hue);
  // 77/78 «Аплодисменты» (MC_APPLAUSE).
  // Шоу из конфетти, бегущих точек, световых вспышек и цветных сцен.
  // Скорость меняет отрисовку, порядок сцен и цвета зашиты в сценарий.
  } else if (mode == MC_APPLAUSE) {
    renderImportedPattern(ImportedPattern::Applause, hue, 255, 0);
  // 73/74 «Шоу по таймкоду» (MC_TIMECODE_SHOW).
  // Сцены переключаются по фиксированным отметкам времени.
  // Таблица сигналов хранит сценарий; ползунок скорости меняет частоту отрисовки, время сцен
  // считается по millis().
  } else if (elapsed < 5000) {
    FastLED.clear();
  } else if (elapsed < 55000) {
    const uint8_t next = (elapsed < 10000) ? 0 : (elapsed < 15000) ? 1 :
      (elapsed < 20000) ? 2 : (elapsed < 25000) ? 3 : (elapsed < 30750) ? 4 :
      (elapsed < 40000) ? 5 : (elapsed < 45000) ? 6 : (elapsed < 50500) ? 7 : 8;
    const bool changed = next != index;
    index = next;
    switch (next) {
      case 0:
      case 5: renderImportedPattern(ImportedPattern::Confetti,
                elapsed >= 35000 ? uint8_t(HUE_PINK + (elapsed - 35000) / 20) : hue, 64, 10); break;
      case 1:
      case 4: renderImportedPattern(ImportedPattern::Juggle, hue, 8, 7); break;
      case 2: renderImportedPattern(ImportedPattern::Glitter, hue, 7, 80); break;
      case 3: renderImportedPattern(ImportedPattern::Beat, hue, 62, 0); break;
      case 6: if (changed) fill_solid(leds, NUM_LEDS, CRGB::Red); break;
      case 7: if (changed) fill_solid(leds, NUM_LEDS, CRGB::Blue); break;
      case 8: fadeToBlackBy(leds, NUM_LEDS, 1); break;
    }
  } else if (elapsed < 80000) {
    renderImportedPattern(ImportedPattern::Applause, hue, 255 >> ((elapsed - 55000) / 5000), 0);
  } else {
    fadeToBlackBy(leds, NUM_LEDS, 1);
  }
}
