# lora_rcaby – Warcaby po LoRa Mesh (LilyGO T-Deck)

Warcaby 8x8 dla dwóch graczy, które działają przez LoRa. Sieć jest **mesh**: każdy T-Deck
przekazuje cudze pakiety dalej (flooding z TTL=7, deduplikacja, losowe opóźnienie retransmisji),
więc jeśli przeciwnik jest poza Twoim zasięgiem, ruchy skaczą przez inne węzły. Węzły
pośredniczące nie muszą grać – wystarczy, że mają ten firmware.

## Struktura
- `lib/checkers` – silnik gry (zasady rosyjskie: bicie obowiązkowe, damka lata, bicie wstecz).
- `lib/mesh` – protokół mesh niezależny od sprzętu (`mesh::Radio` to interfejs).
- `lib/session` – zaproszenia, ruchy z potwierdzeniami i retransmisją, poddanie.
- `src/` – firmware T-Deck: radio SX1262 (RadioLib), ekran (TFT_eSPI), klawiatura, trackball.
- `test/` – testy na PC (`cd test && make`): reguły + pełna partia przez łańcuch A–R1–R2–B
  ze stratą 30% pakietów.

## Budowanie
`pio run -t upload` (PlatformIO, env `t-deck`).

## Sterowanie
Trackball (obrót = kursor, klik = OK) albo klawiatura: `w/a/s/d` lub `i/j/k/l`, Enter/spacja = OK,
Backspace/`q` = wstecz, `n` w lobby = zmiana nazwy gracza (zapisywana w pamięci, rozgłaszana od razu). Lobby: wybierz gracza z listy (widać liczbę skoków) i zaproś.
W grze: OK na swoim pionku, potem na polu docelowym (przy biciu wielokrotnym klikaj kolejne pola),
Wstecz cofa wybór, a bez wyboru pyta o poddanie.

## Radio
Domyślnie 869.525 MHz (EU868), SF9/BW125, sync word 0x12 (prywatny, nie miesza się z Meshtastic).
Zmień w `src/config.h`.

## Status
Logika, mesh i sesja przetestowane na hoście. **Firmware pod T-Decka (`src/`) nie był jeszcze
kompilowany ani uruchamiany na sprzęcie** – możliwe poprawki: kolejność kolorów/inwersja ekranu,
piny, napięcie TCXO.
