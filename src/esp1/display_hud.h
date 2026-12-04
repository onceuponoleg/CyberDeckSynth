#pragma once
#include <Arduino.h>
#include "tft_st7789.h"
#include "sequencer.h"
#include "protocol.h"

class SmartHud {
public:
    void begin(TftST7789* display) {
        tft_ = display;
        tft_->begin();
        showBootSplash();
        drawBaseLayout();
    }

    uint8_t cycleViewMode() {
        viewMode_ = (viewMode_ + 1) % 3;
        dashInit_ = false;
        return viewMode_;
    }

    uint8_t viewMode() const { return viewMode_; }

    // Запуск 3-кадровой визуальной вспышки при срабатывании Auto-Drop
    void triggerDropStrobe(uint16_t accentCol) {
        strobeCol_    = accentCol;
        strobeStage_  = 1;
        strobeNextMs_ = millis();
    }

    void tickStrobe() {
        if (strobeStage_ == 0) return;
        uint32_t now = millis();
        if ((int32_t)(now - strobeNextMs_) < 0) return;

        if (strobeStage_ == 1) {
            drawStrobeFrames(COL_WHITE);
            for (uint8_t i = 0; i < 16; i++) {
                tft_->fillRect(8 + i * 19, 152, 16, 14, COL_WHITE);
            }
            tft_->fillRect(196, 3, 44, 18, COL_WHITE);
            tft_->drawText(200, 7, "DRP", COL_BG, COL_WHITE, 2);

            strobeStage_  = 2;
            strobeNextMs_ = now + 65;
        } else if (strobeStage_ == 2) {
            drawStrobeFrames(strobeCol_);
            for (uint8_t i = 0; i < 16; i++) {
                tft_->fillRect(8 + i * 19, 152, 16, 14, strobeCol_);
            }
            tft_->fillRect(196, 3, 44, 18, strobeCol_);
            tft_->drawText(200, 7, "DRP", COL_BG, strobeCol_, 2);

            strobeStage_  = 3;
            strobeNextMs_ = now + 95;
        } else {
            tft_->drawRect(4, 26,  312, 124, COL_BG);
            tft_->drawRect(5, 27,  310, 122, COL_BG);
            tft_->drawRect(6, 28,  308, 120, COL_BORDER);
            tft_->drawRect(7, 29,  306, 118, COL_BG);

            tft_->drawRect(4, 170, 312, 66,  COL_BG);
            tft_->drawRect(5, 171, 310, 64,  COL_BG);
            tft_->drawRect(6, 172, 308, 62,  COL_BORDER);
            tft_->drawRect(7, 173, 306, 60,  COL_BG);

            for (uint8_t i = 0; i < 16; i++) {
                tft_->fillRect(8 + i * 19, 152, 16, 14, (i % 4 == 0) ? COL_BORDER : COL_PANEL);
            }
            tft_->fillRect(196, 3, 44, 18, COL_PANEL);

            pStep_       = 255;
            pBar_        = 255;
            if (!popupActive_) dashInit_ = false;
            strobeStage_ = 0;
        }
    }

