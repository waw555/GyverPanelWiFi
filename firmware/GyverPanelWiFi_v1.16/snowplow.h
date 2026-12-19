#pragma once

// Снегоуборщик. Снежинки появляются в случайных столбцах и оседают
// слоем в 3–4 пикселя. Отвал убирает слой по одному столбцу за проход.
// Скорость управляет падением снега и ходом трактора, яркость общая для кадра.
static void renderSnowplow() {
  static constexpr char tractor[][10] = {
    "   A     ",
    "  ####   ",
    "  #oo#  /",
    "  #oo#  /",
    "L######H/",
    " OO  OO /"
  };
  constexpr uint8_t tractorWidth = sizeof(tractor[0]) - 1;
  constexpr uint8_t tractorHeight = sizeof(tractor) / sizeof(*tractor);
  struct Flake {
    uint16_t height;  // 256 units per pixel, zero means the slot is free.
    uint8_t x;
    uint8_t fallSpeed;
  };
  static Flake flakes[12];
  static uint8_t snow[64];
  static uint32_t previous;
  static uint16_t spawnIn, plowTime;
  static uint8_t depth, fullColumns;
  static int16_t blade;
  static bool clearing;

  const uint8_t width = min<uint8_t>(pWIDTH, sizeof(snow));
  const uint32_t now = millis();
  if (loadingFlag) {
    loadingFlag = false;
    previous = now;
    spawnIn = 0;
    fullColumns = 0;
    clearing = false;
    depth = min<uint8_t>(random8(3, 5), pHEIGHT - 1);
    memset(snow, 0, sizeof(snow));
    memset(flakes, 0, sizeof(flakes));
  }
  const uint16_t elapsed = min<uint32_t>(now - previous, 100) *
                           (50 + uint16_t(255 - getEffectSpeedValue(MC_SNOWPLOW))) / 150;
  previous = now;
  FastLED.clear();

  if (!clearing) {
    for (Flake &flake : flakes) {
      if (!flake.height) continue;
      const uint16_t floor = uint16_t(snow[flake.x]) * 256;
      const uint16_t fall = elapsed * flake.fallSpeed;
      if (flake.height <= floor + fall) {
        if (snow[flake.x] < depth && ++snow[flake.x] == depth) ++fullColumns;
        flake.height = 0;
      } else {
        flake.height -= fall;
      }
    }

    if (fullColumns == width) {
      blade = -1;
      plowTime = 0;
      clearing = true;
      memset(flakes, 0, sizeof(flakes));
    } else if (elapsed < spawnIn) {
      spawnIn -= elapsed;
    } else {
      for (Flake &flake : flakes) {
        if (flake.height) continue;
        uint8_t pick = random8(width - fullColumns);
        for (uint8_t x = 0; x < width; ++x) {
          if (snow[x] == depth || pick-- != 0) continue;
          flake = {uint16_t((pHEIGHT - 1) * 256), x, random8(3, 9)};
          break;
        }
        break;
      }
      spawnIn = random8(45, 115);
    }
  } else {
    plowTime += elapsed;
    while (plowTime >= 130) {
      plowTime -= 130;
      ++blade;
      if (blade < width) snow[blade] = 0;
      if (blade >= width + tractorWidth - 1) {
        clearing = false;
        fullColumns = 0;
        depth = min<uint8_t>(random8(3, 5), pHEIGHT - 1);
        spawnIn = 0;
        break;
      }
    }
  }

  for (uint8_t x = 0; x < width; ++x) {
    for (uint8_t y = 0; y < snow[x]; ++y) {
      drawPixelXY(x, y, y + 1 == snow[x] ? CRGB(175, 215, 255) : CRGB(84, 125, 183));
    }
  }
  for (const Flake &flake : flakes) {
    if (flake.height) drawPixelXY(flake.x, flake.height / 256, CRGB(220, 237, 255));
  }

  if (!clearing) return;
  for (uint8_t row = 0; row < tractorHeight; ++row) {
    const uint8_t y = tractorHeight - 1 - row;
    if (y >= pHEIGHT) continue;
    for (uint8_t column = 0; column < tractorWidth; ++column) {
      const int16_t x = blade - (tractorWidth - 1) + column;
      if (x < 0 || x >= width) continue;
      CRGB color;
      switch (tractor[row][column]) {
        case '#': color = CRGB(255, 104, 7); break;
        case 'o': color = CRGB(63, 135, 223); break;
        case 'O': color = CRGB(92, 82, 71); break;
        case 'L': color = CRGB(255, 24, 4); break;
        case 'H': color = CRGB(255, 218, 112); break;
        case 'A': color = (blade & 1) ? CRGB(255, 180, 0) : CRGB(110, 50, 0); break;
        case '/': color = CRGB(145, 159, 173); break;
        default: continue;
      }
      drawPixelXY(x, y, color);
    }
  }
}
