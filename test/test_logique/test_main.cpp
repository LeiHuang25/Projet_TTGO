#include <unity.h>
#include "logique.h"

void setUp() {}
void tearDown() {}

// --- Seuil "above" : seuil 25, marge 0.5

void test_above_allume_au_dessus_du_seuil() {
    TEST_ASSERT_TRUE(appliquerSeuil(25.1f, false, 25.0f, 0.5f, false));
}

void test_above_eteint_sous_la_marge() {
    TEST_ASSERT_FALSE(appliquerSeuil(24.4f, true, 25.0f, 0.5f, false));
}

void test_above_garde_son_etat_dans_la_marge() {
    TEST_ASSERT_TRUE(appliquerSeuil(24.8f, true, 25.0f, 0.5f, false));
    TEST_ASSERT_FALSE(appliquerSeuil(24.8f, false, 25.0f, 0.5f, false));
}

void test_above_valeur_egale_au_seuil_ne_change_rien() {
    TEST_ASSERT_FALSE(appliquerSeuil(25.0f, false, 25.0f, 0.5f, false));
    TEST_ASSERT_TRUE(appliquerSeuil(25.0f, true, 25.0f, 0.5f, false));
}

// --- Seuil "below" : seuil 30, marge 5

void test_below_allume_en_dessous_du_seuil() {
    TEST_ASSERT_TRUE(appliquerSeuil(29.0f, false, 30.0f, 5.0f, true));
}

void test_below_eteint_au_dessus_de_la_marge() {
    TEST_ASSERT_FALSE(appliquerSeuil(36.0f, true, 30.0f, 5.0f, true));
}

void test_below_garde_son_etat_dans_la_marge() {
    TEST_ASSERT_TRUE(appliquerSeuil(33.0f, true, 30.0f, 5.0f, true));
    TEST_ASSERT_FALSE(appliquerSeuil(33.0f, false, 30.0f, 5.0f, true));
}

// --- Validation du seuil recu par l'API

void test_seuil_correct_est_accepte() {
    TEST_ASSERT_TRUE(seuilValide(false, "above", 25.0f, 0.5f));
    TEST_ASSERT_TRUE(seuilValide(true, "below", 30.0f, 5.0f));
}

void test_direction_inconnue_est_refusee() {
    TEST_ASSERT_FALSE(seuilValide(false, "up", 25.0f, 0.5f));
    TEST_ASSERT_FALSE(seuilValide(false, "", 25.0f, 0.5f));
}

void test_marge_nulle_ou_negative_est_refusee() {
    TEST_ASSERT_FALSE(seuilValide(false, "above", 25.0f, 0.0f));
    TEST_ASSERT_FALSE(seuilValide(false, "above", 25.0f, -1.0f));
}

void test_plage_depend_du_capteur() {
    TEST_ASSERT_TRUE(seuilValide(false, "above", 110.0f, 1.0f));    // temperature
    TEST_ASSERT_FALSE(seuilValide(true, "above", 110.0f, 1.0f));    // lumiere
    TEST_ASSERT_FALSE(seuilValide(false, "above", 126.0f, 5.0f));
    TEST_ASSERT_FALSE(seuilValide(false, "below", -56.0f, 5.0f));
}

void test_limite_extinction_hors_plage_est_refusee() {
    TEST_ASSERT_FALSE(seuilValide(true, "above", 2.0f, 5.0f));      // eteindrait a -3 %
    TEST_ASSERT_FALSE(seuilValide(true, "below", 98.0f, 5.0f));     // eteindrait a 103 %
}

void test_valeur_non_finie_est_refusee() {
    TEST_ASSERT_FALSE(seuilValide(false, "above", NAN, 0.5f));
    TEST_ASSERT_FALSE(seuilValide(false, "above", 25.0f, INFINITY));
}

// --- Conversions

void test_milieu_de_plage_donne_25_degres() {
    TEST_ASSERT_FLOAT_WITHIN(0.1f, 25.0f, convertirTemperature(2048));
}

void test_temperature_monte_avec_la_lecture() {
    TEST_ASSERT_TRUE(convertirTemperature(2500) > convertirTemperature(2048));
    TEST_ASSERT_TRUE(convertirTemperature(1500) < convertirTemperature(2048));
}

void test_lectures_extremes_sont_bornees() {
    TEST_ASSERT_EQUAL_FLOAT(convertirTemperature(1), convertirTemperature(0));
    TEST_ASSERT_EQUAL_FLOAT(convertirTemperature(4094), convertirTemperature(4095));
}