    void updateTopBar(const ControlSnapshot& c, uint8_t rootMidi, int8_t chordSemi,
                      uint8_t bar, bool e2Online, bool i2sOk) {
        if (strobeStage_ != 0) return;

        int note = (int)rootMidi + (int)chordSemi;
        while (note < 0) note += 12;
        uint8_t noteIdx = (uint8_t)(note % 12);
        uint8_t bar8    = (uint8_t)(bar & 7);

        if (c.genre != pGenre_ || c.mood != pMood_ || c.eng != pEng_ ||
            c.bpm != pBpm_ || noteIdx != pNote_ || bar8 != pBar_) {
            pGenre_ = c.genre; pMood_ = c.mood; pEng_ = c.eng;
            pBpm_   = c.bpm;   pNote_ = noteIdx; pBar_ = bar8;

            static const char*    G_TXT[3]  = {"TECH", "SYNT", "CYBR"};
            static const uint16_t G_COL[3]  = {COL_ORANGE, COL_MAGENTA, COL_CYAN};
            static const char*    E_TXT[3]  = {"SAW", "ACD", "PLK"};
            static const char*    NOTES[12] = {"C ", "C#", "D ", "D#", "E ", "F ", "F#", "G ", "G#", "A ", "A#", "B "};

            tft_->fillRect(6, 3, 54, 18, G_COL[c.genre % 3]);
            tft_->drawText(9, 7, G_TXT[c.genre % 3], COL_BG, G_COL[c.genre % 3], 2);

            char me[10];
            snprintf(me, sizeof(me), "%s %s", c.mood ? "MYS" : "DRK", E_TXT[c.eng % 3]);
            tft_->drawText(66, 7, me, COL_WHITE, COL_PANEL, 2);

            char bpmStr[6];
            snprintf(bpmStr, sizeof(bpmStr), "%03d", c.bpm);
            tft_->drawText(156, 7, bpmStr, COL_YELLOW, COL_PANEL, 2);

            char chStr[6];
            snprintf(chStr, sizeof(chStr), "%s%u", NOTES[noteIdx], (unsigned)(bar8 + 1));
            uint16_t chCol = (bar8 == 7) ? COL_ORANGE : ((bar8 >= 4) ? COL_YELLOW : COL_CYAN);
            tft_->drawText(198, 7, chStr, chCol, COL_PANEL, 2);
        }

        if (e2Online != pE2_ || i2sOk != pI2s_) {
            pE2_  = e2Online;
            pI2s_ = i2sOk;

            uint16_t cE2  = e2Online ? COL_GREEN : COL_RED;
            uint16_t cI2s = (e2Online && i2sOk) ? COL_GREEN : COL_RED;

            tft_->fillRect(244, 4, 28, 16, cE2);
            tft_->drawText(252, 9, "E2", COL_BG, cE2, 1);

            tft_->fillRect(276, 4, 36, 16, cI2s);
            tft_->drawText(285, 9, "I2S", COL_BG, cI2s, 1);
        }
    }

    void showPopup(const char* cat, const char* title, const char* valStr,
                   const char* sub, uint8_t pct, uint16_t col, uint16_t durMs = 1800) {
        if (pct > 100) pct = 100;
        bool sameCard = popupActive_ && (strcmp(popTitle_, title) == 0);

        if (!sameCard) {
            tft_->fillRect(8, 30, 304, 116, COL_BG);
            tft_->fillRect(8, 30, 304, 14, COL_PANEL);
            tft_->drawText(14, 34, cat, col, COL_PANEL, 1);

            tft_->drawText(14, 50, title, col, COL_BG, 3);
            strncpy(popTitle_, title, sizeof(popTitle_) - 1);
            popTitle_[sizeof(popTitle_) - 1] = 0;
            popSub_[0] = 0;
            popVal_[0] = 0;
            popSegs_   = 255;
        }

        if (strcmp(popVal_, valStr) != 0) {
            strncpy(popVal_, valStr, sizeof(popVal_) - 1);
            popVal_[sizeof(popVal_) - 1] = 0;
            tft_->fillRect(204, 48, 104, 20, COL_BG);
            tft_->drawText(208, 50, popVal_, COL_WHITE, COL_BG, 3);
        }

        if (strcmp(popSub_, sub) != 0) {
            strncpy(popSub_, sub, sizeof(popSub_) - 1);
            popSub_[sizeof(popSub_) - 1] = 0;
            tft_->fillRect(14, 78, 292, 16, COL_BG);
            tft_->drawText(14, 80, popSub_, COL_GRAY, COL_BG, 2);
        }

        uint8_t segs = (uint8_t)(((uint16_t)pct * 20 + 50) / 100);
        if (segs != popSegs_ || !sameCard) {
            popSegs_ = segs;
            for (uint8_t i = 0; i < 20; i++) {
                uint16_t sx = 14 + i * 14 + (i / 5) * 2;
                uint16_t sc = (i < segs) ? col : COL_PANEL;
                tft_->fillRect(sx, 106, 11, 24, sc);
            }
        }

        popupActive_   = true;
        popupExpireMs_ = millis() + durMs;
    }

