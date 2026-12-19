#pragma once

// Side views face right. Rows are stored from roof to wheels.
static constexpr char carSprites[3][4][10] = {
  {"         ", "  ###    ", " #oo##   ", "L#O##OH  "},
  {"#####    ", "##### oo ", "########H", "L#O#O##O "},
  {" ####### ", "#o#o#o#o#", "L#######H", "  O    O "}
};
static constexpr uint8_t carWidths[] = {7, 9, 9};
static constexpr uint8_t carSpeed[] = {12, 8, 6};
static constexpr uint8_t carHues[][2] = {{0, 29}, {152, 190}, {78, 105}};

static constexpr char singleRoadSprites[][6][15] = {
  {"          ", "          ", "  #####   ", " #oo#o##  ", "L########H", "  O    O  "},
  {"#######     ", "####### ##  ", "####### #oo ", "############", "L##########H", "  O O    O  "},
  {" ########## ", "############", "#o#o#o#o#o##", "############", "L##########H", "  O      O  "},
  {"        ", "   o    ", "   ##   ", "  #o ## ", "L######H", " O    O "},
  {"           ", "           ", "     ####  ", "#   ##oo## ", "L#########H", "  O     O  "},
  {"#########     ", "######### ### ", "######### #oo ", "######### ####", "L############H", "  O O     O O "}
};
static constexpr uint8_t singleRoadWidths[] = {10, 12, 12, 8, 11, 14};
static constexpr uint8_t singleRoadSpeeds[] = {12, 8, 6, 15, 10, 7};
static constexpr uint8_t singleRoadHues[] = {152, 8, 94, 193, 38, 127, 224};

struct RoadLane {
  uint32_t travel; // Pixel position in thousandths.
  uint8_t vehicle, hue, gap;
};

template <size_t Height, size_t Stride, typename Plot>
static void drawRoadVehicle(int16_t left, int16_t bottom, bool right, uint8_t hue, uint8_t roadWidth,
                            const char (&sprite)[Height][Stride], uint8_t width, const Plot &plot) {
  const CRGB body = CHSV(hue, 235, 220);
  for (uint8_t row = 0; row < Height; ++row) {
    for (uint8_t column = 0; column < width; ++column) {
      const int16_t x = left + (right ? column : width - 1 - column);
      const int16_t y = bottom + int16_t(Height) - 1 - row;
      if (x < 0 || x >= roadWidth || y < 0 || y >= pHEIGHT) continue;
      CRGB color;
      switch (sprite[row][column]) {
        case '#': color = body; break;
        case 'o': color = CRGB(80, 175, 255); break;
        case 'O': color = CRGB(55, 60, 67); break;
        case 'L': color = CRGB(255, 18, 5); break;
        case 'H': color = CRGB(255, 235, 140); break;
        default: continue;
      }
      plot(x, y, color);
    }
  }
}

template <typename Plot>
static void renderCars(uint8_t roadWidth, const Plot &plot) {
  static RoadLane lanes[2];
  static uint32_t previous;
  const uint32_t now = millis();
  if (loadingFlag) {
    loadingFlag = false;
    lanes[0] = {7000, 0, carHues[0][random8(2)], 3};
    lanes[1] = {7000, 1, carHues[1][random8(2)], 4};
    previous = now;
  }
  const uint32_t elapsed = min<uint32_t>(now - previous, 100);
  previous = now;
  const uint16_t speed = 45 + uint16_t(255 - getEffectSpeedValue(MC_CARS)) * 220 / 255;
  const uint8_t laneCount = pHEIGHT >= 9 ? 2 : 1;
  const int16_t center = pHEIGHT / 2;

  if (laneCount == 2) {
    for (int16_t x = 0; x < roadWidth; ++x) {
      if (x % 5 < 3) plot(x, center - 1, CRGB(26, 22, 12));
    }
  }
  for (uint8_t index = 0; index < laneCount; ++index) {
    RoadLane &lane = lanes[index];
    const uint32_t distance = uint32_t(roadWidth + carWidths[lane.vehicle] + lane.gap) * 1000;
    lane.travel += elapsed * carSpeed[lane.vehicle] * speed / 100;
    if (lane.travel >= distance) {
      lane.travel -= distance;
      lane.vehicle = (lane.vehicle + 1) % 3;
      lane.hue = carHues[lane.vehicle][random8(2)];
      lane.gap = random8(2, 6);
    }
    const bool right = laneCount == 2 ? index == 0 : lane.vehicle != 1;
    const int16_t position = lane.travel / 1000;
    const int16_t left = right ? position - carWidths[lane.vehicle] : roadWidth - position;
    const int16_t bottom = laneCount == 1 ? max(0, center - 2) : index == 0 ? center - 5 : center;
    drawRoadVehicle(left, bottom, right, lane.hue, roadWidth,
                    carSprites[lane.vehicle], carWidths[lane.vehicle], plot);
  }
}

// Машинки 2. Случайный транспорт едет по одной дороге, в том числе
// по общему полотну. Скорость регулирует ход, яркость применяется к кадру.
template <typename Plot>
static void renderSingleRoad(uint8_t roadWidth, const Plot &plot) {
  static RoadLane lane;
  static uint32_t previous;
  static bool right;
  static uint8_t colorIndex;
  static uint8_t lastColor[sizeof(singleRoadWidths)];
  const uint32_t now = millis();
  if (loadingFlag) {
    loadingFlag = false;
    colorIndex = random8(sizeof(singleRoadHues));
    memset(lastColor, 0xFF, sizeof(lastColor));
    lane = {0, random8(sizeof(singleRoadWidths)), singleRoadHues[colorIndex], 2};
    lastColor[lane.vehicle] = colorIndex;
    previous = now;
    right = false;
  }
  const uint32_t elapsed = min<uint32_t>(now - previous, 100);
  previous = now;
  const uint16_t speed = 45 + uint16_t(255 - getEffectSpeedValue(MC_CARS_2)) * 220 / 255;
  lane.travel += elapsed * singleRoadSpeeds[lane.vehicle] * speed / 100;
  const uint32_t distance = uint32_t(roadWidth + singleRoadWidths[lane.vehicle] + lane.gap) * 1000;
  if (lane.travel >= distance) {
    lane.travel -= distance;
    // Uniform selection among the types other than the one that just passed.
    const uint8_t pick = random8(sizeof(singleRoadWidths) - 1);
    lane.vehicle = pick + (pick >= lane.vehicle);
    colorIndex = (colorIndex + 1) % sizeof(singleRoadHues);
    if (colorIndex == lastColor[lane.vehicle]) colorIndex = (colorIndex + 1) % sizeof(singleRoadHues);
    lastColor[lane.vehicle] = colorIndex;
    lane.hue = singleRoadHues[colorIndex];
    right = !right;
  }
  const int16_t bottom = max(0, (int(pHEIGHT) - 8) / 3);
  if (bottom > 0) {
    for (uint8_t x = 0; x < roadWidth; ++x) plot(x, bottom - 1, CRGB(16, 16, 18));
  }
  const int16_t position = lane.travel / 1000;
  const int16_t left = right ? position - singleRoadWidths[lane.vehicle] : roadWidth - position;
  drawRoadVehicle(left, bottom, right, lane.hue, roadWidth,
                  singleRoadSprites[lane.vehicle], singleRoadWidths[lane.vehicle], plot);
}
