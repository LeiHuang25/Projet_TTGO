#pragma once
// Logique pure : aucun acces au materiel, donc testable sur un PC.
#include <ArduinoJson.h>
#include <math.h>
#include <stdint.h>
#include <string.h>
 
constexpr float BETA = 3950.0;
constexpr uint32_t DUREE_VIBRATION_RECENTE_MS = 2000;
 
// --- Seuil
 
inline bool appliquerSeuil(float valeur, bool etatActuel, float seuil,
                           float hysteresis, bool declencherEnDessous) {
    if (declencherEnDessous) {
        if (valeur < seuil) return true;
        if (valeur > seuil + hysteresis) return false;
    } else {
        if (valeur > seuil) return true;
        if (valeur < seuil - hysteresis) return false;
    }
 
    return etatActuel;
}
 
inline bool seuilValide(bool capteurLumiere, const char* direction,
                        float seuil, float hysteresis) {
    const bool enDessous = strcmp(direction, "below") == 0;
    if (!enDessous && strcmp(direction, "above") != 0) return false;
    if (!isfinite(seuil) || !isfinite(hysteresis) || hysteresis <= 0.0f) return false;
 
    const float minimum = capteurLumiere ? 0.0f : -55.0f;
    const float maximum = capteurLumiere ? 100.0f : 125.0f;
    const float limiteExtinction = enDessous ? seuil + hysteresis : seuil - hysteresis;
 
    return seuil >= minimum && seuil <= maximum &&
           limiteExtinction >= minimum && limiteExtinction <= maximum;
}
 
// --- Conversions (lecture = valeur brute de analogRead, 0 a 4095)
 
inline bool lectureTempValide(int lecture) {
    return lecture > 0 && lecture < 4095;
}
 
inline float convertirTemperature(int lecture) {
    if (lecture < 1) lecture = 1;            // evite la division par zero
    if (lecture > 4094) lecture = 4094;
    const float r = 10000.0 * (4095.0 / lecture - 1.0);
    return 1.0 / (log(r / 10000.0) / BETA + 1.0 / 298.15) - 273.15;
}
 
inline int convertirLumiere(int lecture) {
    return lecture * 100 / 4095;
}
// --- Vibration
 
// uint32_t : le calcul reste juste quand millis() repasse a 0 (tous les 49 jours).
inline bool vibrationRecente(uint32_t impulsions, uint32_t dernierChoc, uint32_t maintenant) {
    return impulsions > 0 && maintenant - dernierChoc < DUREE_VIBRATION_RECENTE_MS;
}
 
// --- JSON
 
inline void remplirCapteur(JsonObject capteur, const char* id, const char* type,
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
 
inline void remplirVibration(JsonObject capteur, uint32_t impulsions, bool recente) {
    capteur["id"] = "vib0";
    capteur["type"] = "vibration";
    capteur["unit"] = "bool";
    capteur["value"] = recente;
    capteur["count"] = impulsions;
    capteur["valid"] = true;
}