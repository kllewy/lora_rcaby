// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Krzysztof Lewandowski
// Warcaby po LoRa mesh na LilyGO T-Deck.
#include <Arduino.h>
#include <RadioLib.h>
#include <TFT_eSPI.h>
#include <Preferences.h>
#include <Wire.h>
#include <stdio.h>
#include "config.h"
#include "mesh.h"
#include "session.h"

// ---------------------------------------------------------------- radio
static SX1262 lora = new Module(PIN_LORA_CS, PIN_LORA_DIO1, PIN_LORA_RST, PIN_LORA_BUSY, SPI);
static volatile bool rxFlag = false;
static void IRAM_ATTR onRadioIrq() { rxFlag = true; }

struct SxRadio : mesh::Radio {
  bool begin() {
    int st = lora.begin(LORA_FREQ_MHZ, LORA_BW_KHZ, LORA_SF, LORA_CR, LORA_SYNC, LORA_POWER_DBM,
                        LORA_PREAMBLE, LORA_TCXO_V, false);
    if (st != RADIOLIB_ERR_NONE) { Serial.printf("LoRa init error %d\n", st); return false; }
    lora.setDio2AsRfSwitch(true);
    lora.setCurrentLimit(140);
    lora.setPacketReceivedAction(onRadioIrq);
    listen();
    return true;
  }
  void listen() { lora.startReceive(); rxFlag = false; }
  bool transmit(const uint8_t* d, size_t n) override {
    int st = lora.transmit(d, n);  // blokuje ok. 200-400 ms
    listen();
    return st == RADIOLIB_ERR_NONE;
  }
  int receive(uint8_t* buf, size_t max, int* rssi) override {
    if (!rxFlag) return 0;
    rxFlag = false;
    size_t n = lora.getPacketLength();
    if (n == 0 || n > max) { listen(); return 0; }
    int st = lora.readData(buf, n);
    *rssi = (int)lora.getRSSI();
    listen();
    return st == RADIOLIB_ERR_NONE ? (int)n : 0;
  }
};

// ---------------------------------------------------------------- wejscie
enum Key { K_NONE, K_UP, K_DOWN, K_LEFT, K_RIGHT, K_OK, K_BACK, K_NAME };
static int rawChar = 0;  // ostatni znak z klawiatury (do edycji nazwy)

static volatile int tbUp, tbDown, tbLeft, tbRight, tbClick;
static void IRAM_ATTR isrUp() { tbUp++; }
static void IRAM_ATTR isrDown() { tbDown++; }
static void IRAM_ATTR isrLeft() { tbLeft++; }
static void IRAM_ATTR isrRight() { tbRight++; }
static void IRAM_ATTR isrClick() { tbClick++; }

static Key readKey() {
  // trackball: kazdy impuls = jeden krok (zbocza liczymy w ISR, wiec nic nie ginie podczas TX)
  static int lu, ld, ll, lr, lc;
  if (tbClick != lc) { lc = tbClick; return K_OK; }
  if (tbUp != lu) { lu = tbUp; return K_UP; }
  if (tbDown != ld) { ld = tbDown; return K_DOWN; }
  if (tbLeft != ll) { ll = tbLeft; return K_LEFT; }
  if (tbRight != lr) { lr = tbRight; return K_RIGHT; }
  // klawiatura I2C: w/a/s/d lub i/j/k/l, Enter/spacja = OK, Backspace = wstecz
  if (Wire.requestFrom(KB_ADDR, 1) == 1) {
    int c = Wire.read();
    rawChar = c;
    switch (c) {
      case 'w': case 'i': return K_UP;
      case 's': case 'k': return K_DOWN;
      case 'a': case 'j': return K_LEFT;
      case 'd': case 'l': return K_RIGHT;
      case '\r': case '\n': case ' ': return K_OK;
      case 0x08: case 'q': return K_BACK;
      case 'n': return K_NAME;
    }
  }
  return K_NONE;
}

// ---------------------------------------------------------------- globalne
static TFT_eSPI tft;
static SxRadio radioHw;
static mesh::Mesh* net;
static game::Session* sess;
static char myName[12];

enum Screen { LOBBY, GAME };
static Screen screen = LOBBY;
static int lobbySel = 0;
static bool redraw = true;
static bool editing = false;
static char editBuf[12];
static int editLen = 0;
static Preferences prefs;

