#pragma once
#include <Arduino.h>

// Issue d'un événement
enum FallKind : uint8_t {
  KIND_BALANCE    = 0,   // perte d'équilibre : l'IA a réagi mais pas d'impact
  KIND_FALL_OK    = 1,   // chute confirmée, la personne a répondu (double tape)
  KIND_FALL_ALERT = 2    // chute confirmée, aucune réponse -> alerte
};

struct FallEvent {
  uint16_t id;
  float    p;       // probabilité de chute
  uint32_t ms;      // millis() au moment de l'événement
  FallKind kind;
  bool     acked;   // true quand le PC a confirmé la réception
  bool     sent;    // true si déjà envoyé pendant la connexion en cours
};

void falllog_add(float p, uint32_t nowMs, FallKind kind);   // enregistre un événement
bool falllog_next_to_send(FallEvent &out);          // prochain événement à envoyer (le marque "envoyé")
void falllog_ack(uint16_t id);                      // le PC a bien reçu cet événement
void falllog_new_session();                         // nouvelle connexion : renvoie ce qui n'est pas confirmé
int  falllog_pending();                             // nombre d'événements pas encore confirmés
