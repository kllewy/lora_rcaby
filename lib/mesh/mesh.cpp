// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Krzysztof Lewandowski
#include "mesh.h"
#include <string.h>

namespace mesh {

static constexpr uint32_t TX_GAP_MS = 250;       // przerwa miedzy nadaniami (aby nie zalewac kanalu)
static constexpr uint32_t HELLO_PERIOD_MS = 60000;
static constexpr uint32_t NODE_TTL_MS = 5UL * 60 * 1000;

Mesh::Mesh(Radio& radio, uint32_t selfId, uint32_t seed)
    : radio_(radio), self_(selfId), rng_(selfId ^ (seed * 2654435761u) ^ 0x9E3779B9u) {
  if (rng_ == 0) rng_ = 1;
  nextId_ = (uint16_t)rnd();
}

uint32_t Mesh::rnd() {
  rng_ ^= rng_ << 13; rng_ ^= rng_ >> 17; rng_ ^= rng_ << 5;
  return rng_;
}

void Mesh::setName(const char* name) {
  strncpy(name_, name, sizeof(name_) - 1);
  name_[sizeof(name_) - 1] = 0;
}

bool Mesh::seen(uint32_t src, uint16_t id) {
  for (auto& s : seen_) if (s.used && s.src == src && s.id == id) return true;
  return false;
}
void Mesh::markSeen(uint32_t src, uint16_t id) {
  seen_[seenPos_] = {src, id, true};
  seenPos_ = (seenPos_ + 1) % SEEN;
}

void Mesh::enqueue(const uint8_t* buf, uint8_t len, uint32_t due) {
  int slot = -1;
  for (int i = 0; i < QUEUE; i++) if (!q_[i].used) { slot = i; break; }
  if (slot < 0) {  // kolejka pelna: nadpisz najstarszy
    slot = 0;
    for (int i = 1; i < QUEUE; i++) if (q_[i].due < q_[slot].due) slot = i;
  }
  q_[slot].used = true;
  q_[slot].due = due;
  q_[slot].len = len;
  memcpy(q_[slot].buf, buf, len);
}

static void put32(uint8_t* p, uint32_t v) { for (int i = 0; i < 4; i++) p[i] = (uint8_t)(v >> (8 * i)); }
static uint32_t get32(const uint8_t* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24); }

uint16_t Mesh::send(uint32_t dst, uint8_t type, const uint8_t* payload, uint8_t len, uint8_t ttl) {
  if (len > MAX_PAYLOAD) len = MAX_PAYLOAD;
  uint8_t buf[MAX_PKT];
  uint16_t id = nextId_++;
  buf[0] = MAGIC; buf[1] = ttl; buf[2] = 0;
  put32(buf + 3, self_); put32(buf + 7, dst);
  buf[11] = (uint8_t)id; buf[12] = (uint8_t)(id >> 8);
  buf[13] = type;  // dlugosc payloadu wynika z dlugosci ramki
  if (len) memcpy(buf + HDR, payload, len);
  markSeen(self_, id);
  enqueue(buf, (uint8_t)(HDR + len), 0);
  return id;
}

void Mesh::hello(uint32_t nowMs) {
  send(BROADCAST, TYPE_HELLO, (const uint8_t*)name_, (uint8_t)strlen(name_), 3);
  nextHello_ = nowMs + HELLO_PERIOD_MS;
}

const Node* Mesh::find(uint32_t id) const {
  for (auto& n : nodes_) if (n.used && n.id == id) return &n;
  return nullptr;
}
int Mesh::nodeCount() const {
  int c = 0;
  for (auto& n : nodes_) if (n.used) c++;
  return c;
}

void Mesh::touch(uint32_t id, uint8_t hops, int rssi, uint32_t now, const char* name, uint8_t nlen) {
  Node* n = nullptr;
  Node* free_ = nullptr;
  Node* oldest = &nodes_[0];
  for (auto& x : nodes_) {
    if (x.used && x.id == id) { n = &x; break; }
    if (!x.used && !free_) free_ = &x;
    if (x.used && x.lastSeen < oldest->lastSeen) oldest = &x;
  }
  if (!n) {
    n = free_ ? free_ : oldest;
    *n = Node();
    n->used = true; n->id = id; n->hops = hops;
  }
  // nowsza obserwacja liczy sie, jesli jest krotsza trasa albo stara informacja wygasla
  if (hops <= n->hops || now - n->lastSeen > NODE_TTL_MS / 2) n->hops = hops;
  n->lastSeen = now;
  n->rssi = rssi;
  if (name && nlen) {
    size_t l = nlen < sizeof(n->name) - 1 ? nlen : sizeof(n->name) - 1;
    memcpy(n->name, name, l);
    n->name[l] = 0;
  }
}

void Mesh::handleRx(const uint8_t* buf, int n, int rssi, uint32_t now) {
  if (n < (int)HDR || buf[0] != MAGIC) return;
  Packet p;
  p.ttl = buf[1]; p.hops = buf[2];
  p.src = get32(buf + 3); p.dst = get32(buf + 7);
  p.id = (uint16_t)(buf[11] | (buf[12] << 8));
  p.type = buf[13];
  p.len = (uint8_t)(n - HDR);
  if (p.len > MAX_PAYLOAD) return;
  memcpy(p.payload, buf + HDR, p.len);
  p.rssi = rssi;
  if (p.src == self_ || seen(p.src, p.id)) return;
  markSeen(p.src, p.id);
  received++;

  touch(p.src, p.hops, rssi, now,
        p.type == TYPE_HELLO ? (const char*)p.payload : nullptr, p.type == TYPE_HELLO ? p.len : 0);

  bool forMe = (p.dst == self_ || p.dst == BROADCAST);
  if (forMe && handler_) handler_(p, ctx_);

  // przekaz dalej, jesli to nie nasz unicast i zostal jeszcze TTL
  if (p.dst != self_ && p.ttl > 0) {
    uint8_t out[MAX_PKT];
    memcpy(out, buf, n);
    out[1] = p.ttl - 1;
    out[2] = p.hops + 1;
    enqueue(out, (uint8_t)n, now + 60 + rnd() % 400);  // losowe opoznienie rozprasza kolizje
    relayed++;
  }
}

void Mesh::tick(uint32_t now) {
  uint8_t buf[MAX_PKT];
  int rssi = 0, n;
  while ((n = radio_.receive(buf, sizeof buf, &rssi)) > 0) handleRx(buf, n, rssi, now);

  if (!helloArmed_) { helloArmed_ = true; nextHello_ = now + 2000 + rnd() % 3000; }
  if (now >= nextHello_ && name_[0]) hello(now);

  if (now >= nextTxAt_) {
    int best = -1;
    for (int i = 0; i < QUEUE; i++)
      if (q_[i].used && q_[i].due <= now && (best < 0 || q_[i].due < q_[best].due)) best = i;
    if (best >= 0) {
      radio_.transmit(q_[best].buf, q_[best].len);
      q_[best].used = false;
      sent++;
      nextTxAt_ = now + TX_GAP_MS;  // transmit() moze blokowac, wiec licz od teraz
    }
  }

  for (auto& x : nodes_)
    if (x.used && now - x.lastSeen > NODE_TTL_MS) x.used = false;
}

}  // namespace mesh
