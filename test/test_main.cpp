// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Krzysztof Lewandowski
// Testy na hoscie: logika warcab + gra po symulowanym mesh-u (A - R1 - R2 - B, A nie slyszy B).
#include <assert.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <deque>
#include <vector>
#include "checkers.h"
#include "mesh.h"
#include "session.h"

using namespace chk;

static void testRules() {
  Board b;
  Move mv[MAX_MOVES];
  assert(b.legalMoves(mv) == 7);  // klasyczne 7 ruchow otwarcia
  for (int i = 0; i < 64; i++) b.sq[i] = EMPTY;
  // biały pionek 5,2 (idx 42) bije czarnego 4,3 (35) -> 3,4 (28) i dalej 2,5 (21)->1,6 (14)
  b.sq[42] = WMAN; b.sq[35] = BMAN; b.sq[21] = BMAN;
  int n = b.legalMoves(mv);
  assert(n == 1 && mv[0].len == 3 && mv[0].capture);
  b.apply(mv[0]);
  assert(b.sq[14] == WMAN && b.sq[35] == EMPTY && b.sq[21] == EMPTY && b.turn == BLACK);
  assert(b.status() == WHITE_WINS);  // czarny nie ma ruchow
  // promocja w trakcie bicia -> damka bije dalej
  Board c;
  for (int i = 0; i < 64; i++) c.sq[i] = EMPTY;
  c.sq[17] = WMAN; c.sq[10] = BMAN; c.sq[12] = BMAN;  // 2,1 bije 1,2 -> 0,3 (promocja), potem damka bije 1,4 -> 2,5...
  n = c.legalMoves(mv);
  assert(n >= 1 && mv[0].len == 3);
  c.apply(mv[0]);
  assert(c.sq[mv[0].path[2]] == WKING);
  // bicie obowiazkowe
  Board d;
  for (int i = 0; i < 64; i++) d.sq[i] = EMPTY;
  d.sq[42] = WMAN; d.sq[35] = BMAN; d.sq[56] = WMAN;
  n = d.legalMoves(mv);
  for (int i = 0; i < n; i++) assert(mv[i].capture);
  // damka lata
  Board e;
  for (int i = 0; i < 64; i++) e.sq[i] = EMPTY;
  e.sq[56] = WKING;
  n = e.legalMoves(mv);
  assert(n == 7);
  puts("rules ok");
}

// ---- symulowana siec ----
struct Air;
struct SimRadio : mesh::Radio {
  Air* air; int id;
  std::deque<std::vector<uint8_t>> inbox;
  bool transmit(const uint8_t* d, size_t n) override;
  int receive(uint8_t* buf, size_t max, int* rssi) override {
    if (inbox.empty()) return 0;
    auto v = inbox.front(); inbox.pop_front();
    memcpy(buf, v.data(), v.size()); *rssi = -90;
    return (int)v.size();
  }
};
struct Air {
  bool link[4][4] = {};
  int lossPct = 0;
  SimRadio* r[4];
};
bool SimRadio::transmit(const uint8_t* d, size_t n) {
  for (int j = 0; j < 4; j++)
    if (j != id && air->link[id][j] && rand() % 100 >= air->lossPct)
      air->r[j]->inbox.emplace_back(d, d + n);
  return true;
}

static void testMesh(int loss, unsigned seed) {
  srand(seed);
  Air air; air.lossPct = loss;
  SimRadio rad[4];
  for (int i = 0; i < 4; i++) { rad[i].air = &air; rad[i].id = i; air.r[i] = &rad[i]; }
  for (int i = 0; i < 3; i++) air.link[i][i + 1] = air.link[i + 1][i] = true;  // lancuch 0-1-2-3
  mesh::Mesh mA(rad[0], 0xA0, 1), mR1(rad[1], 0x01, 2), mR2(rad[2], 0x02, 3), mB(rad[3], 0xB0, 4);
  mA.setName("Alice"); mB.setName("Bob"); mR1.setName("R1"); mR2.setName("R2");
  game::Session A(mA), B(mB);

  uint32_t t = 0;
  auto step = [&](int ms) {
    for (int k = 0; k < ms; k += 10) {
      t += 10;
      mA.tick(t); mR1.tick(t); mR2.tick(t); mB.tick(t);
      A.tick(t); B.tick(t);
    }
  };
  step(20000);  // wymiana HELLO
  const mesh::Node* nb = mA.find(0xB0);
  assert(nb && nb->hops >= 2 && strcmp(nb->name, "Bob") == 0);

  assert(A.invite(0xB0, t));
  for (int i = 0; i < 4000 && B.state != game::Session::INVITED; i++) step(10);
  assert(B.state == game::Session::INVITED);
  B.accept(t);
  for (int i = 0; i < 8000 && A.state != game::Session::PLAYING; i++) step(10);
  assert(A.state == game::Session::PLAYING && A.mySide == WHITE && B.mySide == BLACK);

  int moves = 0;
  while (A.state == game::Session::PLAYING && B.state == game::Session::PLAYING && moves < 400) {
    game::Session& s = A.myTurn() ? A : B;
    if (s.myTurn()) {
      Move mv[MAX_MOVES];
      int n = s.board.legalMoves(mv);
      s.playMove(mv[rand() % n], t);
      moves++;
    }
    // poczekaj az przeciwnik zobaczy ruch (stop-and-wait)
    for (int i = 0; i < 20000 && A.board.ply != B.board.ply; i++) step(10);
    assert(A.board.ply == B.board.ply);
    assert(memcmp(A.board.sq, B.board.sq, sizeof A.board.sq) == 0);
  }
  step(60000);  // dowiezienie ostatniego ACK
  assert(A.state == game::Session::OVER || A.state == game::Session::PLAYING);
  if (A.state == game::Session::OVER) {
    assert(B.state == game::Session::OVER);
    assert((A.result == game::Session::WON) == (B.result == game::Session::LOST));
    assert((A.result == game::Session::DRAW) == (B.result == game::Session::DRAW));
  }
  printf("mesh loss=%d%% seed=%u: %d ruchow, wynik A=%d, relay R1=%u R2=%u ok\n", loss, seed, moves,
         (int)A.result, mR1.relayed, mR2.relayed);
}

static void testResign() {
  Air air; SimRadio rad[4];
  for (int i = 0; i < 4; i++) { rad[i].air = &air; rad[i].id = i; air.r[i] = &rad[i]; }
  air.link[0][3] = air.link[3][0] = true;
  mesh::Mesh mA(rad[0], 1, 1), mx(rad[1], 2, 1), my(rad[2], 3, 1), mB(rad[3], 4, 1);
  game::Session A(mA), B(mB);
  uint32_t t = 0;
  auto step = [&](int ms) { for (int k = 0; k < ms; k += 10) { t += 10; mA.tick(t); mB.tick(t); A.tick(t); B.tick(t);} };
  A.invite(4, t); step(2000); assert(B.state == game::Session::INVITED);
  B.accept(t); step(2000); assert(A.state == game::Session::PLAYING);
  B.resign(t); step(3000);
  assert(A.result == game::Session::WON && B.result == game::Session::LOST);
  puts("resign ok");
}

int main() {
  testRules();
  testMesh(0, 1);
  testMesh(30, 2);
  testMesh(30, 3);
  testResign();
  puts("ALL OK");
}