// stan planszy
static int curR = 5, curC = 0;  // kursor w wspolrzednych widoku
static uint8_t selPath[chk::MAX_PATH];
static int selLen = 0;
static bool confirmResign = false;

static const int SQ = 30;
static uint16_t C_LIGHT, C_DARK, C_WP, C_BP, C_HI, C_SEL, C_CUR, C_BG, C_FG, C_DIM;

static inline int toBoard(int v) { return sess->mySide == chk::WHITE ? v : 7 - v; }
static inline int sqAt(int vr, int vc) { return toBoard(vr) * 8 + toBoard(vc); }

// ---------------------------------------------------------------- rysowanie
static void drawPiece(int cx, int cy, chk::Piece p) {
  bool white = (p == chk::WMAN || p == chk::WKING);
  tft.fillCircle(cx, cy, 12, white ? C_WP : C_BP);
  tft.drawCircle(cx, cy, 12, white ? TFT_DARKGREY : TFT_LIGHTGREY);
  tft.drawCircle(cx, cy, 8, white ? TFT_DARKGREY : TFT_LIGHTGREY);
  if (chk::isKing(p)) { tft.fillCircle(cx, cy, 5, TFT_YELLOW); }
}

static void candidates(chk::Move* out, int* n) {
  chk::Move all[chk::MAX_MOVES];
  int total = sess->board.legalMoves(all);
  *n = 0;
  for (int i = 0; i < total; i++) {
    if (all[i].len <= selLen) continue;
    bool ok = true;
    for (int k = 0; k < selLen; k++) if (all[i].path[k] != selPath[k]) { ok = false; break; }
    if (ok) out[(*n)++] = all[i];
  }
}

static void drawBoard() {
  chk::Move cand[chk::MAX_MOVES];
  int nc = 0;
  bool mine = sess->myTurn();
  if (mine) candidates(cand, &nc);
  for (int vr = 0; vr < 8; vr++) {
    for (int vc = 0; vc < 8; vc++) {
      int s = sqAt(vr, vc);
      int x = vc * SQ, y = vr * SQ;
      tft.fillRect(x, y, SQ, SQ, chk::isDark(s) ? C_DARK : C_LIGHT);
      chk::Piece p = sess->board.sq[s];
      bool hint = false, picked = false;
      for (int i = 0; i < nc; i++) if (cand[i].path[selLen] == s) hint = true;
      for (int k = 0; k < selLen; k++) if (selPath[k] == s) picked = true;
      if (hint) tft.drawRect(x + 1, y + 1, SQ - 2, SQ - 2, C_HI), tft.drawRect(x + 2, y + 2, SQ - 4, SQ - 4, C_HI);
      if (picked) tft.drawRect(x + 1, y + 1, SQ - 2, SQ - 2, C_SEL), tft.drawRect(x + 2, y + 2, SQ - 4, SQ - 4, C_SEL);
      if (p != chk::EMPTY) drawPiece(x + SQ / 2, y + SQ / 2, p);
      if (mine && vr == curR && vc == curC) tft.drawRect(x, y, SQ, SQ, C_CUR);
    }
  }
}

