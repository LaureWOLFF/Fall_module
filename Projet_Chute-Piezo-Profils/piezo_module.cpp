#include "piezo_module.h"
#include "config.h"
#include <math.h>

#ifndef PIEZO_MODE
#define PIEZO_MODE 0
#endif

// Historique de l'amplitude (~4 s à 500 Hz), rangé dans l'ordre chronologique
static const int RING = 2048;
static uint32_t ringT[RING];
static uint16_t ringA[RING];
static int ringPos = 0;               // prochaine case à écrire
// Seuil d'impact calibré dynamiquement (accessible par alert_module.cpp)
static volatile uint16_t g_seuilImpact = 600;

// Dates des dernières tapes (pulses au-dessus de SEUIL_TAP)
static const int NPULSES = 8;
static uint32_t pulseT[NPULSES];
static int pulsePos = 0;

static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;

static uint8_t adcPins[] = {PIEZO_G_PIN, PIEZO_D_PIN};
static void ARDUINO_ISR_ATTR onAdcDone() {}   // la lecture se fait dans la tâche

// ===== Tâche : lit les blocs fournis par le DMA, indépendante de l'inférence IA =====
static void piezoTask(void*) {
  adc_continuous_result_t *res = nullptr;
  float offG = 0, offD = 0;
  int nCal = 0;
  const int CAL_N = 500;               // ~1 s de calibration du repos au démarrage
  bool above = false;
  uint32_t lastPulse = 0;
  uint16_t pulsePeak = 0;
  uint32_t pulseStart = 0;

  float minG = 1e9f, maxG = -1e9f;
  float minD = 1e9f, maxD = -1e9f;
  uint16_t seuilTap = 200;             // valeurs par défaut avant fin de calibration
  uint16_t seuilImpact = 600;

  for (;;) {
    if (!analogContinuousRead(&res, 20)) continue;

    float g = 0, d = 0;
    for (int i = 0; i < NB_PIEZOS; i++) {
      if (res[i].pin == PIEZO_G_PIN) g = res[i].avg_read_raw;
      else if (res[i].pin == PIEZO_D_PIN) d = res[i].avg_read_raw;
    }

    if (nCal < CAL_N) {
      offG += g; offD += d;
      if (g < minG) minG = g;
      if (g > maxG) maxG = g;
      if (NB_PIEZOS == 2) {
        if (d < minD) minD = d;
        if (d > maxD) maxD = d;
      }

      if (++nCal == CAL_N) {
        offG /= CAL_N;
        offD /= CAL_N;

        // Demi-amplitude crête-à-crête du bruit de repos autour de la moyenne
        float noiseG = fmaxf(maxG - offG, offG - minG);
        float noiseD = (NB_PIEZOS == 2) ? fmaxf(maxD - offD, offD - minD) : 0.0f;
        uint16_t noiseMax = (uint16_t)ceilf(fmaxf(noiseG, noiseD));

        seuilTap    = noiseMax + MARGE_TAP;
        seuilImpact = noiseMax + MARGE_IMPACT;
        g_seuilImpact = seuilImpact;

        Serial.printf("Piezo : reposG=%d, bruitMax=%u -> seuilTap=%u, seuilImpact=%u\n",
                      (int)offG, (unsigned)noiseMax,
                      (unsigned)seuilTap, (unsigned)seuilImpact);

        if ((maxG - minG) > 150)
          Serial.println("ATTENTION : piezo tres bruyant au repos (absent, flottant ou mal branche ?)");
      }
      continue;
    }

    float ag = fabsf(g - offG), ad = fabsf(d - offD);
    uint16_t amp = (uint16_t)fmaxf(ag, ad);

    // Suivi lent de la dérive du repos
    if (ag < 40) offG += (g - offG) * 0.001f;
    if (ad < 40) offD += (d - offD) * 0.001f;

    uint32_t now = millis();
    portENTER_CRITICAL(&mux);
    ringT[ringPos] = now;
    ringA[ringPos] = amp;
    ringPos = (ringPos + 1) % RING;
    portEXIT_CRITICAL(&mux);

    // Détection avec les seuils calibrés automatiquement
    if (!above && amp > seuilTap && (now - lastPulse) > TAP_REFRACTORY_MS) {
      above = true;
      lastPulse = now;
      pulsePeak = amp;
      pulseStart = now;
      portENTER_CRITICAL(&mux);
      pulseT[pulsePos] = now;
      pulsePos = (pulsePos + 1) % NPULSES;
      portEXIT_CRITICAL(&mux);
    } else if (above && amp < seuilTap / 2) {
      above = false;
#if PIEZO_MODE == 1
      Serial.printf("PIEZO %s : pic=%u, duree=%u ms\n",
                    pulsePeak > seuilImpact ? "IMPACT" : "tape",
                    (unsigned)pulsePeak, (unsigned)(now - pulseStart));
#endif
    }
    if (above && amp > pulsePeak) pulsePeak = amp;

#if PIEZO_MODE == 2
    static float pkG = 0, pkD = 0;
    static int nPlot = 0;
    pkG = fmaxf(pkG, ag);
    pkD = fmaxf(pkD, ad);
    if (++nPlot >= 5) {
      Serial.printf("G:%d,D:%d,TAP:%u,IMPACT:%u\n", (int)pkG, (int)pkD,
                    (unsigned)seuilTap, (unsigned)seuilImpact);
      pkG = pkD = 0;
      nPlot = 0;
    }
#endif
  }
}


