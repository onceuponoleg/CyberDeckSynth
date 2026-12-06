#pragma once
#include <Arduino.h>
#include <SPI.h>
#include <driver/gpio.h>
#include "pins_esp1.h"

constexpr uint16_t TFT_W = 320;
constexpr uint16_t TFT_H = 240;

constexpr uint16_t COL_BG      = 0x0000;
constexpr uint16_t COL_GRID    = 0x1083;
constexpr uint16_t COL_PANEL   = 0x10A4;
constexpr uint16_t COL_BORDER  = 0x31A8;
constexpr uint16_t COL_WHITE   = 0xFFFF;
constexpr uint16_t COL_GRAY    = 0x8410;
constexpr uint16_t COL_CYAN    = 0x07FF;
constexpr uint16_t COL_GREEN   = 0x07E0;
constexpr uint16_t COL_YELLOW  = 0xFFE0;
constexpr uint16_t COL_ORANGE  = 0xFD20;
constexpr uint16_t COL_RED     = 0xF800;
constexpr uint16_t COL_MAGENTA = 0xF81F;

struct Glyph5x5 { char ch; uint8_t row[5]; };
static const Glyph5x5 FONT5X5[] = {
    {'0', {0x0E,0x11,0x11,0x11,0x0E}}, {'1', {0x04,0x0C,0x04,0x04,0x0E}},
    {'2', {0x1E,0x01,0x0E,0x10,0x1F}}, {'3', {0x1E,0x01,0x0E,0x01,0x1E}},
    {'4', {0x12,0x12,0x1F,0x02,0x02}}, {'5', {0x1F,0x10,0x1E,0x01,0x1E}},
    {'6', {0x0F,0x10,0x1E,0x11,0x0E}}, {'7', {0x1F,0x01,0x02,0x04,0x04}},
    {'8', {0x0E,0x11,0x0E,0x11,0x0E}}, {'9', {0x0E,0x11,0x0F,0x01,0x1E}},
    {'A', {0x0E,0x11,0x1F,0x11,0x11}}, {'B', {0x1E,0x11,0x1E,0x11,0x1E}},
    {'C', {0x0F,0x10,0x10,0x10,0x0F}}, {'D', {0x1E,0x11,0x11,0x11,0x1E}},
    {'E', {0x1F,0x10,0x1E,0x10,0x1F}}, {'F', {0x1F,0x10,0x1E,0x10,0x10}},
    {'G', {0x0F,0x10,0x17,0x11,0x0F}}, {'H', {0x11,0x11,0x1F,0x11,0x11}},
    {'I', {0x0E,0x04,0x04,0x04,0x0E}}, {'J', {0x01,0x01,0x01,0x11,0x0E}},
    {'K', {0x11,0x12,0x1C,0x12,0x11}}, {'L', {0x10,0x10,0x10,0x10,0x1F}},
    {'M', {0x11,0x1B,0x15,0x11,0x11}}, {'N', {0x11,0x19,0x15,0x13,0x11}},
    {'O', {0x0E,0x11,0x11,0x11,0x0E}}, {'P', {0x1E,0x11,0x1E,0x10,0x10}},
    {'Q', {0x0E,0x11,0x15,0x12,0x0D}}, {'R', {0x1E,0x11,0x1E,0x12,0x11}},
    {'S', {0x0F,0x10,0x0E,0x01,0x1E}}, {'T', {0x1F,0x04,0x04,0x04,0x04}},
    {'U', {0x11,0x11,0x11,0x11,0x0E}}, {'V', {0x11,0x11,0x11,0x0A,0x04}},
    {'W', {0x11,0x11,0x15,0x1B,0x11}}, {'X', {0x11,0x0A,0x04,0x0A,0x11}},
    {'Y', {0x11,0x0A,0x04,0x04,0x04}}, {'Z', {0x1F,0x02,0x04,0x08,0x1F}},
    {':', {0x00,0x04,0x00,0x04,0x00}}, {'/', {0x01,0x02,0x04,0x08,0x10}},
    {'-', {0x00,0x00,0x1F,0x00,0x00}}, {'%', {0x19,0x1A,0x04,0x0B,0x13}},
    {'.', {0x00,0x00,0x00,0x00,0x04}}, {'+', {0x00,0x04,0x0E,0x04,0x00}},
    {'#', {0x0A,0x1F,0x0A,0x1F,0x0A}}, {'_', {0x00,0x00,0x00,0x00,0x1F}},
    {' ', {0x00,0x00,0x00,0x00,0x00}}
};

