#pragma once
#include <Arduino.h>

// ===== Matériel (MPU6050 en I2C) =====
constexpr int     SDA_PIN  = 6;
constexpr int     SCL_PIN  = 7;
constexpr uint8_t MPU_ADDR = 0x68;

// ===== Piézos (ADC continu / DMA) et buzzer =====
// Pins ADC de l'ESP32-C6 : GPIO0 à GPIO6 (le 6 est déjà pris par SDA)

constexpr uint8_t NB_PIEZOS   = 1;   // 1 = seulement le gauche (GPIO0) ; 2 = gauche + droit

constexpr uint8_t PIEZO_G_PIN = 0;
constexpr uint8_t PIEZO_D_PIN = 1;
constexpr uint8_t BUZZER_PIN  = 19;
#define BUZZER_PASSIVE            // décommente si ton buzzer est passif
constexpr uint16_t BUZZER_FREQ = 2700;   // Hz, utilisé seulement en mode passif

// Seuils piézo en unités ADC (0..4095, écart par rapport au repos) : À CALIBRER
constexpr uint16_t SEUIL_IMPACT = 800;   // choc d'une chute
constexpr uint16_t SEUIL_TAP    = 250;   // tape volontaire sur le boîtier (plus faible)
#define PIEZO_DEBUG 0                    // 1 = affiche l'amplitude sur le port série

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
constexpr float FALL_THRESHOLD = 0.5f;    // seuil de dectedtion d'une chute/perte d'equilidre

// Délai minimal entre deux alertes de chute (évite les alertes en rafale)
constexpr uint32_t ALERT_COOLDOWN_MS = 5000;

// ===== Bluetooth (mêmes valeurs que Config.java côté PC) =====
constexpr const char* DEVICE_NAME  = "ESP32C6-Demo";
constexpr const char* SERVICE_UUID = "4fafc201-1fb5-459e-8fcc-c5c9c331914b";
constexpr const char* CHAR_UUID    = "beb5483e-36e1-4688-b7f5-ea07361b26a8";
constexpr const char* TX_CHAR_UUID = "6e400003-b5a3-f393-e0a9-e50e24dcca9e";  // ESP32 -> PC (notification)
constexpr uint32_t FALL_COOLDOWN_MS = 10000;   // pause après un événement terminé (la fenêtre IA contient encore la chute)
