#pragma once

#include <esp_spi_flash.h>

// Loaded after the sketch's declarations in the simulator build.
int16_t getPixelNumber(int8_t x, int8_t y);
void setEffect(uint8_t effect);
void setManualModeTo(bool enabled);
void set_isTurnedOff(bool enabled);
void setCurrentTime(uint8_t hour, uint8_t minute, uint8_t second, uint8_t day, uint8_t month, uint16_t year);

class VirtualPanel : public CLEDController {
public:
    void init() override {}
    uint16_t getMaxRefreshRate() const override { return 50; }

protected:
    void show(const CRGB* data, int count, CRGB scale) override {
        send(data, count, scale, false);
    }

    void showColor(const CRGB& color, int count, CRGB scale) override {
        send(&color, count, scale, true);
    }

private:
    void send(const CRGB* data, int count, CRGB scale, bool solid) {
        Serial.printf("@GPF %u %u %d\n", unsigned(pWIDTH), unsigned(pHEIGHT), int(thisMode));
        uint8_t row[127 * 3];
        for (int y = pHEIGHT - 1; y >= 0; --y) {
            for (int x = 0; x < pWIDTH; ++x) {
                const int index = getPixelNumber(x, y);
                const CRGB color = solid ? *data : (index >= 0 && index < count ? data[index] : CRGB::Black);
                row[3 * x] = scale8(color.r, scale.r);
                row[3 * x + 1] = scale8(color.g, scale.g);
                row[3 * x + 2] = scale8(color.b, scale.b);
            }
            Serial.write(row, pWIDTH * 3);
        }
        Serial.println();
    }
};

static VirtualPanel virtualPanel;

static void virtualPanelSelect(unsigned effect) {
    if (effect >= MAX_EFFECT) return;
    set_isTurnedOff(false);
    setEffect(effect);
    setManualModeTo(true);
    Serial.printf("@GPS %u\n", effect);
}

static void virtualPanelStart() {
    setCurrentTime(12, 34, 0, 1, 1, 2025);
    clockOverlayEnabled = false;
    Serial.print("@GPE ");
    Serial.println(EFFECT_LIST);
    virtualPanelSelect(MC_RAINBOW2);
}

static void virtualPanelRead() {
    static unsigned selection = 0;
    static bool hasDigits = false;
    while (Serial.available() > 0) {
        const int byte = Serial.read();
        if (byte >= '0' && byte <= '9') {
            if (selection < 1000) selection = selection * 10 + byte - '0';
            hasDigits = true;
        } else {
            if (byte == '\n' && hasDigits) virtualPanelSelect(selection);
            selection = 0;
            hasDigits = false;
        }
    }
}

// Arduino-ESP32 1.0.6 uses a DPORT cross-core handshake for flash writes.
// The QEMU ESP32 model does not complete that handshake.
extern "C" void IRAM_ATTR __wrap_esp_dport_access_stall_other_cpu_start() {}
extern "C" void IRAM_ATTR __wrap_esp_dport_access_stall_other_cpu_end() {}


// QEMU's flash access does not require the hardware IPC/cache shutdown path.
static void IRAM_ATTR virtualFlashGuard() {}
static spi_flash_guard_funcs_t virtualFlashOps;

static void virtualPanelInit() {
    virtualFlashOps = *spi_flash_guard_get();
    virtualFlashOps.start = virtualFlashGuard;
    virtualFlashOps.end = virtualFlashGuard;
    spi_flash_guard_set(&virtualFlashOps);
}
