// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Krzysztof Lewandowski
// Prosta siec mesh (flooding z TTL + deduplikacja) niezalezna od sprzetu.
// Kazdy wezel przekazuje cudze pakiety dalej, wiec gracze poza bezposrednim zasiegiem
// radia nadal moga grac - pakiety skacza przez inne wezly.
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace mesh {

constexpr uint8_t MAGIC = 0xC7;
constexpr uint32_t BROADCAST = 0xFFFFFFFFu;
constexpr size_t HDR = 14;
constexpr size_t MAX_PAYLOAD = 48;
constexpr size_t MAX_PKT = HDR + MAX_PAYLOAD;
constexpr uint8_t DEFAULT_TTL = 7;
constexpr uint8_t TYPE_HELLO = 1;  // typy >= 2 naleza do warstwy gry

struct Packet {
  uint8_t ttl = 0;     // ile jeszcze przekazan dozwolonych
  uint8_t hops = 0;    // ile razy pakiet byl juz przekazany (0 = prosto od nadawcy)
  uint32_t src = 0, dst = 0;
  uint16_t id = 0;
  uint8_t type = 0, len = 0;
  uint8_t payload[MAX_PAYLOAD] = {};
  int rssi = 0;
};

// Abstrakcja radia: nieblokujacy odbior, nadawanie moze blokowac.
struct Radio {
  virtual ~Radio() {}
  virtual bool transmit(const uint8_t* data, size_t len) = 0;
  virtual int receive(uint8_t* buf, size_t max, int* rssi) = 0;  // 0 = brak pakietu
};

struct Node {
  bool used = false;
  uint32_t id = 0;
  char name[12] = {};
  uint32_t lastSeen = 0;
  uint8_t hops = 0;  // najmniejsza zaobserwowana liczba przekazan
  int rssi = 0;      // RSSI ostatniego pakietu (od ostatniego przekaznika)
};

class Mesh {
 public:
  static constexpr int MAX_NODES = 16;
  static constexpr int QUEUE = 8;
  static constexpr int SEEN = 64;
  using Handler = void (*)(const Packet&, void*);

  Mesh(Radio& radio, uint32_t selfId, uint32_t seed);
  void setName(const char* name);
  void onPacket(Handler h, void* ctx) { handler_ = h; ctx_ = ctx; }
  uint16_t send(uint32_t dst, uint8_t type, const uint8_t* payload, uint8_t len,
                uint8_t ttl = DEFAULT_TTL);
  void tick(uint32_t nowMs);
  void hello(uint32_t nowMs);  // wyslij beacon od razu

  uint32_t self() const { return self_; }
  const Node* find(uint32_t id) const;
  int nodeCount() const;
  const Node* node(int i) const { return &nodes_[i]; }
  uint32_t relayed = 0, sent = 0, received = 0;  // statystyki

 private:
  struct Tx { bool used = false; uint32_t due = 0; uint8_t len = 0; uint8_t buf[MAX_PKT]; };
  struct Seen { uint32_t src = 0; uint16_t id = 0; bool used = false; };

  uint32_t rnd();
  bool seen(uint32_t src, uint16_t id);
  void markSeen(uint32_t src, uint16_t id);
  void enqueue(const uint8_t* buf, uint8_t len, uint32_t due);
  void handleRx(const uint8_t* buf, int n, int rssi, uint32_t now);
  void touch(uint32_t id, uint8_t hops, int rssi, uint32_t now, const char* name, uint8_t nlen);

  Radio& radio_;
  uint32_t self_, rng_;
  uint16_t nextId_;
  char name_[12] = {};
  Handler handler_ = nullptr;
  void* ctx_ = nullptr;
  Tx q_[QUEUE];
  Seen seen_[SEEN];
  int seenPos_ = 0;
  Node nodes_[MAX_NODES];
  uint32_t nextTxAt_ = 0, nextHello_ = 0;
  bool helloArmed_ = false;
};

}  // namespace mesh
