// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Krzysztof Lewandowski
#include "session.h"
#include <string.h>

namespace game {

using chk::Move;
static constexpr uint16_t RESIGN_ACK_PLY = 0xFFFF;

Session::Session(mesh::Mesh& m) : mesh_(m) { mesh_.onPacket(trampoline, this); }

void Session::startPending(uint8_t type, const uint8_t* buf, uint8_t len, uint16_t ply,
                           uint8_t maxTries, uint32_t now) {
  pend_.active = true;
  pend_.type = type; pend_.len = len; pend_.tries = 0; pend_.maxTries = maxTries;
  pend_.ply = ply;
  memcpy(pend_.buf, buf, len);
  pend_.next = now;
  sendPending(now);
}

void Session::sendPending(uint32_t now) {
  mesh_.send(peer, pend_.type, pend_.buf, pend_.len);
  pend_.tries++;
  uint32_t backoff = 4000 + 1500u * (pend_.tries < 6 ? pend_.tries : 6);
  pend_.next = now + backoff;
}

void Session::tick(uint32_t now) {
  now_ = now;
  if (pend_.active && now >= pend_.next) {
    if (pend_.maxTries && pend_.tries >= pend_.maxTries) {
      pend_.active = false;
      if (state == INVITING) { state = IDLE; notice = "Brak odpowiedzi"; dirty = true; }
      else if (pend_.type == RESIGN) { /* poddanie bez potwierdzenia - trudno */ }
    } else {
      sendPending(now);
      dirty = true;
    }
  }
}

bool Session::invite(uint32_t to, uint32_t now) {
  if (state != IDLE && state != OVER) return false;
  peer = to;
  gid_ = (uint16_t)(now ^ (mesh_.self() * 40503u) ^ to);
  if (gid_ == 0) gid_ = 1;
  uint8_t b[2] = {(uint8_t)gid_, (uint8_t)(gid_ >> 8)};
  state = INVITING; result = NONE; notice = "";
  startPending(INVITE, b, 2, 0, 12, now);
  dirty = true;
  return true;
}

void Session::startGame(chk::Side side) {
  board.reset();
  mySide = side;
  state = PLAYING;
  result = NONE;
  notice = "";
  pend_.active = false;
  dirty = true;
}

void Session::accept(uint32_t now) {
  if (state != INVITED) return;
  uint8_t b[2] = {(uint8_t)gid_, (uint8_t)(gid_ >> 8)};
  startGame(chk::BLACK);
  startPending(ACCEPT, b, 2, 0, 12, now);  // ponawiaj, az bialy zagra pierwszy ruch
}

void Session::decline() {
  if (state != INVITED) return;
  uint8_t b[2] = {(uint8_t)gid_, (uint8_t)(gid_ >> 8)};
  mesh_.send(peer, DECLINE, b, 2);
  state = IDLE;
  dirty = true;
}

bool Session::playMove(const Move& m, uint32_t now) {
  if (!myTurn()) return false;
  Move legal;
  if (!board.findMove(m.path, m.len, &legal)) return false;
  uint8_t b[mesh::MAX_PAYLOAD];
  uint16_t ply = board.ply;
  b[0] = (uint8_t)gid_; b[1] = (uint8_t)(gid_ >> 8);
  b[2] = (uint8_t)ply; b[3] = (uint8_t)(ply >> 8);
  b[4] = legal.len;
  memcpy(b + 5, legal.path, legal.len);
  board.apply(legal);
  startPending(MOVE, b, (uint8_t)(5 + legal.len), ply, 0, now);  // 0 = ponawiaj do skutku
  checkEnd();
  dirty = true;
  return true;
}

void Session::resign(uint32_t now) {
  if (state != PLAYING) return;
  uint8_t b[2] = {(uint8_t)gid_, (uint8_t)(gid_ >> 8)};
  state = OVER; result = LOST; notice = "Poddales sie";
  startPending(RESIGN, b, 2, RESIGN_ACK_PLY, 8, now);
  dirty = true;
}

void Session::leave() {
  pend_.active = false;
  state = IDLE;
  result = NONE;
  dirty = true;
}

void Session::checkEnd() {
  chk::Status st = board.status();
  if (st == chk::ONGOING) return;
  state = OVER;
  if (st == chk::DRAW) { result = DRAW; notice = "Remis"; }
  else {
    bool whiteWon = (st == chk::WHITE_WINS);
    bool iWon = whiteWon == (mySide == chk::WHITE);
    result = iWon ? WON : LOST;
    notice = iWon ? "Wygrales!" : "Przegrales";
  }
}

void Session::sendAck(uint16_t ply) {
  uint8_t b[4] = {(uint8_t)gid_, (uint8_t)(gid_ >> 8), (uint8_t)ply, (uint8_t)(ply >> 8)};
  mesh_.send(peer, ACK, b, 4);
}

void Session::applyOpponent(const mesh::Packet& p) {
  if (p.len < 6) return;
  uint16_t ply = (uint16_t)(p.payload[2] | (p.payload[3] << 8));
  uint8_t plen = p.payload[4];
  if (p.len < 5 + plen) return;
  if (ply < board.ply) { sendAck(ply); return; }  // duplikat - nasze ACK zginelo
  if (ply != board.ply || state != PLAYING || board.turn == mySide) return;
  Move m;
  if (!board.findMove(p.payload + 5, plen, &m)) return;  // nielegalny ruch - ignoruj
  board.apply(m);
  if (pend_.active && (pend_.type == MOVE || pend_.type == ACCEPT)) pend_.active = false;  // ruch przeciwnika potwierdza nasze poprzednie
  sendAck(ply);
  checkEnd();
  dirty = true;
}

void Session::handle(const mesh::Packet& p) {
  if (p.type < INVITE || p.len < 2) return;
  uint16_t gid = (uint16_t)(p.payload[0] | (p.payload[1] << 8));
  uint8_t gb[2] = {p.payload[0], p.payload[1]};

  switch (p.type) {
    case INVITE:
      if (state == PLAYING && p.src == peer && gid == gid_) {  // nasz ACCEPT zginal
        mesh_.send(peer, ACCEPT, gb, 2);
      } else if (state == INVITING && p.src == peer) {
        // zaprosilismy sie nawzajem: wezel o wyzszym id przyjmuje zaproszenie
        if (mesh_.self() > p.src) { gid_ = gid; startGame(chk::BLACK); startPending(ACCEPT, gb, 2, 0, 12, now_); }
      } else if (state == INVITED && p.src == peer) {
        gid_ = gid;
      } else if (state == IDLE || state == OVER) {
        state = INVITED; peer = p.src; gid_ = gid; result = NONE;
        notice = ""; pend_.active = false; dirty = true;
      } else if (!(state == PLAYING && p.src == peer)) {
        mesh_.send(p.src, DECLINE, gb, 2);  // zajety
      }
      break;
    case ACCEPT:
      if (state == INVITING && p.src == peer && gid == gid_) startGame(chk::WHITE);
      break;
    case DECLINE:
      if (state == INVITING && p.src == peer && gid == gid_) {
        pend_.active = false; state = IDLE; notice = "Odrzucono zaproszenie"; dirty = true;
      }
      break;
    case MOVE:
      if ((state == PLAYING || state == OVER) && p.src == peer && gid == gid_) applyOpponent(p);
      break;
    case ACK:
      if (p.len >= 4 && p.src == peer && gid == gid_ && pend_.active) {
        uint16_t ply = (uint16_t)(p.payload[2] | (p.payload[3] << 8));
        if ((pend_.type == MOVE || pend_.type == RESIGN) && pend_.ply == ply) { pend_.active = false; dirty = true; }
      }
      break;
    case RESIGN:
      if (p.src == peer && gid == gid_) {
        if (state == PLAYING) { state = OVER; result = WON; notice = "Przeciwnik sie poddal"; dirty = true; }
        sendAck(RESIGN_ACK_PLY);
      }
      break;
  }
}

}  // namespace game
