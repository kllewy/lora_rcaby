// Generuje polecenia rysowania prawdziwego kodu GUI z src/main.cpp dla kilku scen (na PC).
#include "../../src/main.cpp"
#include <vector>
#include <deque>
#include <cstdlib>

struct SimRadio : mesh::Radio {
  std::deque<std::vector<uint8_t>>* peerBox = nullptr;
  std::deque<std::vector<uint8_t>> inbox;
  bool transmit(const uint8_t* d, size_t n) override { if (peerBox) peerBox->emplace_back(d, d + n); return true; }
  int receive(uint8_t* buf, size_t, int* rssi) override {
    if (inbox.empty()) return 0;
    auto v = inbox.front(); inbox.pop_front();
    memcpy(buf, v.data(), v.size()); *rssi = -97; return (int)v.size();
  }
};

static void scene(const char* name) {
  printf("scene %s\n", name);
  redraw = false;
  render();
  printf("end\n");
}

int main() {
  setup();  // inicjalizuje TFT/kolory; net/sess zastapimy symulowanymi
  // Siec: my (hw), gracz "Bartek" (bezposrednio), "Ola" i "Kasia" przez przekazniki (mesh).
  static SimRadio me, bartek, relay;
  me.peerBox = &bartek.inbox;
  static mesh::Mesh mBartek(bartek, 0xB1, 7), mOla(relay, 0xA2, 9);
  bartek.peerBox = &me.inbox;
  relay.peerBox = nullptr;  // "Ola" slyszymy tylko przez przekazniki
  net = new mesh::Mesh(me, 0x4A3F21, 3);
  net->setName("Krzysztof");
  sess = new game::Session(*net);
  strncpy(myName, "Krzysztof", sizeof myName);
  mBartek.setName("Bartek"); mOla.setName("Ola");
  auto tickAll = [&](int ms) { for (int i = 0; i < ms; i += 10) { fakeNow() += 10; net->tick(fakeNow()); mBartek.tick(fakeNow()); mOla.tick(fakeNow()); sess->tick(fakeNow()); } };
  tickAll(8000);
  // "Ola" przyszla przez 2 przekazniki: wstrzyknij pakiet z hops=2
  { uint8_t pk[mesh::MAX_PKT]; int n = 0; pk[n++] = mesh::MAGIC; pk[n++] = 1; pk[n++] = 2;
    uint32_t src = 0xA2, dst = mesh::BROADCAST;
    for (int i = 0; i < 4; i++) pk[n++] = src >> (8 * i);
    for (int i = 0; i < 4; i++) pk[n++] = dst >> (8 * i);
    pk[n++] = 0x11; pk[n++] = 0x22; pk[n++] = mesh::TYPE_HELLO;
    memcpy(pk + n, "Ola", 3); n += 3;
    me.inbox.emplace_back(pk, pk + n); }
  tickAll(100);
  lobbySel = 0;
  scene("1_lobby");

  editing = true; strcpy(editBuf, "Krzysztof"); editLen = 9;
  scene("2_edycja_nazwy");
  editing = false;

  // zaproszenie przychodzace: Bartek zaprasza nas
  mBartek.send(0x4A3F21, game::INVITE, (const uint8_t*)"\x34\x12", 2);
  tickAll(2000);
  scene("3_zaproszenie");
  sess->accept(fakeNow());
  tickAll(100);
  screen = GAME; selLen = 0; curR = 5; curC = 1;
  scene("4_start_gry");  // czarne - widok obrocony

  // dalsza partia: losowe ruchy obu stron na lokalnej planszy
  srand(5);
  for (int i = 0; i < 14; i++) {
    chk::Move mv[chk::MAX_MOVES]; int n = sess->board.legalMoves(mv);
    if (!n) break;
    chk::Move m = mv[rand() % n];
    if (sess->board.turn == sess->mySide) sess->playMove(m, fakeNow()); else sess->board.apply(m);
  }
  while (sess->board.turn != sess->mySide) { chk::Move mv[chk::MAX_MOVES]; int n = sess->board.legalMoves(mv); if (!n) break; sess->board.apply(mv[0]); }
  selLen = 0; curR = 4; curC = 3;
  scene("5_twoj_ruch");
  // wybierz pierwszy mozliwy pionek
  { chk::Move mv[chk::MAX_MOVES]; int n = sess->board.legalMoves(mv);
    if (n) { selPath[0] = mv[0].path[0]; selLen = 1;
      for (int vr = 0; vr < 8; vr++) for (int vc = 0; vc < 8; vc++) if (sqAt(vr, vc) == mv[0].path[1]) { curR = vr; curC = vc; } } }
  scene("6_wybrany_pionek");
  selLen = 0; confirmResign = true;
  scene("7_poddanie");
  confirmResign = false;
  sess->state = game::Session::OVER; sess->result = game::Session::WON; sess->notice = "Wygrales!";
  scene("8_koniec");
}
