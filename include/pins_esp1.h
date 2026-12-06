#pragma once
#include <Arduino.h>

// --- Display ST7789 V2.2 (320x240 landscape, SPI_MODE0, INVON, MADCTL=0x60) ---
// IMPORTANT: call gpio_reset_pin(TFT_DC) after SPI.begin(TFT_SCL, -1, TFT_SDA, -1)
constexpr uint8_t TFT_CS_PIN   = 10;
constexpr uint8_t TFT_SCL_PIN  = 11; // SCLK (swapped)
constexpr uint8_t TFT_SDA_PIN  = 12; // MOSI (swapped)
constexpr uint8_t TFT_DC_PIN   = 13;
constexpr uint8_t TFT_RST_PIN  = 14;

// --- Multiplexer CD74HC4067 ---
constexpr uint8_t MUX_SIG_PIN  = 8;
constexpr uint8_t MUX_S0_PIN   = 45;
constexpr uint8_t MUX_S1_PIN   = 9;
constexpr uint8_t MUX_S2_PIN   = 46;
constexpr uint8_t MUX_S3_PIN   = 0;

// CD74HC4067 channels (C08 is empty - do not poll)
constexpr uint8_t MUX_BTN_MUT    = 0;
constexpr uint8_t MUX_BTN_FILL   = 1;
constexpr uint8_t MUX_BTN_TAP    = 2;
constexpr uint8_t MUX_BTN_SEED   = 3;
constexpr uint8_t MUX_TOG_GENRE1 = 4;
constexpr uint8_t MUX_TOG_GENRE2 = 5;
constexpr uint8_t MUX_TOG_MOOD   = 6;  // 2-pos, INVERTED
constexpr uint8_t MUX_BTN_ARP    = 7;
constexpr uint8_t MUX_UNUSED_CH  = 8;
constexpr uint8_t MUX_TOG_DRV    = 9;  // 2-pos, NORMAL
constexpr uint8_t MUX_BTN_OCT_DN = 10;
constexpr uint8_t MUX_BTN_SOLO   = 11;
constexpr uint8_t MUX_BTN_OCT_UP = 12;
constexpr uint8_t MUX_TOG_ENG1   = 13;
constexpr uint8_t MUX_TOG_ENG2   = 14;
constexpr uint8_t MUX_TOG_DKILL  = 15; // 2-pos, INVERTED

constexpr bool TOG_MOOD_INV  = true;
constexpr bool TOG_DRV_INV   = false;
constexpr bool TOG_DKILL_INV = true;

// --- Encoders ESP #1 (A, B, dir: +1 normal / -1 inverted) ---
struct EncPinDef { uint8_t pinA; uint8_t pinB; int8_t dir; };
constexpr EncPinDef ENC_BPM   = { 1,  2,  1};
constexpr EncPinDef ENC_TENS  = { 3,  4, -1}; // INVERTED
constexpr EncPinDef ENC_DEJA  = { 5,  6,  1};
constexpr EncPinDef ENC_DENS  = { 7, 15,  1};
constexpr EncPinDef ENC_BEAT  = {16, 21,  1};
constexpr EncPinDef ENC_CUT   = {38, 39,  1};
constexpr EncPinDef ENC_GROWL = {47, 48, -1}; // INVERTED

// --- Inter-Board Bridge (ESP #1) ---
constexpr uint8_t UART_TX_PIN  = 17;
constexpr uint8_t UART_RX_PIN  = 18;
constexpr uint8_t I2S_DOUT_PIN = 40; // Slave TX -> ESP #2 GPIO 39
constexpr uint8_t I2S_BCK_PIN  = 41; // Slave IN
constexpr uint8_t I2S_WS_PIN   = 42; // Slave IN