    void tickViewport(const ControlSnapshot& c, uint8_t drv, const Msg2To1& e2) {
        if (strobeStage_ != 0) return;

        if (popupActive_) {
            if ((int32_t)(millis() - popupExpireMs_) < 0) return;
            popupActive_ = false;
            dashInit_    = false;
        }

        if (viewMode_ == 1) {
            renderSpectrum(c, drv, e2);
            return;
        }
        if (viewMode_ == 2) {
            renderScope(c, drv, e2);
            return;
        }

        // ---------------- РЕЖИМ 0: КОКПИТ ПАРАМЕТРОВ ----------------
        if (!dashInit_) {
            tft_->fillRect(8, 30, 304, 116, COL_BG);
            tft_->fillRect(159, 32, 2, 112, COL_BORDER);

            tft_->drawText(14,  34, "01-02 SYNTH", COL_CYAN,  COL_BG, 1);
            tft_->drawText(168, 34, "03 WARP FX",  COL_GREEN, COL_BG, 1);

            static const char* L_LBL[6] = {"CUT", "GRW", "TMB", "BET", "DNS", "TNS"};
            for (int i = 0; i < 6; i++) {
                tft_->drawText(14, 46 + i * 12, L_LBL[i], COL_GRAY, COL_BG, 1);
                dLeft_[i] = 255;
            }
            static const char* R_LBL[4] = {"SHM", "ECH", "PMP", "GHS"};
            for (int i = 0; i < 4; i++) {
                tft_->drawText(168, 46 + i * 12, R_LBL[i], COL_GRAY, COL_BG, 1);
                dRight_[i] = 255;
            }

            dFlags_   = 0xFFFF;
            dBtnMask_ = 255;
            dSpFx_    = 255;
            dashInit_ = true;
        }

        uint8_t lVals[6] = {
            (uint8_t)c.cut, (uint8_t)c.growl, (uint8_t)c.timb,
            (uint8_t)c.beat, (uint8_t)c.dens, (uint8_t)c.tens
        };
        static const uint16_t L_COLS[6] = {COL_CYAN, COL_ORANGE, COL_MAGENTA, COL_YELLOW, COL_GREEN, COL_CYAN};
        for (int i = 0; i < 6; i++) {
            if (lVals[i] != dLeft_[i]) {
                dLeft_[i] = lVals[i];
                tft_->drawBar(38, 46 + i * 12, 114, 7, lVals[i], L_COLS[i], COL_PANEL);
            }
        }

        uint8_t rVals[4] = {e2.shim, e2.echo, e2.pump, e2.ghost};
        static const uint16_t R_COLS[4] = {COL_CYAN, COL_GREEN, COL_YELLOW, COL_MAGENTA};
        for (int i = 0; i < 4; i++) {
            if (rVals[i] != dRight_[i]) {
                dRight_[i] = rVals[i];
                tft_->drawBar(192, 46 + i * 12, 114, 7, rVals[i], R_COLS[i], COL_PANEL);
            }
        }

        bool autoDrone = (c.dkill != 0 && c.shim >= 25);
        uint8_t dejaZone = (c.deja <= 15) ? 0 : ((c.deja <= 65) ? 1 : 2);
        uint16_t flags = (drv ? 1 : 0) | (c.dkill ? 2 : 0) |
                         ((uint16_t)(c.oct + 1) << 2) | ((uint16_t)dejaZone << 4) |
                         (c.arpHold ? 64 : 0) | (c.soloHold ? 128 : 0) |
                         (c.fillHold ? 256 : 0) | (autoDrone ? 512 : 0);
        if (flags != dFlags_) {
            dFlags_ = flags;
            tft_->fillRect(14, 122, 30, 18, drv ? COL_RED : COL_PANEL);
            tft_->drawText(20, 128, "DRV", drv ? COL_WHITE : COL_GRAY, drv ? COL_RED : COL_PANEL, 1);

            if (c.fillHold) {
                tft_->fillRect(48, 122, 34, 18, COL_ORANGE);
                tft_->drawText(53, 128, "FILL", COL_BG, COL_ORANGE, 1);
            } else if (c.soloHold) {
                tft_->fillRect(48, 122, 34, 18, COL_CYAN);
                tft_->drawText(53, 128, "SOLO", COL_BG, COL_CYAN, 1);
            } else if (autoDrone) {
                tft_->fillRect(48, 122, 34, 18, COL_CYAN);
                tft_->drawText(56, 128, "DRN", COL_BG, COL_CYAN, 1);
            } else {
                tft_->fillRect(48, 122, 34, 18, c.dkill ? COL_ORANGE : COL_PANEL);
                tft_->drawText(54, 128, c.dkill ? "MUTE" : "DRM", c.dkill ? COL_BG : COL_GRAY,
                               c.dkill ? COL_ORANGE : COL_PANEL, 1);
            }

            char octS[5]; snprintf(octS, sizeof(octS), "O%+d", c.oct);
            tft_->fillRect(86, 122, 28, 18, (c.oct != 0) ? COL_CYAN : COL_PANEL);
            tft_->drawText(91, 128, octS, (c.oct != 0) ? COL_BG : COL_GRAY,
                           (c.oct != 0) ? COL_CYAN : COL_PANEL, 1);

            if (c.arpHold) {
                tft_->fillRect(118, 122, 34, 18, COL_MAGENTA);
                tft_->drawText(125, 128, "ARP", COL_WHITE, COL_MAGENTA, 1);
            } else {
                static const char* DJ_S[3] = {"LCK", "VAR", "LOP"};
                uint16_t dCol = (dejaZone == 0) ? COL_PANEL : ((dejaZone == 1) ? COL_YELLOW : COL_MAGENTA);
                tft_->fillRect(118, 122, 34, 18, dCol);
                tft_->drawText(125, 128, DJ_S[dejaZone], (dejaZone == 0) ? COL_GRAY : COL_BG, dCol, 1);
            }
        }

        // Строка статусов: стиль ARP (A:MEL/POL/TRM) + FLAVOR (STD/ETH/BRN) + FX/DRY
        uint8_t spFx = (uint8_t)((c.arpStyle & 3) |
                                 ((c.flavor & 3) << 2) |
                                 ((e2.fxoff ? 1 : 0) << 4) |
                                 ((c.arpHold ? 1 : 0) << 5));
        if (spFx != dSpFx_) {
            dSpFx_ = spFx;

            static const char* AR_TXT[3] = {"A:MEL", "A:POL", "A:TRM"};
            uint16_t arBg = c.arpHold ? COL_MAGENTA : COL_PANEL;
            uint16_t arFg = c.arpHold ? COL_WHITE   : COL_YELLOW;
            tft_->fillRect(168, 98, 37, 18, arBg);
            tft_->drawText(172, 105, AR_TXT[c.arpStyle % 3], arFg, arBg, 1);

            static const char* FL_TXT[3] = {"STD", "ETH", "BRN"};
            uint8_t fl = c.flavor % 3;
            uint16_t flBg = (fl == 0) ? COL_PANEL : ((fl == 1) ? COL_CYAN : COL_ORANGE);
            uint16_t flFg = (fl == 0) ? COL_GRAY  : COL_BG;
            tft_->fillRect(208, 98, 36, 18, flBg);
            tft_->drawText(217, 105, FL_TXT[fl], flFg, flBg, 1);

            uint16_t fxBg = e2.fxoff ? COL_ORANGE : COL_GREEN;
            tft_->fillRect(248, 98, 58, 18, fxBg);
            tft_->drawText(257, 102, e2.fxoff ? "DRY" : "FX ", COL_BG, fxBg, 2);
        }

        if (e2.btn_mask != dBtnMask_) {
            dBtnMask_ = e2.btn_mask;
            static const char* B_LBL[4] = {"STT", "STP", "RIS", "VOX"};
            static const uint8_t B_MSK[4] = {MASK_BTN_STUT, MASK_BTN_STOP, MASK_BTN_RISE, MASK_BTN_VOX};
            for (int i = 0; i < 4; i++) {
                bool on = (e2.btn_mask & B_MSK[i]) != 0;
                uint16_t x  = 168 + i * 35;
                uint16_t bg = on ? COL_RED : COL_PANEL;
                uint16_t fg = on ? COL_WHITE : COL_GRAY;
                tft_->fillRect(x, 122, 33, 18, bg);
                tft_->drawText(x + 7, 128, B_LBL[i], fg, bg, 1);
            }
        }
    }

