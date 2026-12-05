// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Krzysztof Lewandowski
#pragma once
// Piny LilyGO T-Deck
#define PIN_POWER_ON 10
#define PIN_SPI_SCK 40
#define PIN_SPI_MISO 38
#define PIN_SPI_MOSI 41
#define PIN_TFT_CS 12
#define PIN_TFT_BL 42
#define PIN_SD_CS 39
#define PIN_LORA_CS 9
#define PIN_LORA_DIO1 45
#define PIN_LORA_RST 17
#define PIN_LORA_BUSY 13
#define PIN_I2C_SDA 18
#define PIN_I2C_SCL 8
#define KB_ADDR 0x55
#define PIN_TB_UP 3
#define PIN_TB_DOWN 15
#define PIN_TB_LEFT 1
#define PIN_TB_RIGHT 2
#define PIN_TB_CLICK 0

// Radio. Domyslnie pasmo EU868 (PL): 869.525 MHz to podpasmo 10% duty cycle / 500 mW.
// Zmien, jesli grasz poza Europa. Prywatny sync word (0x12) - nie miesza sie z Meshtastic (0x2B).
#define LORA_FREQ_MHZ 869.525f
#define LORA_BW_KHZ 125.0f
#define LORA_SF 9
#define LORA_CR 5          // 4/5
#define LORA_SYNC 0x12
#define LORA_POWER_DBM 14
#define LORA_PREAMBLE 12
#define LORA_TCXO_V 1.8f   // T-Deck ma TCXO sterowany z DIO3
