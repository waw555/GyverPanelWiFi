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
    #if defined(MC_GENERATIVE_FIRST)
      #if defined(VIRTUAL_PANEL_METADATA)
      Serial.println("@GPA 2");
      #else
      Serial.println("@GPA 1");
      #endif
    #endif
    virtualPanelSelect(MC_RAINBOW2);
}

#if defined(MC_GENERATIVE_FIRST)
void resetPanelEffect(uint8_t effect);
void putEffectSpeed(uint8_t effect, uint8_t speed);
void putEffectContrast(uint8_t effect, uint8_t contrast);
void putScaleForEffect(uint8_t effect, uint8_t value);
void putScaleForEffect2(uint8_t effect, uint8_t value);
void setTimersForMode(uint8_t effect);

#if defined(VIRTUAL_PANEL_METADATA)
String panelEffectControl(uint8_t effect, bool second);
#endif

static void virtualPanelSendConfig(unsigned id) {
    Serial.printf("@GPC %u %u %u %u %u\n", id, 255 - effectSpeed[id], effectContrast[id],
                  effectScaleParam[id], effectScaleParam2[id]);
    #if defined(VIRTUAL_PANEL_METADATA)
    const String density = panelEffectControl(id, false);
    const String style = panelEffectControl(id, true);
    Serial.printf("@GPM %u\t%s\t%s\n", id, density.c_str(), style.c_str());
    #endif
}

static void virtualPanelConfigure(const char *command) {
    unsigned id, speed, contrast, density, style;
    char extra;
    if (sscanf(command, "Q %u %c", &id, &extra) == 1 && id < MAX_EFFECT) {
        virtualPanelSendConfig(id);
    } else if (sscanf(command, "R %u %c", &id, &extra) == 1 && id < MAX_EFFECT) {
        resetPanelEffect(id);
        if (id == thisMode) setTimersForMode(id);
        virtualPanelSendConfig(id);
    } else if (sscanf(command, "P %u %u %u %u %u %c", &id, &speed, &contrast, &density, &style, &extra) == 5 &&
               id < MAX_EFFECT && speed <= 255 && contrast >= 10 && contrast <= 255 && density <= 255 && style <= 255) {
        putEffectSpeed(id, 255 - speed);
        putEffectContrast(id, contrast);
        putScaleForEffect(id, density);
        putScaleForEffect2(id, style);
        if (id == thisMode) setTimersForMode(id);
        virtualPanelSendConfig(id);
    }
}
#endif

static void virtualPanelRead() {
    static char command[32];
    static size_t length = 0;
    while (Serial.available() > 0) {
        const int byte = Serial.read();
        if (byte == '\n') {
            if (length && length < sizeof command) {
                command[length] = '\0';
                #if defined(MC_GENERATIVE_FIRST)
                virtualPanelConfigure(command);
                #endif
                char *end;
                const unsigned long effect = strtoul(command, &end, 10);
                if (end != command && *end == '\0' && effect < MAX_EFFECT) virtualPanelSelect(effect);
            }
            length = 0;
        } else if (length < sizeof command) {
            command[length++] = char(byte);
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