    void updateStep(uint8_t activeStep, const ControlSnapshot& c) {
        if (strobeStage_ != 0) return;
        if (activeStep == pStep_) return;
        if (pStep_ < 16) {
            uint16_t px = 8 + pStep_ * 19;
            tft_->fillRect(px, 152, 16, 14, (pStep_ % 4 == 0) ? COL_BORDER : COL_PANEL);
        }
        uint16_t ax  = 8 + activeStep * 19;
        uint16_t col = c.fillHold ? COL_ORANGE : (c.arpHold ? COL_MAGENTA :
                       (c.genre == 0 ? COL_ORANGE : (c.genre == 1 ? COL_MAGENTA : COL_CYAN)));
        tft_->fillRect(ax, 152, 16, 14, col);
        pStep_ = activeStep;
    }

    void updateBottomStrip(const Msg2To1& e2) {
        if (strobeStage_ != 0) return;

        if (e2.eq_low != pLow_) {
            pLow_ = e2.eq_low;
            tft_->drawBar(34, 179, 118, 10, pLow_, COL_ORANGE, COL_PANEL);
        }
        if (e2.eq_mid != pMid_) {
            pMid_ = e2.eq_mid;
            tft_->drawBar(184, 179, 122, 10, pMid_, COL_YELLOW, COL_PANEL);
        }
        if (e2.eq_high != pHigh_) {
            pHigh_ = e2.eq_high;
            tft_->drawBar(34, 195, 118, 10, pHigh_, COL_CYAN, COL_PANEL);
        }
        if (e2.volume != pVol_) {
            pVol_ = e2.volume;
            tft_->drawBar(184, 195, 122, 10, pVol_, COL_GREEN, COL_PANEL);
        }

        uint8_t segs = (uint8_t)(((uint16_t)e2.vu_peak * 24 + 50) / 100);
        if (segs > 24) segs = 24;

        uint32_t now = millis();
        if (segs >= vuPeakSeg_) {
            vuPeakSeg_ = segs;
            vuPeakHoldMs_ = now + 450;
        } else if (vuPeakSeg_ > 0 && now > vuPeakHoldMs_) {
            vuPeakSeg_--;
            vuPeakHoldMs_ = now + 70;
        }

        if (segs != pVuSegs_ || vuPeakSeg_ != pVuPeakSeg_) {
            for (uint8_t i = 0; i < 24; i++) {
                uint16_t col = COL_PANEL;
                if (vuPeakSeg_ > 0 && i == (vuPeakSeg_ - 1)) {
                    col = COL_WHITE;
                } else if (i < segs) {
                    col = (i >= 20) ? COL_RED : ((i >= 14) ? COL_YELLOW : COL_GREEN);
                }
                if (col != vuCache_[i]) {
                    vuCache_[i] = col;
                    tft_->fillRect(42 + i * 11, 213, 9, 13, col);
                }
            }
            pVuSegs_    = segs;
            pVuPeakSeg_ = vuPeakSeg_;
        }
    }

private:
    static constexpr uint16_t VIZ_X = 8;
    static constexpr uint16_t VIZ_Y = 44;
    static constexpr uint16_t VIZ_W = 304;
    static constexpr uint16_t VIZ_H = 100;
    static constexpr uint16_t STRIP_H = 20;

