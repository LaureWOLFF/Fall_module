#pragma once
#include <Arduino.h>
#include "fall_module.h"

void alert_init();                                // configure le buzzer
void alert_on_inference(const FallResult &r);     // à appeler après chaque inférence IA
void alert_update();                              // à appeler à chaque tour de loop()
