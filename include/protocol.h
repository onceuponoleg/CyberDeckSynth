#pragma once
#include <Arduino.h>

constexpr uint32_t UART_BRIDGE_BAUD = 460800;

constexpr uint8_t MASK_BTN_STUT = (1 << 0);
constexpr uint8_t MASK_BTN_STOP = (1 << 1);
constexpr uint8_t MASK_BTN_RISE = (1 << 2);
constexpr uint8_t MASK_BTN_VOX  = (1 << 3);

enum Esp2EventId : uint8_t {
    EV2_NONE  = 0,
    EV2_TIMB  = 1,
    EV2_SHIM  = 2,
    EV2_ECHO  = 3,
    EV2_PUMP  = 4,
    EV2_GHOST = 5,
    EV2_LOW   = 6,
    EV2_MID   = 7,
    EV2_HIGH  = 8,
    EV2_VOL   = 9,
    EV2_STUT  = 10,
    EV2_STOP  = 11,
    EV2_RISE  = 12,
    EV2_VOX   = 13,
    EV2_FXOFF = 14,
    EV2_SPACE = 15
};

inline const char* esp2EventName(uint8_t id) {
    switch (id) {
        case EV2_TIMB:  return "TIMBRE";
        case EV2_SHIM:  return "SHIMMER";
        case EV2_ECHO:  return "ECHO";
        case EV2_PUMP:  return "SIDECHAIN";
        case EV2_GHOST: return "GHOST";
        case EV2_LOW:   return "EQ LOW";
        case EV2_MID:   return "EQ MID";
        case EV2_HIGH:  return "EQ HIGH";
        case EV2_VOL:   return "VOLUME";
        case EV2_STUT:  return "FX STUT";
        case EV2_STOP:  return "FX STOP";
        case EV2_RISE:  return "FX RISE";
        case EV2_VOX:   return "FX VOX";
        case EV2_FXOFF: return "FX KILL";
        case EV2_SPACE: return "SPACE";
        default:        return "ESP2";
    }
}

inline uint8_t calcCrc8(const uint8_t* data, size_t len) {
    uint8_t crc = 0x00;
    for (size_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (uint8_t b = 0; b < 8; b++) {
            crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0x07) : (uint8_t)(crc << 1);
        }
    }
    return crc;
}

// Packet ESP #1 -> ESP #2
struct __attribute__((packed)) Msg1To2 {
    uint8_t  magic0;     // 0xAA
    uint8_t  magic1;     // 0x55
    uint16_t bpm_x10;    // 600..1800
    uint8_t  step;       // 0..15
    uint8_t  genre;      // 0=TECH, 1=SYNT, 2=CYBR
    uint8_t  mood;       // 0=DRK, 1=MYS
    uint8_t  drv;        // 0=CLEAN, 1=DRIVE
    uint8_t  dkill;      // 0=ON, 1=MUTED
    uint8_t  kick_seq;   // increments on every kick hit
    uint8_t  root_note;  // MIDI note
    uint8_t  scale_id;   // scale index
    uint8_t  reset_seq;  // increments on full preset reset (SEED+MUT)
    uint8_t  vox_gain;   // VOX gain 40..160% (controlled via TAP + VOX)
    uint8_t  crc;
};

// Packet ESP #2 -> ESP #1
struct __attribute__((packed)) Msg2To1 {
    uint8_t magic0;      // 0x55
    uint8_t magic1;      // 0xAA
    uint8_t timb;        // 0..100
    uint8_t shim;        // 0..100
    uint8_t echo;        // 0..100
    uint8_t pump;        // 0..100
    uint8_t ghost;       // 0..100
    uint8_t eq_low;      // 0..100
    uint8_t eq_mid;      // 0..100
    uint8_t eq_high;     // 0..100
    uint8_t volume;      // 0..100
    uint8_t btn_mask;    // MASK_BTN_*
    uint8_t space_mode;  // 0..2 (ARP MODE / TAP+FLAVOR)
    uint8_t fxoff;       // 0=FX ON, 1=SMOOTH 2.5S FX KILL
    uint8_t i2s_ok;      // 1 if audio stream is arriving from ESP #1
    uint8_t vu_peak;     // 0..100
    uint8_t ev_id;       // Esp2EventId
    uint8_t ev_val;      // 0..100
    uint8_t ev_seq;      // event counter
    uint8_t spec[16];    // 16 spectrum bands (0..100)
    int8_t  wave[32];    // 32 oscilloscope points (-100..+100)
    char    vox_tag[10]; // Active VOX sample tag (null-terminated)
    uint8_t crc;
};

template <typename T, uint8_t M0, uint8_t M1>
class PacketParser {
public:
    bool feed(uint8_t byte, T& out) {
        if (pos_ == 0) {
            if (byte == M0) buf_[pos_++] = byte;
            return false;
        }
        if (pos_ == 1) {
            if (byte == M1) {
                buf_[pos_++] = byte;
            } else {
                pos_ = (byte == M0) ? 1 : 0;
            }
            return false;
        }
        buf_[pos_++] = byte;
        if (pos_ == sizeof(T)) {
            pos_ = 0;
            uint8_t expected = calcCrc8(buf_, sizeof(T) - 1);
            if (expected == buf_[sizeof(T) - 1]) {
                memcpy(&out, buf_, sizeof(T));
                return true;
            }
        }
        return false;
    }

    void reset() {
        pos_ = 0;
    }

private:
    uint8_t buf_[sizeof(T)];
    size_t  pos_ = 0;
};