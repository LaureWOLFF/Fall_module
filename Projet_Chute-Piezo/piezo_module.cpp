#include "piezo_module.h"
#include "config.h"
#include <math.h>

// Historique de l'amplitude (~4 s à 500 Hz)
static const int RING = 2048;
static uint32_t ringT[RING];
static uint16_t ringA[RING];
static int ringPos = 0;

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

  for (;;) {
    if (!analogContinuousRead(&res, 20)) continue;   // attend un bloc (timeout 20 ms)

    float g = 0, d = 0;
    for (int i = 0; i < NB_PIEZOS; i++) {            // on retrouve chaque capteur par sa pin
      if (res[i].pin == PIEZO_G_PIN) g = res[i].avg_read_raw;
      else if (res[i].pin == PIEZO_D_PIN) d = res[i].avg_read_raw;
    }

    if (nCal < CAL_N) {                              // calibration : capteurs immobiles
      offG += g; offD += d;
      if (++nCal == CAL_N) { offG /= CAL_N; offD /= CAL_N; }
      continue;
    }

    float ag = fabsf(g - offG), ad = fabsf(d - offD);
    uint16_t amp = (uint16_t)fmaxf(ag, ad);
    if (ag < 40) offG += (g - offG) * 0.01f;         // suivi lent de la dérive du repos
    if (ad < 40) offD += (d - offD) * 0.01f;

    uint32_t now = millis();
    portENTER_CRITICAL(&mux);
    ringT[ringPos] = now;
    ringA[ringPos] = amp;
    ringPos = (ringPos + 1) % RING;
    portEXIT_CRITICAL(&mux);

    // Détection d'une tape : front montant au-dessus de SEUIL_TAP, avec hystérésis + période réfractaire
    if (!above && amp > SEUIL_TAP && (now - lastPulse) > TAP_REFRACTORY_MS) {
      above = true;
      lastPulse = now;
      portENTER_CRITICAL(&mux);
      pulseT[pulsePos] = now;
      pulsePos = (pulsePos + 1) % NPULSES;
      portEXIT_CRITICAL(&mux);
    } else if (above && amp < SEUIL_TAP / 2) {
      above = false;
    }

#if PIEZO_PLOT
    // 100 points/s : on garde le pic des 5 derniers échantillons pour ne pas rater un choc
    static float pkG = 0, pkD = 0;
    static int nPlot = 0;
    pkG = fmaxf(pkG, ag);
    pkD = fmaxf(pkD, ad);
    if (++nPlot >= 5) {
      Serial.printf("G:%d,D:%d,TAP:%u,IMPACT:%u\n", (int)pkG, (int)pkD,
                    (unsigned)SEUIL_TAP, (unsigned)SEUIL_IMPACT);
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

uint16_t piezo_peak_since(uint32_t t0, uint32_t *tPeak) {
  uint16_t m = 0;
  uint32_t tm = 0;
  portENTER_CRITICAL(&mux);
  for (int i = 0; i < RING; i++) {
    if (ringT[i] >= t0 && ringA[i] > m) { m = ringA[i]; tm = ringT[i]; }
  }
  portEXIT_CRITICAL(&mux);
  if (tPeak) *tPeak = tm;
  return m;
}

// Double tape : deux tapes séparées de TAP_GAP_MIN_MS à TAP_GAP_MAX_MS, depuis t0
bool piezo_double_tap_since(uint32_t t0) {
  uint32_t p[NPULSES];
  portENTER_CRITICAL(&mux);
  memcpy(p, pulseT, sizeof(p));
  portEXIT_CRITICAL(&mux);

  for (int i = 0; i < NPULSES; i++) {
    if (p[i] == 0 || (int32_t)(p[i] - t0) < 0) continue;
    for (int j = 0; j < NPULSES; j++) {
      if (p[j] == 0 || (int32_t)(p[j] - t0) < 0) continue;
      if ((int32_t)(p[j] - p[i]) <= 0) continue;     // j après i
      uint32_t gap = p[j] - p[i];
      if (gap >= TAP_GAP_MIN_MS && gap <= TAP_GAP_MAX_MS) return true;
    }
  }
  return false;
}
