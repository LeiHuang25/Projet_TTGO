#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include "config.h"

Adafruit_ST7789 screen(
    PIN_TFT_CS,
    PIN_TFT_DC,
    PIN_TFT_MOSI,
    PIN_TFT_SCLK,
    PIN_TFT_RST
);

constexpr unsigned long BLINK_INTERVAL_MS = 1000;

bool ledOn = false;
unsigned long lastBlinkAt = 0;

void setup() {
    Serial.begin(115200);
    Serial.println("TTGO OK");

    pinMode(PIN_LED, OUTPUT);
    digitalWrite(PIN_LED, LOW);

    pinMode(PIN_TFT_BACKLIGHT, OUTPUT);
    digitalWrite(PIN_TFT_BACKLIGHT, LOW);

    screen.init(135, 240);
    screen.setRotation(1);
    screen.fillScreen(ST77XX_BLACK);
    screen.setTextColor(ST77XX_WHITE);
    screen.setTextSize(3);
    screen.setCursor(25, 55);
    screen.print("TTGO OK");

    digitalWrite(PIN_TFT_BACKLIGHT, HIGH);
    lastBlinkAt = millis();
}

void loop() {
    const unsigned long now = millis();

    if (now - lastBlinkAt >= BLINK_INTERVAL_MS) {
        lastBlinkAt = now;
        ledOn = !ledOn;
        digitalWrite(PIN_LED, ledOn ? HIGH : LOW);
        Serial.println(ledOn ? "LED ON" : "LED OFF");
    }
}