    void drawStrobeFrames(uint16_t col) {
        tft_->drawRect(4, 26,  312, 124, col);
        tft_->drawRect(5, 27,  310, 122, col);
        tft_->drawRect(6, 28,  308, 120, col);
        tft_->drawRect(7, 29,  306, 118, col);
        tft_->drawRect(4, 170, 312, 66,  col);
        tft_->drawRect(5, 171, 310, 64,  col);
        tft_->drawRect(6, 172, 308, 62,  col);
        tft_->drawRect(7, 173, 306, 60,  col);
    }

    inline uint32_t nextVizRand() {
        vizRng_ = vizRng_ * 1664525u + 1013904223u;
        return vizRng_ >> 8;
    }

    inline void putPx(int x, int sy, uint16_t col) {
        if ((unsigned)x >= VIZ_W || (unsigned)sy >= STRIP_H) return;
        size_t idx = ((size_t)sy * VIZ_W + (size_t)x) * 2u;
        stripBuf_[idx]     = (uint8_t)(col >> 8);
        stripBuf_[idx + 1] = (uint8_t)(col & 0xFF);
    }

    void drawVizHeader(const char* title, const ControlSnapshot& c, uint8_t drv, const Msg2To1& e2) {
        bool stut  = ((e2.btn_mask & MASK_BTN_STUT) != 0) && !e2.fxoff;
        bool stop  = ((e2.btn_mask & MASK_BTN_STOP) != 0) && !e2.fxoff;
        bool drone = (c.dkill != 0 && c.shim >= 25);
        uint8_t stCode = stut ? 1 : (stop ? 2 : (drone ? 3 : (drv && !e2.fxoff ? 4 : 0)));

        if (!dashInit_) {
            tft_->fillRect(8, 30, 304, 116, COL_BG);
            tft_->fillRect(8, 30, 304, 13, COL_PANEL);
            tft_->drawText(14, 34, title, COL_CYAN, COL_PANEL, 1);
            vizHdrState_ = 255;
            dashInit_ = true;
        }
        if (stCode != vizHdrState_) {
            vizHdrState_ = stCode;
            tft_->fillRect(190, 30, 122, 13, COL_PANEL);
            if (stCode == 1) {
                tft_->fillRect(228, 31, 80, 11, COL_RED);
                tft_->drawText(234, 34, "STUT GLITCH", COL_WHITE, COL_RED, 1);
            } else if (stCode == 2) {
                tft_->fillRect(234, 31, 74, 11, COL_YELLOW);
                tft_->drawText(241, 34, "STOP HOLD", COL_BG, COL_YELLOW, 1);
            } else if (stCode == 3) {
                tft_->fillRect(234, 31, 74, 11, COL_CYAN);
                tft_->drawText(241, 34, "AUTO DRONE", COL_BG, COL_CYAN, 1);
            } else if (stCode == 4) {
                tft_->fillRect(244, 31, 64, 11, COL_RED);
                tft_->drawText(251, 34, "DRIVE ON", COL_WHITE, COL_RED, 1);
            } else {
                tft_->drawText(224, 34, "TAP+O+ VIEW", COL_GRAY, COL_PANEL, 1);
            }
        }
    }

