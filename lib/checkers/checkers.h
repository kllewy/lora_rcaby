// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Krzysztof Lewandowski
// Warcaby 8x8 (zasady rosyjskie/"brazylijskie" w wersji domowej):
//  - bicie obowiazkowe, pionki bija tez do tylu,
//  - damka lata po przekatnych i bije z dystansu,
//  - pionek, ktory w trakcie bicia dojdzie do ostatniego rzedu, zostaje damka i bije dalej,
//  - bite pionki zdejmuje sie dopiero po zakonczeniu ruchu (nie wolno przeskoczyc dwa razy tego samego),
//  - remis: 30 pol-ruchow (15 na strone) samych ruchow damek bez bicia.
// Biale stoja na dole (rzedy 5-7) i ruszaja sie pierwsze. Pola: idx = rzad*8 + kolumna, rzad 0 = gora.
#pragma once
#include <stdint.h>

namespace chk {

enum Piece : uint8_t { EMPTY = 0, WMAN, WKING, BMAN, BKING };
enum Side : uint8_t { WHITE = 0, BLACK = 1 };
enum Status : uint8_t { ONGOING = 0, WHITE_WINS, BLACK_WINS, DRAW };

constexpr int MAX_PATH = 14;    // start + do 12 bic + zapas
constexpr int MAX_MOVES = 128;

struct Move {
  uint8_t len = 0;              // liczba pol w sciezce (>= 2)
  uint8_t path[MAX_PATH] = {};  // pole startowe, potem kolejne pola ladowania
  bool capture = false;
  bool operator==(const Move& o) const;
};

inline int rowOf(int s) { return s >> 3; }
inline int colOf(int s) { return s & 7; }
inline bool isKing(Piece p) { return p == WKING || p == BKING; }
inline Side sideOf(Piece p) { return (p == WMAN || p == WKING) ? WHITE : BLACK; }
inline bool isDark(int s) { return ((rowOf(s) + colOf(s)) & 1) == 1; }

class Board {
 public:
  Piece sq[64];
  Side turn = WHITE;
  uint16_t ply = 0;    // ile ruchow juz wykonano
  uint8_t quiet = 0;   // ruchy damek bez bicia z rzedu

  Board() { reset(); }
  void reset();
  int legalMoves(Move* out) const;                       // zwraca liczbe ruchow (max MAX_MOVES)
  bool findMove(const uint8_t* path, uint8_t len, Move* out) const;  // czy sciezka to legalny ruch
  void apply(const Move& m);                             // zaklada, ze ruch jest legalny
  Status status() const;
  int count(Side s) const;
};

}  // namespace chk