class TftST7789 {
public:
    void begin() {
        SPI.begin(TFT_SCL_PIN, -1, TFT_SDA_PIN, -1);

        gpio_reset_pin((gpio_num_t)TFT_DC_PIN);
        gpio_reset_pin((gpio_num_t)TFT_CS_PIN);
        gpio_reset_pin((gpio_num_t)TFT_RST_PIN);
        pinMode(TFT_DC_PIN, OUTPUT);
        pinMode(TFT_CS_PIN, OUTPUT);
        pinMode(TFT_RST_PIN, OUTPUT);
        digitalWrite(TFT_CS_PIN, HIGH);
        digitalWrite(TFT_DC_PIN, HIGH);
        digitalWrite(TFT_RST_PIN, HIGH);

        digitalWrite(TFT_RST_PIN, LOW);  delay(40);
        digitalWrite(TFT_RST_PIN, HIGH); delay(140);

        cmd(0x01); delay(140);
        cmd(0x11); delay(120);
        cmd(0x3A); data(0x55);
        cmd(0x36); data(0x60);
        cmd(0x21);
        cmd(0x13); delay(10);
        cmd(0x29); delay(40);
        fillRect(0, 0, TFT_W, TFT_H, COL_BG);
    }

    void fillRect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t col) {
        if (w == 0 || h == 0 || x >= TFT_W || y >= TFT_H) return;
        if (x + w > TFT_W) w = TFT_W - x;
        if (y + h > TFT_H) h = TFT_H - y;
        setAddrWindow(x, y, x + w - 1, y + h - 1);

        uint8_t chunk[128];
        uint8_t hi = col >> 8, lo = col & 0xFF;
        for (int i = 0; i < 64; i++) { chunk[i * 2] = hi; chunk[i * 2 + 1] = lo; }

        uint32_t total = (uint32_t)w * (uint32_t)h;
        uint32_t blocks = total / 64, rem = total % 64;

        SPI.beginTransaction(SPISettings(20000000, MSBFIRST, SPI_MODE0));
        digitalWrite(TFT_DC_PIN, HIGH);
        digitalWrite(TFT_CS_PIN, LOW);
        while (blocks--) SPI.writeBytes(chunk, 128);
        if (rem > 0) SPI.writeBytes(chunk, rem * 2);
        digitalWrite(TFT_CS_PIN, HIGH);
        SPI.endTransaction();
    }

    // Fast blit of a pre-rendered RGB565 (big-endian) buffer in a single SPI transaction (zero flicker)
    void pushBytes(uint16_t x, uint16_t y, uint16_t w, uint16_t h, const uint8_t* data, size_t len) {
        if (w == 0 || h == 0 || x >= TFT_W || y >= TFT_H || !data || len == 0) return;
        setAddrWindow(x, y, x + w - 1, y + h - 1);
        SPI.beginTransaction(SPISettings(20000000, MSBFIRST, SPI_MODE0));
        digitalWrite(TFT_DC_PIN, HIGH);
        digitalWrite(TFT_CS_PIN, LOW);
        SPI.writeBytes(data, len);
        digitalWrite(TFT_CS_PIN, HIGH);
        SPI.endTransaction();
    }

    void drawRect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t col) {
        fillRect(x, y, w, 1, col);
        fillRect(x, y + h - 1, w, 1, col);
        fillRect(x, y, 1, h, col);
        fillRect(x + w - 1, y, 1, h, col);
    }

    void drawChar(uint16_t x, uint16_t y, char c, uint16_t fg, uint16_t bg, uint8_t sc) {
        if (sc < 1) sc = 1;
        if (sc > 4) sc = 4;
        uint16_t w = 6 * sc;
        uint16_t h = 5 * sc;
        if (x + w > TFT_W || y + h > TFT_H) return;

        c = toupper((unsigned char)c);
        const uint8_t* rows = FONT5X5[sizeof(FONT5X5) / sizeof(Glyph5x5) - 1].row;
        for (size_t i = 0; i < sizeof(FONT5X5) / sizeof(Glyph5x5); i++) {
            if (FONT5X5[i].ch == c) { rows = FONT5X5[i].row; break; }
        }

        uint8_t buf[960];
        uint8_t fHi = fg >> 8, fLo = fg & 0xFF;
        uint8_t bHi = bg >> 8, bLo = bg & 0xFF;
        size_t pos = 0;

        for (uint8_t r = 0; r < 5; r++) {
            uint8_t bits = rows[r];
            for (uint8_t sy = 0; sy < sc; sy++) {
                for (uint8_t col = 0; col < 6; col++) {
                    bool on = (col < 5) && ((bits & (0x10 >> col)) != 0);
                    uint8_t hi = on ? fHi : bHi;
                    uint8_t lo = on ? fLo : bLo;
                    for (uint8_t sx = 0; sx < sc; sx++) {
                        buf[pos++] = hi;
                        buf[pos++] = lo;
                    }
                }
            }
        }

        setAddrWindow(x, y, x + w - 1, y + h - 1);
        SPI.beginTransaction(SPISettings(20000000, MSBFIRST, SPI_MODE0));
        digitalWrite(TFT_DC_PIN, HIGH);
        digitalWrite(TFT_CS_PIN, LOW);
        SPI.writeBytes(buf, pos);
        digitalWrite(TFT_CS_PIN, HIGH);
        SPI.endTransaction();
    }

    void drawText(uint16_t x, uint16_t y, const char* s, uint16_t fg, uint16_t bg, uint8_t sc) {
        uint16_t cx = x;
        while (*s) { drawChar(cx, y, *s++, fg, bg, sc); cx += 6 * sc; }
    }

    void drawBar(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint8_t pct, uint16_t fg, uint16_t bg) {
        if (pct > 100) pct = 100;
        uint16_t fillW = (uint16_t)(((uint32_t)w * pct) / 100);
        if (fillW > 0) fillRect(x, y, fillW, h, fg);
        if (fillW < w) fillRect(x + fillW, y, w - fillW, h, bg);
    }

