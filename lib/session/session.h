// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Krzysztof Lewandowski
// Warstwa gry: zaproszenia, ruchy z potwierdzeniami (stop-and-wait) i poddanie sie - wszystko
// po mesh-u. Pakiety gry sa unicastem do przeciwnika, ale moga skakac przez dowolne wezly.
#pragma once
#include "checkers.h"
#include "mesh.h"

namespace game {

enum MsgType : uint8_t { INVITE = 2, ACCEPT = 3, DECLINE = 4, MOVE = 5, ACK = 6, RESIGN = 7 };

class Session {
 public:
  enum State : uint8_t { IDLE, INVITING, INVITED, PLAYING, OVER };
  enum Result : uint8_t { NONE, WON, LOST, DRAW };

  Session(mesh::Mesh& mesh);

  void tick(uint32_t now);
  bool invite(uint32_t peer, uint32_t now);
  void accept(uint32_t now);
  void decline();
  bool playMove(const chk::Move& m, uint32_t now);  // tylko gdy twoja kolej
  void resign(uint32_t now);
  void leave();  // wroc do lobby (porzuca ewentualne niepotwierdzone wiadomosci)

  bool myTurn() const { return state == PLAYING && board.turn == mySide; }

  State state = IDLE;
  Result result = NONE;
  const char* notice = "";  // krotki komunikat do UI (zmienia sie wskaznik, nie tresc)
  uint32_t peer = 0;
  chk::Side mySide = chk::WHITE;
  chk::Board board;
  bool dirty = false;       // UI powinno przerysowac
  uint8_t pendingTries() const { return pend_.active ? pend_.tries : 0; }
  bool waitingAck() const { return pend_.active && pend_.type == MOVE; }

 private:
  struct Pending {
    bool active = false;
    uint8_t type = 0, len = 0, tries = 0, maxTries = 0;
    uint8_t buf[mesh::MAX_PAYLOAD];
    uint16_t ply = 0;
    uint32_t next = 0;
  };

  static void trampoline(const mesh::Packet& p, void* ctx) { ((Session*)ctx)->handle(p); }
  void handle(const mesh::Packet& p);
  void sendPending(uint32_t now);
  void startPending(uint8_t type, const uint8_t* buf, uint8_t len, uint16_t ply, uint8_t maxTries, uint32_t now);
  void sendAck(uint16_t ply);
  void startGame(chk::Side side);
  void checkEnd();
  void applyOpponent(const mesh::Packet& p);

  mesh::Mesh& mesh_;
  Pending pend_;
  uint16_t gid_ = 0;
  uint32_t now_ = 0;
};

}  // namespace game
