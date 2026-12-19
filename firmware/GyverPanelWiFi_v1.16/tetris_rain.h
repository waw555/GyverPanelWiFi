#pragma once

// Use the same seven pieces and rotations as the Tetris game.
extern const int8_t figures[7][12][2] PROGMEM;

constexpr uint8_t TETRIS_RAIN_MAX_ROWS = 8;
struct TetrisRainCell { uint8_t x, y; };
struct TetrisRainBall {
  int32_t y;
  int16_t velocity;
  uint8_t x, color, bounces, gravity, jumpHeight;
};

static uint8_t tetrisRainPile[TETRIS_RAIN_MAX_ROWS][PANEL_MAX_SIDE];
static TetrisRainBall tetrisRainBalls[3];
static TetrisRainCell tetrisRainFlash[4];

static uint8_t tetrisRainRows(uint8_t density) {
  // Retain the original web values for heights 3, 4 and 5.
  if (density >= 252 && density <= 254) return density - 246;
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
  if (!pWIDTH || pHEIGHT < 3) return;
  // Leave one row of headroom on short panels.
  const uint8_t rows = min(tetrisRainRows(getEffectScaleParamValue(MC_TETRIS_RAIN)), uint8_t(pHEIGHT - 1));

  static uint8_t flashAge, nextBall;
  static uint16_t sweep;
  static bool flashing;
  static bool preferRight;
  if (loadingFlag) {
    loadingFlag = false;
    memset(tetrisRainPile, 0, sizeof(tetrisRainPile));
    memset(tetrisRainBalls, 0, sizeof(tetrisRainBalls));
    flashAge = nextBall = sweep = 0;
    flashing = false;
    preferRight = false;
  }

  bool changed = false;
  if (sweep && ++sweep > pWIDTH) {
    memmove(tetrisRainPile[0], tetrisRainPile[2], (rows - 2) * sizeof(tetrisRainPile[0]));
    memset(tetrisRainPile[rows - 2], 0, 2 * sizeof(tetrisRainPile[0]));
    sweep = 0;
    changed = true;
  }
  if (flashing && ++flashAge >= flashFrames) {
    for (const auto &cell : tetrisRainFlash) tetrisRainPile[cell.y][cell.x] = 0;
    flashing = false;
    changed = true;
  }
  if (!flashing && !sweep) {
    preferRight = !preferRight;
    changed |= settleTetrisRain(rows, preferRight);
  }

  bool airborne = false;
  for (auto &ball : tetrisRainBalls) {
    if (!ball.color) continue;
    const uint8_t height = tetrisRainTop(ball.x, rows);
    const int32_t floor = int32_t(height) * 256;
    ball.y += ball.velocity;
    ball.velocity -= ball.gravity;
    if (ball.y <= floor && ball.velocity < 0) {
      if (height < rows && ball.bounces != 0) {
        ball.y = floor;
        const uint8_t bounceHeight = ball.bounces == 2 ? ball.jumpHeight : (2 * ball.jumpHeight + 1) / 3;
        // Position is advanced before gravity is applied.
        ball.velocity = lroundf(sqrtf(512.0f * ball.gravity * bounceHeight) - 0.5f * ball.gravity);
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
  if (!flashing && !sweep) {
    if (changed && findTetrisRainPiece(rows)) {
      flashing = true;
      flashAge = 0;
    } else if (nextBall) {
      --nextBall;
    } else {
      auto *slot = tetrisRainBalls;
      while (slot != tetrisRainBalls + 3 && slot->color) ++slot;
      if (slot != tetrisRainBalls + 3) {
        const uint8_t start = random8(pWIDTH);
        for (uint16_t i = 0; i < pWIDTH; ++i) {
          const uint8_t x = (start + i) % pWIDTH;
          if (tetrisRainTop(x, rows) >= rows) continue;
          bool occupied = false;
          for (const auto &ball : tetrisRainBalls) occupied |= ball.color && ball.x == x;
          if (occupied) continue;
          const uint8_t jumpStyle = getEffectScaleParamValue2(MC_TETRIS_RAIN);
          const uint8_t jumpHeight = jumpStyle >= 1 && jumpStyle <= 4 ? jumpStyle + 2 : random8(3, 7);
          *slot = {int32_t(pHEIGHT - 1) * 256, -45, x, random8(1, 5), 2, random8(19, 43), jumpHeight};
          nextBall = random8(4, 12);
          break;
        }
        if (!slot->color && !airborne && !changed) sweep = 1;
      }
    }
  }

  FastLED.clear();
  for (uint8_t x = 0; x < pWIDTH; ++x) {
    const bool clearBottom = x < sweep;
    const bool clearSecond = x + sweep >= pWIDTH;
    for (uint8_t y = 0; y < rows; ++y) {
      if ((y == 0 && clearBottom) || (y == 1 && clearSecond)) continue;
      const uint8_t index = tetrisRainPile[y][x];
      if (!index) continue;
      // The first missing support drops the stack by one. The second drop
      // happens across the full width when both sweeps finish.
      const bool drop = y > 0 && (clearBottom || (y > 1 && clearSecond));
      drawPixelXY(x, y - drop, tetrisRainColor(index));
    }
  }
  if (flashing) {
    for (const auto &cell : tetrisRainFlash) {
      CRGB color = tetrisRainColor(tetrisRainPile[cell.y][cell.x]);
      if (flashAge < 4) color = blend(CRGB::White, color, flashAge * 48);
      else color.nscale8((flashFrames - flashAge) * 255 / (flashFrames - 4));
      drawPixelXY(cell.x, cell.y, color);
    }
  }
  for (const auto &ball : tetrisRainBalls) {
    if (!ball.color) continue;
    const int32_t y = (ball.y + 128) / 256;
    if (y >= 0 && y < pHEIGHT) drawPixelXY(ball.x, y, tetrisRainColor(ball.color));
  }
}
