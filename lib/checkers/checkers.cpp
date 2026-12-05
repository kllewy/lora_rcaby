// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Krzysztof Lewandowski
#include "checkers.h"
#include <string.h>

namespace chk {

static const int8_t DR[4] = {-1, -1, 1, 1};
static const int8_t DC[4] = {-1, 1, -1, 1};

static inline bool inb(int r, int c) { return r >= 0 && r < 8 && c >= 0 && c < 8; }
static inline bool isEnemy(Piece p, Side me) { return p != EMPTY && sideOf(p) != me; }

bool Move::operator==(const Move& o) const {
  if (len != o.len) return false;
  return memcmp(path, o.path, len) == 0;
}

void Board::reset() {
  for (int i = 0; i < 64; i++) {
    sq[i] = EMPTY;
    if (!isDark(i)) continue;
    if (rowOf(i) <= 2) sq[i] = BMAN;
    else if (rowOf(i) >= 5) sq[i] = WMAN;
  }
  turn = WHITE;
  ply = 0;
  quiet = 0;
}

int Board::count(Side s) const {
  int n = 0;
  for (int i = 0; i < 64; i++)
    if (sq[i] != EMPTY && sideOf(sq[i]) == s) n++;
  return n;
}

namespace {
struct Gen {
  Piece s[64];
  Side side;
  Move* out;
  int n;
  uint8_t path[MAX_PATH];
  int plen;
  int promoRow;
};

void dfs(Gen& g, int pos, bool king, uint64_t caps) {
  bool any = false;
  int r = rowOf(pos), c = colOf(pos);
  for (int d = 0; d < 4; d++) {
    if (g.plen >= MAX_PATH) break;
    if (!king) {
      int r2 = r + 2 * DR[d], c2 = c + 2 * DC[d];
      if (!inb(r2, c2)) continue;
      int m = (r + DR[d]) * 8 + (c + DC[d]);
      int l = r2 * 8 + c2;
      if (isEnemy(g.s[m], g.side) && !((caps >> m) & 1) && g.s[l] == EMPTY) {
        any = true;
        g.path[g.plen++] = (uint8_t)l;
        dfs(g, l, r2 == g.promoRow, caps | (1ull << m));
        g.plen--;
      }
    } else {
      int rr = r + DR[d], cc = c + DC[d];
      while (inb(rr, cc) && g.s[rr * 8 + cc] == EMPTY) { rr += DR[d]; cc += DC[d]; }
      if (!inb(rr, cc)) continue;
      int m = rr * 8 + cc;
      if (!isEnemy(g.s[m], g.side) || ((caps >> m) & 1)) continue;
      int lr = rr + DR[d], lc = cc + DC[d];
      while (inb(lr, lc) && g.s[lr * 8 + lc] == EMPTY && g.plen < MAX_PATH) {
        any = true;
        g.path[g.plen++] = (uint8_t)(lr * 8 + lc);
        dfs(g, lr * 8 + lc, true, caps | (1ull << m));
        g.plen--;
        lr += DR[d]; lc += DC[d];
      }
    }
  }
  if (!any && g.plen > 1 && g.n < MAX_MOVES) {
    Move& mv = g.out[g.n++];
    mv.len = (uint8_t)g.plen;
    mv.capture = true;
    memcpy(mv.path, g.path, g.plen);
  }
}
}  // namespace

int Board::legalMoves(Move* out) const {
  Gen g;
  memcpy(g.s, sq, sizeof sq);
  g.side = turn;
  g.out = out;
  g.n = 0;
  g.promoRow = (turn == WHITE) ? 0 : 7;

  // 1) bicia (obowiazkowe)
  for (int i = 0; i < 64; i++) {
    Piece p = sq[i];
    if (p == EMPTY || sideOf(p) != turn) continue;
    g.s[i] = EMPTY;  // pole startowe wolne w trakcie bicia
    g.plen = 1;
    g.path[0] = (uint8_t)i;
    dfs(g, i, isKing(p), 0);
    g.s[i] = p;
  }
  if (g.n > 0) return g.n;

  // 2) zwykle ruchy
  for (int i = 0; i < 64; i++) {
    Piece p = sq[i];
    if (p == EMPTY || sideOf(p) != turn) continue;
    int r = rowOf(i), c = colOf(i);
    for (int d = 0; d < 4; d++) {
      if (!isKing(p)) {
        int fwd = (turn == WHITE) ? -1 : 1;
        if (DR[d] != fwd) continue;
      }
      int rr = r + DR[d], cc = c + DC[d];
      while (inb(rr, cc) && sq[rr * 8 + cc] == EMPTY) {
        if (g.n < MAX_MOVES) {
          Move& mv = out[g.n++];
          mv.len = 2; mv.capture = false;
          mv.path[0] = (uint8_t)i; mv.path[1] = (uint8_t)(rr * 8 + cc);
        }
        if (!isKing(p)) break;
        rr += DR[d]; cc += DC[d];
      }
    }
  }
  return g.n;
}

bool Board::findMove(const uint8_t* path, uint8_t len, Move* out) const {
  if (len < 2 || len > MAX_PATH) return false;
  Move all[MAX_MOVES];
  int n = legalMoves(all);
  for (int i = 0; i < n; i++) {
    if (all[i].len == len && memcmp(all[i].path, path, len) == 0) {
      if (out) *out = all[i];
      return true;
    }
  }
  return false;
}

void Board::apply(const Move& m) {
  Piece p = sq[m.path[0]];
  bool wasKing = isKing(p);
  sq[m.path[0]] = EMPTY;
  for (int i = 1; i < m.len; i++) {
    int from = m.path[i - 1], to = m.path[i];
    int dr = (rowOf(to) > rowOf(from)) - (rowOf(to) < rowOf(from));
    int dc = (colOf(to) > colOf(from)) - (colOf(to) < colOf(from));
    int r = rowOf(from) + dr, c = colOf(from) + dc;
    while (r * 8 + c != to) {
      sq[r * 8 + c] = EMPTY;  // zdejmuje zbitego (na pustych polach nic sie nie dzieje)
      r += dr; c += dc;
    }
  }
  int last = m.path[m.len - 1];
  if (!isKing(p)) {
    int promo = (sideOf(p) == WHITE) ? 0 : 7;
    bool crowned = false;
    for (int i = 1; i < m.len; i++) if (rowOf(m.path[i]) == promo) crowned = true;
    if (crowned) p = (sideOf(p) == WHITE) ? WKING : BKING;
  }
  sq[last] = p;
  if (m.capture || !wasKing) quiet = 0; else quiet++;
  turn = (turn == WHITE) ? BLACK : WHITE;
  ply++;
}

Status Board::status() const {
  Move tmp[MAX_MOVES];
  if (legalMoves(tmp) == 0) return turn == WHITE ? BLACK_WINS : WHITE_WINS;
  if (quiet >= 30) return DRAW;
  return ONGOING;
}

}  // namespace chk
