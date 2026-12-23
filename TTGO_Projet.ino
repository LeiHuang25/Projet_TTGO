#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include <WebServer.h>
#include <math.h>
#include <WiFi.h>
#include <ArduinoJson.h>
#include <freertos/FreeRTOS.h>
#include <freertos/portmacro.h>

#include "config.h"
#include "secrets.h"

Adafruit_ST7789 screen(
    PIN_TFT_CS, PIN_TFT_DC, PIN_TFT_MOSI, PIN_TFT_SCLK, PIN_TFT_RST
);

WebServer serveur(80);

float derniereTemp = 0;
int derniereLumiere = 0;
unsigned long dernierChoc = 0;

constexpr int PIN_LIGHT = 33;
constexpr float BETA = 3950.0;

bool modeAuto = true;
bool seuilConfigure = true;
bool tempValide = false;

bool ledOn = false;
float seuil = 25.0;
float hysteresis = 0.5f;
bool utiliserLumiere = false;
bool declencherEnDessous = false;

constexpr int PIN_VIBRATION = 27;
constexpr unsigned long DUREE_AFFICHAGE_VIBRATION_MS = 1000;

portMUX_TYPE verrouVibration = portMUX_INITIALIZER_UNLOCKED;
volatile uint32_t impulsionsVibration = 0;
uint32_t nombreImpulsionsVibration = 0;

bool appliquerSeuil(float valeur, bool etatActuel) {
    if (declencherEnDessous) {
        if (valeur < seuil) return true;
        if (valeur > seuil + hysteresis) return false;
    } else {
        if (valeur > seuil) return true;
        if (valeur < seuil - hysteresis) return false;
    }

    return etatActuel;
}

void envoyerSeuil() {
    if (!seuilConfigure) {
        serveur.send(404, "application/json",
            R"({"error":{"code":"threshold_not_found","message":"No threshold configured"}})");
        return;
    }
    JsonDocument reponse;
    reponse["sensor_id"] = utiliserLumiere ? "light0" : "temp0";
    reponse["value"] = seuil;
    reponse["direction"] = declencherEnDessous ? "below" : "above";
    reponse["hysteresis"] = hysteresis;
    reponse["enabled"] = modeAuto;

    String json;
    serializeJson(reponse, json);
    serveur.send(200, "application/json", json);
}

void modifierSeuil() {
    JsonDocument demande;

    if (deserializeJson(demande, serveur.arg("plain")) ||
        !demande["sensor_id"].is<const char*>() ||
        !demande["value"].is<float>() ||
        !demande["direction"].is<const char*>() ||
        !demande["hysteresis"].is<float>() ||
        !demande["enabled"].is<bool>()) {
        serveur.send(400, "application/json",
            R"({"error":{"code":"invalid_request","message":"Missing or invalid JSON fields"}})");
        return;
    }

    const String capteur = demande["sensor_id"].as<const char*>();
    const String direction = demande["direction"].as<const char*>();
    const float nouveauSeuil = demande["value"].as<float>();
    const float nouvelleMarge = demande["hysteresis"].as<float>();

    if (capteur != "temp0" && capteur != "light0") {
        serveur.send(404, "application/json",
            R"({"error":{"code":"sensor_not_found","message":"Unknown sensor"}})");
        return;
    }

    const bool capteurLumiere = capteur == "light0";
    const float minimum = capteurLumiere ? 0.0f : -55.0f;
    const float maximum = capteurLumiere ? 100.0f : 125.0f;
    const float limiteExtinction = direction == "below"
        ? nouveauSeuil + nouvelleMarge
        : nouveauSeuil - nouvelleMarge;

    if ((direction != "above" && direction != "below") ||
        !isfinite(nouveauSeuil) || !isfinite(nouvelleMarge) ||
        nouvelleMarge <= 0.0f ||
        nouveauSeuil < minimum || nouveauSeuil > maximum ||
        limiteExtinction < minimum || limiteExtinction > maximum) {
        serveur.send(422, "application/json",
            R"({"error":{"code":"invalid_threshold","message":"Invalid direction, threshold or hysteresis"}})");
        return;
    }

    utiliserLumiere = capteurLumiere;
    seuil = nouveauSeuil;
    hysteresis = nouvelleMarge;
    declencherEnDessous = direction == "below";
    seuilConfigure = true;
    modeAuto = demande["enabled"].as<bool>();

    envoyerSeuil();
}

