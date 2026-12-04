#pragma once
#include <Arduino.h>

// Démarre l'ADC continu (DMA) sur les 2 piézos et la tâche qui le lit (~500 Hz).
// Garde ~4 s d'historique de l'amplitude et la date des dernières "tapes".
void piezo_init();
uint16_t piezo_seuil_impact();

// Plus grand pic (écart au repos, unités ADC) depuis la date t0 (millis()).
// Si tPeak n'est pas nul, y met la date de ce pic.
uint16_t piezo_peak_since(uint32_t t0, uint32_t *tPeak = nullptr);

// true si deux tapes séparées de TAP_GAP_MIN_MS..TAP_GAP_MAX_MS ont eu lieu depuis t0.
bool piezo_double_tap_since(uint32_t t0);