private:
    void setAddrWindow(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1) {
        uint8_t ca[4] = {(uint8_t)(x0 >> 8), (uint8_t)(x0 & 0xFF), (uint8_t)(x1 >> 8), (uint8_t)(x1 & 0xFF)};
        uint8_t ra[4] = {(uint8_t)(y0 >> 8), (uint8_t)(y0 & 0xFF), (uint8_t)(y1 >> 8), (uint8_t)(y1 & 0xFF)};
        cmd(0x2A); dataArr(ca, 4);
        cmd(0x2B); dataArr(ra, 4);
        cmd(0x2C);
    }
    void cmd(uint8_t c) {
        SPI.beginTransaction(SPISettings(20000000, MSBFIRST, SPI_MODE0));
        digitalWrite(TFT_DC_PIN, LOW);
        digitalWrite(TFT_CS_PIN, LOW);
        SPI.transfer(c);
        digitalWrite(TFT_CS_PIN, HIGH);
        SPI.endTransaction();
    }
    void data(uint8_t d) {
        SPI.beginTransaction(SPISettings(20000000, MSBFIRST, SPI_MODE0));
        digitalWrite(TFT_DC_PIN, HIGH);
        digitalWrite(TFT_CS_PIN, LOW);
        SPI.transfer(d);
        digitalWrite(TFT_CS_PIN, HIGH);
        SPI.endTransaction();
    }
    void dataArr(const uint8_t* arr, size_t len) {
        SPI.beginTransaction(SPISettings(20000000, MSBFIRST, SPI_MODE0));
        digitalWrite(TFT_DC_PIN, HIGH);
        digitalWrite(TFT_CS_PIN, LOW);
        SPI.writeBytes(arr, len);
        digitalWrite(TFT_CS_PIN, HIGH);
        SPI.endTransaction();
    }
};