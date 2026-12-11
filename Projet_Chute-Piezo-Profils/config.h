#pragma once
#include <Arduino.h>

// ===== Matériel (MPU6050 en I2C) =====
constexpr int     SDA_PIN  = 6;
constexpr int     SCL_PIN  = 7;
constexpr uint8_t MPU_ADDR = 0x68;

// ===== Piézos (ADC continu / DMA) et buzzer =====
// Pins ADC de l'ESP32-C6 : GPIO0 à GPIO6 (le 6 est déjà pris par SDA)
// Montage de chaque piézo : résistance 1 MΩ en parallèle + diode de protection.

constexpr uint8_t NB_PIEZOS   = 1;   // 1 = seulement le gauche (GPIO0) ; 2 = gauche + droit

constexpr uint8_t PIEZO_G_PIN = 0;
constexpr uint8_t PIEZO_D_PIN = 1;
constexpr uint8_t BUZZER_PIN  = 19;
#define BUZZER_PASSIVE            // commente cette ligne si ton buzzer est actif
constexpr uint16_t BUZZER_FREQ = 2700;   // Hz, (non utilisé : les fréquences sont dans alert_module.cpp)

// Seuils piézo en unités ADC (0..4095, écart par rapport au repos) : À CALIBRER
constexpr uint16_t MARGE_IMPACT = 300;   // choc d'une chute
constexpr uint16_t MARGE_TAP    = 60;   // tape volontaire sur le boîtier (plus faible)

// Visualisation du piézo (pour calibrer les seuils)
//   0 = rien
//   1 = texte : une ligne par pulse détecté (pic, durée), "IMPACT" ou "tape"
//   2 = tracé : courbe pour l'Arduino Serial Plotter (désactive les autres affichages dans le .ino)
#define PIEZO_MODE 1

// ===== Logique chute / acquittement =====
constexpr uint32_t FENETRE_IMPACT_MS = 1500;   // attente d'un impact après la détection IA
constexpr uint32_t LOOKBACK_MS       = 3000;   // regard en arrière (fenêtre IA 2,56 s + hop 0,5 s)
constexpr uint32_t TAP_LOCKOUT_MS    = 500;    // on ignore les rebonds juste après l'impact
constexpr uint32_t TAP_GAP_MIN_MS    = 150;    // écart mini entre les 2 tapes
constexpr uint32_t TAP_GAP_MAX_MS    = 700;    // écart maxi entre les 2 tapes
constexpr uint32_t TAP_REFRACTORY_MS = 100;    // le piézo "sonne" : on ignore ce délai après une tape
constexpr uint32_t TAP_QUIET_BEFORE_MS = 400;  // calme exigé AVANT la 1re tape (tape isolée)
constexpr uint32_t TAP_QUIET_AFTER_MS  = 350;  // calme exigé APRÈS la 2e tape (pas de 3e pulse)
constexpr uint32_t DELAI_REPONSE_MS  = 15000;  // temps pour faire le double tape avant l'alerte
constexpr uint32_t ALARME_MAX_MS     = 120000; // durée max du buzzer après alerte envoyée

// ===== Signal (doit correspondre à l'entraînement du modèle) =====
constexpr int   FS_HZ          = 50;     // 50 échantillons par seconde
constexpr int   WINDOW         = 128;    // 128 échantillons = 2,56 s
constexpr int   N_CH           = 6;      // ax, ay, az [g], gx, gy, gz [deg/s] / 250
constexpr int   HOP            = 25;     // une inférence tous les 25 échantillons (0,5 s)
constexpr float GYRO_DIV       = 250.0f;
constexpr float FALL_THRESHOLD = 0.5f;    // seuil de détection d'une chute / perte d'équilibre

// ===== User profiles (modular, see profile_module.cpp) =====
// threshold = FALL_THRESHOLD + age offset + sum of condition offsets
// A negative offset = more sensitive. A positive offset = fewer false alarms.
// false = the threshold is always FALL_THRESHOLD (current behaviour).
constexpr bool  PROFILES_ENABLED = false;
constexpr float THRESHOLD_MIN    = 0.20f;   // limits of the final threshold
constexpr float THRESHOLD_MAX    = 0.90f;

// Age rules: the first rule that contains the age is used. Offsets to define after tests.
struct AgeRule { int minAge; int maxAge; float offset; };
constexpr AgeRule AGE_RULES[] = {
  {  0,  29, 0.00f },
  { 30,  49, 0.00f },
  { 50, 120, 0.00f },
};
constexpr int NB_AGE_RULES = sizeof(AGE_RULES) / sizeof(AGE_RULES[0]);

// Condition rules: names received in COND=... (lowercase). All offsets are added.
struct ConditionRule { const char* name; float offset; };
constexpr ConditionRule CONDITION_RULES[] = {
  { "hypotension", 0.00f },
  { "diabetes",    0.00f },
  { "epilepsy",    0.00f },
  { "cardiac",     0.00f },
  { "vertigo",     0.00f },
};
constexpr int NB_CONDITION_RULES = sizeof(CONDITION_RULES) / sizeof(CONDITION_RULES[0]);

// Délai minimal entre deux alertes de chute (non utilisé dans ces fichiers ; à retirer si le .ino ne s'en sert pas)
constexpr uint32_t ALERT_COOLDOWN_MS = 5000;

// ===== Bluetooth (mêmes valeurs que Config.java côté PC) =====
constexpr const char* DEVICE_NAME  = "ESP32C6-Demo";
constexpr const char* SERVICE_UUID = "4fafc201-1fb5-459e-8fcc-c5c9c331914b";
constexpr const char* CHAR_UUID    = "beb5483e-36e1-4688-b7f5-ea07361b26a8";
constexpr const char* TX_CHAR_UUID = "6e400003-b5a3-f393-e0a9-e50e24dcca9e";  // ESP32 -> PC (notification)

// Pause après un événement terminé : la fenêtre IA contient encore la chute, on évite un 2e événement
constexpr uint32_t FALL_COOLDOWN_MS = 2500;