    void renderSpectrum(const ControlSnapshot& c, uint8_t drv, const Msg2To1& e2) {
        drawVizHeader("VIZ 2/3 : SPECTRUM 16", c, drv, e2);

        bool stut = ((e2.btn_mask & MASK_BTN_STUT) != 0) && !e2.fxoff;
        bool stop = ((e2.btn_mask & MASK_BTN_STOP) != 0) && !e2.fxoff;

        uint8_t barH[16];
        for (int b = 0; b < 16; b++) {
            uint8_t v = e2.spec[b];
            if (v > 100) v = 100;
            if (!stop) {
                if (v >= specPeak_[b]) specPeak_[b] = v;
                else if (specPeak_[b] > 2) specPeak_[b] -= 2;
                else specPeak_[b] = 0;
                specHold_[b] = v;
            }
            barH[b] = (uint8_t)(((uint16_t)specHold_[b] * (VIZ_H - 4)) / 100);
        }

        uint16_t baseCol = (c.genre == 0) ? COL_ORANGE : ((c.genre == 1) ? COL_MAGENTA : COL_CYAN);
        if (stop) baseCol = COL_CYAN;

        for (int s = 0; s < 5; s++) {
            memset(stripBuf_, 0, sizeof(stripBuf_));
            int y0 = s * STRIP_H;

            int tearX = stut ? ((int)(nextVizRand() % 49) - 24) : 0;
            int noiseRow = (stut && (nextVizRand() % 3 == 0)) ? (int)(nextVizRand() % STRIP_H) : -1;

            for (int sy = 0; sy < STRIP_H; sy++) {
                int y = y0 + sy;
                bool segGap = ((y & 3) == 0);
                bool gridH  = (y == 25 || y == 50 || y == 75);

                if (sy == noiseRow) {
                    uint16_t nc = (nextVizRand() & 1) ? COL_RED : COL_WHITE;
                    int xA = (int)(nextVizRand() % 180);
                    int xL = 30 + (int)(nextVizRand() % 110);
                    for (int x = xA; x < xA + xL && x < VIZ_W; x++) putPx(x, sy, nc);
                    continue;
                }

                for (int x = 0; x < VIZ_W; x++) {
                    if (gridH && ((x & 3) == 0)) putPx(x, sy, COL_GRID);

                    int sx = x + tearX;
                    if (sx < 0) sx += VIZ_W;
                    else if (sx >= VIZ_W) sx -= VIZ_W;

                    int b = sx / 19;
                    int bx = sx - b * 19;
                    if (b < 0 || b >= 16 || bx < 2 || bx >= 17) continue;

                    int topY  = (VIZ_H - 1) - barH[b];
                    int peakY = (VIZ_H - 2) - (int)(((uint16_t)specPeak_[b] * (VIZ_H - 4)) / 100);

                    if (y >= peakY && y <= peakY + 1 && specPeak_[b] > 2) {
                        putPx(x, sy, stop ? COL_YELLOW : COL_WHITE);
                    } else if (!segGap && y >= topY) {
                        uint16_t col;
                        if (stop) {
                            col = (y < 30) ? COL_YELLOW : COL_BORDER;
                        } else if (stut && ((nextVizRand() & 7) == 0)) {
                            col = COL_RED;
                        } else if (y < 22) {
                            col = COL_RED;
                        } else if (y < 48) {
                            col = COL_YELLOW;
                        } else {
                            col = baseCol;
                        }
                        putPx(x, sy, col);
                    }
                }
            }
            tft_->pushBytes(VIZ_X, VIZ_Y + y0, VIZ_W, STRIP_H, stripBuf_, sizeof(stripBuf_));
        }
    }

