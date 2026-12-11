#include "profile_module.h"
#include "config.h"
#include <Preferences.h>

static Preferences prefs;

static String userName = "";
static int    userAge = 0;                       // 0 = unknown
static String userMessage = "";
static String userConditions = "";               // e.g. "hypotension,diabetes"
static volatile float threshold = FALL_THRESHOLD;

// ===== Rules =====

// Offset of the first age rule that contains the age
static float ageOffset(int age) {
  if (age <= 0) {
    return 0.0f;
  }
  for (int i = 0; i < NB_AGE_RULES; i++) {
    if (age >= AGE_RULES[i].minAge && age <= AGE_RULES[i].maxAge) {
      return AGE_RULES[i].offset;
    }
  }
  return 0.0f;
}

// True if the name is in the comma separated list
static bool hasCondition(const String &list, const char *name) {
  int start = 0;
  while (start < (int)list.length()) {
    int end = list.indexOf(',', start);
    if (end < 0) {
      end = list.length();
    }
    String item = list.substring(start, end);
    item.trim();
    if (item == name) {
      return true;
    }
    start = end + 1;
  }
  return false;
}

// Sum of the offsets of all the conditions of the user
static float conditionsOffset(const String &list) {
  float sum = 0.0f;
  for (int i = 0; i < NB_CONDITION_RULES; i++) {
    if (hasCondition(list, CONDITION_RULES[i].name)) {
      sum += CONDITION_RULES[i].offset;
    }
  }
  return sum;
}

static void updateThreshold() {
  if (!PROFILES_ENABLED) {
    threshold = FALL_THRESHOLD;                  // current behaviour
    Serial.printf(">>> Profiles disabled -> AI threshold=%.2f\n", threshold);
    return;
  }

  float t = FALL_THRESHOLD;
  t += ageOffset(userAge);
  t += conditionsOffset(userConditions);

  if (t < THRESHOLD_MIN) {
    t = THRESHOLD_MIN;
  }
  if (t > THRESHOLD_MAX) {
    t = THRESHOLD_MAX;
  }
  threshold = t;
  Serial.printf(">>> Profile: age=%d cond='%s' -> AI threshold=%.2f\n",
                userAge, userConditions.c_str(), threshold);
}

// ===== API =====

void profile_init() {
  prefs.begin("profile", true);                  // read-only
  userName = prefs.getString("name", "");
  userAge = prefs.getInt("age", 0);
  userMessage = prefs.getString("msg", "");
  userConditions = prefs.getString("cond", "");
  prefs.end();

  Serial.printf(">>> Saved profile: name='%s' age=%d msg='%s' cond='%s'\n",
                userName.c_str(), userAge, userMessage.c_str(), userConditions.c_str());
  updateThreshold();
}

bool profile_handle_line(const String &line) {
  bool found = false;

  prefs.begin("profile", false);                 // read-write

  // Split "KEY=value;KEY=value;..."
  int start = 0;
  while (start < (int)line.length()) {
    int end = line.indexOf(';', start);
    if (end < 0) {
      end = line.length();
    }
    String field = line.substring(start, end);
    int eq = field.indexOf('=');
    if (eq > 0) {
      String key = field.substring(0, eq);
      String value = field.substring(eq + 1);
      value.trim();

      if (key == "NAME") {
        userName = value;
        prefs.putString("name", userName);
        found = true;
      } else if (key == "AGE") {
        int age = value.toInt();                 // 0 if not a number
        if (age < 0 || age > 120) {
          age = 0;                               // invalid age = unknown
        }
        userAge = age;
        prefs.putInt("age", userAge);
        found = true;
      } else if (key == "MSG") {
        userMessage = value;
        prefs.putString("msg", userMessage);
        found = true;
      } else if (key == "COND") {
        value.toLowerCase();
        userConditions = value;
        prefs.putString("cond", userConditions);
        found = true;
      }
    }
    start = end + 1;
  }

  prefs.end();

  if (found) {
    updateThreshold();
  }
  return found;
}

float  profile_threshold()  { return threshold; }
int    profile_age()        { return userAge; }
String profile_name()       { return userName; }
String profile_message()    { return userMessage; }
String profile_conditions() { return userConditions; }
