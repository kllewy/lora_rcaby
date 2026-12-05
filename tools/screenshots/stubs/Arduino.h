#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <string>
#define IRAM_ATTR
#define HIGH 1
#define LOW 0
#define OUTPUT 1
#define INPUT_PULLUP 2
#define CHANGE 3
inline uint32_t& fakeNow() { static uint32_t t = 0; return t; }
inline uint32_t millis() { return fakeNow(); }
inline uint32_t micros() { return fakeNow() * 1000; }
inline void delay(uint32_t) {}
inline void pinMode(int, int) {}
inline void digitalWrite(int, int) {}
inline void attachInterrupt(int, void (*)(), int) {}
struct String {
  std::string s;
  String(const char* c = "") : s(c) {}
  size_t length() const { return s.size(); }
  const char* c_str() const { return s.c_str(); }
};
struct SerialStub { void begin(int) {} template <class... A> void printf(const char*, A...) {} };
static SerialStub Serial;
struct EspStub { uint64_t getEfuseMac() { return 0x4A3F21; } };
static EspStub ESP;
struct SPIStub { void begin(int, int, int) {} };
static SPIStub SPI;