    void renderScope(const ControlSnapshot& c, uint8_t drv, const Msg2To1& e2) {
        drawVizHeader("VIZ 3/3 : CYBER SCOPE", c, drv, e2);

        bool stut = ((e2.btn_mask & MASK_BTN_STUT) != 0) && !e2.fxoff;
        bool stop = ((e2.btn_mask & MASK_BTN_STOP) != 0) && !e2.fxoff;

        int16_t waveY[VIZ_W];
        for (int x = 0; x < VIZ_W; x++) {
            int32_t pos256 = (x * 31 * 256) / (VIZ_W - 1);
            int idx  = pos256 >> 8;
            int frac = pos256 & 255;
            if (idx >= 31) { idx = 31; frac = 0; }
            int v0 = e2.wave[idx];
            int v1 = (idx < 31) ? e2.wave[idx + 1] : v0;
            int v  = v0 + (((v1 - v0) * frac) >> 8);
            int y  = 50 - (v * 44) / 100;
            if (y < 3) y = 3;
            if (y > VIZ_H - 4) y = VIZ_H - 4;
            waveY[x] = (int16_t)y;
        }

        uint16_t glowCol = stop ? COL_YELLOW : ((drv && !e2.fxoff) ? COL_MAGENTA :
                           ((c.genre == 0) ? COL_ORANGE : ((c.genre == 1) ? COL_MAGENTA : COL_CYAN)));
        uint16_t coreCol = stop ? COL_ORANGE : COL_WHITE;

        for (int s = 0; s < 5; s++) {
            memset(stripBuf_, 0, sizeof(stripBuf_));
            int y0 = s * STRIP_H;
            int y1 = y0 + STRIP_H - 1;

            for (int sy = 0; sy < STRIP_H; sy++) {
                int y = y0 + sy;
                if (y == 50) {
                    for (int x = 0; x < VIZ_W; x += 2) putPx(x, sy, COL_BORDER);
                } else if (y == 25 || y == 75) {
                    for (int x = 0; x < VIZ_W; x += 4) putPx(x, sy, COL_GRID);
                }
                if ((y & 3) == 0) {
                    for (int vx = 38; vx < VIZ_W; vx += 38) putPx(vx, sy, COL_GRID);
                }
            }

            int tearX = stut ? ((int)(nextVizRand() % 53) - 26) : 0;

            for (int x = 0; x < VIZ_W; x++) {
                int sx = x + tearX;
                if (sx < 0) sx += VIZ_W;
                else if (sx >= VIZ_W) sx -= VIZ_W;

                int ya = waveY[sx];
                int yb = (sx > 0) ? waveY[sx - 1] : ya;
                int lo = (ya < yb) ? ya : yb;
                int hi = (ya > yb) ? ya : yb;

                if (stut) {
                    int gx = (sx + 7) % VIZ_W;
                    int gy = waveY[gx] + ((s & 1) ? -2 : 2);
                    if (gy >= y0 && gy <= y1) putPx(x, gy - y0, COL_RED);
                }

                int glo = lo - 1;
                int ghi = hi + 1;
                if (ghi >= y0 && glo <= y1) {
                    if (glo < y0) glo = y0;
                    if (ghi > y1) ghi = y1;
                    for (int y = glo; y <= ghi; y++) putPx(x, y - y0, glowCol);
                }

                if (hi >= y0 && lo <= y1) {
                    int clo = (lo < y0) ? y0 : lo;
                    int chi = (hi > y1) ? y1 : hi;
                    for (int y = clo; y <= chi; y++) putPx(x, y - y0, coreCol);
                }
            }

            if (stut && (nextVizRand() % 2 == 0)) {
                int nr = (int)(nextVizRand() % STRIP_H);
                int xA = (int)(nextVizRand() % 200);
                int xL = 24 + (int)(nextVizRand() % 90);
                uint16_t nc = (nextVizRand() & 1) ? COL_CYAN : COL_RED;
                for (int x = xA; x < xA + xL && x < VIZ_W; x++) putPx(x, nr, nc);
            }

            tft_->pushBytes(VIZ_X, VIZ_Y + y0, VIZ_W, STRIP_H, stripBuf_, sizeof(stripBuf_));
        }
    }

