#include "alert_module.h"
#include "config.h"
#include "piezo_module.h"
#include "fall_event.h"

// ======================================================================
//  SONS : {fréquence Hz, durée ms, volume}. fréquence 0 = silence.
//  Volume = rapport cyclique 0..128 (128 = maximum, très fort ; 10-20 = doux).
//  Pour modifier un son, change simplement les notes ci-dessous.
// ======================================================================
struct Note { uint16_t f; uint16_t ms; uint8_t vol; };

// Perte d'équilibre : deux notes très douces qui DESCENDENT, une seule fois
static const Note SND_BALANCE[] = { {1100, 150, 8}, {0, 50, 0}, {900, 250, 8} };

// Chute confirmée : trois notes qui MONTENT, répétées avec une longue pause
static const Note SND_FALL[]    = { {900, 180, 14}, {0, 60, 0}, {1100, 180, 14}, {0, 60, 0},
                                    {1300, 300, 14}, {0, 900, 0} };

// Alerte (aucune réponse) : sirène qui alterne deux tons, avec une petite respiration
static const Note SND_ALERT[]   = { {900, 250, 40}, {1300, 250, 40}, {0, 150, 0} };

// Acquittement (double tape reconnu) : deux notes rapides et douces qui montent
static const Note SND_ACK[]     = { {1000, 90, 8}, {0, 30, 0}, {1400, 180, 8} };

// ======================================================================
enum State { NORMAL, CHUTE_EN_COURS, CHUTE_CONFIRMEE, ALERTE_ENVOYEE };
static State    state = NORMAL;
static float    pFall = 0;
static uint32_t tStart = 0;          // détection IA
static uint32_t tImpact = 0;         // moment où l'impact est confirmé
static uint32_t tTapFrom = 0;        // on n'accepte que les tapes après cette date
static uint32_t tCooldown = 0;       // pas de nouvel événement avant cette date (FALL_COOLDOWN_MS)
static bool     armed = true;        // ré-armé quand l'IA repasse sous le seuil (déclenchement sur front montant)

static bool before(uint32_t t) { return (int32_t)(millis() - t) < 0; }   // millis() < t (sans souci de débordement)

// ===== Séquenceur de sons : tourne dans SA PROPRE tâche =====
// (l'inférence IA et l'envoi BLE bloquent loop() ; la mélodie ne doit pas en souffrir)
static portMUX_TYPE sMux = portMUX_INITIALIZER_UNLOCKED;
static const Note *seq = nullptr;
static uint8_t  seqLen = 0, seqIdx = 0;
static bool     seqLoop = false;
static uint32_t seqNext = 0;
static bool     toneOn = false;      // utilisé uniquement par la tâche son

static void setTone(uint16_t f, uint8_t vol) {
#ifdef BUZZER_PASSIVE
  if (f && vol) {
    ledcChangeFrequency(BUZZER_PIN, f, 8);
    ledcWrite(BUZZER_PIN, vol);                 // petit rapport cyclique = volume faible
  } else {
    ledcWrite(BUZZER_PIN, 0);
  }
#else
  digitalWrite(BUZZER_PIN, (f && vol) ? HIGH : LOW);   // buzzer actif : seul le rythme compte
#endif
}

static void stopSound() {
  portENTER_CRITICAL(&sMux);
  seq = nullptr;                                // la tâche coupera le buzzer
  portEXIT_CRITICAL(&sMux);
}

static void playSound(const Note *s, uint8_t n, bool loop) {
  portENTER_CRITICAL(&sMux);
  seq = s; seqLen = n; seqIdx = 0; seqLoop = loop;
  seqNext = millis();                           // la première note part tout de suite
  portEXIT_CRITICAL(&sMux);
}
#define PLAY(arr, loop) playSound(arr, sizeof(arr) / sizeof(arr[0]), loop)

static void soundUpdate() {
  bool change = false;
  Note n = {0, 0, 0};

  portENTER_CRITICAL(&sMux);
  if (seq && !before(seqNext)) {
    if (seqIdx >= seqLen) {
      if (seqLoop) seqIdx = 0; else seq = nullptr;      // son unique terminé
    }
    if (seq) {
      n = seq[seqIdx++];
      seqNext = millis() + n.ms;
      change = true;
    }
  }
  bool needSilence = (!seq && toneOn);
  portEXIT_CRITICAL(&sMux);

  if (change) { setTone(n.f, n.vol); toneOn = (n.f && n.vol); }
  else if (needSilence) { setTone(0, 0); toneOn = false; }
}