void envoyerEtatLed() {
    serveur.send(
        200, "application/json",
        ledOn ? R"({"state":"on"})" : R"({"state":"off"})"
    );
}

void commanderLedManuellement(bool nouvelEtat) {
    modeAuto = false;
    ledOn = nouvelEtat;
    digitalWrite(PIN_LED, ledOn ? HIGH : LOW);
}

void modifierEtatLed() {
    JsonDocument demande;

    if (deserializeJson(demande, serveur.arg("plain")) ||
        !demande["state"].is<const char*>()) {
        serveur.send(400, "application/json",
            R"({"error":{"code":"invalid_request","message":"Expected a JSON string field named state"}})");
        return;
    }

    const String etat = demande["state"].as<const char*>();
    if (etat != "on" && etat != "off") {
        serveur.send(422, "application/json",
            R"({"error":{"code":"invalid_state","message":"state must be on or off"}})");
        return;
    }

    commanderLedManuellement(etat == "on");
    envoyerEtatLed();
}

void envoyerCapteur(const char* id, const char* type,
                    const char* unite, float valeur) {
    JsonDocument reponse;
    reponse["id"] = id;
    reponse["type"] = type;
    reponse["unit"] = unite;
    reponse["value"] = valeur;

    String json;
    serializeJson(reponse, json);
    serveur.send(200, "application/json", json);
}

void remplirCapteur(JsonObject capteur, const char* id, const char* type,
                    const char* unite, float valeur, bool valide) {
    capteur["id"] = id;
    capteur["type"] = type;
    capteur["unit"] = unite;
    if (valide) {
        capteur["value"] = roundf(valeur * 10.0f) / 10.0;   // un chiffre apres la virgule
    } else {
        capteur["value"] = nullptr;
    }
    capteur["valid"] = valide;
}

void remplirVibration(JsonObject capteur) {
    capteur["id"] = "vib0";
    capteur["type"] = "vibration";
    capteur["unit"] = "bool";
    capteur["value"] = nombreImpulsionsVibration > 0 && millis() - dernierChoc < 2000;
    capteur["count"] = nombreImpulsionsVibration;
    capteur["valid"] = true;
}

void envoyerCapteurs() {
    JsonDocument reponse;
    JsonArray liste = reponse["sensors"].to<JsonArray>();

    remplirCapteur(liste.add<JsonObject>(), "temp0", "temperature", "celsius",
                   derniereTemp, tempValide);
    remplirCapteur(liste.add<JsonObject>(), "light0", "light", "percent",
                   derniereLumiere, true);
    remplirVibration(liste.add<JsonObject>());

    String json;
    serializeJson(reponse, json);
    serveur.send(200, "application/json", json);
}

void IRAM_ATTR detecterChoc() {
    portENTER_CRITICAL_ISR(&verrouVibration);
    ++impulsionsVibration;
    portEXIT_CRITICAL_ISR(&verrouVibration);
}

void actualiserVibration() {
    static bool messageAffiche = false;
    static unsigned long debutAffichage = 0;

    portENTER_CRITICAL(&verrouVibration);
    const uint32_t impulsions = impulsionsVibration;
    portEXIT_CRITICAL(&verrouVibration);

    const unsigned long maintenant = millis();

    if (impulsions != nombreImpulsionsVibration) {
        nombreImpulsionsVibration = impulsions;
        dernierChoc = maintenant;
        debutAffichage = maintenant;

        if (!messageAffiche) {
            screen.setCursor(10, 0);
            screen.print("VIBRATION !");
            messageAffiche = true;
        }
    }

    if (messageAffiche &&
        maintenant - debutAffichage >= DUREE_AFFICHAGE_VIBRATION_MS) {
        screen.fillRect(10, 0, 144, 16, ST77XX_BLACK);
        messageAffiche = false;
    }
}