static void drawPanel() {
  const int x = 246;
  tft.fillRect(240, 0, 80, 240, C_BG);
  tft.setTextColor(C_FG, C_BG);
  const mesh::Node* pn = net->find(sess->peer);
  tft.drawString("vs", x, 4, 2);
  tft.drawString(pn && pn->name[0] ? pn->name : "?", x, 22, 2);
  if (pn) {
    char b[24];
    if (pn->hops == 0) snprintf(b, sizeof b, "bezposr.");
    else snprintf(b, sizeof b, "%u skok.", pn->hops);
    tft.setTextColor(C_DIM, C_BG);
    tft.drawString(b, x, 42, 2);
  }
  tft.setTextColor(C_FG, C_BG);
  tft.drawString(sess->mySide == chk::WHITE ? "Biale" : "Czarne", x, 70, 2);
  char b[24];
  snprintf(b, sizeof b, "Ty:%d On:%d", sess->board.count(sess->mySide),
           sess->board.count(sess->mySide == chk::WHITE ? chk::BLACK : chk::WHITE));
  tft.drawString(b, x, 88, 2);

  if (sess->state == game::Session::OVER) {
    tft.setTextColor(TFT_YELLOW, C_BG);
    tft.drawString(sess->notice, x, 130, 2);
    tft.setTextColor(C_DIM, C_BG);
    tft.drawString("OK=lobby", x, 150, 2);
  } else if (confirmResign) {
    tft.setTextColor(TFT_RED, C_BG);
    tft.drawString("Poddac?", x, 130, 2);
    tft.drawString("OK = tak", x, 150, 2);
    tft.drawString("Wstecz=nie", x, 170, 2);
  } else {
    tft.setTextColor(sess->myTurn() ? TFT_GREEN : C_DIM, C_BG);
    tft.drawString(sess->myTurn() ? "Twoj ruch" : "Czekaj...", x, 130, 2);
  }
  if (sess->waitingAck()) {
    tft.setTextColor(TFT_ORANGE, C_BG);
    snprintf(b, sizeof b, "wysylam %u", sess->pendingTries());
    tft.drawString(b, x, 200, 2);
  }
  tft.setTextColor(C_DIM, C_BG);
  tft.drawString("Wstecz=cofnij", x, 222, 1);
}

static void drawLobby() {
  tft.fillScreen(C_BG);
  if (editing) {
    tft.setTextColor(TFT_CYAN, C_BG);
    tft.drawString("Twoja nazwa gracza", 10, 40, 4);
    char eb[16];
    snprintf(eb, sizeof eb, "%s_", editBuf);
    tft.setTextColor(TFT_WHITE, C_BG);
    tft.drawString(eb, 10, 100, 4);
    tft.setTextColor(C_DIM, C_BG);
    tft.drawString("Pisz na klawiaturze (max 10 znakow)", 10, 160, 2);
    tft.drawString("Enter = zapisz   Backspace = kasuj (pusta = anuluj)", 10, 180, 1);
    return;
  }
  tft.setTextColor(TFT_CYAN, C_BG);
  char b[48];
  snprintf(b, sizeof b, "WARCABY MESH   (%s)", myName);
  tft.drawString(b, 6, 6, 2);
  tft.setTextColor(C_DIM, C_BG);
  snprintf(b, sizeof b, "w sieci: %d   tx:%lu rx:%lu relay:%lu", net->nodeCount(), (unsigned long)net->sent,
           (unsigned long)net->received, (unsigned long)net->relayed);
  tft.drawString(b, 6, 26, 1);

  auto st = sess->state;
  if (st == game::Session::INVITING || st == game::Session::INVITED) {
    const mesh::Node* pn = net->find(sess->peer);
    const char* nm = pn && pn->name[0] ? pn->name : "?";
    tft.setTextColor(TFT_YELLOW, C_BG);
    if (st == game::Session::INVITED) {
      snprintf(b, sizeof b, "%s zaprasza do gry!", nm);
      tft.drawString(b, 10, 90, 4);
      tft.setTextColor(C_FG, C_BG);
      tft.drawString("OK = przyjmij    Wstecz = odrzuc", 10, 150, 2);
    } else {
      snprintf(b, sizeof b, "Zapraszam %s...", nm);
      tft.drawString(b, 10, 90, 4);
      tft.setTextColor(C_DIM, C_BG);
      snprintf(b, sizeof b, "proba %u   (Wstecz = anuluj)", sess->pendingTries());
      tft.drawString(b, 10, 150, 2);
    }
    return;
  }

  int n = net->nodeCount();
  if (n == 0) {
    tft.setTextColor(C_DIM, C_BG);
    tft.drawString("Szukam graczy w zasiegu mesh...", 10, 100, 2);
  }
  if (lobbySel >= n) lobbySel = n ? n - 1 : 0;
  int row = 0;
  for (int i = 0; i < mesh::Mesh::MAX_NODES; i++) {
    const mesh::Node* nd = net->node(i);
    if (!nd->used) continue;
    int y = 46 + row * 22;
    bool sel = (row == lobbySel);
    if (sel) tft.fillRect(0, y - 2, 320, 22, 0x2104);
    tft.setTextColor(sel ? TFT_WHITE : C_FG, sel ? 0x2104 : C_BG);
    snprintf(b, sizeof b, "%-11s", nd->name[0] ? nd->name : "?");
    tft.drawString(b, 8, y, 2);
    tft.setTextColor(C_DIM, sel ? 0x2104 : C_BG);
    if (nd->hops == 0) snprintf(b, sizeof b, "bezposr. %ddBm", nd->rssi);
    else snprintf(b, sizeof b, "%u skok. (mesh)", nd->hops);
    tft.drawString(b, 130, y, 2);
    if (++row >= 8) break;
  }
  tft.setTextColor(C_DIM, C_BG);
  tft.drawString("w/s = wybor  OK = zapros  n = zmien nazwe", 6, 224, 1);
  if (sess->notice[0]) { tft.setTextColor(TFT_ORANGE, C_BG); tft.drawString(sess->notice, 200, 224, 1); }
}

