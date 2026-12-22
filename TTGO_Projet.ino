#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include <math.h>
#include "config.h"

Adafruit_ST7789 screen(
    PIN_TFT_CS, PIN_TFT_DC, PIN_TFT_MOSI, PIN_TFT_SCLK, PIN_TFT_RST
);

constexpr int PIN_TEMP = 32;
constexpr int PIN_LIGHT = 33;
constexpr int SEUIL_LUMIERE = 40;   
constexpr float BETA = 3950.0;

void setup() {
    Serial.begin(115200);
    pinMode(PIN_LED, OUTPUT);
    pinMode(PIN_TFT_BACKLIGHT, OUTPUT);

    screen.init(135, 240);
    screen.setRotation(1);
    screen.fillScreen(ST77XX_BLACK);
    screen.setTextColor(ST77XX_WHITE, ST77XX_BLACK);
    screen.setTextSize(2);
    digitalWrite(PIN_TFT_BACKLIGHT, HIGH);
}

void loop() {
    const int brut = constrain(analogRead(PIN_TEMP), 1, 4094);
    const float r = 10000.0 * (4095.0 / brut - 1.0);
    const float temp = 1.0 / (log(r / 10000.0) / BETA + 1.0 / 298.15) - 273.15;

    const int lumiere = map(analogRead(PIN_LIGHT), 0, 4095, 0, 100);
    const bool sombre = lumiere < SEUIL_LUMIERE;
    digitalWrite(PIN_LED, sombre ? HIGH : LOW);

    screen.setCursor(10, 20);
    screen.printf("Temp: %5.1f C ", temp);
    screen.setCursor(10, 55);
    screen.printf("Lum:  %3d %%  ", lumiere);
    screen.setCursor(10, 90);
    screen.print(sombre ? "LED: ON " : "LED: OFF");
    delay(500);
}