static void soundTask(void*) {
  for (;;) {
    soundUpdate();
    vTaskDelay(pdMS_TO_TICKS(5));
  }
}

void alert_init() {
#ifdef BUZZER_PASSIVE
  ledcAttach(BUZZER_PIN, 1000, 8);              // PWM 8 bits sur la broche du buzzer
#else
  pinMode(BUZZER_PIN, OUTPUT);
#endif
  setTone(0, 0);
  xTaskCreate(soundTask, "sound", 3072, NULL, 3, NULL);
}

// ===== Transitions =====
static void finish(FallKind kind, const char *msg) {
  falllog_add(pFall, millis(), kind);
  Serial.printf("%s (%d en attente d'envoi)\n", msg, falllog_pending());
  if (kind == KIND_BALANCE) PLAY(SND_BALANCE, false);
  else                      PLAY(SND_ACK, false);
  tCooldown = millis() + FALL_COOLDOWN_MS;      // la fenêtre IA contient encore cette chute
  state = NORMAL;
}

static void enterConfirmed(uint32_t tPeak) {
  uint32_t now = millis();
  tImpact = now;
  uint32_t from = tPeak + TAP_LOCKOUT_MS;       // on ignore les rebonds de l'impact
  tTapFrom = ((int32_t)(from - now) > 0) ? from : now;
  state = CHUTE_CONFIRMEE;
  PLAY(SND_FALL, true);
  Serial.println("Impact confirme : double tape pour dire que ca va");
}

// ===== Appelé après chaque inférence =====
void alert_on_inference(const FallResult &r) {
  if (!r.fall) { armed = true; return; }       // l'IA est repassée sous le seuil : prête pour une nouvelle chute
  if (before(tCooldown)) { armed = false; return; }   // pause après événement : il faudra un nouveau front montant
  if (state != NORMAL || !armed) return;       // événement en cours, ou même chute encore dans la fenêtre de l'IA
  armed = false;

  pFall = r.p;
  tStart = millis();
  Serial.println("IA : chute probable");

  // L'impact a peut-être déjà eu lieu pendant la fenêtre de l'IA : on regarde en arrière
  // (protégé : juste après le démarrage, tStart < LOOKBACK_MS ferait déborder la soustraction)
  uint32_t t0 = (tStart > LOOKBACK_MS) ? (tStart - LOOKBACK_MS) : 0;
  uint32_t tPeak = 0;
  if (piezo_peak_since(t0, &tPeak) > piezo_seuil_impact()) {
    enterConfirmed(tPeak);
  } else {
    state = CHUTE_EN_COURS;                     // sinon on attend un impact (en silence)
  }
}

// ===== Appelé à chaque tour de loop() =====
void alert_update() {
  uint32_t now = millis();

  switch (state) {
    case NORMAL:
      break;

    case CHUTE_EN_COURS: {
      uint32_t tPeak = 0;
      if (piezo_peak_since(tStart, &tPeak) > piezo_seuil_impact()) {
        enterConfirmed(tPeak);
      } else if (now - tStart > FENETRE_IMPACT_MS) {
        finish(KIND_BALANCE, "Perte d'equilibre (pas d'impact)");
      }
      break;
    }

    case CHUTE_CONFIRMEE:
      if (piezo_double_tap_since(tTapFrom)) {
        finish(KIND_FALL_OK, "Chute, personne consciente (double tape)");
      } else if (now - tImpact > DELAI_REPONSE_MS) {
        falllog_add(pFall, now, KIND_FALL_ALERT);
        Serial.printf("ALERTE : chute sans reponse, la personne est peut-etre inconsciente (%d en attente d'envoi)\n", falllog_pending());   // une seule fois
        state = ALERTE_ENVOYEE;
        PLAY(SND_ALERT, true);                  // la sirène remplace l'alarme de chute
      }
      break;

    case ALERTE_ENVOYEE:
      if (piezo_double_tap_since(tTapFrom)) {
        finish(KIND_FALL_OK, "Reponse tardive : personne consciente / prise en charge");
      } else if (now - tImpact > ALARME_MAX_MS) {
        stopSound();
        tCooldown = now + FALL_COOLDOWN_MS;
        state = NORMAL;
      }
      break;
  }
}