static void render() {
  if (screen == LOBBY) { drawLobby(); return; }
  drawBoard();
  drawPanel();
}

// ---------------------------------------------------------------- sterowanie
static const mesh::Node* nthNode(int n) {
  int row = 0;
  for (int i = 0; i < mesh::Mesh::MAX_NODES; i++) {
    const mesh::Node* nd = net->node(i);
    if (!nd->used) continue;
    if (row++ == n) return nd;
  }
  return nullptr;
}

static void saveName(const char* n) {
  strncpy(myName, n, sizeof myName - 1);
  myName[sizeof myName - 1] = 0;
  prefs.putString("name", myName);
  net->setName(myName);
  net->hello(millis());  // rozglos nowa nazwe od razu
}

static void handleEdit(Key k) {
  int c = rawChar;
  rawChar = 0;
  if (k == K_OK && c == 0) c = '\r';  // klik trackballa = zatwierdz
  if (c == '\r' || c == '\n') {
    if (editLen > 0) saveName(editBuf);
    editing = false;
  } else if (c == 0x08) {
    if (editLen == 0) editing = false;
    else editBuf[--editLen] = 0;
  } else if (c >= 32 && c < 127 && editLen < 10) {
    editBuf[editLen++] = (char)c;
    editBuf[editLen] = 0;
  }
  redraw = true;
}

static void handleLobby(Key k) {
  auto st = sess->state;
  if (st == game::Session::INVITED) {
    if (k == K_OK) sess->accept(millis());
    else if (k == K_BACK) sess->decline();
  } else if (st == game::Session::INVITING) {
    if (k == K_BACK) sess->leave();
  } else {
    int n = net->nodeCount();
    if (k == K_NAME) {
      editing = true;
      strncpy(editBuf, myName, sizeof editBuf - 1);
      editBuf[sizeof editBuf - 1] = 0;
      editLen = strlen(editBuf);
    } else if (k == K_UP && lobbySel > 0) lobbySel--;
    else if (k == K_DOWN && lobbySel + 1 < n) lobbySel++;
    else if (k == K_OK) {
      const mesh::Node* nd = nthNode(lobbySel);
      if (nd) sess->invite(nd->id, millis());
    }
  }
  redraw = true;
}

static void handleGame(Key k) {
  using namespace chk;
  if (sess->state == game::Session::OVER) {
    if (k == K_OK || k == K_BACK) { sess->leave(); screen = LOBBY; selLen = 0; }
    redraw = true;
    return;
  }
  if (confirmResign) {
    if (k == K_OK) { sess->resign(millis()); confirmResign = false; }
    else if (k == K_BACK) confirmResign = false;
    redraw = true;
    return;
  }
  if (k == K_UP && curR > 0) curR--;
  else if (k == K_DOWN && curR < 7) curR++;
  else if (k == K_LEFT && curC > 0) curC--;
  else if (k == K_RIGHT && curC < 7) curC++;
  else if (k == K_BACK) {
    if (selLen > 0) selLen--;
    else confirmResign = true;
  } else if (k == K_OK && sess->myTurn()) {
    int s = sqAt(curR, curC);
    Move cand[MAX_MOVES];
    int nc;
    candidates(cand, &nc);
    bool next = false;
    for (int i = 0; i < nc; i++) if (cand[i].path[selLen] == s) next = true;
    if (next) {
      selPath[selLen++] = (uint8_t)s;
      Move m;
      if (selLen >= 2 && sess->board.findMove(selPath, (uint8_t)selLen, &m)) {
        sess->playMove(m, millis());
        selLen = 0;
      }
    } else if (selLen == 1 && s == selPath[0]) {
      selLen = 0;
    }
  }
  redraw = true;
}