void piezo_init() {
  analogContinuousSetWidth(12);
  analogContinuousSetAtten(ADC_11db);
  // NB_PIEZOS pins, 20 conversions moyennées par pin, 10 kHz par pin -> un bloc toutes les ~2 ms
  analogContinuous(adcPins, NB_PIEZOS, 20, 10000 * NB_PIEZOS, &onAdcDone);
  analogContinuousStart();
  xTaskCreate(piezoTask, "piezo", 4096, NULL, 6, NULL);
  Serial.println("Piezos : calibration du repos (1 s), ne pas bouger...");
}

// Plus grand pic depuis t0. On remonte du plus récent vers le plus ancien et on
// s'arrête dès qu'on dépasse t0 : la section critique reste courte.
uint16_t piezo_peak_since(uint32_t t0, uint32_t *tPeak) {
  uint16_t m = 0;
  uint32_t tm = 0;
  portENTER_CRITICAL(&mux);
  int i = ringPos;
  for (int n = 0; n < RING; n++) {
    i = (i - 1 + RING) % RING;
    if (ringT[i] == 0 || (int32_t)(ringT[i] - t0) < 0) break;   // case vide ou trop ancienne
    if (ringA[i] > m) { m = ringA[i]; tm = ringT[i]; }
  }
  portEXIT_CRITICAL(&mux);
  if (tPeak) *tPeak = tm;
  return m;
}

uint16_t piezo_seuil_impact() {
  return g_seuilImpact;
}

// Double tape : deux tapes séparées de TAP_GAP_MIN_MS à TAP_GAP_MAX_MS, depuis t0,
// isolées (calme avant la 1re, calme après la 2e) : une secousse à 3-4 pulses ne compte pas.
bool piezo_double_tap_since(uint32_t t0) {
  uint32_t p[NPULSES];
  portENTER_CRITICAL(&mux);
  memcpy(p, pulseT, sizeof(p));
  portEXIT_CRITICAL(&mux);
  uint32_t now = millis();

  for (int i = 0; i < NPULSES; i++) {
    if (p[i] == 0 || (int32_t)(p[i] - t0) < 0) continue;
    for (int j = 0; j < NPULSES; j++) {
      if (p[j] == 0 || (int32_t)(p[j] - p[i]) <= 0) continue;   // j doit être après i
      uint32_t gap = p[j] - p[i];
      if (gap < TAP_GAP_MIN_MS || gap > TAP_GAP_MAX_MS) continue;
      if ((int32_t)(now - p[j]) < (int32_t)TAP_QUIET_AFTER_MS) continue;   // on attend la fin du calme

      // Il ne doit y avoir QUE ces deux pulses entre (1re - calme avant) et (2e + calme après)
      uint32_t lo = p[i] - TAP_QUIET_BEFORE_MS;
      uint32_t hi = p[j] + TAP_QUIET_AFTER_MS;
      int n = 0;
      for (int k = 0; k < NPULSES; k++) {
        if (p[k] == 0) continue;
        if ((int32_t)(p[k] - lo) >= 0 && (int32_t)(hi - p[k]) >= 0) n++;
      }
      if (n == 2) return true;
    }
  }
  return false;
}
