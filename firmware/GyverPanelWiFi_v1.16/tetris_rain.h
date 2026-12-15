#pragma once

// Use the same seven pieces and rotations as the Tetris game.
extern const int8_t figures[7][12][2] PROGMEM;

constexpr uint8_t TETRIS_RAIN_MAX_ROWS = 5;
struct TetrisRainCell { uint8_t x, y; };
struct TetrisRainBall {
  int32_t y;
  int16_t velocity;
  uint8_t x, color, bounces;
};

static uint8_t tetrisRainPile[TETRIS_RAIN_MAX_ROWS][UINT8_MAX];
static TetrisRainBall tetrisRainBalls[3];
static TetrisRainCell tetrisRainFlash[4];

static uint8_t tetrisRainRows(uint8_t density) {
  return 3 + (uint16_t(density) * 2 + 127) / 255;
}

static uint8_t tetrisRainTop(uint8_t x, uint8_t rows) {
  while (rows && !tetrisRainPile[rows - 1][x]) --rows;
  return rows;
}

static bool findTetrisRainPiece(uint8_t rows) {
  for (uint8_t y = 0; y < rows; ++y) {
    for (uint8_t x = 0; x < pWIDTH; ++x) {
      const uint8_t color = tetrisRainPile[y][x];
      if (!color) continue;
      for (uint8_t shape = 0; shape < 7; ++shape) {
        for (uint8_t angle = 0; angle < 12; angle += 3) {
          tetrisRainFlash[0] = {x, y};
          uint8_t vertex = 0;
          for (; vertex < 3; ++vertex) {
            const int16_t px = x + int8_t(pgm_read_byte(&figures[shape][angle + vertex][0]));
            const int16_t py = y + int8_t(pgm_read_byte(&figures[shape][angle + vertex][1]));
            if (px < 0 || px >= pWIDTH || py < 0 || py >= rows || tetrisRainPile[py][px] != color) break;
            tetrisRainFlash[vertex + 1] = {uint8_t(px), uint8_t(py)};
          }
          if (vertex == 3) return true;
        }
      }
    }
  }
  return false;
}

// Move at most one row per update. A pixel can roll downhill past an open side.
static bool settleTetrisRain(uint8_t rows, bool preferRight) {
  bool moved = false;
  for (uint8_t y = 1; y < rows; ++y) {
    for (uint8_t x = 0; x < pWIDTH; ++x) {
      uint8_t &color = tetrisRainPile[y][x];
      if (!color) continue;
      int16_t target = x;
      if (tetrisRainPile[y - 1][x]) {
        const bool left = x > 0 && !tetrisRainPile[y][x - 1] && !tetrisRainPile[y - 1][x - 1];
        const bool right = x + 1 < pWIDTH && !tetrisRainPile[y][x + 1] && !tetrisRainPile[y - 1][x + 1];
        if (!left && !right) continue;
        target += right && (!left || preferRight) ? 1 : -1;
      }
      tetrisRainPile[y - 1][target] = color;
      color = 0;
      moved = true;
    }
  }
  return moved;
}

static CRGB tetrisRainColor(uint8_t index) {
  static const uint8_t hues[] = {0, 40, 100, 160};
  return CHSV(hues[index - 1], 230, 215);
}

static void renderTetrisRain() {
  constexpr uint8_t flashFrames = 20;
  // Leave one row of headroom on short panels.
  const uint8_t rows = min(tetrisRainRows(getEffectScaleParamValue(MC_TETRIS_RAIN)), uint8_t(pHEIGHT - 1));
  if (!pWIDTH || pHEIGHT < 2) return;

  static uint8_t flashCount, flashAge, nextBall;
  static bool preferRight;
  if (loadingFlag) {
    loadingFlag = false;
    memset(tetrisRainPile, 0, sizeof(tetrisRainPile));
    memset(tetrisRainBalls, 0, sizeof(tetrisRainBalls));
    flashCount = flashAge = nextBall = 0;
    preferRight = false;
  }

  if (flashCount && ++flashAge >= flashFrames) {
    for (uint8_t i = 0; i < flashCount; ++i) {
      const auto &cell = tetrisRainFlash[i];
      tetrisRainPile[cell.y][cell.x] = 0;
    }
    flashCount = 0;
  }
  if (!flashCount) {
    preferRight = !preferRight;
    bool changed = settleTetrisRain(rows, preferRight);
    bool airborne = false;
    for (auto &ball : tetrisRainBalls) {
      if (!ball.color) continue;
      const uint8_t height = tetrisRainTop(ball.x, rows);
      const int32_t floor = int32_t(height) * 256;
      ball.y += ball.velocity;
      ball.velocity -= 30;
      if (ball.y <= floor && ball.velocity < 0) {
        if (height < rows && ball.bounces != 0) {
          ball.y = floor;
          ball.velocity = max(55, min(155, -ball.velocity / 3));
          --ball.bounces;
        } else {
          if (height < rows) {
            tetrisRainPile[height][ball.x] = ball.color;
            changed = true;
          }
          ball.color = 0;
        }
      }
      airborne |= ball.color != 0;
    }
    if (changed && findTetrisRainPiece(rows)) {
      flashCount = 4;
      flashAge = 0;
    } else if (nextBall) {
      --nextBall;
    } else {
      for (auto &slot : tetrisRainBalls) {
        if (slot.color) continue;
        const uint8_t start = random8(pWIDTH);
        for (uint16_t i = 0; i < pWIDTH; ++i) {
          const uint8_t x = (start + i) % pWIDTH;
          if (tetrisRainTop(x, rows) >= rows) continue;
          bool occupied = false;
          for (const auto &ball : tetrisRainBalls) occupied |= ball.color && ball.x == x;
          if (occupied) continue;
          slot = {int32_t(pHEIGHT - 1) * 256, -45, x, random8(1, 5), 2};
          nextBall = random8(4, 12);
          break;
        }
        // A completely packed board without a match sheds one top pixel.
        if (!slot.color && !airborne) {
          tetrisRainFlash[0] = {start, uint8_t(rows - 1)};
          flashCount = 1;
          flashAge = 4;
        }
        break;
      }
    }
  }

  FastLED.clear();
  for (uint8_t y = 0; y < rows; ++y) {
    for (uint8_t x = 0; x < pWIDTH; ++x) {
      const uint8_t index = tetrisRainPile[y][x];
      if (index) drawPixelXY(x, y, tetrisRainColor(index));
    }
  }
  for (uint8_t i = 0; i < flashCount; ++i) {
    const auto &cell = tetrisRainFlash[i];
    CRGB color = tetrisRainColor(tetrisRainPile[cell.y][cell.x]);
    if (flashAge < 4) color = blend(CRGB::White, color, flashAge * 48);
    else color.nscale8((flashFrames - flashAge) * 255 / (flashFrames - 4));
    drawPixelXY(cell.x, cell.y, color);
  }
  for (const auto &ball : tetrisRainBalls) {
    if (!ball.color) continue;
    const int32_t y = (ball.y + 128) / 256;
    if (y >= 0 && y < pHEIGHT) drawPixelXY(ball.x, y, tetrisRainColor(ball.color));
  }
}