void setup() {
    Serial.begin(115200);

    pinMode(PIN_LED, OUTPUT);
    pinMode(PIN_TFT_BACKLIGHT, OUTPUT);
    pinMode(PIN_VIBRATION, INPUT_PULLUP);
    attachInterrupt(PIN_VIBRATION, detecterChoc, FALLING);

    screen.init(135, 240);
    screen.setRotation(1);
    screen.fillScreen(ST77XX_BLACK);
    screen.setTextColor(ST77XX_WHITE, ST77XX_BLACK);
    screen.setTextSize(2);
    digitalWrite(PIN_TFT_BACKLIGHT, HIGH);

    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

    serveur.on("/api/v1/sensors/temp0", HTTP_GET, []() {
        envoyerCapteur("temp0", "temperature", "celsius", derniereTemp);
    });

    serveur.on("/api/v1/sensors/light0", HTTP_GET, []() {
        envoyerCapteur("light0", "light", "percent", derniereLumiere);
    });

    serveur.on("/led/auto", []() {
        if (!seuilConfigure) {
            serveur.send(409, "application/json",
                R"({"error":{"code":"threshold_required","message":"Configure a threshold first"}})");
            return;
        }
        modeAuto = true;
        serveur.send(200, "text/plain", "Mode automatique");
    });

    serveur.on("/api/v1/led", HTTP_GET, envoyerEtatLed);
    serveur.on("/api/v1/led", HTTP_PUT, modifierEtatLed);

    serveur.on("/api/v1/led/toggle", HTTP_POST, []() {
        commanderLedManuellement(!ledOn);
        envoyerEtatLed();
    });

    serveur.on("/api/v1/led/threshold", HTTP_GET, envoyerSeuil);
    serveur.on("/api/v1/led/threshold", HTTP_PUT, modifierSeuil);

    serveur.on("/api/v1/led/threshold", HTTP_DELETE, []() {
        seuilConfigure = false;
        modeAuto = false;
        serveur.send(204);
    });

    serveur.on("/api/v1/health", HTTP_GET, []() {
        JsonDocument reponse;
        reponse["uptime_s"] = millis() / 1000UL;
        reponse["rssi"] = WiFi.RSSI();
        reponse["free_heap"] = ESP.getFreeHeap();
        reponse["version"] = "1.0.0";

        String json;
        serializeJson(reponse, json);
        serveur.send(200, "application/json", json);
    });

    serveur.on("/api/v1/sensors", HTTP_GET, envoyerCapteurs);

    serveur.on("/api/v1/sensors/vib0", HTTP_GET, []() {
        JsonDocument reponse;
        remplirVibration(reponse.to<JsonObject>());

        String json;
        serializeJson(reponse, json);
        serveur.send(200, "application/json", json);
    });

    serveur.on("/api/v1/sensors/vib0", HTTP_DELETE, []() {
        portENTER_CRITICAL(&verrouVibration);
        impulsionsVibration = 0;
        portEXIT_CRITICAL(&verrouVibration);
        nombreImpulsionsVibration = 0;
        serveur.send(204);
    });

    serveur.begin();
}

void loop() {
    actualiserVibration();
    serveur.handleClient();

    const int lectureTemp = analogRead(PIN_TEMPERATURE);
    const int brut = constrain(lectureTemp, 1, 4094);
    const float r = 10000.0 * (4095.0 / brut - 1.0);
    const float temp = 1.0 / (log(r / 10000.0) / BETA + 1.0 / 298.15) - 273.15;
    tempValide = lectureTemp > 0 && lectureTemp < 4095 && isfinite(temp);

    const int lumiere = map(analogRead(PIN_LIGHT), 0, 4095, 0, 100);

    if (modeAuto) {
        const float valeur = utiliserLumiere ? lumiere : temp;
        ledOn = appliquerSeuil(valeur, ledOn);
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