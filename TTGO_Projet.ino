#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include <WebServer.h>
#include <math.h>
#include <WiFi.h>

#include "config.h"
#include "secrets.h"

Adafruit_ST7789 screen(
    PIN_TFT_CS, PIN_TFT_DC, PIN_TFT_MOSI, PIN_TFT_SCLK, PIN_TFT_RST
);

WebServer serveur(80);

float derniereTemp = 0;
int derniereLumiere = 0;

constexpr int PIN_TEMP = 32;
constexpr int PIN_LIGHT = 33;
constexpr int SEUIL_LUMIERE = 40;   
constexpr float BETA = 3950.0;

bool modeAuto = true;

bool ledOn = false;
float seuil = 25.0;

bool appliquerSeuil(float valeur, float seuil, float marge, bool etatActuel) {
    if (valeur > seuil) return true;
    if (valeur < seuil - marge) return false;
    return etatActuel;
}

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

    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

    serveur.on("/", []() {
        serveur.send(200, "text/plain", "Bonjour, ici la TTGO");
    });

    serveur.on("/api/v1/sensors", HTTP_GET, []() {
        String json = "{\"temperature\":" + String(derniereTemp, 1);
        json += ",\"lumiere\":" + String(derniereLumiere) + "}";
        serveur.send(200, "application/json", json);
    });

    serveur.on("/led/on", []() {
        modeAuto = false;
        ledOn = true;
        digitalWrite(PIN_LED, HIGH);
        serveur.send(200, "text/plain", "LED allumee");
    });
    serveur.on("/led/off", []() {
        modeAuto = false;
        ledOn = false;
        digitalWrite(PIN_LED, LOW);
        serveur.send(200, "text/plain", "LED eteinte");
    });
    serveur.on("/led/auto", []() {
        modeAuto = true;
        serveur.send(200, "text/plain", "Mode automatique");
    });

    serveur.on("/api/v1/led", HTTP_GET, []() {
        serveur.send(200, "application/json",
            ledOn ? "{"state":"on"}" : "{"state":"off"}");
    });

    serveur.begin();
}

void loop() {
    serveur.handleClient();
    const int brut = constrain(analogRead(PIN_TEMP), 1, 4094);
    const float r = 10000.0 * (4095.0 / brut - 1.0);
    const float temp = 1.0 / (log(r / 10000.0) / BETA + 1.0 / 298.15) - 273.15;

    const int lumiere = map(analogRead(PIN_LIGHT), 0, 4095, 0, 100);
    if (modeAuto) {
      ledOn = appliquerSeuil(temp, seuil, 0.5f, ledOn);
    }
    digitalWrite(PIN_LED, ledOn ? HIGH : LOW);

    screen.setCursor(10, 20);
    screen.printf("Temp: %5.1f C ", temp);
    screen.setCursor(10, 55);
    screen.printf("Lum:  %3d %%  ", lumiere);
    screen.setCursor(10, 90);
    screen.print(ledOn ? "LED: ON " : "LED: OFF");
    derniereTemp = temp;
    derniereLumiere = lumiere;

    delay(500);

    screen.setCursor(10, 115);
    if (WiFi.status() == WL_CONNECTED) {
        screen.print(WiFi.localIP().toString() + "   ");
    } else {
        screen.print("WiFi...        ");
    }
}