void test_lectures_extremes_sont_invalides() {
    TEST_ASSERT_FALSE(lectureTempValide(0));
    TEST_ASSERT_FALSE(lectureTempValide(4095));
    TEST_ASSERT_TRUE(lectureTempValide(1));
    TEST_ASSERT_TRUE(lectureTempValide(4094));
}

void test_lumiere_va_de_0_a_100() {
    TEST_ASSERT_EQUAL_INT(0, convertirLumiere(0));
    TEST_ASSERT_EQUAL_INT(50, convertirLumiere(2048));
    TEST_ASSERT_EQUAL_INT(100, convertirLumiere(4095));
}

// --- Vibration

void test_vibration_recente_pendant_2_secondes() {
    TEST_ASSERT_TRUE(vibrationRecente(1, 10000, 11999));
    TEST_ASSERT_FALSE(vibrationRecente(1, 10000, 12000));
}

void test_aucune_vibration_au_demarrage() {
    TEST_ASSERT_FALSE(vibrationRecente(0, 0, 500));
}

void test_vibration_quand_millis_repasse_a_zero() {
    TEST_ASSERT_TRUE(vibrationRecente(1, 4294967000u, 500));
}

// --- JSON

void test_json_capteur_valide() {
    JsonDocument doc;
    remplirCapteur(doc.to<JsonObject>(), "temp0", "temperature", "celsius", 22.46f, true);

    TEST_ASSERT_EQUAL_STRING("temp0", doc["id"]);
    TEST_ASSERT_EQUAL_STRING("temperature", doc["type"]);
    TEST_ASSERT_EQUAL_STRING("celsius", doc["unit"]);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 22.5f, doc["value"].as<float>());
    TEST_ASSERT_TRUE(doc["valid"].as<bool>());
}

void test_json_capteur_en_panne_a_une_valeur_null() {
    JsonDocument doc;
    remplirCapteur(doc.to<JsonObject>(), "temp0", "temperature", "celsius", -90.0f, false);

    TEST_ASSERT_TRUE(doc["value"].isNull());
    TEST_ASSERT_TRUE(doc["valid"].is<bool>());
    TEST_ASSERT_FALSE(doc["valid"].as<bool>());
}

void test_json_vibration() {
    JsonDocument doc;
    remplirVibration(doc.to<JsonObject>(), 7, true);

    TEST_ASSERT_EQUAL_STRING("vib0", doc["id"]);
    TEST_ASSERT_TRUE(doc["value"].as<bool>());
    TEST_ASSERT_EQUAL_UINT32(7, doc["count"].as<uint32_t>());
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_above_allume_au_dessus_du_seuil);
    RUN_TEST(test_above_eteint_sous_la_marge);
    RUN_TEST(test_above_garde_son_etat_dans_la_marge);
    RUN_TEST(test_above_valeur_egale_au_seuil_ne_change_rien);
    RUN_TEST(test_below_allume_en_dessous_du_seuil);
    RUN_TEST(test_below_eteint_au_dessus_de_la_marge);
    RUN_TEST(test_below_garde_son_etat_dans_la_marge);
    RUN_TEST(test_seuil_correct_est_accepte);
    RUN_TEST(test_direction_inconnue_est_refusee);
    RUN_TEST(test_marge_nulle_ou_negative_est_refusee);
    RUN_TEST(test_plage_depend_du_capteur);
    RUN_TEST(test_limite_extinction_hors_plage_est_refusee);
    RUN_TEST(test_valeur_non_finie_est_refusee);
    RUN_TEST(test_milieu_de_plage_donne_25_degres);
    RUN_TEST(test_temperature_monte_avec_la_lecture);
    RUN_TEST(test_lectures_extremes_sont_bornees);
    RUN_TEST(test_lectures_extremes_sont_invalides);
    RUN_TEST(test_lumiere_va_de_0_a_100);
    RUN_TEST(test_vibration_recente_pendant_2_secondes);
    RUN_TEST(test_aucune_vibration_au_demarrage);
    RUN_TEST(test_vibration_quand_millis_repasse_a_zero);
    RUN_TEST(test_json_capteur_valide);
    RUN_TEST(test_json_capteur_en_panne_a_une_valeur_null);
    RUN_TEST(test_json_vibration);
    return UNITY_END();
}