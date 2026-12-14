#pragma once

constexpr uint8_t PANEL_MAX_DATA_PINS = 14;
constexpr uint8_t PANEL_BUTTON_COUNT = 5;

struct PanelPinConfig {
  uint8_t dataCount;
  int8_t data[PANEL_MAX_DATA_PINS];
  int8_t power;
  bool powerActiveLow;
  int8_t button[PANEL_BUTTON_COUNT]; // Power, up, right, down, left
  bool powerButtonActiveHigh;
};
