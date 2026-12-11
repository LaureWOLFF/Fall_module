#pragma once
#include <Arduino.h>

// User profile received from the PC app, saved in flash (NVS).
//   Current message : NAME=...;AGE=...;MSG=...
//   Future field    : COND=hypotension,diabetes,...  (comma separated)
//
// The AI threshold is computed from the profile:
//   threshold = FALL_THRESHOLD + age offset + sum of condition offsets
// The rules are in config.h (AGE_RULES, CONDITION_RULES).
// While PROFILES_ENABLED is false, the threshold is always FALL_THRESHOLD.

void   profile_init();                          // load the saved profile from flash
bool   profile_handle_line(const String &line); // read NAME/AGE/MSG/COND; true if a field was found
float  profile_threshold();                     // AI threshold for the current profile

int    profile_age();                           // 0 if unknown
String profile_name();
String profile_message();
String profile_conditions();
