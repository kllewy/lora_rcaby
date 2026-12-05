Wersja testowa v0.1 – warcaby 8x8 po LoRa mesh na LilyGO T-Deck.

**Pliki**
- `warcaby-tdeck-v0.1-merged.bin` – pełny obraz (bootloader + partycje + aplikacja), wgrywasz od adresu 0x0:
  `esptool --chip esp32s3 write-flash 0x0 warcaby-tdeck-v0.1-merged.bin` (T-Deck w trybie download: trzymaj trackball, włącz zasilanie).
- `warcaby-tdeck-v0.1-app.bin` – tylko aplikacja (offset 0x10000), do aktualizacji.

**Uwaga:** firmware kompiluje się, ale nie był jeszcze uruchamiany na sprzęcie (ekran, piny, TCXO do weryfikacji). Do gry potrzeba min. dwóch T-Decków; dodatkowe służą jako przekaźniki mesh.
