# E1.31 transport for GyverPanelWiFi

These files contain the project’s ESPAsyncE131 fork from `libraries/ESP_Async_E1.31`.
The sketch uses this copy so Arduino IDE can build it alongside upstream ESPAsyncE131 1.0.5,
which lacks the packet transmission methods needed by the panel in MASTER mode.

The original notices are retained in the source files. ESP8266 uses the project’s
ESPAsyncUDP dependency. ESP32 uses AsyncUDP from its Arduino core.
