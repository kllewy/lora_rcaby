#pragma once
#include "Arduino.h"
struct Preferences { void begin(const char*, bool) {} String getString(const char*, const char*) { return String(""); } void putString(const char*, const char*) {} };
