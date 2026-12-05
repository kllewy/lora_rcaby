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

## Wgrywanie na T-Decka
Gotowe pliki są w `release/v0.1/` (oraz w Releases). Potrzebujesz kabla USB-C i narzędzia `esptool`
(`pip install esptool`).

1. Podłącz T-Decka kablem USB-C.
2. Wejdź w tryb download: **przytrzymaj klik trackballa**, włącz urządzenie (przełącznik zasilania) i puść.
   Port pojawi się jako `/dev/ttyACM0` (Linux), `/dev/cu.usbmodem*` (macOS) albo `COMx` (Windows).
3. Wgraj pełny obraz od adresu 0x0:
   ```
   esptool --chip esp32s3 --port /dev/ttyACM0 write-flash 0x0 release/v0.1/warcaby-tdeck-v0.1-merged.bin
   ```
4. Zrestartuj T-Decka (wyłącz i włącz zasilanie). Na ekranie pojawi się lobby z Twoją nazwą (`TD-XXXX`).

Aktualizacja samej aplikacji: `write-flash 0x10000 release/v0.1/warcaby-tdeck-v0.1-app.bin`.
Weryfikacja pobranych plików: `sha256sum -c release/v0.1/SHA256SUMS`.

Albo zbuduj ze źródeł: `pio run -t upload` (PlatformIO, env `t-deck`).

## Sterowanie
Trackball (obrót = kursor, klik = OK) albo klawiatura: `w/a/s/d` lub `i/j/k/l`, Enter/spacja = OK,
Backspace/`q` = wstecz, `n` w lobby = zmiana nazwy gracza (zapisywana w pamięci, rozgłaszana od razu). Lobby: wybierz gracza z listy (widać liczbę skoków) i zaproś.
W grze: OK na swoim pionku, potem na polu docelowym (przy biciu wielokrotnym klikaj kolejne pola),
Wstecz cofa wybór, a bez wyboru pyta o poddanie.

## Wygląd interfejsu
Podgląd wygenerowany z prawdziwego kodu GUI (`src/main.cpp`) na PC – układ jest wierny, ale czcionki
w T-Decku (TFT_eSPI) wyglądają trochę inaczej. Regeneracja: `tools/screenshots/` (`harness.cpp` + `render.py`).

![Podgląd](docs/podglad.png)

Pojedyncze ekrany: `docs/1_lobby.png` (lista graczy z liczbą skoków), `2_edycja_nazwy`, `3_zaproszenie`,
`4_start_gry` (czarne – plansza obrócona), `5_twoj_ruch` (zielone ramki = pionki z legalnym ruchem),
`6_wybrany_pionek`, `7_poddanie`, `8_koniec`.

## Radio
Domyślnie 869.525 MHz (EU868), SF9/BW125, sync word 0x12 (prywatny, nie miesza się z Meshtastic).
Zmień w `src/config.h`.

## Licencja
GPL-3.0-or-later – pełny tekst w pliku `LICENSE`. Projekt korzysta z bibliotek RadioLib (MIT) i TFT_eSPI (BSD), zgodnych z GPL.

## Status
Logika, mesh i sesja przetestowane na hoście. **Firmware pod T-Decka (`src/`) nie był jeszcze
kompilowany ani uruchamiany na sprzęcie** – możliwe poprawki: kolejność kolorów/inwersja ekranu,
piny, napięcie TCXO.
