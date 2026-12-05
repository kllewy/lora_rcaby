#pragma once
struct WireStub { void begin(int, int) {} int requestFrom(int, int) { return 0; } int read() { return 0; } };
static WireStub Wire;