    void showBootSplash() {
        tft_->fillRect(0, 0, TFT_W, TFT_H, COL_BG);
        tft_->drawRect(18, 42, 284, 152, COL_CYAN);
        tft_->drawRect(22, 46, 276, 144, COL_BORDER);

        tft_->drawText(70,  70,  "CYBER-DECK",            COL_CYAN,    COL_BG, 3);
        tft_->drawText(100, 102, "V3.4 MIXER",            COL_MAGENTA, COL_BG, 2);
        tft_->drawText(97,  124, "SAW + ACD + PLK + MIX", COL_GRAY,    COL_BG, 1);

        tft_->drawRect(58, 146, 204, 14, COL_BORDER);
        for (uint8_t i = 0; i <= 20; i++) {
            tft_->fillRect(60, 148, i * 10, 10, (i > 15) ? COL_GREEN : COL_CYAN);
            delay(22);
        }
        delay(120);
    }

    void drawBaseLayout() {
        tft_->fillRect(0, 0, TFT_W, TFT_H, COL_BG);
        tft_->fillRect(0, 0, TFT_W, 24, COL_PANEL);

        tft_->drawRect(6, 28,  308, 120, COL_BORDER);
        tft_->drawRect(6, 172, 308, 62,  COL_BORDER);

        for (uint8_t i = 0; i < 16; i++) {
            tft_->fillRect(8 + i * 19, 152, 16, 14, (i % 4 == 0) ? COL_BORDER : COL_PANEL);
        }

        tft_->drawText(14,  179, "L",  COL_ORANGE, COL_BG, 2);
        tft_->drawText(164, 179, "M",  COL_YELLOW, COL_BG, 2);
        tft_->drawText(14,  195, "H",  COL_CYAN,   COL_BG, 2);
        tft_->drawText(164, 195, "V",  COL_GREEN,  COL_BG, 2);
        tft_->drawText(14,  214, "VU", COL_CYAN,   COL_BG, 2);

        for (int i = 0; i < 24; i++) {
            vuCache_[i] = COL_PANEL;
            tft_->fillRect(42 + i * 11, 213, 9, 13, COL_PANEL);
        }
    }

    TftST7789* tft_ = nullptr;

    uint8_t pGenre_ = 255, pMood_ = 255, pEng_ = 255, pNote_ = 255, pBar_ = 255;
    int16_t pBpm_   = -1;
    bool    pE2_    = true, pI2s_ = true;

    bool     popupActive_   = false;
    uint32_t popupExpireMs_ = 0;
    char     popTitle_[16]  = {};
    char     popVal_[12]    = {};
    char     popSub_[24]    = {};
    uint8_t  popSegs_       = 255;

    uint8_t  strobeStage_  = 0;
    uint32_t strobeNextMs_ = 0;
    uint16_t strobeCol_    = COL_CYAN;

    uint8_t  viewMode_    = 0;
    uint8_t  vizHdrState_ = 255;
    uint8_t  specPeak_[16] = {0};
    uint8_t  specHold_[16] = {0};
    uint32_t vizRng_       = 0xC7B31234u;
    uint8_t  stripBuf_[VIZ_W * STRIP_H * 2];

    bool     dashInit_  = false;
    uint8_t  dLeft_[6]  = {255, 255, 255, 255, 255, 255};
    uint8_t  dRight_[4] = {255, 255, 255, 255};
    uint16_t dFlags_    = 0xFFFF;
    uint8_t  dBtnMask_  = 255;
    uint8_t  dSpFx_     = 255;

    uint8_t  pStep_ = 255;
    uint8_t  pLow_ = 255, pMid_ = 255, pHigh_ = 255, pVol_ = 255;
    uint8_t  pVuSegs_ = 255, pVuPeakSeg_ = 255, vuPeakSeg_ = 0;
    uint32_t vuPeakHoldMs_ = 0;
    uint16_t vuCache_[24] = {};
};