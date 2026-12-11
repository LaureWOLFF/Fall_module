#include "config.h"
#include "fall_module.h"
#include "fall_event.h"
#include "ble_module.h"
#include "piezo_module.h"
#include "alert_module.h"
#include "profile_module.h"

static const char* kindName(FallKind k) {
  switch (k) {
    case KIND_BALANCE:    return "BALANCE";
    case KIND_FALL_OK:    return "FALL_OK";
    default:              return "FALL_ALERT";
  }
}

// Envoie un événement enregistré au PC, seulement s'il est connecté et prêt.
static void sendPendingFall() {
  if (!ble_ready()) return;

  FallEvent e;
  if (!falllog_next_to_send(e)) return;     // rien à envoyer

  char msg[96];
  snprintf(msg, sizeof(msg), "EVT=%s;ID=%u;P=%.3f;AGO=%lu",
           kindName(e.kind), (unsigned)e.id, e.p, (unsigned long)((millis() - e.ms) / 1000));
  ble_send_line(msg);
}

void setup() {
  Serial.begin(115200);
  delay(1000);
  profile_init();               // load the saved profile (AI threshold)
  piezo_init();  
  ble_init();
  alert_init();
  fall_init();
}

void loop() {
  sendPendingFall();            // ne fait rien s'il n'y a rien à envoyer
  alert_update();               // buzzer + machine à états (impact piézo, double tape)

  FallResult r;
  if (!fall_update(r)) {
    delay(5);
    return;
  }
  
  Serial.printf("p=%.3f  acc=[%+.2f %+.2f %+.2f] g  gyr=[%+7.1f %+7.1f %+7.1f] deg/s  inference=%lu us%s\n",
                r.p, r.acc[0], r.acc[1], r.acc[2], r.gyr[0], r.gyr[1], r.gyr[2],
                (unsigned long)r.us, r.fall ? "  <-- LOSS BALANCE DETECTED" : "");
                
  alert_on_inference(r);        // l'IA déclenche, le piézo confirme
}
