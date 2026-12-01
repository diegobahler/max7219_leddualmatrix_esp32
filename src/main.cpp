#include <Arduino.h>
#include <MD_Parola.h>
#include <MD_MAX72xx.h>
#include <SPI.h>

// Assumes two cascaded 8x8 FC-16 modules, wired in series.
constexpr MD_MAX72XX::moduleType_t HARDWARE_TYPE = MD_MAX72XX::FC16_HW;
constexpr uint8_t MAX_DEVICES = 2;
constexpr uint8_t CS_PIN = 5;
constexpr uint8_t BRIGHTNESS = 3;  // Range: 0-15; start low for comfort.

MD_Parola display(HARDWARE_TYPE, CS_PIN, MAX_DEVICES);

void setup() {
  Serial.begin(115200);
  display.begin();
  display.setIntensity(BRIGHTNESS);
  display.displayClear();
  display.displayText("ESP32 + 2 MAX7219", PA_CENTER, 70, 0,
                      PA_SCROLL_LEFT, PA_SCROLL_LEFT);
  Serial.println("Dual MAX7219 matrix demo started");
}

void loop() {
  if (display.displayAnimate()) {
    display.displayReset();
  }
}