// ---------------------------------------------------------------- setup / loop
void setup() {
  Serial.begin(115200);
  pinMode(PIN_POWER_ON, OUTPUT);
  digitalWrite(PIN_POWER_ON, HIGH);  // zasilanie peryferiow (radio, ekran, klawiatura)
  pinMode(PIN_TFT_CS, OUTPUT); digitalWrite(PIN_TFT_CS, HIGH);
  pinMode(PIN_SD_CS, OUTPUT); digitalWrite(PIN_SD_CS, HIGH);
  pinMode(PIN_LORA_CS, OUTPUT); digitalWrite(PIN_LORA_CS, HIGH);
  pinMode(PIN_TFT_BL, OUTPUT); digitalWrite(PIN_TFT_BL, HIGH);
  delay(500);

  SPI.begin(PIN_SPI_SCK, PIN_SPI_MISO, PIN_SPI_MOSI);
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
  const int pins[5] = {PIN_TB_UP, PIN_TB_DOWN, PIN_TB_LEFT, PIN_TB_RIGHT, PIN_TB_CLICK};
  void (*isrs[5])() = {isrUp, isrDown, isrLeft, isrRight, isrClick};
  for (int i = 0; i < 5; i++) { pinMode(pins[i], INPUT_PULLUP); attachInterrupt(pins[i], isrs[i], CHANGE); }

  tft.init();
  tft.setRotation(1);  // 320x240
  C_BG = tft.color565(10, 12, 20); C_FG = tft.color565(220, 225, 235); C_DIM = tft.color565(120, 130, 150);
  C_LIGHT = tft.color565(235, 215, 180); C_DARK = tft.color565(120, 80, 50);
  C_WP = tft.color565(245, 245, 240); C_BP = tft.color565(35, 35, 40);
  C_HI = tft.color565(60, 220, 90); C_SEL = tft.color565(255, 200, 0); C_CUR = tft.color565(60, 160, 255);
  tft.fillScreen(C_BG);
  tft.setTextColor(C_FG, C_BG);
  tft.drawString("Warcaby LoRa Mesh - start...", 10, 100, 2);

  uint32_t id = (uint32_t)ESP.getEfuseMac();
  snprintf(myName, sizeof myName, "TD-%04X", (unsigned)(id & 0xFFFF));
  prefs.begin("warcaby", false);
  String saved = prefs.getString("name", "");
  if (saved.length() > 0) { strncpy(myName, saved.c_str(), sizeof myName - 1); myName[sizeof myName - 1] = 0; }
  if (!radioHw.begin()) {
    tft.setTextColor(TFT_RED, C_BG);
    tft.drawString("BLAD RADIA LoRa (sprawdz serial)", 10, 130, 2);
    while (true) delay(1000);
  }
  net = new mesh::Mesh(radioHw, id, micros());
  net->setName(myName);
  sess = new game::Session(*net);
  Serial.printf("node %08X name %s\n", (unsigned)id, myName);
}

void loop() {
  uint32_t now = millis();
  net->tick(now);
  sess->tick(now);

  // przejscia ekranow wynikajace ze stanu sesji
  Screen want = (sess->state == game::Session::PLAYING || sess->state == game::Session::OVER) ? GAME : LOBBY;
  if (want != screen) {
    screen = want;
    selLen = 0; confirmResign = false;
    curR = 5; curC = 0;
    redraw = true;
  }
  if (sess->dirty) { sess->dirty = false; redraw = true; }

  Key k = readKey();
  if (editing) { if (k != K_NONE || rawChar) handleEdit(k); }
  else if (k != K_NONE) { if (screen == LOBBY) handleLobby(k); else handleGame(k); }
  rawChar = 0;

  static uint32_t lastLobby = 0;
  if (screen == LOBBY && now - lastLobby > 2000) { lastLobby = now; redraw = true; }  // odswiez liste wezlow
  if (redraw) { redraw = false; render(); }
  delay(5);
}
