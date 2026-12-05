#pragma once
#include <stddef.h>
#include <stdint.h>
#define RADIOLIB_ERR_NONE 0
struct Module { template <class T> Module(int, int, int, int, T&) {} };
struct SX1262 {
  SX1262(Module*) {}
  int begin(float, float, int, int, int, int, int, float, bool) { return 0; }
  void setDio2AsRfSwitch(bool) {} void setCurrentLimit(float) {}
  void setPacketReceivedAction(void (*)()) {}
  int startReceive() { return 0; } int transmit(const uint8_t*, size_t) { return 0; }
  size_t getPacketLength() { return 0; } int readData(uint8_t*, size_t) { return 0; } float getRSSI() { return 0; }
};
