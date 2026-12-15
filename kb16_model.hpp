#pragma once
// kb16_model.hpp — DOIO KB16 layout, unified QMK/VIA keycodes, live LED math, undo & doio-me-v1 JSON I/O
// Pure C++17 standard library (zero external dependencies)

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace kb16 {

    struct Rgb {
        uint8_t r = 255;
        uint8_t g = 255;
        uint8_t b = 255;
    };

    // Matches QMK's 0..255 HSV color wheel
    inline Rgb HsvToRgb(uint8_t h, uint8_t s, uint8_t v) {
        if (s == 0) return { v, v, v };
        float hf = (static_cast<float>(h) / 255.0f) * 6.0f;
        int   sector = static_cast<int>(std::floor(hf)) % 6;
        float f = hf - std::floor(hf);
        float vf = v / 255.0f;
        float sf = s / 255.0f;
        float p = vf * (1.0f - sf);
        float q = vf * (1.0f - sf * f);
        float t = vf * (1.0f - sf * (1.0f - f));
        float rf = 0, gf = 0, bf = 0;
        switch (sector) {
        case 0: rf = vf; gf = t;  bf = p;  break;
        case 1: rf = q;  gf = vf; bf = p;  break;
        case 2: rf = p;  gf = vf; bf = t;  break;
        case 3: rf = p;  gf = q;  bf = vf; break;
        case 4: rf = t;  gf = p;  bf = vf; break;
        default:rf = vf; gf = p;  bf = q;  break;
        }
        auto to8 = [](float x) -> uint8_t {
            return static_cast<uint8_t>(std::clamp(x * 255.0f + 0.5f, 0.0f, 255.0f));
            };
        return { to8(rf), to8(gf), to8(bf) };
    }

    // Converts normalized 0..1 RGB into QMK 0..255 HSV
    inline void RgbToHsv(float r, float g, float b, uint8_t& outH, uint8_t& outS, uint8_t& outV) {
        r = std::clamp(r, 0.0f, 1.0f);
        g = std::clamp(g, 0.0f, 1.0f);
        b = std::clamp(b, 0.0f, 1.0f);
        float mx = std::max({ r, g, b });
        float mn = std::min({ r, g, b });
        float d = mx - mn;

        float hf = 0.0f;
        if (d > 1e-5f) {
            if (mx == r)      hf = std::fmod((g - b) / d + 6.0f, 6.0f) / 6.0f;
            else if (mx == g) hf = ((b - r) / d + 2.0f) / 6.0f;
            else              hf = ((r - g) / d + 4.0f) / 6.0f;
        }
        float sf = (mx > 1e-5f) ? (d / mx) : 0.0f;
        outH = static_cast<uint8_t>(std::clamp(hf * 255.0f + 0.5f, 0.0f, 255.0f));
        outS = static_cast<uint8_t>(std::clamp(sf * 255.0f + 0.5f, 0.0f, 255.0f));
        outV = static_cast<uint8_t>(std::clamp(mx * 255.0f + 0.5f, 0.0f, 255.0f));
    }

    // ─── Keycode Categories & Database ──────────────────────────────────────────

    enum class KeyCat : int {
        All = 0,
        Number,
        Letter,
        Key,
        Mod,
        Nav,
        Fn,
        Num,
        Media,
        Mouse,
        RGB,
        Layer,
        Macro,
        Sym,
        COUNT
    };

    inline const char* CategoryName(KeyCat c) {
        switch (c) {
        case KeyCat::All:    return "All";
        case KeyCat::Number: return "Number";
        case KeyCat::Letter: return "Letter";
        case KeyCat::Key:    return "Key";
        case KeyCat::Mod:    return "Mod";
        case KeyCat::Nav:    return "Nav";
        case KeyCat::Fn:     return "Fn";
        case KeyCat::Num:    return "Numpad";
        case KeyCat::Media:  return "Media";
        case KeyCat::Mouse:  return "Mouse";
        case KeyCat::RGB:    return "RGB";
        case KeyCat::Layer:  return "Layer";
        case KeyCat::Macro:  return "Macro";
        case KeyCat::Sym:    return "Sym";
        default:             return "?";
        }
    }

    inline Rgb CategoryColor(KeyCat c) {
        switch (c) {
        case KeyCat::All:    return { 110, 130, 175 };
        case KeyCat::Number: return { 52, 210, 145 };
        case KeyCat::Letter: return { 66, 158, 245 };
        case KeyCat::Key:    return { 248, 175,  55 };
        case KeyCat::Mod:    return { 165,  95, 245 };
        case KeyCat::Nav:    return { 52, 200, 175 };
        case KeyCat::Fn:     return { 95, 130, 245 };
        case KeyCat::Num:    return { 68, 195, 115 };
        case KeyCat::Media:  return { 245,  95, 145 };
        case KeyCat::Mouse:  return { 245, 150,  60 };
        case KeyCat::RGB:    return { 240,  85, 210 };
        case KeyCat::Layer:  return { 240, 195,  55 };
        case KeyCat::Macro:  return { 50, 210, 235 };
        case KeyCat::Sym:    return { 145, 205,  70 };
        default:             return { 120, 130, 150 };
        }
    }

    struct KeyDef {
        const char* code;
        const char* label;
        uint16_t    qmk;
        KeyCat      cat;
    };

    inline bool MatchesKeyCat(const KeyDef& def, KeyCat filter) {
        switch (filter) {
        case KeyCat::All:
            return true;
        case KeyCat::Number:
            return def.cat == KeyCat::Number || def.cat == KeyCat::Num;
        case KeyCat::Letter:
            return def.cat == KeyCat::Letter;
        case KeyCat::Key:
            return def.cat == KeyCat::Key
                || def.cat == KeyCat::Nav
                || (def.qmk >= 0x00E0 && def.qmk <= 0x00E7);
        default:
            return def.cat == filter;
        }
    }

    

    inline const std::vector<KeyDef>& KeycodeDb() {
        static const std::vector<KeyDef> db = {
            // Modifiers
            { "KC_LSFT",      "LSFT", 0x00E1, KeyCat::Mod },
            { "KC_RSFT",      "RSFT", 0x00E5, KeyCat::Mod },
            { "KC_LCTL",      "LCTL", 0x00E0, KeyCat::Mod },
            { "KC_RCTL",      "RCTL", 0x00E4, KeyCat::Mod },
            { "KC_LALT",      "LALT", 0x00E2, KeyCat::Mod },
            { "KC_RALT",      "RALT", 0x00E6, KeyCat::Mod },
            { "KC_LGUI",      "LWIN", 0x00E3, KeyCat::Mod },
            { "KC_RGUI",      "RWIN", 0x00E7, KeyCat::Mod },

            // Special Keys
            { "KC_ENT",    "ENT",  0x0028, KeyCat::Key },
            { "KC_SPC",    "SPC",  0x002C, KeyCat::Key },
            { "KC_BSPC",   "BSPC", 0x002A, KeyCat::Key },
            { "KC_TAB",    "TAB",  0x002B, KeyCat::Key },
            { "KC_ESC",    "ESC",  0x0029, KeyCat::Key },
            { "KC_DEL",    "DEL",  0x004C, KeyCat::Key },
            { "KC_INS",    "INS",  0x0049, KeyCat::Key },
            { "KC_CAPS",   "CAPS", 0x0039, KeyCat::Key },
            { "KC_PSCR",   "PRTS", 0x0046, KeyCat::Key },
            { "KC_SCRL",   "SCRL", 0x0047, KeyCat::Key },
            { "KC_PAUS",   "PAUS", 0x0048, KeyCat::Key },
            { "KC_APP",    "APP",  0x0065, KeyCat::Key },
            { "KC_MENU",   "MENU", 0x0076, KeyCat::Key },
            { "QK_GESC",   "GESC", 0x7C16, KeyCat::Key },
            { "KC_NO",     "---",  0x0000, KeyCat::Key },
            { "KC_TRNS",   "TRNS", 0x0001, KeyCat::Key },
            { "KC_SELECT", "SEL",  0x0077, KeyCat::Key },
            { "KC_AGAIN",  "REDO", 0x0079, KeyCat::Key },
            { "KC_UNDO",   "UNDO", 0x007A, KeyCat::Key },
            { "KC_CUT",    "CUT",  0x007B, KeyCat::Key },
            { "KC_COPY",   "COPY", 0x007C, KeyCat::Key },
            { "KC_PSTE",   "PSTE", 0x007D, KeyCat::Key },
            { "KC_FIND",   "FIND", 0x007E, KeyCat::Key },
            { "KC_LCAP",   "LCAP", 0x0082, KeyCat::Key },
            { "KC_LNUM",   "LNUM", 0x0083, KeyCat::Key },
            { "KC_LSCR",   "LSCR", 0x0084, KeyCat::Key },

            // Letters A-Z
            { "KC_A","A",0x0004,KeyCat::Letter }, { "KC_B","B",0x0005,KeyCat::Letter },
            { "KC_C","C",0x0006,KeyCat::Letter }, { "KC_D","D",0x0007,KeyCat::Letter },
            { "KC_E","E",0x0008,KeyCat::Letter }, { "KC_F","F",0x0009,KeyCat::Letter },
            { "KC_G","G",0x000A,KeyCat::Letter }, { "KC_H","H",0x000B,KeyCat::Letter },
            { "KC_I","I",0x000C,KeyCat::Letter }, { "KC_J","J",0x000D,KeyCat::Letter },
            { "KC_K","K",0x000E,KeyCat::Letter }, { "KC_L","L",0x000F,KeyCat::Letter },
            { "KC_M","M",0x0010,KeyCat::Letter }, { "KC_N","N",0x0011,KeyCat::Letter },
            { "KC_O","O",0x0012,KeyCat::Letter }, { "KC_P","P",0x0013,KeyCat::Letter },
            { "KC_Q","Q",0x0014,KeyCat::Letter }, { "KC_R","R",0x0015,KeyCat::Letter },
            { "KC_S","S",0x0016,KeyCat::Letter }, { "KC_T","T",0x0017,KeyCat::Letter },
            { "KC_U","U",0x0018,KeyCat::Letter }, { "KC_V","V",0x0019,KeyCat::Letter },
            { "KC_W","W",0x001A,KeyCat::Letter }, { "KC_X","X",0x001B,KeyCat::Letter },
            { "KC_Y","Y",0x001C,KeyCat::Letter }, { "KC_Z","Z",0x001D,KeyCat::Letter },

            // Top-Row Numbers 1-0
            { "KC_1","1",0x001E,KeyCat::Number }, { "KC_2","2",0x001F,KeyCat::Number },
            { "KC_3","3",0x0020,KeyCat::Number }, { "KC_4","4",0x0021,KeyCat::Number },
            { "KC_5","5",0x0022,KeyCat::Number }, { "KC_6","6",0x0023,KeyCat::Number },
            { "KC_7","7",0x0024,KeyCat::Number }, { "KC_8","8",0x0025,KeyCat::Number },
            { "KC_9","9",0x0026,KeyCat::Number }, { "KC_0","0",0x0027,KeyCat::Number },

            // Numpad
            { "KC_P0","N0",0x0062,KeyCat::Num },   { "KC_P1","N1",0x0059,KeyCat::Num },
            { "KC_P2","N2",0x005A,KeyCat::Num },   { "KC_P3","N3",0x005B,KeyCat::Num },
            { "KC_P4","N4",0x005C,KeyCat::Num },   { "KC_P5","N5",0x005D,KeyCat::Num },
            { "KC_P6","N6",0x005E,KeyCat::Num },   { "KC_P7","N7",0x005F,KeyCat::Num },
            { "KC_P8","N8",0x0060,KeyCat::Num },   { "KC_P9","N9",0x0061,KeyCat::Num },
            { "KC_PPLS","N+",0x0057,KeyCat::Num }, { "KC_PMNS","N-",0x0056,KeyCat::Num },
            { "KC_PAST","N*",0x0055,KeyCat::Num }, { "KC_PSLS","N/",0x0054,KeyCat::Num },
            { "KC_PENT","NENT",0x0058,KeyCat::Num},{ "KC_PDOT","N.",0x0063,KeyCat::Num },
            { "KC_NUM","NLCK",0x0053,KeyCat::Num },

            // Modifier Shortcuts
            { "C(KC_C)",      "COPY", 0x0106, KeyCat::Mod },
            { "C(KC_V)",      "PSTE", 0x0119, KeyCat::Mod },
            { "C(KC_X)",      "CUT",  0x011B, KeyCat::Mod },
            { "C(KC_Z)",      "UNDO", 0x011D, KeyCat::Mod },
            { "C(KC_Y)",      "REDO", 0x011C, KeyCat::Mod },
            { "C(KC_S)",      "SAVE", 0x0116, KeyCat::Mod },
            { "C(KC_A)",      "ALL",  0x0104, KeyCat::Mod },
            { "C(KC_F)",      "FIND", 0x0109, KeyCat::Mod },
            { "C(KC_W)",      "CLSE", 0x011A, KeyCat::Mod },
            { "C(KC_T)",      "NTAB", 0x0117, KeyCat::Mod },
            { "A(KC_TAB)",    "ATAB", 0x042B, KeyCat::Mod },
            { "G(KC_D)",      "DESK", 0x0807, KeyCat::Mod },
            { "G(S(KC_S))",   "SNIP", 0x0A16, KeyCat::Mod },
            { "C(S(KC_T))",   "RTAB", 0x0317, KeyCat::Mod },
            { "C(KC_EQL)",    "ZM+",  0x012E, KeyCat::Mod },
            { "C(KC_MINS)",   "ZM-",  0x012D, KeyCat::Mod },

            // Navigation
            { "KC_UP",   "UP",   0x0052, KeyCat::Nav },
            { "KC_DOWN", "DOWN", 0x0051, KeyCat::Nav },
            { "KC_LEFT", "LEFT", 0x0050, KeyCat::Nav },
            { "KC_RGHT", "RGHT", 0x004F, KeyCat::Nav },
            { "KC_HOME", "HOME", 0x004A, KeyCat::Nav },
            { "KC_END",  "END",  0x004D, KeyCat::Nav },
            { "KC_PGUP", "PGUP", 0x004B, KeyCat::Nav },
            { "KC_PGDN", "PGDN", 0x004E, KeyCat::Nav },

            // Function Keys
            { "KC_F1","F1",0x003A,KeyCat::Fn },   { "KC_F2","F2",0x003B,KeyCat::Fn },
            { "KC_F3","F3",0x003C,KeyCat::Fn },   { "KC_F4","F4",0x003D,KeyCat::Fn },
            { "KC_F5","F5",0x003E,KeyCat::Fn },   { "KC_F6","F6",0x003F,KeyCat::Fn },
            { "KC_F7","F7",0x0040,KeyCat::Fn },   { "KC_F8","F8",0x0041,KeyCat::Fn },
            { "KC_F9","F9",0x0042,KeyCat::Fn },   { "KC_F10","F10",0x0043,KeyCat::Fn },
            { "KC_F11","F11",0x0044,KeyCat::Fn }, { "KC_F12","F12",0x0045,KeyCat::Fn },
            { "KC_F13","F13",0x0068,KeyCat::Fn }, { "KC_F14","F14",0x0069,KeyCat::Fn },
            { "KC_F15","F15",0x006A,KeyCat::Fn }, { "KC_F16","F16",0x006B,KeyCat::Fn },

            // Media & System
            { "KC_MPLY", "PLAY", 0x00AE, KeyCat::Media },
            { "KC_MSTP", "STOP", 0x00AD, KeyCat::Media },
            { "KC_MNXT", "NEXT", 0x00AB, KeyCat::Media },
            { "KC_MPRV", "PREV", 0x00AC, KeyCat::Media },
            { "KC_MFFD", "FFWD", 0x00BB, KeyCat::Media },
            { "KC_MRWD", "RWND", 0x00BC, KeyCat::Media },
            { "KC_MUTE", "MUTE", 0x00A8, KeyCat::Media },
            { "KC_VOLU", "VOL+", 0x00A9, KeyCat::Media },
            { "KC_VOLD", "VOL-", 0x00AA, KeyCat::Media },
            { "KC_BRIU", "BRI+", 0x00BD, KeyCat::Media },
            { "KC_BRID", "BRI-", 0x00BE, KeyCat::Media },
            { "KC_PWR",  "PWR",  0x00A5, KeyCat::Media },
            { "KC_SLEP", "SLEP", 0x00A6, KeyCat::Media },
            { "KC_WAKE", "WAKE", 0x00A7, KeyCat::Media },
            { "KC_EJCT", "EJCT", 0x00AF, KeyCat::Media },
            { "KC_MSEL", "MSEL", 0x00B0, KeyCat::Media },
            { "KC_MAIL", "MAIL", 0x00B1, KeyCat::Media },
            { "KC_CALC", "CALC", 0x00B2, KeyCat::Media },
            { "KC_MYCM", "PC",   0x00B3, KeyCat::Media },
            { "KC_WSCH", "SRCH", 0x00B4, KeyCat::Media },
            { "KC_WHOM", "WHOM", 0x00B5, KeyCat::Media },
            { "KC_WBAK", "BACK", 0x00B6, KeyCat::Media },
            { "KC_WFWD", "FWD",  0x00B7, KeyCat::Media },
            { "KC_WSTP", "WSTP", 0x00B8, KeyCat::Media },
            { "KC_WREF", "RFSH", 0x00B9, KeyCat::Media },
            { "KC_WFAV", "FAV",  0x00BA, KeyCat::Media },

            // Mouse (including Mouse Accel 0..2)
            { "MS_UP",   "M-UP", 0x00CD, KeyCat::Mouse },
            { "MS_DOWN", "M-DN", 0x00CE, KeyCat::Mouse },
            { "MS_LEFT", "M-LT", 0x00CF, KeyCat::Mouse },
            { "MS_RGHT", "M-RT", 0x00D0, KeyCat::Mouse },
            { "MS_BTN1", "LCLK", 0x00D1, KeyCat::Mouse },
            { "MS_BTN2", "RCLK", 0x00D2, KeyCat::Mouse },
            { "MS_BTN3", "MCLK", 0x00D3, KeyCat::Mouse },
            { "MS_BTN4", "MB4",  0x00D4, KeyCat::Mouse },
            { "MS_BTN5", "MB5",  0x00D5, KeyCat::Mouse },
            { "MS_WHLU", "WHL+", 0x00D9, KeyCat::Mouse },
            { "MS_WHLD", "WHL-", 0x00DA, KeyCat::Mouse },
            { "MS_WHLL", "WHLL", 0x00DB, KeyCat::Mouse },
            { "MS_WHLR", "WHLR", 0x00DC, KeyCat::Mouse },
            { "MS_ACL0", "MA0",  0x00DD, KeyCat::Mouse },
            { "MS_ACL1", "MA1",  0x00DE, KeyCat::Mouse },
            { "MS_ACL2", "MA2",  0x00DF, KeyCat::Mouse },

            // RGB Controls
            { "RGB_TOG",  "RGB",  0x7820, KeyCat::RGB },
            { "RGB_MOD",  "RMOD", 0x7821, KeyCat::RGB },
            { "RGB_RMOD", "RREV", 0x7822, KeyCat::RGB },
            { "RGB_HUI",  "HUE+", 0x7823, KeyCat::RGB },
            { "RGB_HUD",  "HUE-", 0x7824, KeyCat::RGB },
            { "RGB_SAI",  "SAT+", 0x7825, KeyCat::RGB },
            { "RGB_SAD",  "SAT-", 0x7826, KeyCat::RGB },
            { "RGB_VAI",  "VAL+", 0x7827, KeyCat::RGB },
            { "RGB_VAD",  "VAL-", 0x7828, KeyCat::RGB },
            { "RGB_SPI",  "SPD+", 0x7829, KeyCat::RGB },
            { "RGB_SPD",  "SPD-", 0x782A, KeyCat::RGB },
            { "RGB_M_P",  "RGBP", 0x782B, KeyCat::RGB },
            { "RGB_M_B",  "RGBB", 0x782C, KeyCat::RGB },
            { "RGB_M_R",  "RGBR", 0x782D, KeyCat::RGB },
            { "RGB_M_SW", "SWRL", 0x782E, KeyCat::RGB },
            { "RGB_M_SN", "SNAK", 0x782F, KeyCat::RGB },
            { "RGB_M_K",  "KNGT", 0x7830, KeyCat::RGB },
            { "RGB_M_X",  "XMAS", 0x7831, KeyCat::RGB },
            { "RGB_M_G",  "GRAD", 0x7832, KeyCat::RGB },
            { "S1_DEC",   "S1-",  0x5F09, KeyCat::RGB },
            { "S1_INC",   "S1+",  0x5F08, KeyCat::RGB },
            { "S2_DEC",   "S2-",  0x5F0D, KeyCat::RGB },
            { "S2_INC",   "S2+",  0x5F0C, KeyCat::RGB },
            { "BL_DOWN",  "BL-",  0x7802, KeyCat::RGB },
            { "BL_UP",    "BL+",  0x7803, KeyCat::RGB },
            { "BL_TOGG",  "BL",   0x7804, KeyCat::RGB },
            { "BL_STEP",  "BLST", 0x7805, KeyCat::RGB },
            { "BL_BRTG",  "BLBR", 0x7806, KeyCat::RGB },
            { "RM_TOGG",  "RM",   0x7842, KeyCat::RGB },
            { "RM_NEXT",  "RM+",  0x7843, KeyCat::RGB },
            { "RM_PREV",  "RM-",  0x7844, KeyCat::RGB },
            { "RM_VALU",  "RMV+", 0x7849, KeyCat::RGB },
            { "RM_VALD",  "RMV-", 0x784A, KeyCat::RGB },

            // Layer Switches (full 0..9 for TO, MO, TG, DF, OSL, TT)
            { "TO(0)","TO 0",0x5200,KeyCat::Layer }, { "TO(1)","TO 1",0x5201,KeyCat::Layer },
            { "TO(2)","TO 2",0x5202,KeyCat::Layer }, { "TO(3)","TO 3",0x5203,KeyCat::Layer },
            { "TO(4)","TO 4",0x5204,KeyCat::Layer }, { "TO(5)","TO 5",0x5205,KeyCat::Layer },
            { "TO(6)","TO 6",0x5206,KeyCat::Layer }, { "TO(7)","TO 7",0x5207,KeyCat::Layer },
            { "TO(8)","TO 8",0x5208,KeyCat::Layer }, { "TO(9)","TO 9",0x5209,KeyCat::Layer },

            { "MO(0)","MO 0",0x5220,KeyCat::Layer }, { "MO(1)","MO 1",0x5221,KeyCat::Layer },
            { "MO(2)","MO 2",0x5222,KeyCat::Layer }, { "MO(3)","MO 3",0x5223,KeyCat::Layer },
            { "MO(4)","MO 4",0x5224,KeyCat::Layer }, { "MO(5)","MO 5",0x5225,KeyCat::Layer },
            { "MO(6)","MO 6",0x5226,KeyCat::Layer }, { "MO(7)","MO 7",0x5227,KeyCat::Layer },
            { "MO(8)","MO 8",0x5228,KeyCat::Layer }, { "MO(9)","MO 9",0x5229,KeyCat::Layer },

            { "TG(0)","TG 0",0x5260,KeyCat::Layer }, { "TG(1)","TG 1",0x5261,KeyCat::Layer },
            { "TG(2)","TG 2",0x5262,KeyCat::Layer }, { "TG(3)","TG 3",0x5263,KeyCat::Layer },
            { "TG(4)","TG 4",0x5264,KeyCat::Layer }, { "TG(5)","TG 5",0x5265,KeyCat::Layer },
            { "TG(6)","TG 6",0x5266,KeyCat::Layer }, { "TG(7)","TG 7",0x5267,KeyCat::Layer },
            { "TG(8)","TG 8",0x5268,KeyCat::Layer }, { "TG(9)","TG 9",0x5269,KeyCat::Layer },

            { "DF(0)","DF 0",0x5240,KeyCat::Layer }, { "DF(1)","DF 1",0x5241,KeyCat::Layer },
            { "DF(2)","DF 2",0x5242,KeyCat::Layer }, { "DF(3)","DF 3",0x5243,KeyCat::Layer },
            { "DF(4)","DF 4",0x5244,KeyCat::Layer }, { "DF(5)","DF 5",0x5245,KeyCat::Layer },
            { "DF(6)","DF 6",0x5246,KeyCat::Layer }, { "DF(7)","DF 7",0x5247,KeyCat::Layer },
            { "DF(8)","DF 8",0x5248,KeyCat::Layer }, { "DF(9)","DF 9",0x5249,KeyCat::Layer },

            { "OSL(0)","OS 0",0x5280,KeyCat::Layer }, { "OSL(1)","OS 1",0x5281,KeyCat::Layer },
            { "OSL(2)","OS 2",0x5282,KeyCat::Layer }, { "OSL(3)","OS 3",0x5283,KeyCat::Layer },
            { "OSL(4)","OS 4",0x5284,KeyCat::Layer }, { "OSL(5)","OS 5",0x5285,KeyCat::Layer },
            { "OSL(6)","OS 6",0x5286,KeyCat::Layer }, { "OSL(7)","OS 7",0x5287,KeyCat::Layer },
            { "OSL(8)","OS 8",0x5288,KeyCat::Layer }, { "OSL(9)","OS 9",0x5289,KeyCat::Layer },

            { "TT(0)","TT 0",0x52C0,KeyCat::Layer }, { "TT(1)","TT 1",0x52C1,KeyCat::Layer },
            { "TT(2)","TT 2",0x52C2,KeyCat::Layer }, { "TT(3)","TT 3",0x52C3,KeyCat::Layer },
            { "TT(4)","TT 4",0x52C4,KeyCat::Layer }, { "TT(5)","TT 5",0x52C5,KeyCat::Layer },
            { "TT(6)","TT 6",0x52C6,KeyCat::Layer }, { "TT(7)","TT 7",0x52C7,KeyCat::Layer },
            { "TT(8)","TT 8",0x52C8,KeyCat::Layer }, { "TT(9)","TT 9",0x52C9,KeyCat::Layer },

            { "QK_BOOT","BOOT",0x7C00,KeyCat::Layer },

            // Macros
            { "MC_0","M0",0x7700,KeyCat::Macro },   { "MC_1","M1",0x7701,KeyCat::Macro },
            { "MC_2","M2",0x7702,KeyCat::Macro },   { "MC_3","M3",0x7703,KeyCat::Macro },
            { "MC_4","M4",0x7704,KeyCat::Macro },   { "MC_5","M5",0x7705,KeyCat::Macro },
            { "MC_6","M6",0x7706,KeyCat::Macro },   { "MC_7","M7",0x7707,KeyCat::Macro },
            { "MC_8","M8",0x7708,KeyCat::Macro },   { "MC_9","M9",0x7709,KeyCat::Macro },
            { "MC_10","M10",0x770A,KeyCat::Macro }, { "MC_11","M11",0x770B,KeyCat::Macro },
            { "MC_12","M12",0x770C,KeyCat::Macro }, { "MC_13","M13",0x770D,KeyCat::Macro },
            { "MC_14","M14",0x770E,KeyCat::Macro }, { "MC_15","M15",0x770F,KeyCat::Macro },

            // Punctuation & Symbols
            { "KC_MINS","-",  0x002D, KeyCat::Sym }, { "KC_EQL", "=",  0x002E, KeyCat::Sym },
            { "KC_LBRC","[",  0x002F, KeyCat::Sym }, { "KC_RBRC","]",  0x0030, KeyCat::Sym },
            { "KC_BSLS","\\", 0x0031, KeyCat::Sym }, { "KC_SCLN",";",  0x0033, KeyCat::Sym },
            { "KC_QUOT","'",  0x0034, KeyCat::Sym }, { "KC_GRV", "`",  0x0035, KeyCat::Sym },
            { "KC_COMM",",",  0x0036, KeyCat::Sym }, { "KC_DOT", ".",  0x0037, KeyCat::Sym },
            { "KC_SLSH","/",  0x0038, KeyCat::Sym },
            { "S(KC_1)","!",  0x021E, KeyCat::Sym }, { "S(KC_2)","@",  0x021F, KeyCat::Sym },
            { "S(KC_3)","#",  0x0220, KeyCat::Sym }, { "S(KC_4)","$",  0x0221, KeyCat::Sym },
            { "S(KC_5)","%",  0x0222, KeyCat::Sym }, { "S(KC_6)","^",  0x0223, KeyCat::Sym },
            { "S(KC_7)","&",  0x0224, KeyCat::Sym }, { "S(KC_8)","*",  0x0225, KeyCat::Sym },
            { "S(KC_9)","(",  0x0226, KeyCat::Sym }, { "S(KC_0)",")",  0x0227, KeyCat::Sym },
            { "S(KC_MINS)","_",0x022D,KeyCat::Sym }, { "S(KC_EQL)","+",0x022E, KeyCat::Sym },
            { "S(KC_LBRC)","{",0x022F,KeyCat::Sym }, { "S(KC_RBRC)","}",0x0230, KeyCat::Sym },
            { "S(KC_BSLS)","|",0x0231,KeyCat::Sym }, { "S(KC_SCLN)",":",0x0233, KeyCat::Sym },
            { "S(KC_QUOT)","\"",0x0234,KeyCat::Sym },{ "S(KC_GRV)", "~",0x0235, KeyCat::Sym },
            { "S(KC_COMM)","<",0x0236,KeyCat::Sym }, { "S(KC_DOT)", ">",0x0237, KeyCat::Sym },
            { "S(KC_SLSH)","?",0x0238,KeyCat::Sym },
        };
        return db;
    }



    inline std::string ToUpperAscii(std::string s) {
        for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        return s;
    }

    inline std::string ToLowerAscii(std::string s) {
        for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return s;
    }

    inline std::string TrimAscii(const std::string& s) {
        size_t a = s.find_first_not_of(" \t\r\n");
        if (a == std::string::npos) return {};
        size_t b = s.find_last_not_of(" \t\r\n");
        return s.substr(a, b - a + 1);
    }

    // Protocol-aware QMK keycode encoder (supports VIA v9/v10/v11 and VIA v12+)
    // Protocol-aware QMK keycode encoder (supports VIA v9/v10, v11, and v12+)
     

    // Protocol-aware QMK keycode encoder (supports VIA v9, v10, v11, and v12+)
    inline uint16_t EncodeKeycode(const std::string& rawCode, uint16_t protoVer = 12, uint16_t legacyToBase = 0x5010) {
        std::string c = TrimAscii(ToUpperAscii(rawCode));
        if (c.empty() || c == "KC_NO" || c == "XXXXXXX") return 0x0000;
        if (c == "KC_TRNS" || c == "KC_TRANSPARENT" || c == "_______") return 0x0001;

        if (c.rfind("0X", 0) == 0 && c.size() <= 6) {
            try { return static_cast<uint16_t>(std::stoul(c, nullptr, 16)); }
            catch (...) {}
        }

        // Legacy / long QMK aliases
        if (c == "KC_ENTER") return 0x0028;
        if (c == "KC_ESCAPE") return 0x0029;
        if (c == "KC_BACKSPACE") return 0x002A;
        if (c == "KC_SPACE") return 0x002C;
        if (c == "KC_MINUS") return 0x002D;
        if (c == "KC_EQUAL") return 0x002E;
        if (c == "KC_CAPSLOCK" || c == "KC_CAPS_LOCK") return 0x0039;
        if (c == "KC_PSCREEN" || c == "KC_PRINT_SCREEN") return 0x0046;
        if (c == "KC_SLCK" || c == "KC_SCROLLLOCK" || c == "KC_SCROLL_LOCK") return 0x0047;
        if (c == "KC_INSERT") return 0x0049;
        if (c == "KC_DELETE") return 0x004C;
        if (c == "KC_PGDOWN") return 0x004E;
        if (c == "KC_RIGHT") return 0x004F;
        if (c == "KC_NLCK" || c == "KC_NUMLOCK" || c == "KC_NUM_LOCK") return 0x0053;
        if (c == "KC_SELECT") return 0x0077;
        if (c == "KC_REDO" || c == "KC_AGAIN") return 0x0079;
        if (c == "KC_PASTE") return 0x007D;
        if (c == "KC_LOCKING_CAPS") return 0x0082;
        if (c == "KC_LOCKING_NUM") return 0x0083;
        if (c == "KC_LOCKING_SCROLL") return 0x0084;
        if (c == "KC_LEFT_CTRL" || c == "KC_LCTRL") return 0x00E0;
        if (c == "KC_LEFT_SHIFT" || c == "KC_LSHIFT") return 0x00E1;
        if (c == "KC_LEFT_ALT") return 0x00E2;
        if (c == "KC_LEFT_GUI" || c == "KC_LWIN") return 0x00E3;
        if (c == "KC_RIGHT_CTRL" || c == "KC_RCTRL") return 0x00E4;
        if (c == "KC_RIGHT_SHIFT" || c == "KC_RSHIFT") return 0x00E5;
        if (c == "KC_RIGHT_ALT") return 0x00E6;
        if (c == "KC_RIGHT_GUI" || c == "KC_RWIN") return 0x00E7;
        if (c == "KC_SYSTEM_POWER") return 0x00A5;
        if (c == "KC_SYSTEM_SLEEP") return 0x00A6;
        if (c == "KC_SYSTEM_WAKE") return 0x00A7;
        if (c == "KC_AUDIO_MUTE") return 0x00A8;
        if (c == "KC_AUDIO_VOL_UP") return 0x00A9;
        if (c == "KC_AUDIO_VOL_DOWN") return 0x00AA;
        if (c == "KC_MEDIA_NEXT_TRACK") return 0x00AB;
        if (c == "KC_MEDIA_PREV_TRACK") return 0x00AC;
        if (c == "KC_MEDIA_STOP") return 0x00AD;
        if (c == "KC_MEDIA_PLAY_PAUSE") return 0x00AE;
        if (c == "KC_MEDIA_EJECT") return 0x00AF;
        if (c == "KC_MEDIA_SELECT") return 0x00B0;
        if (c == "KC_CALCULATOR") return 0x00B2;
        if (c == "KC_MY_COMPUTER") return 0x00B3;
        if (c == "KC_WWW_SEARCH") return 0x00B4;
        if (c == "KC_WWW_HOME") return 0x00B5;
        if (c == "KC_WWW_BACK") return 0x00B6;
        if (c == "KC_WWW_FORWARD" || c == "KC_WWW_FWRD") return 0x00B7;
        if (c == "KC_WWW_STOP") return 0x00B8;
        if (c == "KC_WWW_REFRESH" || c == "KC_WWW_RFSH") return 0x00B9;
        if (c == "KC_WWW_FAVORITES") return 0x00BA;
        if (c == "KC_MEDIA_FAST_FORWARD") return 0x00BB;
        if (c == "KC_MEDIA_REWIND") return 0x00BC;
        if (c == "KC_BRIGHTNESS_UP") return 0x00BD;
        if (c == "KC_BRIGHTNESS_DOWN") return 0x00BE;

        // Shifted symbol aliases (KC_EXLM .. KC_QUES)
        if (c == "KC_EXLM") return 0x021E;
        if (c == "KC_AT")   return 0x021F;
        if (c == "KC_HASH") return 0x0220;
        if (c == "KC_DLR")  return 0x0221;
        if (c == "KC_PERC") return 0x0222;
        if (c == "KC_CIRC") return 0x0223;
        if (c == "KC_AMPR") return 0x0224;
        if (c == "KC_ASTR") return 0x0225;
        if (c == "KC_LPRN") return 0x0226;
        if (c == "KC_RPRN") return 0x0227;
        if (c == "KC_UNDS") return 0x022D;
        if (c == "KC_PLUS") return 0x022E;
        if (c == "KC_LCBR") return 0x022F;
        if (c == "KC_RCBR") return 0x0230;
        if (c == "KC_PIPE") return 0x0231;
        if (c == "KC_COLN") return 0x0233;
        if (c == "KC_DQUO") return 0x0234;
        if (c == "KC_TILD") return 0x0235;
        if (c == "KC_LT")   return 0x0236;
        if (c == "KC_GT")   return 0x0237;
        if (c == "KC_QUES") return 0x0238;

        // Grave Escape (changed in VIA v11+)
        if (c == "QK_GESC" || c == "KC_GESC" || c == "GRAVE_ESC") {
            return (protoVer >= 11) ? 0x7C16 : 0x5C16;
        }

        // Mouse keys (VIA v11+: 0x00CD..0x00DF, VIA v9..10: 0x00F0..0x00FF)
        auto mouseCode = [&](uint16_t v11, uint16_t v9) -> uint16_t {
            return (protoVer >= 11) ? v11 : v9;
            };
        if (c == "MS_UP" || c == "KC_MS_UP")                       return mouseCode(0x00CD, 0x00F0);
        if (c == "MS_DOWN" || c == "KC_MS_DOWN")                     return mouseCode(0x00CE, 0x00F1);
        if (c == "MS_LEFT" || c == "KC_MS_LEFT")                     return mouseCode(0x00CF, 0x00F2);
        if (c == "MS_RGHT" || c == "KC_MS_RIGHT")                    return mouseCode(0x00D0, 0x00F3);
        if (c == "MS_BTN1" || c == "KC_MS_BTN1")                     return mouseCode(0x00D1, 0x00F4);
        if (c == "MS_BTN2" || c == "KC_MS_BTN2")                     return mouseCode(0x00D2, 0x00F5);
        if (c == "MS_BTN3" || c == "KC_MS_BTN3")                     return mouseCode(0x00D3, 0x00F6);
        if (c == "MS_BTN4" || c == "KC_MS_BTN4")                     return mouseCode(0x00D4, 0x00F7);
        if (c == "MS_BTN5" || c == "KC_MS_BTN5")                     return mouseCode(0x00D5, 0x00F8);
        if (c == "MS_WHLU" || c == "KC_MS_WH_UP")                    return mouseCode(0x00D9, 0x00F9);
        if (c == "MS_WHLD" || c == "KC_MS_WH_DOWN")                  return mouseCode(0x00DA, 0x00FA);
        if (c == "MS_WHLL" || c == "KC_MS_WH_LEFT")                  return mouseCode(0x00DB, 0x00FB);
        if (c == "MS_WHLR" || c == "KC_MS_WH_RIGHT")                 return mouseCode(0x00DC, 0x00FC);
        if (c == "MS_ACL0" || c == "KC_MS_ACCEL0" || c == "KC_ACL0") return mouseCode(0x00DD, 0x00FD);
        if (c == "MS_ACL1" || c == "KC_MS_ACCEL1" || c == "KC_ACL1") return mouseCode(0x00DE, 0x00FE);
        if (c == "MS_ACL2" || c == "KC_MS_ACCEL2" || c == "KC_ACL2") return mouseCode(0x00DF, 0x00FF);

        // VIA custom lighting keycodes
        if (c == "BR_INC") return 0x5F00;
        if (c == "BR_DEC") return 0x5F01;
        if (c == "EF_INC") return 0x5F02;
        if (c == "EF_DEC") return 0x5F03;
        if (c == "ES_INC") return 0x5F04;
        if (c == "ES_DEC") return 0x5F05;
        if (c == "H1_INC") return 0x5F06;
        if (c == "H1_DEC") return 0x5F07;
        if (c == "S1_INC") return 0x5F08;
        if (c == "S1_DEC") return 0x5F09;
        if (c == "H2_INC") return 0x5F0A;
        if (c == "H2_DEC") return 0x5F0B;
        if (c == "S2_INC") return 0x5F0C;
        if (c == "S2_DEC") return 0x5F0D;

        // Layer actions (changed in VIA v11+; v9/v10 uses legacyToBase 0x5010 or 0x5000)
        auto parseParenInt = [](const std::string& s, const char* pfx, int& out) -> bool {
            size_t len = std::char_traits<char>::length(pfx);
            if (s.rfind(pfx, 0) == 0 && s.size() > len + 1 && s.back() == ')') {
                try { out = std::stoi(s.substr(len, s.size() - len - 1)); return true; }
                catch (...) {}
            }
            return false;
            };
        int n = 0;
        if (parseParenInt(c, "TO(", n)) {
            if (protoVer >= 11) return static_cast<uint16_t>(0x5200 | (n & 0x1F));
            return static_cast<uint16_t>(legacyToBase | (n & 0x0F));
        }
        if (parseParenInt(c, "MO(", n))
            return static_cast<uint16_t>((protoVer >= 11 ? 0x5220 : 0x5100) | (n & 0x1F));
        if (parseParenInt(c, "DF(", n))
            return static_cast<uint16_t>((protoVer >= 11 ? 0x5240 : 0x5200) | (n & 0x1F));
        if (parseParenInt(c, "TG(", n))
            return static_cast<uint16_t>((protoVer >= 11 ? 0x5260 : 0x5300) | (n & 0x1F));
        if (parseParenInt(c, "OSL(", n))
            return static_cast<uint16_t>((protoVer >= 11 ? 0x5280 : 0x5400) | (n & 0x1F));
        if (parseParenInt(c, "TT(", n))
            return static_cast<uint16_t>((protoVer >= 11 ? 0x52C0 : 0x5800) | (n & 0x1F));

        // Macros: v12+ = 0x7700, v11 = 0x7702, v9..v10 = 0x5F12
        int macroIdx = -1;
        if (c.rfind("MC_", 0) == 0) { try { macroIdx = std::stoi(c.substr(3)); } catch (...) {} }
        else if (c.rfind("QK_MACRO_", 0) == 0) { try { macroIdx = std::stoi(c.substr(9)); } catch (...) {} }
        else if (parseParenInt(c, "MACRO(", n)) { macroIdx = n; }
        else if (c.rfind("MACRO", 0) == 0 && c.size() > 5 && std::isdigit(static_cast<unsigned char>(c[5]))) {
            try { macroIdx = std::stoi(c.substr(5)); }
            catch (...) {}
        }
        if (macroIdx >= 0 && macroIdx < 32) {
            uint16_t base = (protoVer >= 12) ? 0x7700 : (protoVer == 11 ? 0x7702 : 0x5F12);
            return static_cast<uint16_t>(base + macroIdx);
        }

        // RGB, Backlight & Boot controls (VIA v9..v10)
        if (protoVer < 11) {
            if (c == "QK_BOOT")  return 0x5C00;
            if (c == "BL_DOWN" || c == "BL_DEC") return 0x5CBD;
            if (c == "BL_UP" || c == "BL_INC") return 0x5CBE;
            if (c == "BL_TOGG")  return 0x5CBF;
            if (c == "BL_STEP")  return 0x5CC0;
            if (c == "BL_BRTG")  return 0x5CC1;
            if (c == "RGB_TOG")  return 0x5CC2;
            if (c == "RGB_MOD")  return 0x5CC3;
            if (c == "RGB_RMOD") return 0x5CC4;
            if (c == "RGB_HUI")  return 0x5CC5;
            if (c == "RGB_HUD")  return 0x5CC6;
            if (c == "RGB_SAI")  return 0x5CC7;
            if (c == "RGB_SAD")  return 0x5CC8;
            if (c == "RGB_VAI")  return 0x5CC9;
            if (c == "RGB_VAD")  return 0x5CCA;
            if (c == "RGB_SPI")  return 0x5CCB;
            if (c == "RGB_SPD")  return 0x5CCC;
            if (c == "RGB_M_P")  return 0x5CCD;
            if (c == "RGB_M_B")  return 0x5CCE;
            if (c == "RGB_M_R")  return 0x5CCF;
            if (c == "RGB_M_SW") return 0x5CD0;
            if (c == "RGB_M_SN") return 0x5CD1;
            if (c == "RGB_M_K")  return 0x5CD2;
            if (c == "RGB_M_X")  return 0x5CD3;
            if (c == "RGB_M_G")  return 0x5CD4;
        }

        // Modifier wrappers
        auto stripMod = [&](const char* pfx, uint16_t bit, uint16_t& out) -> bool {
            size_t len = std::char_traits<char>::length(pfx);
            if (c.rfind(pfx, 0) == 0 && c.size() > len + 1 && c.back() == ')') {
                uint16_t inner = EncodeKeycode(c.substr(len, c.size() - len - 1), protoVer, legacyToBase);
                out = static_cast<uint16_t>(bit | inner);
                return true;
            }
            return false;
            };
        uint16_t modOut = 0;
        if (stripMod("C(", 0x0100, modOut) || stripMod("LCTL(", 0x0100, modOut)) return modOut;
        if (stripMod("S(", 0x0200, modOut) || stripMod("LSFT(", 0x0200, modOut)) return modOut;
        if (stripMod("A(", 0x0400, modOut) || stripMod("LALT(", 0x0400, modOut)) return modOut;
        if (stripMod("G(", 0x0800, modOut) || stripMod("LGUI(", 0x0800, modOut)) return modOut;

        for (const auto& def : KeycodeDb()) {
            if (c == def.code) return def.qmk;
        }
        return 0x0000;
    }





    // Protocol-aware QMK keycode decoder (supports VIA v9, v10, v11, and v12+)
    inline std::string DecodeKeycode(uint16_t raw, uint16_t protoVer = 12) {
        if (raw == 0x0000) return "KC_NO";
        if (raw == 0x0001) return "KC_TRNS";

        // VIA custom lighting keycodes (0x5F00..0x5F0D)
        if (raw >= 0x5F00 && raw <= 0x5F0D) {
            static const char* kViaLight[] = {
                "BR_INC", "BR_DEC", "EF_INC", "EF_DEC", "ES_INC", "ES_DEC",
                "H1_INC", "H1_DEC", "S1_INC", "S1_DEC", "H2_INC", "H2_DEC", "S2_INC", "S2_DEC"
            };
            return kViaLight[raw - 0x5F00];
        }

        // Macros checked BEFORE table lookup so v11 (0x7702) doesn't collide with v12 (0x7700)
        if (protoVer >= 12 && raw >= 0x7700 && raw <= 0x771F) return "QK_MACRO_" + std::to_string(raw - 0x7700);
        if (protoVer == 11 && raw >= 0x7702 && raw <= 0x7711) return "QK_MACRO_" + std::to_string(raw - 0x7702);
        if (protoVer < 11 && raw >= 0x5F12 && raw <= 0x5F21) return "QK_MACRO_" + std::to_string(raw - 0x5F12);

        // Layers (VIA v11+ vs VIA v9..10)
        if (protoVer >= 11) {
            if (raw >= 0x5200 && raw <= 0x521F) return "TO(" + std::to_string(raw - 0x5200) + ")";
            if (raw >= 0x5220 && raw <= 0x523F) return "MO(" + std::to_string(raw - 0x5220) + ")";
            if (raw >= 0x5240 && raw <= 0x525F) return "DF(" + std::to_string(raw - 0x5240) + ")";
            if (raw >= 0x5260 && raw <= 0x527F) return "TG(" + std::to_string(raw - 0x5260) + ")";
            if (raw >= 0x5280 && raw <= 0x529F) return "OSL(" + std::to_string(raw - 0x5280) + ")";
            if (raw >= 0x52C0 && raw <= 0x52DF) return "TT(" + std::to_string(raw - 0x52C0) + ")";
        }
        else {
            if (raw >= 0x5000 && raw <= 0x50FF) return "TO(" + std::to_string(raw & 0x0F) + ")";
            if (raw >= 0x5100 && raw <= 0x51FF) return "MO(" + std::to_string(raw & 0x1F) + ")";
            if (raw >= 0x5200 && raw <= 0x52FF) return "DF(" + std::to_string(raw & 0x1F) + ")";
            if (raw >= 0x5300 && raw <= 0x53FF) return "TG(" + std::to_string(raw & 0x1F) + ")";
            if (raw >= 0x5400 && raw <= 0x54FF) return "OSL(" + std::to_string(raw & 0x1F) + ")";
            if (raw >= 0x5800 && raw <= 0x58FF) return "TT(" + std::to_string(raw & 0x1F) + ")";
        }

        // Legacy v9..v10 Mouse keys (0x00F0..0x00FF)
        if (protoVer < 11 && raw >= 0x00F0 && raw <= 0x00FF) {
            static const char* kOldMouse[] = {
                "MS_UP", "MS_DOWN", "MS_LEFT", "MS_RGHT",
                "MS_BTN1", "MS_BTN2", "MS_BTN3", "MS_BTN4", "MS_BTN5",
                "MS_WHLU", "MS_WHLD", "MS_WHLL", "MS_WHLR",
                "MS_ACL0", "MS_ACL1", "MS_ACL2"
            };
            return kOldMouse[raw - 0x00F0];
        }

        // Legacy v9..v10 RGB, Backlight, Grave Esc & Boot
        if (protoVer < 11) {
            switch (raw) {
            case 0x5C00: return "QK_BOOT";
            case 0x5C16: return "QK_GESC";
            case 0x5CBD: return "BL_DOWN";  case 0x5CBE: return "BL_UP";    case 0x5CBF: return "BL_TOGG";
            case 0x5CC0: return "BL_STEP";  case 0x5CC1: return "BL_BRTG";
            case 0x5CC2: return "RGB_TOG";  case 0x5CC3: return "RGB_MOD";  case 0x5CC4: return "RGB_RMOD";
            case 0x5CC5: return "RGB_HUI";  case 0x5CC6: return "RGB_HUD";  case 0x5CC7: return "RGB_SAI";
            case 0x5CC8: return "RGB_SAD";  case 0x5CC9: return "RGB_VAI";  case 0x5CCA: return "RGB_VAD";
            case 0x5CCB: return "RGB_SPI";  case 0x5CCC: return "RGB_SPD";
            case 0x5CCD: return "RGB_M_P";  case 0x5CCE: return "RGB_M_B";  case 0x5CCF: return "RGB_M_R";
            case 0x5CD0: return "RGB_M_SW"; case 0x5CD1: return "RGB_M_SN"; case 0x5CD2: return "RGB_M_K";
            case 0x5CD3: return "RGB_M_X";  case 0x5CD4: return "RGB_M_G";
            default: break;
            }
        }

        // Exact match in table (basic, media, v11+ mouse/RGB/boot, common shortcuts)
        for (const auto& def : KeycodeDb()) {
            if (def.qmk == raw) return def.code;
        }

        // Dynamic modifier combos
        if (raw >= 0x0100 && raw <= 0x1FFF) {
            std::string inner = DecodeKeycode(static_cast<uint16_t>(raw & 0x00FF), protoVer);
            uint16_t mods = raw & 0x0F00;
            std::string res = inner;
            if (mods & 0x0200) res = "S(" + res + ")";
            if (mods & 0x0400) res = "A(" + res + ")";
            if (mods & 0x0800) res = "G(" + res + ")";
            if (mods & 0x0100) res = "C(" + res + ")";
            return res;
        }

        char hex[16];
        std::snprintf(hex, sizeof(hex), "0x%04X", raw);
        return hex;
    }







    inline std::string NormalizeKeycode(const std::string& code, uint16_t protoVer = 9) {
        std::string c = TrimAscii(ToUpperAscii(code));
        if (c.rfind("0X", 0) == 0 && c.size() <= 7) {
            try {
                uint16_t raw = static_cast<uint16_t>(std::stoul(c, nullptr, 16));
                return DecodeKeycode(raw, protoVer);
            }
            catch (...) {}
        }
        return code;
    }

    inline std::string ShortLabel(const std::string& code) {
        std::string norm = NormalizeKeycode(code);
        std::string c = TrimAscii(ToUpperAscii(norm));
        for (const auto& def : KeycodeDb()) {
            if (c == def.code) return def.label;
        }
        // Automatically resolve any legacy/long alias (KC_EXLM, KC_NLCK, KC_PASTE, KC_MS_ACCEL0, etc.)
        uint16_t raw = EncodeKeycode(c, 12);
        if (raw != 0) {
            for (const auto& def : KeycodeDb()) {
                if (def.qmk == raw) return def.label;
            }
        }
        if (c.rfind("TO(", 0) == 0 && c.size() > 4)   return "L>" + c.substr(3, c.size() - 4);
        if (c.rfind("MO(", 0) == 0 && c.size() > 4)   return "L+" + c.substr(3, c.size() - 4);
        if (c.rfind("TG(", 0) == 0 && c.size() > 4)   return "LT" + c.substr(3, c.size() - 4);
        if (c.rfind("DF(", 0) == 0 && c.size() > 4)   return "DF" + c.substr(3, c.size() - 4);
        if (c.rfind("OSL(", 0) == 0 && c.size() > 5)  return "OS" + c.substr(4, c.size() - 5);
        if (c.rfind("TT(", 0) == 0 && c.size() > 4)   return "TT" + c.substr(3, c.size() - 4);
        if (c.rfind("QK_MACRO_", 0) == 0)             return "M" + c.substr(9);
        if (c.rfind("MC_", 0) == 0)                   return "M" + c.substr(3);
        if (c.rfind("MACRO", 0) == 0 && c.size() > 5) return "M" + c.substr(5);
        if (c.rfind("KC_", 0) == 0) {
            std::string s = c.substr(3);
            return s.size() > 5 ? s.substr(0, 5) : s;
        }
        if (c.rfind("0X", 0) == 0 && c.size() > 2) {
            std::string h = c.substr(2);
            while (h.size() > 2 && h[0] == '0') h.erase(0, 1);
            return "#" + (h.size() > 4 ? h.substr(h.size() - 4) : h);
        }
        return c.size() > 6 ? c.substr(0, 6) : c;
    }

    // ─── Live RGB LED State & doio-me-v1 Per-Layer LED Schemes ──────────────────

    struct LedScheme {
        std::string name = "Ocean Blue";
        float brightness = 1.0f;
        float r1 = 0.10f, g1 = 0.45f, b1 = 0.90f; // primary
        float r2 = 0.95f, g2 = 0.30f, b2 = 0.55f; // secondary
        float speed = 1.0f;
        int   type = 0;
    };

    struct LedState {
        uint8_t brightness = 225;
        uint8_t effect = 1;
        uint8_t speed = 128;
        uint8_t hue = 151;
        uint8_t sat = 227;

        Rgb EvalColor(float nx, float ny, float timeSec) const {
            if (effect == 0 || brightness == 0) return { 28, 32, 44 };

            float spd = 0.25f + (speed / 255.0f) * 2.2f;
            uint8_t effKind = effect;
            if (effKind > 5) effKind = static_cast<uint8_t>(2 + (effKind % 4));

            switch (effKind) {
            case 1:
                return HsvToRgb(hue, sat, brightness);
            case 2: {
                float pulse = 0.28f + 0.72f * (0.5f + 0.5f * std::sin(timeSec * spd * 2.6f));
                return HsvToRgb(hue, sat, static_cast<uint8_t>(brightness * pulse));
            }
            case 3: {
                uint8_t h = static_cast<uint8_t>(std::fmod((nx * 0.75f + ny * 0.25f) * 255.0f + hue, 256.0f));
                return HsvToRgb(h, 245, brightness);
            }
            case 4: {
                float phase = timeSec * spd * 0.45f;
                float hf = std::fmod(nx * 0.65f + ny * 0.20f - phase, 1.0f);
                if (hf < 0.0f) hf += 1.0f;
                return HsvToRgb(static_cast<uint8_t>(hf * 255.0f), 245, brightness);
            }
            case 5: {
                float hf = std::fmod(timeSec * spd * 0.22f + hue / 255.0f, 1.0f);
                return HsvToRgb(static_cast<uint8_t>(hf * 255.0f), sat, brightness);
            }
            default:
                return HsvToRgb(hue, sat, brightness);
            }
        }

        const char* EffectLabel() const {
            switch (effect) {
            case 0: return "Off";
            case 1: return "Solid";
            case 2: return "Breathing";
            case 3: return "Rainbow";
            case 4: return "Wave";
            case 5: return "Cycle";
            default: return "FW Effect";
            }
        }
    };

    // ─── Per-Key Custom Color Presets & Press Animations ────────────────────────

    enum class KeyColorId : uint8_t { Auto = 0, Red, Blue, Green, Gold, Purple, COUNT };
    enum class KeyAnimId : uint8_t { Flash = 0, Ripple, Bounce, Spark, Rainbow, COUNT };

    inline const char* KeyColorName(uint8_t id) {
        switch (id) {
        case 1:  return "Red";
        case 2:  return "Blue";
        case 3:  return "Green";
        case 4:  return "Gold";
        case 5:  return "Purple";
        default: return "Auto";
        }
    }

    inline Rgb KeyColorRgb(uint8_t id) {
        switch (id) {
        case 1:  return { 245,  68,  88 };
        case 2:  return { 55, 165, 255 };
        case 3:  return { 52, 225, 132 };
        case 4:  return { 250, 195,  48 };
        case 5:  return { 182,  95, 255 };
        default: return { 110, 130, 175 };
        }
    }

    inline const char* KeyAnimName(uint8_t id) {
        switch (id) {
        case 1:  return "Ripple";
        case 2:  return "Bounce";
        case 3:  return "Spark";
        case 4:  return "Rainbow";
        default: return "Flash";
        }
    }

    // ─── DOIO KB16 Config State, Factory Default (doio-me-v1), Undo & JSON I/O ─

    struct UndoItem {
        int         layer = 0;
        int         slot = 0;
        std::string before;
        std::string after;
    };

    struct Kb16State {
        static constexpr int      kKeyCount = 16;
        static constexpr int      kSlotCount = 25;
        static constexpr int      kMaxLayers = 9;
        static constexpr int      kMaxMacros = 16;
        static constexpr uint32_t kDefaultVendorProductId = 4276969568u; // 0xFEED6060 (DOIO KB16)

        std::string formatTag = "doio-me-v1";
        std::string deviceName = "DOIO";
        uint32_t    vendorProductId = kDefaultVendorProductId;

        int  layerCount = kMaxLayers;
        int  activeLayer = 0;
        bool dirty = false;
        bool isV2Matrix = true; // true = KB16B-02 V2 (5x7), false = KB16-01 V1 (4x8)

        struct MatrixRC { int row; int col; };

        static MatrixRC SlotToMatrix(int slot, bool v2) {
            if (v2) {
                if (slot >= 0 && slot < kKeyCount) {
                    return { slot / 4, (slot % 4) + 1 };
                }
                static constexpr MatrixRC kV2Knobs[9] = {
                    { 4, 6 }, { 4, 5 }, { 3, 6 }, // Knob 1
                    { 1, 5 }, { 3, 5 }, { 0, 5 }, // Knob 2
                    { 0, 6 }, { 2, 5 }, { 1, 6 }  // Knob 3
                };
                if (slot >= kKeyCount && slot < kSlotCount) {
                    return kV2Knobs[slot - kKeyCount];
                }
                return { 0, 0 };
            }
            if (slot >= 0 && slot < kKeyCount) return { slot / 4, slot % 4 };
            if (slot >= kKeyCount && slot < kSlotCount) {
                int k = (slot - kKeyCount) / 3;
                int a = (slot - kKeyCount) % 3;
                return { k, 4 + a };
            }
            return { 0, 0 };
        }

        // Exact 9-layer default firmware table from the DOIO site (doio-me-v1, V2 5x7 flat indices 0..19)
        static const std::array<std::array<const char*, 20>, kMaxLayers>& FactoryDefaultRawLayers() {
            static const std::array<std::array<const char*, 20>, kMaxLayers> kDefault = { {
                    // Layer 0
                    { "KC_TRNS","KC_P1","KC_2","KC_3","KC_4","KC_TRNS","KC_PGDN",
                      "KC_TRNS","KC_5","KC_6","KC_7","KC_8","KC_UNDO","KC_PGUP",
                      "KC_TRNS","KC_9","KC_0","KC_UP","KC_ENT","KC_UNDO" },
                      // Layer 1
                      { "KC_TRNS","KC_A","KC_B","KC_C","KC_D","KC_H","KC_T",
                        "KC_TRNS","KC_I","KC_J","KC_K","KC_L","KC_G","KC_S",
                        "KC_TRNS","KC_O","KC_P","KC_Q","KC_R","KC_N" },
                        // Layer 2
                        { "KC_TRNS","KC_A","KC_S","KC_D","KC_NO","KC_END","KC_PGDN",
                          "KC_TRNS","KC_Z","KC_X","KC_C","KC_NO","KC_HOME","KC_PGUP",
                          "KC_TRNS","KC_SPC","KC_ENT","KC_UP","KC_NO","KC_ENT" },
                          // Layer 3
                          { "KC_TRNS","RGB_M_P","RGB_M_B","RGB_M_R","RGB_M_SW","RGB_HUI","RGB_SAI",
                            "KC_TRNS","RGB_M_SN","RGB_M_K","RGB_M_X","RGB_M_G","RGB_HUD","RGB_SAD",
                            "KC_TRNS","S1_DEC","S1_INC","S2_DEC","S2_INC","RGB_M_B" },
                            // Layer 4
                            { "KC_TRNS","QK_MACRO_0","QK_MACRO_1","QK_MACRO_2","QK_MACRO_3","KC_MNXT","KC_MFFD",
                              "KC_TRNS","QK_MACRO_5","QK_MACRO_6","QK_MACRO_7","QK_MACRO_8","KC_MPRV","KC_MRWD",
                              "KC_TRNS","QK_MACRO_9","QK_MACRO_10","QK_MACRO_11","QK_MACRO_12","KC_MPLY" },
                              // Layer 5
                              { "KC_TRNS","S(KC_GRV)","S(KC_1)","S(KC_2)","S(KC_3)","S(KC_7)","KC_PASTE",
                                "KC_TRNS","S(KC_8)","S(KC_9)","S(KC_0)","S(KC_MINS)","S(KC_6)","KC_COPY",
                                "KC_TRNS","S(KC_RBRC)","S(KC_BSLS)","KC_UP","S(KC_QUOT)","KC_CUT" },
                                // Layer 6
                                { "KC_TRNS","KC_F1","KC_F2","KC_F3","KC_F4","KC_PASTE","KC_MENU",
                                  "KC_TRNS","KC_F5","KC_F6","KC_F7","KC_F8","KC_CUT","KC_MAIL",
                                  "KC_TRNS","KC_F9","KC_F10","KC_UP","KC_F11","KC_CALC" },
                                  // Layer 7
                                  { "KC_TRNS","TG(1)","TG(2)","TG(3)","TG(4)","TG(8)","OSL(0)",
                                    "KC_TRNS","TG(9)","TO(0)","TO(1)","TO(2)","TG(7)","TT(9)",
                                    "KC_TRNS","TT(5)","TT(6)","TT(7)","TT(8)","OSL(5)" },
                                    // Layer 8
                                    { "KC_TRNS","KC_LNUM","KC_PSCR","KC_CAPS","KC_WWW_BACK","KC_PGDN","KC_RSFT",
                                      "KC_TRNS","KC_WWW_HOME","KC_SLCK","KC_TAB","KC_END","KC_PGUP","KC_LSFT",
                                      "KC_TRNS","KC_INS","KC_WWW_HOME","KC_UP","KC_1","KC_ENT" }
                                } };
            return kDefault;
        }

        std::array<std::array<std::string, kSlotCount>, kMaxLayers> layers{};
        std::array<std::array<uint8_t, kSlotCount>, kMaxLayers>     slotColors{};
        std::array<std::array<uint8_t, kSlotCount>, kMaxLayers>     slotAnims{};
        std::array<std::array<std::string, kSlotCount>, kMaxLayers> slotRunCmds{};
        std::array<LedScheme, kMaxLayers>                           ledSchemes{};
        std::array<std::string, kMaxMacros>                         macros{};
        LedState led{};

        std::vector<UndoItem> undoStack;
        std::vector<UndoItem> redoStack;

        Kb16State() { LoadFactoryDefaults(); }

        static std::string SlotName(int slot) {
            if (slot >= 0 && slot < kKeyCount) {
                char b[32];
                std::snprintf(b, sizeof(b), "Key [%d,%d]", slot / 4, slot % 4);
                return b;
            }
            if (slot >= kKeyCount && slot < kSlotCount) {
                int k = (slot - kKeyCount) / 3 + 1;
                int a = (slot - kKeyCount) % 3;
                const char* an = (a == 0) ? "CCW (-)" : (a == 1) ? "Click" : "CW (+)";
                char b[32];
                std::snprintf(b, sizeof(b), "Knob %d %s", k, an);
                return b;
            }
            return "None";
        }

        void ApplyLayerLedScheme(int li) {
            if (li < 0 || li >= kMaxLayers) return;
            const LedScheme& sc = ledSchemes[li];
            uint8_t h = 151, s = 227, v = 230;
            RgbToHsv(sc.r1, sc.g1, sc.b1, h, s, v);
            led.hue = h;
            led.sat = s;
            led.brightness = static_cast<uint8_t>(std::clamp(v * sc.brightness, 0.0f, 255.0f));
            led.speed = static_cast<uint8_t>(std::clamp(sc.speed * 128.0f, 0.0f, 255.0f));
            led.effect = (sc.type == 0) ? 1 : static_cast<uint8_t>(std::clamp(sc.type, 0, 255));
        }

        void LoadFactoryDefaults() {
            formatTag = "doio-me-v1";
            deviceName = "DOIO";
            vendorProductId = kDefaultVendorProductId;
            isV2Matrix = true;
            layerCount = kMaxLayers;
            activeLayer = 0;
            dirty = false;
            undoStack.clear();
            redoStack.clear();

            for (auto& l : layers)      l.fill("KC_TRNS");
            for (auto& c : slotColors)  c.fill(0);
            for (auto& a : slotAnims)   a.fill(0);
            for (auto& r : slotRunCmds) r.fill("");

            // Load user's exact 9-layer 5x7 (35-entry) default configuration
            static const char* const kUserDefaultLayers[9][35] = {
                {
                    "KC_TRNS", "KC_7", "KC_8", "KC_9", "QK_MACRO_0", "RGB_VAI", "KC_VOLD",
                    "KC_TRNS", "KC_4", "KC_5", "KC_6", "QK_MACRO_4", "RGB_VAD", "KC_VOLU",
                    "KC_TRNS", "KC_1", "KC_2", "KC_3", "QK_MACRO_5", "KC_MPLY", "KC_TRNS",
                    "KC_TRNS", "KC_UNDO", "QK_MACRO_1", "QK_MACRO_2", "QK_MACRO_3", "TO(1)", "RGB_SAI",
                    "KC_TRNS", "KC_TRNS", "KC_TRNS", "KC_TRNS", "KC_TRNS", "TO(8)", "RGB_SAD"
                },
                {
                    "KC_TRNS", "RGB_M_P", "RGB_M_B", "RGB_M_R", "RGB_M_SW", "MS_RGHT", "KC_VOLD",
                    "KC_TRNS", "RGB_RMOD", "RGB_M_K", "RGB_M_X", "RGB_M_G", "MS_LEFT", "KC_VOLU",
                    "KC_TRNS", "RGB_MOD", "BL_BRTG", "RGB_HUI", "RGB_HUD", "KC_MPLY", "KC_TRNS",
                    "KC_TRNS", "RGB_TOG", "RM_VALU", "RGB_SAI", "RGB_M_SW", "TO(2)", "MS_DOWN",
                    "KC_TRNS", "KC_TRNS", "KC_TRNS", "KC_TRNS", "KC_TRNS", "TO(0)", "MS_UP"
                },
                {
                    "KC_TRNS", "KC_A", "KC_B", "KC_C", "KC_D", "C(KC_Z)", "KC_UP",
                    "KC_TRNS", "KC_E", "KC_F", "KC_G", "KC_H", "C(KC_Y)", "KC_DOWN",
                    "KC_TRNS", "KC_I", "KC_J", "KC_K", "KC_L", "KC_HOME", "KC_TRNS",
                    "KC_TRNS", "KC_M", "KC_N", "KC_O", "KC_P", "TO(3)", "C(KC_V)",
                    "KC_TRNS", "KC_TRNS", "KC_TRNS", "KC_TRNS", "KC_TRNS", "TO(1)", "C(KC_C)"
                },
                {
                    "KC_TRNS", "KC_Q", "KC_R", "KC_S", "KC_T", "RGB_M_K", "RGB_MOD",
                    "KC_TRNS", "KC_U", "KC_V", "KC_W", "KC_X", "RGB_M_B", "RGB_RMOD",
                    "KC_TRNS", "KC_Y", "KC_Z", "KC_LBRC", "KC_RBRC", "RGB_TOG", "KC_TRNS",
                    "KC_TRNS", "S(KC_COMM)", "S(KC_DOT)", "S(KC_LBRC)", "S(KC_RBRC)", "TO(4)", "RGB_M_B",
                    "KC_TRNS", "KC_TRNS", "KC_TRNS", "KC_TRNS", "KC_TRNS", "TO(2)", "RGB_M_P"
                },
                {
                    "KC_TRNS", "KC_MINS", "KC_EQL", "KC_BSLS", "KC_SLSH", "KC_NO", "KC_NO",
                    "KC_TRNS", "KC_SCLN", "KC_QUOT", "KC_GRV", "KC_DOT", "KC_MPLY", "KC_NO",
                    "KC_TRNS", "S(KC_1)", "S(KC_2)", "S(KC_3)", "S(KC_4)", "KC_NO", "KC_TRNS",
                    "KC_TRNS", "S(KC_5)", "S(KC_7)", "S(KC_BSLS)", "S(KC_SCLN)", "TO(5)", "QK_MACRO_12",
                    "KC_TRNS", "KC_TRNS", "KC_TRNS", "KC_TRNS", "KC_TRNS", "TO(3)", "QK_MACRO_10"
                },
                {
                    "KC_TRNS", "KC_ESC", "KC_INS", "KC_HOME", "KC_PSCR", "KC_MSTP", "KC_VOLD",
                    "KC_TRNS", "KC_CAPS", "KC_SPC", "KC_END", "KC_TAB", "KC_MUTE", "KC_VOLU",
                    "KC_TRNS", "KC_LSFT", "KC_PGUP", "KC_UP", "KC_PGDN", "KC_MPLY", "KC_TRNS",
                    "KC_TRNS", "KC_LCTL", "KC_LEFT", "KC_DOWN", "KC_LEFT", "TO(6)", "KC_MNXT",
                    "KC_TRNS", "KC_TRNS", "KC_TRNS", "KC_TRNS", "KC_TRNS", "TO(4)", "KC_MPRV"
                },
                {
                    "KC_TRNS", "KC_F1", "KC_F2", "KC_F3", "KC_F4", "KC_RGHT", "KC_UP",
                    "KC_TRNS", "KC_F5", "KC_F6", "KC_F7", "KC_F8", "KC_LEFT", "KC_DOWN",
                    "KC_TRNS", "KC_F9", "KC_F10", "KC_F11", "KC_F12", "KC_HOME", "KC_TRNS",
                    "KC_TRNS", "C(KC_Z)", "C(KC_Y)", "C(KC_C)", "C(KC_V)", "TO(7)", "KC_PGDN",
                    "KC_TRNS", "KC_TRNS", "KC_TRNS", "KC_TRNS", "KC_TRNS", "TO(5)", "KC_PGUP"
                },
                {
                    "KC_TRNS", "KC_NO", "KC_NO", "KC_NO", "KC_NO", "KC_MUTE", "KC_VOLD",
                    "KC_TRNS", "KC_NO", "KC_NO", "KC_NO", "KC_NO", "KC_MSTP", "KC_VOLU",
                    "KC_TRNS", "KC_NO", "KC_NO", "KC_NO", "KC_NO", "KC_MPLY", "KC_TRNS",
                    "KC_TRNS", "KC_NO", "KC_NO", "KC_NO", "KC_NO", "TO(8)", "KC_MPRV",
                    "KC_TRNS", "KC_TRNS", "KC_TRNS", "KC_TRNS", "KC_TRNS", "TO(6)", "KC_MNXT"
                },
                {
                    "KC_TRNS", "MS_BTN1", "MS_BTN2", "MS_ACL0", "MS_WHLU", "KC_MUTE", "KC_VOLD",
                    "KC_TRNS", "KC_MPLY", "KC_MSTP", "KC_RSFT", "MS_WHLD", "KC_CALC", "KC_VOLU",
                    "KC_TRNS", "KC_MNXT", "KC_MPRV", "MS_UP", "KC_END", "KC_MPLY", "KC_TRNS",
                    "KC_TRNS", "KC_PGUP", "MS_LEFT", "MS_DOWN", "MS_RGHT", "TO(0)", "KC_MPRV",
                    "KC_TRNS", "KC_TRNS", "KC_TRNS", "KC_TRNS", "KC_TRNS", "KC_MSTP", "KC_MNXT"
                }
            };
            for (int li = 0; li < kMaxLayers; ++li) {
                for (int si = 0; si < kSlotCount; ++si) {
                    int flat = SlotToFlat(si, true);
                    if (flat >= 0 && flat < 35) {
                        layers[li][si] = NormalizeKeycode(kUserDefaultLayers[li][flat]);
                    }
                }
            }

            ledSchemes = { {
                { "Ocean Blue",    1.0f, 0.10f, 0.45f, 0.90f, 0.95f, 0.30f, 0.55f, 1.0f, 0 },
                { "Mint Green",    1.0f, 0.15f, 0.85f, 0.55f, 0.95f, 0.30f, 0.55f, 1.0f, 0 },
                { "Sunset Orange", 1.0f, 0.95f, 0.55f, 0.10f, 0.95f, 0.30f, 0.55f, 1.0f, 0 },
                { "Rose Pink",     1.0f, 0.95f, 0.30f, 0.55f, 0.95f, 0.30f, 0.55f, 1.0f, 0 },
                { "Lavender",      1.0f, 0.65f, 0.40f, 0.95f, 0.95f, 0.30f, 0.55f, 1.0f, 0 },
                { "Teal",          1.0f, 0.15f, 0.85f, 0.80f, 0.95f, 0.30f, 0.55f, 1.0f, 0 },
                { "Gold",          1.0f, 0.95f, 0.80f, 0.15f, 0.95f, 0.30f, 0.55f, 1.0f, 0 },
                { "White",         1.0f, 0.95f, 0.95f, 0.95f, 0.95f, 0.30f, 0.55f, 1.0f, 0 },
                { "Red Alert",     1.0f, 0.90f, 0.10f, 0.10f, 0.95f, 0.30f, 0.55f, 1.0f, 0 }
            } };

            macros.fill("");
            macros[0] = "{KC_PSCR}";
            macros[1] = "{+KC_LCTL}{+KC_C}{-KC_C}{-KC_LCTL}";
            macros[2] = "{+KC_LCTL}{+KC_X}{-KC_X}{-KC_LCTL}";
            macros[3] = "{+KC_LCTL}{+KC_V}{-KC_V}{-KC_LCTL}";
            macros[5] = "{KC_DEL}";

            slotColors[0] = { 0,0,4,1,0,0,0,2,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0 };
            slotColors[3] = { 1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0 };
            slotAnims[0]  = { 0,0,0,0,0,0,0,0,2,0,0,1,0,0,0,0,0,0,0,0,0,0,0,0,0 };

            slotRunCmds[3][0] = "appwiz.cpl,,1";
            slotRunCmds[5][0] = "appwiz.cpl,,1";
            const char* l7Runs[16] = {
                "desk.cpl", "desk.cpl,,2", "firewall.cpl", "main.cpl",
                "mmsys.cpl", "powercfg.cpl", "sysdm.cpl", "timedate.cpl",
                "appwiz.cpl", "control /name Microsoft.ActionCenter",
                "control /name Microsoft.AdministrativeTools",
                "control /name Microsoft.AutoPlay",
                "control /name Microsoft.BackupAndRestore",
                "control /name Microsoft.FolderOptions",
                "control /name Microsoft.ParentalControls",
                "control /name Microsoft.DevicesAndPrinters"
            };
            for (int i = 0; i < 16; ++i) slotRunCmds[7][i] = l7Runs[i];

            led.brightness = 217;
            led.effect = 1;
            led.speed = 128;
            led.hue = 109;
            led.sat = 210;
        }

        void LoadDemoDefaults() { LoadFactoryDefaults(); }

        uint8_t GetSlotColor(int layer, int slot) const {
            if (layer < 0 || layer >= kMaxLayers || slot < 0 || slot >= kSlotCount) return 0;
            return slotColors[layer][slot];
        }
        void SetSlotColor(int layer, int slot, uint8_t colorId) {
            if (layer < 0 || layer >= kMaxLayers || slot < 0 || slot >= kSlotCount) return;
            slotColors[layer][slot] = (colorId < static_cast<uint8_t>(KeyColorId::COUNT)) ? colorId : 0;
            dirty = true;
        }

        uint8_t GetSlotAnim(int layer, int slot) const {
            if (layer < 0 || layer >= kMaxLayers || slot < 0 || slot >= kSlotCount) return 0;
            return slotAnims[layer][slot];
        }
        void SetSlotAnim(int layer, int slot, uint8_t animId) {
            if (layer < 0 || layer >= kMaxLayers || slot < 0 || slot >= kSlotCount) return;
            slotAnims[layer][slot] = (animId < static_cast<uint8_t>(KeyAnimId::COUNT)) ? animId : 0;
            dirty = true;
        }

        const std::string& GetSlotRunCmd(int layer, int slot) const {
            static const std::string kEmpty;
            if (layer < 0 || layer >= kMaxLayers || slot < 0 || slot >= kSlotCount) return kEmpty;
            return slotRunCmds[layer][slot];
        }
        void SetSlotRunCmd(int layer, int slot, const std::string& cmd) {
            if (layer < 0 || layer >= kMaxLayers || slot < 0 || slot >= kSlotCount) return;
            slotRunCmds[layer][slot] = cmd;
            dirty = true;
        }

        const std::string& Get(int layer, int slot) const {
            static const std::string kNo = "KC_NO";
            if (layer < 0 || layer >= kMaxLayers || slot < 0 || slot >= kSlotCount) return kNo;
            return layers[layer][slot];
        }

        bool SetSlot(int layer, int slot, const std::string& code, bool pushUndo = true) {
            if (layer < 0 || layer >= kMaxLayers || slot < 0 || slot >= kSlotCount) return false;
            if (layers[layer][slot] == code) return false;
            if (pushUndo) {
                undoStack.push_back({ layer, slot, layers[layer][slot], code });
                if (undoStack.size() > 200) undoStack.erase(undoStack.begin());
                redoStack.clear();
            }
            layers[layer][slot] = code;
            dirty = true;
            return true;
        }

        bool Undo(UndoItem& applied) {
            if (undoStack.empty()) return false;
            applied = undoStack.back();
            undoStack.pop_back();
            layers[applied.layer][applied.slot] = applied.before;
            redoStack.push_back(applied);
            dirty = true;
            return true;
        }

        bool Redo(UndoItem& applied) {
            if (redoStack.empty()) return false;
            applied = redoStack.back();
            redoStack.pop_back();
            layers[applied.layer][applied.slot] = applied.after;
            undoStack.push_back(applied);
            dirty = true;
            return true;
        }

        static std::string JsonEscape(const std::string& s) {
            std::string out;
            out.reserve(s.size() + 4);
            for (char c : s) {
                if (c == '\\') out += "\\\\";
                else if (c == '"') out += "\\\"";
                else if (c == '\n') out += "\\n";
                else if (c == '\r') out += "\\r";
                else if (c == '\t') out += "\\t";
                else out.push_back(c);
            }
            return out;
        }

        static std::string FormatJsonFloat(float v) {
            char buf[32];
            std::snprintf(buf, sizeof(buf), "%.6f", static_cast<double>(v));
            std::string s(buf);
            while (s.size() > 2 && s.back() == '0' && s[s.size() - 2] != '.') s.pop_back();
            return s;
        }

        static std::string ToDoioKeycode(const std::string& kc) {
            std::string up = TrimAscii(ToUpperAscii(kc));
            if (up.rfind("MC_", 0) == 0 && up.size() > 3) {
                return "QK_MACRO_" + up.substr(3);
            }
            return kc;
        }

        static int SlotToFlat(int slot, bool v2) {
            MatrixRC rc = SlotToMatrix(slot, v2);
            return rc.row * (v2 ? 7 : 8) + rc.col;
        }

        // Saves in doio-me-v1 format with required "_format", "name": "DOIO", "vendorProductId": 4276969568
        bool SaveJson(const std::string& path) const {
            std::ofstream f(path, std::ios::trunc);
            if (!f.is_open()) return false;

            const std::string outFormat = formatTag.empty() ? "doio-me-v1" : formatTag;
            const std::string outName = deviceName.empty() ? "DOIO" : deviceName;
            const uint32_t    outVpId = (vendorProductId != 0) ? vendorProductId : kDefaultVendorProductId;

            f << "{\n";
            f << "  \"_format\": \"" << JsonEscape(outFormat) << "\",\n";

            // Layers (V2 5x7 = 35 cells with indices 0..19 matching doio-me-v1, V1 4x8 = 32 cells)
            const int cols = isV2Matrix ? 7 : 8;
            const int flatSize = isV2Matrix ? 35 : 32;
            f << "  \"layers\": [\n";
            for (int li = 0; li < layerCount; ++li) {
                std::vector<std::string> flat(flatSize, "KC_TRNS");
                for (int si = 0; si < kSlotCount; ++si) {
                    flat[SlotToFlat(si, isV2Matrix)] = ToDoioKeycode(layers[li][si]);
                }
                f << "    [";
                for (int fi = 0; fi < flatSize; ++fi) {
                    if (fi % cols == 0) f << "\n      ";
                    f << "\"" << JsonEscape(flat[fi]) << "\"" << (fi + 1 < flatSize ? ", " : "");
                }
                f << "\n    ]" << (li + 1 < layerCount ? "," : "") << "\n";
            }
            f << "  ],\n";

            // 9 per-layer LED schemes (doio-me-v1)
            f << "  \"ledSchemes\": [\n";
            for (int li = 0; li < kMaxLayers; ++li) {
                const LedScheme& sc = ledSchemes[li];
                f << "    {\n";
                f << "      \"brightness\": " << FormatJsonFloat(sc.brightness) << ",\n";
                f << "      \"name\": \"" << JsonEscape(sc.name) << "\",\n";
                f << "      \"primary\": {\n";
                f << "        \"b\": " << FormatJsonFloat(sc.b1) << ",\n";
                f << "        \"g\": " << FormatJsonFloat(sc.g1) << ",\n";
                f << "        \"r\": " << FormatJsonFloat(sc.r1) << "\n";
                f << "      },\n";
                f << "      \"secondary\": {\n";
                f << "        \"b\": " << FormatJsonFloat(sc.b2) << ",\n";
                f << "        \"g\": " << FormatJsonFloat(sc.g2) << ",\n";
                f << "        \"r\": " << FormatJsonFloat(sc.r2) << "\n";
                f << "      },\n";
                f << "      \"speed\": " << FormatJsonFloat(sc.speed) << ",\n";
                f << "      \"type\": " << sc.type << "\n";
                f << "    }" << (li + 1 < kMaxLayers ? "," : "") << "\n";
            }
            f << "  ],\n";

            // 16 Macros
            f << "  \"macros\": [\n";
            for (int i = 0; i < kMaxMacros; ++i) {
                f << "    \"" << JsonEscape(macros[i]) << "\"" << (i + 1 < kMaxMacros ? "," : "") << "\n";
            }
            f << "  ],\n";

            f << "  \"name\": \"" << JsonEscape(outName) << "\",\n";
            f << "  \"vendorProductId\": " << outVpId << ",\n";

            // Studio live LED & custom per-key settings
            f << "  \"led\": {\n";
            f << "    \"brightness\": " << static_cast<int>(led.brightness) << ",\n";
            f << "    \"effect\": " << static_cast<int>(led.effect) << ",\n";
            f << "    \"speed\": " << static_cast<int>(led.speed) << ",\n";
            f << "    \"hue\": " << static_cast<int>(led.hue) << ",\n";
            f << "    \"sat\": " << static_cast<int>(led.sat) << "\n";
            f << "  },\n";

            f << "  \"slotColors\": [\n";
            for (int li = 0; li < layerCount; ++li) {
                f << "    [";
                for (int si = 0; si < kSlotCount; ++si) {
                    f << static_cast<int>(slotColors[li][si]) << (si + 1 < kSlotCount ? "," : "");
                }
                f << "]" << (li + 1 < layerCount ? "," : "") << "\n";
            }
            f << "  ],\n";

            f << "  \"slotAnims\": [\n";
            for (int li = 0; li < layerCount; ++li) {
                f << "    [";
                for (int si = 0; si < kSlotCount; ++si) {
                    f << static_cast<int>(slotAnims[li][si]) << (si + 1 < kSlotCount ? "," : "");
                }
                f << "]" << (li + 1 < layerCount ? "," : "") << "\n";
            }
            f << "  ],\n";

            f << "  \"slotRunCmds\": [\n";
            for (int li = 0; li < layerCount; ++li) {
                f << "    [";
                for (int si = 0; si < kSlotCount; ++si) {
                    f << "\"" << JsonEscape(slotRunCmds[li][si]) << "\"" << (si + 1 < kSlotCount ? "," : "");
                }
                f << "]" << (li + 1 < layerCount ? "," : "") << "\n";
            }
            f << "  ]\n";
            f << "}\n";
            return f.good();
        }

        // Loads doio-me-v1 (20-entry or 35-entry V2), V1 32-entry, or compact Studio JSON
        bool LoadJson(const std::string& path) {
            std::ifstream f(path);
            if (!f.is_open()) return false;
            std::stringstream ss;
            ss << f.rdbuf();
            const std::string txt = ss.str();
            if (txt.empty()) return false;

            auto skipWsIn = [](const std::string& src, size_t& p) {
                while (p < src.size() && std::isspace(static_cast<unsigned char>(src[p]))) ++p;
                };
            auto parseStrIn = [&](const std::string& src, size_t& p, std::string& out) -> bool {
                skipWsIn(src, p);
                if (p >= src.size() || src[p] != '"') return false;
                ++p;
                out.clear();
                while (p < src.size() && src[p] != '"') {
                    if (src[p] == '\\' && p + 1 < src.size()) {
                        ++p;
                        if (src[p] == 'n') out.push_back('\n');
                        else if (src[p] == 't') out.push_back('\t');
                        else out.push_back(src[p]);
                    }
                    else {
                        out.push_back(src[p]);
                    }
                    ++p;
                }
                if (p < src.size() && src[p] == '"') { ++p; return true; }
                return false;
                };
            // Brace-depth-aware key lookup (matches only keys at depth == 1 inside `src`)
            auto findDepth1Key = [&](const std::string& src, const std::string& key) -> size_t {
                std::string needle = "\"" + key + "\"";
                int depth = 0;
                bool inStr = false;
                for (size_t i = 0; i < src.size(); ++i) {
                    char ch = src[i];
                    if (inStr) {
                        if (ch == '\\' && i + 1 < src.size()) { ++i; continue; }
                        if (ch == '"') inStr = false;
                        continue;
                    }
                    if (ch == '"') {
                        if (depth == 1 && i + needle.size() <= src.size()
                            && src.compare(i, needle.size(), needle) == 0) {
                            size_t p = i + needle.size();
                            skipWsIn(src, p);
                            if (p < src.size() && src[p] == ':') return p + 1;
                        }
                        inStr = true;
                    }
                    else if (ch == '{' || ch == '[') { ++depth; }
                    else if (ch == '}' || ch == ']') { --depth; }
                }
                return std::string::npos;
                };
            auto extractObject = [&](const std::string& src, size_t& p, std::string& outObj) -> bool {
                skipWsIn(src, p);
                if (p >= src.size() || src[p] != '{') return false;
                size_t start = p;
                int depth = 0;
                bool inStr = false;
                for (; p < src.size(); ++p) {
                    char ch = src[p];
                    if (inStr) {
                        if (ch == '\\' && p + 1 < src.size()) { ++p; continue; }
                        if (ch == '"') inStr = false;
                        continue;
                    }
                    if (ch == '"') inStr = true;
                    else if (ch == '{') ++depth;
                    else if (ch == '}') {
                        --depth;
                        if (depth == 0) {
                            outObj = src.substr(start, p - start + 1);
                            ++p;
                            return true;
                        }
                    }
                }
                return false;
                };
            auto parseFloatAt = [&](const std::string& src, size_t p, float& out) {
                if (p == std::string::npos) return;
                skipWsIn(src, p);
                char* endPtr = nullptr;
                float v = std::strtof(src.c_str() + p, &endPtr);
                if (endPtr != src.c_str() + p) out = v;
                };
            auto parseIntAt = [&](const std::string& src, size_t p, int& out) {
                if (p == std::string::npos) return;
                skipWsIn(src, p);
                char* endPtr = nullptr;
                long v = std::strtol(src.c_str() + p, &endPtr, 10);
                if (endPtr != src.c_str() + p) out = static_cast<int>(v);
                };
            auto parseUint32At = [&](const std::string& src, size_t p, uint32_t& out) {
                if (p == std::string::npos) return;
                skipWsIn(src, p);
                char* endPtr = nullptr;
                unsigned long long v = std::strtoull(src.c_str() + p, &endPtr, 10);
                if (endPtr != src.c_str() + p) out = static_cast<uint32_t>(v);
                };

            // Metadata ("_format", "name", "vendorProductId")
            std::string loadedFmt;
            if (size_t fp = findDepth1Key(txt, "_format"); fp != std::string::npos) {
                parseStrIn(txt, fp, loadedFmt);
            }
            formatTag = "doio-me-v1";

            std::string loadedName;
            if (size_t np = findDepth1Key(txt, "name"); np != std::string::npos && parseStrIn(txt, np, loadedName)) {
                if (!loadedName.empty()) deviceName = loadedName;
            }
            if (deviceName.empty()) deviceName = "DOIO";

            uint32_t loadedVpId = 0;
            if (size_t vp = findDepth1Key(txt, "vendorProductId"); vp != std::string::npos) {
                parseUint32At(txt, vp, loadedVpId);
            }
            vendorProductId = (loadedVpId != 0) ? loadedVpId : kDefaultVendorProductId;

            // Optional Studio "led" block
            bool hasLedBlock = false;
            if (size_t lp = findDepth1Key(txt, "led"); lp != std::string::npos) {
                std::string ledObj;
                if (extractObject(txt, lp, ledObj)) {
                    hasLedBlock = true;
                    auto getU8 = [&](const char* k, uint8_t& dst) {
                        int v = dst;
                        parseIntAt(ledObj, findDepth1Key(ledObj, k), v);
                        dst = static_cast<uint8_t>(std::clamp(v, 0, 255));
                        };
                    getU8("brightness", led.brightness);
                    getU8("effect", led.effect);
                    getU8("speed", led.speed);
                    getU8("hue", led.hue);
                    getU8("sat", led.sat);
                }
            }

            // doio-me-v1 "ledSchemes" array
            bool hasLedSchemes = false;
            if (size_t sp = findDepth1Key(txt, "ledSchemes"); sp != std::string::npos) {
                skipWsIn(txt, sp);
                if (sp < txt.size() && txt[sp] == '[') {
                    ++sp;
                    int idx = 0;
                    while (sp < txt.size() && idx < kMaxLayers) {
                        skipWsIn(txt, sp);
                        if (sp >= txt.size() || txt[sp] == ']') break;
                        if (txt[sp] == '{') {
                            std::string obj;
                            if (!extractObject(txt, sp, obj)) break;
                            LedScheme sc = ledSchemes[idx];
                            if (size_t kp = findDepth1Key(obj, "name"); kp != std::string::npos) parseStrIn(obj, kp, sc.name);
                            parseFloatAt(obj, findDepth1Key(obj, "brightness"), sc.brightness);
                            parseFloatAt(obj, findDepth1Key(obj, "speed"), sc.speed);
                            parseIntAt(obj, findDepth1Key(obj, "type"), sc.type);
                            if (size_t pp = findDepth1Key(obj, "primary"); pp != std::string::npos) {
                                std::string sub;
                                if (extractObject(obj, pp, sub)) {
                                    parseFloatAt(sub, findDepth1Key(sub, "r"), sc.r1);
                                    parseFloatAt(sub, findDepth1Key(sub, "g"), sc.g1);
                                    parseFloatAt(sub, findDepth1Key(sub, "b"), sc.b1);
                                }
                            }
                            if (size_t qp = findDepth1Key(obj, "secondary"); qp != std::string::npos) {
                                std::string sub;
                                if (extractObject(obj, qp, sub)) {
                                    parseFloatAt(sub, findDepth1Key(sub, "r"), sc.r2);
                                    parseFloatAt(sub, findDepth1Key(sub, "g"), sc.g2);
                                    parseFloatAt(sub, findDepth1Key(sub, "b"), sc.b2);
                                }
                            }
                            ledSchemes[idx++] = sc;
                            hasLedSchemes = true;
                        }
                        else {
                            ++sp;
                        }
                    }
                }
            }

            // Macros
            if (size_t mp = findDepth1Key(txt, "macros"); mp != std::string::npos) {
                skipWsIn(txt, mp);
                if (mp < txt.size() && txt[mp] == '[') {
                    ++mp;
                    int idx = 0;
                    while (mp < txt.size() && txt[mp] != ']' && idx < kMaxMacros) {
                        skipWsIn(txt, mp);
                        if (mp < txt.size() && txt[mp] == '"') {
                            std::string s;
                            if (parseStrIn(txt, mp, s)) macros[idx++] = s;
                        }
                        else {
                            ++mp;
                        }
                    }
                }
            }

            // Layers (supports 35-item V2, 20-item doio-me-v1 V2, 32-item V1, or compact 25-slot)
            bool loadedAnyLayer = false;
            if (size_t p = findDepth1Key(txt, "layers"); p != std::string::npos) {
                skipWsIn(txt, p);
                if (p < txt.size() && txt[p] == '[') {
                    ++p;
                    int li = 0;
                    while (p < txt.size() && li < kMaxLayers) {
                        skipWsIn(txt, p);
                        if (p >= txt.size() || txt[p] == ']') break;
                        if (txt[p] == '[') {
                            ++p;
                            std::vector<std::string> row;
                            while (p < txt.size()) {
                                skipWsIn(txt, p);
                                if (p >= txt.size() || txt[p] == ']') { if (p < txt.size()) ++p; break; }
                                if (txt[p] == '"') {
                                    std::string kc;
                                    if (parseStrIn(txt, p, kc)) row.push_back(kc);
                                }
                                else {
                                    ++p;
                                }
                            }
                            layers[li].fill("KC_TRNS");
                            bool isPartialV2 = (row.size() == 20)
                                || (loadedFmt == "doio-me-v1" && row.size() >= 15 && row.size() < 32);

                            if (row.size() >= 35 || isPartialV2) {
                                isV2Matrix = true;
                                for (int si = 0; si < kSlotCount; ++si) {
                                    int flat = SlotToFlat(si, true);
                                    if (flat >= 0 && static_cast<size_t>(flat) < row.size()) {
                                        layers[li][si] = NormalizeKeycode(row[flat]);
                                    }
                                }
                            }
                            else if (row.size() >= 32) {
                                isV2Matrix = false;
                                for (int si = 0; si < kSlotCount; ++si) {
                                    layers[li][si] = NormalizeKeycode(row[SlotToFlat(si, false)]);
                                }
                            }
                            else {
                                for (size_t i = 0; i < row.size() && i < static_cast<size_t>(kSlotCount); ++i) {
                                    layers[li][i] = NormalizeKeycode(row[i]);
                                }
                            }
                            ++li;
                            loadedAnyLayer = true;
                        }
                        else {
                            ++p;
                        }
                    }
                    if (li > 0) layerCount = std::clamp(li, 1, kMaxLayers);
                }
            }

            if (loadedAnyLayer) {
                activeLayer = std::clamp(activeLayer, 0, layerCount - 1);
                if (!hasLedBlock && hasLedSchemes) ApplyLayerLedScheme(activeLayer);
                dirty = false;
                undoStack.clear();
                redoStack.clear();
            }

            auto parseUint8Matrix = [&](const char* key,
                std::array<std::array<uint8_t, kSlotCount>, kMaxLayers>& dst,
                uint8_t maxVal) {
                    size_t p = findDepth1Key(txt, key);
                    if (p == std::string::npos) return;
                    skipWsIn(txt, p);
                    if (p >= txt.size() || txt[p] != '[') return;
                    ++p;
                    int li = 0;
                    while (p < txt.size() && li < kMaxLayers) {
                        skipWsIn(txt, p);
                        if (p >= txt.size() || txt[p] == ']') break;
                        if (txt[p] == '[') {
                            ++p;
                            int si = 0;
                            while (p < txt.size()) {
                                skipWsIn(txt, p);
                                if (p >= txt.size() || txt[p] == ']') { if (p < txt.size()) ++p; break; }
                                if (std::isdigit(static_cast<unsigned char>(txt[p]))) {
                                    int v = 0;
                                    while (p < txt.size() && std::isdigit(static_cast<unsigned char>(txt[p]))) {
                                        v = v * 10 + (txt[p++] - '0');
                                    }
                                    if (si < kSlotCount) {
                                        dst[li][si++] = static_cast<uint8_t>(std::clamp(v, 0, static_cast<int>(maxVal)));
                                    }
                                }
                                else {
                                    ++p;
                                }
                            }
                            ++li;
                        }
                        else {
                            ++p;
                        }
                    }
                };
            parseUint8Matrix("slotColors", slotColors, static_cast<uint8_t>(KeyColorId::COUNT) - 1);
            parseUint8Matrix("slotAnims", slotAnims, static_cast<uint8_t>(KeyAnimId::COUNT) - 1);

            if (size_t rp = findDepth1Key(txt, "slotRunCmds"); rp != std::string::npos) {
                skipWsIn(txt, rp);
                if (rp < txt.size() && txt[rp] == '[') {
                    ++rp;
                    int li = 0;
                    while (rp < txt.size() && li < kMaxLayers) {
                        skipWsIn(txt, rp);
                        if (rp >= txt.size() || txt[rp] == ']') break;
                        if (txt[rp] == '[') {
                            ++rp;
                            int si = 0;
                            while (rp < txt.size()) {
                                skipWsIn(txt, rp);
                                if (rp >= txt.size() || txt[rp] == ']') { if (rp < txt.size()) ++rp; break; }
                                if (txt[rp] == '"') {
                                    std::string s;
                                    if (parseStrIn(txt, rp, s) && si < kSlotCount) slotRunCmds[li][si++] = s;
                                }
                                else {
                                    ++rp;
                                }
                            }
                            ++li;
                        }
                        else {
                            ++rp;
                        }
                    }
                }
            }

            return loadedAnyLayer;
        }
    };

} // namespace kb16