#pragma once
#include <Arduino.h>

// --- Potentiometers ADC1 (all 4 inverted: 4095 - raw) ---
constexpr uint8_t POT_LOW_PIN  = 1;
constexpr uint8_t POT_MID_PIN  = 2;
constexpr uint8_t POT_HIGH_PIN = 3;
constexpr uint8_t POT_VOL_PIN  = 4;
constexpr bool    POTS_INV     = true;

// --- Encoders ESP #2 (A, B, dir: +1 normal / -1 inverted) ---
struct EncPinDef { uint8_t pinA; uint8_t pinB; int8_t dir; };
constexpr EncPinDef ENC_TIMB  = { 5,  6, -1}; // INVERTED
constexpr EncPinDef ENC_SHIM  = { 7,  8,  1};
constexpr EncPinDef ENC_ECHO  = { 9, 10,  1};
constexpr EncPinDef ENC_PUMP  = {11, 12,  1};
constexpr EncPinDef ENC_GHOST = {13, 14,  1};

// --- Red Buttons & Toggles ESP #2 ---
constexpr uint8_t BTN_STUT_PIN   = 15;
constexpr uint8_t BTN_RISE_PIN   = 16; // swapped with STOP
constexpr uint8_t BTN_STOP_PIN   = 21; // swapped with RISE
constexpr uint8_t BTN_VOX_PIN    = 38;

constexpr uint8_t TOG_FXOFF_PIN  = 45; // 2-pos, INVERTED
constexpr bool    TOG_FXOFF_INV  = true;
constexpr uint8_t TOG_SPACE1_PIN = 47; // 3-pos
constexpr uint8_t TOG_SPACE2_PIN = 48;

// --- Inter-Board Bridge & MAX98357A (ESP #2 Master) ---
constexpr uint8_t UART_TX_PIN  = 17;
constexpr uint8_t UART_RX_PIN  = 18;
constexpr uint8_t I2S_DIN_PIN  = 39; // RX from ESP #1 GPIO 40
constexpr uint8_t I2S_DOUT_PIN = 40; // TX to MAX98357A DIN
constexpr uint8_t I2S_BCK_PIN  = 41; // Master OUT
constexpr uint8_t I2S_WS_PIN   = 42; // Master OUT