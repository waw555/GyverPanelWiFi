#pragma once

// Снегоуборщик. Снежинки образуют сугробы в случайных местах.
// Трактор выезжает, когда заданное число нижних рядов заполнены по всей ширине.
// Скорость управляет падением снега и ходом трактора, яркость общая для кадра.
template <typename Plot>
static void renderSnowplow(uint8_t width, const Plot &plot) {
  static constexpr char tractor[][12] = {
    "    A      ",
    "   #####   ",
    "   #oo##   ",
    "   #oo##  /",
    "  ########/",
    "L########H/",
    " OOO  OO  /",
    " OOO  OO  /"
  };
  constexpr uint8_t tractorWidth = sizeof(tractor[0]) - 1;
  constexpr uint8_t tractorHeight = sizeof(tractor) / sizeof(*tractor);
  struct Flake {
    uint16_t height;  // 256 units per pixel, zero means the slot is free.
    uint8_t x;
    uint8_t fallSpeed;
  };
  static Flake flakes[12];
  static uint8_t snow[PANEL_MAX_SIDE];
  static uint32_t previous;
  static uint16_t spawnIn, plowTime;
  static uint8_t readyColumns, openColumns, lastWidth, lastDepth, gustX, gustFlakes;
  static int16_t blade;
  static bool clearing, fromRight;

  const uint8_t setting = getEffectScaleParamValue(MC_SNOWPLOW);
  const uint8_t startDepth = min<uint8_t>(3 + (setting <= 5 ? setting : 0), pHEIGHT - 1);
  const uint8_t maxDepth = min<uint8_t>(startDepth + 4, pHEIGHT - 1);
  const uint32_t now = millis();
  if (loadingFlag || width != lastWidth || startDepth != lastDepth) {
    lastWidth = width;
    lastDepth = startDepth;
    gustFlakes = 0;
    loadingFlag = false;
    previous = now;
    spawnIn = 0;
    readyColumns = 0;
    openColumns = width;
    clearing = false;
    memset(snow, 0, sizeof(snow));
    memset(flakes, 0, sizeof(flakes));
  }
  const uint16_t elapsed = min<uint32_t>(now - previous, 100) *
                           (50 + uint16_t(255 - getEffectSpeedValue(MC_SNOWPLOW))) / 150;
  previous = now;

  if (!clearing) {
    for (Flake &flake : flakes) {
      if (!flake.height) continue;
      const uint16_t floor = uint16_t(snow[flake.x]) * 256;
      const uint16_t fall = elapsed * flake.fallSpeed;
      if (flake.height <= floor + fall) {
        uint8_t &column = snow[flake.x];
        if (column < maxDepth) {
          ++column;
          if (column == startDepth) ++readyColumns;
          if (column == maxDepth) --openColumns;
        }
        flake.height = 0;
      } else {
        flake.height -= fall;
      }
    }

    if (readyColumns == width) {
      const uint8_t direction = getEffectScaleParamValue2(MC_SNOWPLOW);
      fromRight = direction == 1 || (direction == 2 && random8(2));
      blade = -1;
      plowTime = 0;
      clearing = true;
      memset(flakes, 0, sizeof(flakes));
    } else if (elapsed < spawnIn) {
      spawnIn -= elapsed;
    } else {
      for (Flake &flake : flakes) {
        if (flake.height) continue;
        if (!gustFlakes) {
          gustX = random8(width);
          gustFlakes = random8(3, 10);
        }
        --gustFlakes;
        const int16_t nearGust = int16_t(gustX) + random8(5) - 2;
        uint8_t x = random8(width);
        if (nearGust >= 0 && nearGust < width && random8(3) != 0) x = nearGust;
        if (snow[x] >= maxDepth) {
          uint8_t pick = random8(openColumns);
          for (x = 0; x < width; ++x) {
            if (snow[x] < maxDepth && pick-- == 0) break;
          }
        }
        flake = {uint16_t((pHEIGHT - 1) * 256), x, random8(3, 10)};
        break;
      }
      spawnIn = uint16_t(random8(35, 135)) * min<uint8_t>(width, 16) / width;
    }
  } else {
    plowTime += elapsed;
    while (plowTime >= 130) {
      plowTime -= 130;
      ++blade;
      if (blade < width) snow[fromRight ? width - 1 - blade : blade] = 0;
      if (blade >= width + tractorWidth - 1) {
        clearing = false;
        readyColumns = 0;
        openColumns = width;
        spawnIn = 0;
        break;
      }
    }
  }

  for (uint8_t x = 0; x < width; ++x) {
    for (uint8_t y = 0; y < snow[x]; ++y) {
      plot(x, y, y + 1 == snow[x] ? CRGB(175, 215, 255) : CRGB(84, 125, 183));
    }
  }
  for (const Flake &flake : flakes) {
    if (flake.height) plot(flake.x, flake.height / 256, CRGB(220, 237, 255));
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
      plot(fromRight ? width - 1 - x : x, y, color);
    }
  }
}
