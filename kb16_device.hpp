#pragma once
// kb16_device.hpp — Direct USB Raw HID (QMK / VIA) driver for DOIO KB16 using ONLY SDL3
// No map.exe, no Win32 APIs, no Administrator UAC required!

#include <SDL3/SDL.h>
#include <SDL3/SDL_hidapi.h>
#include "kb16_model.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <sstream>
#include <string>
#include <vector>

namespace kb16 {

    enum class LightProto {
        None,
        ViaV9RgbLight,   // protocol < 11: cmd 0x07/0x08 + value 0x80..0x83
        ViaV11RgbLight,  // protocol >= 11: cmd 0x07/0x08 + ch 2 + val 1..4
        ViaV11RgbMatrix  // protocol >= 11: cmd 0x07/0x08 + ch 3 + val 1..4
    };

    enum class EncoderMode {
        Matrix4x8,       // Stock DOIO KB16: knobs mapped in matrix
        ViaNative        // Modern QMK VIA: 0x14/0x15 encoder commands + click at col 4
    };

    class Kb16Device {
    public:


        static constexpr uint8_t CMD_GET_PROTO = 0x01;
        static constexpr uint8_t CMD_GET_KB_VALUE = 0x02;
        static constexpr uint8_t CMD_GET_KEYCODE = 0x04;
        static constexpr uint8_t CMD_SET_KEYCODE = 0x05;
        static constexpr uint8_t CMD_KEYMAP_RESET = 0x06;
        static constexpr uint8_t CMD_CUSTOM_SET = 0x07;
        static constexpr uint8_t CMD_CUSTOM_GET = 0x08;
        static constexpr uint8_t CMD_CUSTOM_SAVE = 0x09;
        static constexpr uint8_t CMD_EEPROM_RESET = 0x0B;
        static constexpr uint8_t CMD_MACRO_GET_COUNT = 0x0C;
        static constexpr uint8_t CMD_MACRO_GET_SIZE = 0x0D;
        static constexpr uint8_t CMD_MACRO_GET_BUF = 0x0E;
        static constexpr uint8_t CMD_MACRO_SET_BUF = 0x0F;
        static constexpr uint8_t CMD_MACRO_RESET = 0x10;
        static constexpr uint8_t CMD_GET_LAYER_COUNT = 0x11;
        static constexpr uint8_t CMD_GET_ENCODER = 0x14;
        static constexpr uint8_t CMD_SET_ENCODER = 0x15;
        static constexpr uint8_t CMD_UNHANDLED = 0xFF;

        static constexpr uint16_t VIA_USAGE_PAGE = 0xFF60;
        static constexpr uint16_t VIA_USAGE_ID = 0x0061;

         

        bool Init() {
            SDL_SetHint(SDL_HINT_HIDAPI_ENUMERATE_ONLY_CONTROLLERS, "0");
            return SDL_hid_init() == 0;
        }

        void Shutdown() {
            Disconnect();
            SDL_hid_exit();
        }

        bool        IsConnected()  const { return m_dev != nullptr; }
        uint16_t    ProtocolVer()  const { return m_protoVer; }
        int         MacroCount()   const { return m_macroCount; }
        uint16_t    MacroBufSize() const { return m_macroBufSize; }
        uint16_t    VendorId()     const { return m_vid; }
        uint16_t    ProductId()    const { return m_pid; }
        LightProto  LightingKind() const { return m_lightProto; }
        EncoderMode EncMode()      const { return m_encMode; }
        bool        IsV2Matrix()   const { return m_isV2Matrix; }
        void        SetV2Matrix(bool v2) { m_isV2Matrix = v2; }
        const std::string& ProductName() const { return m_productName; }

        const char* LightingName() const {
            switch (m_lightProto) {
            case LightProto::ViaV11RgbMatrix: return "RGB Matrix";
            case LightProto::ViaV11RgbLight:  return "RGBLight v3";
            case LightProto::ViaV9RgbLight:   return "RGBLight v2";
            default:                          return "Sim LED";
            }
        }

        void Disconnect() {
            if (m_consumerDev) {
                SDL_hid_close(m_consumerDev);
                m_consumerDev = nullptr;
            }
            if (m_dev) {
                SDL_hid_close(m_dev);
                m_dev = nullptr;
            }
            m_path.clear();
            m_productName.clear();
            m_vid = m_pid = 0;
            m_protoVer = 12;
            m_lightProto = LightProto::None;
            m_encMode = EncoderMode::Matrix4x8;
            m_hwLayerCount = Kb16State::kMaxLayers;
            m_macroCount = 0;
            m_macroBufSize = 0;
        }

        std::string PollHotplug(Kb16State& state, bool forceScan = false) {
            Uint64 now = SDL_GetTicks();
            Uint32 changeCount = SDL_hid_device_change_count();
            bool changed = (changeCount != m_lastChangeCount);
            if (changed) m_lastChangeCount = changeCount;

            if (m_dev) {
                if (changed || forceScan) {
                    uint8_t req[32] = { CMD_GET_PROTO };
                    uint8_t rsp[32] = {};
                    if (!Exchange(req, rsp, 120)) {
                        Disconnect();
                        return "DOIO KB16 disconnected";
                    }
                }
                return {};
            }

            if (!forceScan && !changed && m_lastScanMs != 0 && (now - m_lastScanMs) < 1500) {
                return {};
            }
            m_lastScanMs = now;

            if (TryAutoConnect()) {
                if (ReadAll(state)) {
                    char msg[128];
                    std::snprintf(msg, sizeof(msg), "Connected: %s (%04X:%04X, VIA v%u, %s)",
                        m_productName.c_str(), m_vid, m_pid, m_protoVer, LightingName());
                    return msg;
                }
                return "Connected to " + m_productName;
            }
            return {};
        }

        bool ReadAll(Kb16State& state, bool autoDetectMatrix = true) {
            if (!m_dev) return false;

            // 1) VIA protocol version
            uint8_t req[32] = { CMD_GET_PROTO };
            uint8_t rsp[32] = {};
            if (!Exchange(req, rsp, 200)) { Disconnect(); return false; }
            m_protoVer = static_cast<uint16_t>((rsp[1] << 8) | rsp[2]);
            if (m_protoVer == 0 || m_protoVer > 20) m_protoVer = 9;

            // 2) Layer count
            std::memset(req, 0, sizeof(req));
            req[0] = CMD_GET_LAYER_COUNT;
            if (Exchange(req, rsp, 200) && rsp[0] != CMD_UNHANDLED && rsp[1] >= 1) {
                state.layerCount = std::clamp(static_cast<int>(rsp[1]), 1, Kb16State::kMaxLayers);
            }
            else {
                state.layerCount = 4;
            }
            m_hwLayerCount = state.layerCount;
            state.activeLayer = std::clamp(state.activeLayer, 0, state.layerCount - 1);

            // Required DOIO doio-me-v1 metadata
            state.formatTag = "doio-me-v1";
            state.deviceName = "DOIO";
            state.vendorProductId = Kb16State::kDefaultVendorProductId;

            // 3) Auto-detect V2 (5x7) vs V1 (4x8) & encoder mode
            if (autoDetectMatrix) {
                uint16_t k00 = 0, k04 = 0, k45 = 0, k46 = 0;
                ReadMatrixKey(0, 0, 0, k00);
                ReadMatrixKey(0, 0, 4, k04);
                bool hasRow4 = ReadMatrixKey(0, 4, 5, k45) && ReadMatrixKey(0, 4, 6, k46);
                bool row4Active = hasRow4 && ((k45 > 0x0001) || (k46 > 0x0001));
                bool col0Unused = (k00 <= 0x0001) && (k04 > 0x0001);
                m_isV2Matrix = (row4Active || col0Unused);
                state.isV2Matrix = m_isV2Matrix;
            }
            else {
                m_isV2Matrix = state.isV2Matrix;
            }

            m_encMode = EncoderMode::Matrix4x8;
            if (!m_isV2Matrix && m_protoVer >= 10) {
                std::memset(req, 0, sizeof(req));
                req[0] = CMD_GET_ENCODER;
                req[1] = 0;
                req[2] = 0;
                req[3] = 0;
                if (Exchange(req, rsp, 120) && rsp[0] == CMD_GET_ENCODER) {
                    uint16_t ccw = static_cast<uint16_t>((rsp[4] << 8) | rsp[5]);
                    req[3] = 1;
                    uint16_t cw = 0;
                    if (Exchange(req, rsp, 120) && rsp[0] == CMD_GET_ENCODER) {
                        cw = static_cast<uint16_t>((rsp[4] << 8) | rsp[5]);
                    }
                    if (ccw != 0 || cw != 0) m_encMode = EncoderMode::ViaNative;
                }
            }

            // 4) Read 16 keys + 3 rotary knobs for every layer
            for (int li = 0; li < state.layerCount; ++li) {
                for (int si = 0; si < Kb16State::kKeyCount; ++si) {
                    auto rc = Kb16State::SlotToMatrix(si, m_isV2Matrix);
                    uint16_t raw = 0;
                    if (ReadMatrixKey(li, rc.row, rc.col, raw)) {
                        state.layers[li][si] = DecodeKeycode(raw, m_protoVer);
                    }
                }
                for (int k = 0; k < 3; ++k) {
                    int base = Kb16State::kKeyCount + k * 3;
                    if (m_encMode == EncoderMode::ViaNative) {
                        uint16_t ccw = 0, clk = 0, cw = 0;
                        if (ReadEncoderKey(li, k, false, ccw)) state.layers[li][base + 0] = DecodeKeycode(ccw, m_protoVer);
                        if (ReadMatrixKey(li, k, 4, clk))      state.layers[li][base + 1] = DecodeKeycode(clk, m_protoVer);
                        if (ReadEncoderKey(li, k, true, cw))  state.layers[li][base + 2] = DecodeKeycode(cw, m_protoVer);
                    }
                    else {
                        for (int a = 0; a < 3; ++a) {
                            auto rc = Kb16State::SlotToMatrix(base + a, m_isV2Matrix);
                            uint16_t raw = 0;
                            if (ReadMatrixKey(li, rc.row, rc.col, raw)) {
                                state.layers[li][base + a] = DecodeKeycode(raw, m_protoVer);
                            }
                        }
                    }
                }
            }

            // 5) Read VIA macros
            ReadMacros(state);

            // 6) Probe & read live RGB lighting
            ProbeAndReadLed(state.led);

            state.dirty = false;
            state.undoStack.clear();
            state.redoStack.clear();
            return true;
        }

        bool WriteSlot(int layer, int slotId, const std::string& code) {
            if (!m_dev || slotId < 0 || slotId >= Kb16State::kSlotCount) return false;
            uint16_t raw = EncodeKeycode(code, m_protoVer);

            if (slotId >= Kb16State::kKeyCount && m_encMode == EncoderMode::ViaNative) {
                int k = (slotId - Kb16State::kKeyCount) / 3;
                int a = (slotId - Kb16State::kKeyCount) % 3;
                if (a == 0) return WriteEncoderKey(layer, k, false, raw);
                if (a == 1) return WriteMatrixKey(layer, k, 4, raw);
                return WriteEncoderKey(layer, k, true, raw);
            }
            auto rc = Kb16State::SlotToMatrix(slotId, m_isV2Matrix);
            return WriteMatrixKey(layer, rc.row, rc.col, raw);
        }

        // Reset keyboard to the official DOIO site default (doio-me-v1, 9 layers, macros & LEDs)
        bool ResetToFirmwareDefaults(Kb16State& state) {
            state.LoadFactoryDefaults();
            m_isV2Matrix = state.isV2Matrix;
            if (!m_dev) return false;

            uint8_t req[32] = { CMD_GET_PROTO };
            uint8_t rsp[32] = {};
            if (Exchange(req, rsp, 200) && rsp[0] == CMD_GET_PROTO) {
                m_protoVer = static_cast<uint16_t>((rsp[1] << 8) | rsp[2]);
                if (m_protoVer == 0 || m_protoVer > 20) m_protoVer = 9;
            }
            std::memset(req, 0, sizeof(req));
            req[0] = CMD_GET_LAYER_COUNT;
            if (Exchange(req, rsp, 200) && rsp[0] != CMD_UNHANDLED && rsp[1] >= 1) {
                m_hwLayerCount = std::clamp(static_cast<int>(rsp[1]), 1, Kb16State::kMaxLayers);
            }

            // Reset keymap first so Row 3 & physical Layer Switch keep factory ROM defaults
            SendRaw({ CMD_KEYMAP_RESET });
            SDL_Delay(150);

            const auto& factory = Kb16State::FactoryDefaultRawLayers();
            int layersToWrite = std::min(state.layerCount, m_hwLayerCount);
            bool ok = true;

            for (int li = 0; li < layersToWrite; ++li) {
                for (int flat = 0; flat < 20; ++flat) {
                    int r = flat / 7;
                    int c = flat % 7;
                    uint16_t raw = EncodeKeycode(factory[li][flat], m_protoVer);
                    if (!WriteMatrixKey(li, r, c, raw) && c > 0) ok = false;
                }
                for (int si = 0; si < Kb16State::kSlotCount; ++si) {
                    if (Kb16State::SlotToFlat(si, true) >= 20) {
                        auto rc = Kb16State::SlotToMatrix(si, true);
                        uint16_t raw = 0;
                        if (ReadMatrixKey(li, rc.row, rc.col, raw)) {
                            state.layers[li][si] = DecodeKeycode(raw, m_protoVer);
                        }
                    }
                }
            }

            WriteMacros(state);

            if (m_lightProto == LightProto::None) {
                LedState dummy{};
                ProbeAndReadLed(dummy);
            }
            WriteLed(state.led);
            SaveLedEeprom();

            state.layerCount = layersToWrite;
            state.activeLayer = 0;
            state.dirty = false;
            state.undoStack.clear();
            state.redoStack.clear();
            return ok;
        }

        // Push entire config (layers + macros + live LEDs) to the keyboard
        bool FlashAll(const Kb16State& state) {
            if (!m_dev) return false;
            m_isV2Matrix = state.isV2Matrix;

            int layersToWrite = std::min(state.layerCount, m_hwLayerCount);
            for (int li = 0; li < layersToWrite; ++li) {
                for (int si = 0; si < Kb16State::kSlotCount; ++si) {
                    if (!WriteSlot(li, si, state.layers[li][si])) return false;
                }
            }
            WriteMacros(state);
            if (m_lightProto == LightProto::None) {
                LedState dummy{};
                ProbeAndReadLed(dummy);
            }
            WriteLed(state.led);
            SaveLedEeprom();
            return true;
        }

        bool WriteLed(const LedState& led) {
            if (!m_dev || m_lightProto == LightProto::None) return false;

            if (m_lightProto == LightProto::ViaV9RgbLight) {
                bool ok = true;
                ok &= SendRaw({ CMD_CUSTOM_SET, 0x80, led.brightness });
                ok &= SendRaw({ CMD_CUSTOM_SET, 0x81, led.effect });
                ok &= SendRaw({ CMD_CUSTOM_SET, 0x82, led.speed });
                ok &= SendRaw({ CMD_CUSTOM_SET, 0x83, led.hue, led.sat });
                return ok;
            }

            uint8_t ch = (m_lightProto == LightProto::ViaV11RgbMatrix) ? 3 : 2;
            bool ok = true;
            ok &= SendRaw({ CMD_CUSTOM_SET, ch, 1, led.brightness });
            ok &= SendRaw({ CMD_CUSTOM_SET, ch, 2, led.effect });
            ok &= SendRaw({ CMD_CUSTOM_SET, ch, 3, led.speed });
            ok &= SendRaw({ CMD_CUSTOM_SET, ch, 4, led.hue, led.sat });
            return ok;
        }

        bool SaveLedEeprom() {
            if (!m_dev || m_lightProto == LightProto::None) return false;
            if (m_lightProto == LightProto::ViaV9RgbLight) {
                return SendRaw({ CMD_CUSTOM_SAVE });
            }
            uint8_t ch = (m_lightProto == LightProto::ViaV11RgbMatrix) ? 3 : 2;
            return SendRaw({ CMD_CUSTOM_SAVE, ch });
        }

        bool ForceLedPower(bool on, const LedState& led, std::string& outProto) {
            outProto.clear();
            if (!m_dev) return false;

            uint8_t bri = on ? std::max<uint8_t>(led.brightness, 180) : 0;
            uint8_t eff = on ? std::max<uint8_t>(led.effect, 1) : 0;
            bool anyOk = false;

            if (SendRaw({ CMD_CUSTOM_SET, 3, 1, bri }) && SendRaw({ CMD_CUSTOM_SET, 3, 2, eff })) {
                SendRaw({ CMD_CUSTOM_SET, 3, 3, led.speed });
                SendRaw({ CMD_CUSTOM_SET, 3, 4, led.hue, led.sat });
                m_lightProto = LightProto::ViaV11RgbMatrix;
                outProto += "RGBMatrix ";
                anyOk = true;
            }
            if (SendRaw({ CMD_CUSTOM_SET, 2, 1, bri }) && SendRaw({ CMD_CUSTOM_SET, 2, 2, eff })) {
                SendRaw({ CMD_CUSTOM_SET, 2, 3, led.speed });
                SendRaw({ CMD_CUSTOM_SET, 2, 4, led.hue, led.sat });
                if (!anyOk) m_lightProto = LightProto::ViaV11RgbLight;
                outProto += "RGBLightV3 ";
                anyOk = true;
            }
            if (SendRaw({ CMD_CUSTOM_SET, 0x80, bri }) && SendRaw({ CMD_CUSTOM_SET, 0x81, eff })) {
                SendRaw({ CMD_CUSTOM_SET, 0x82, led.speed });
                SendRaw({ CMD_CUSTOM_SET, 0x83, led.hue, led.sat });
                if (!anyOk) m_lightProto = LightProto::ViaV9RgbLight;
                outProto += "RGBLightV2 ";
                anyOk = true;
            }
            if (SendRaw({ CMD_CUSTOM_SET, 1, 1, bri })) {
                SendRaw({ CMD_CUSTOM_SET, 1, 2, static_cast<uint8_t>(on ? 1 : 0) });
                outProto += "BacklightV3 ";
                anyOk = true;
            }
            if (SendRaw({ CMD_CUSTOM_SET, 0x09, bri })) {
                SendRaw({ CMD_CUSTOM_SET, 0x0A, static_cast<uint8_t>(on ? 1 : 0) });
                outProto += "BacklightV2 ";
                anyOk = true;
            }
            return anyOk;
        }

        bool ReadMacros(Kb16State& state) {
            if (!m_dev) return false;
            uint8_t req[32] = { CMD_MACRO_GET_COUNT };
            uint8_t rsp[32] = {};
            if (!Exchange(req, rsp, 150) || rsp[0] != CMD_MACRO_GET_COUNT) return false;
            m_macroCount = std::clamp(static_cast<int>(rsp[1]), 0, Kb16State::kMaxMacros);

            std::memset(req, 0, sizeof(req));
            req[0] = CMD_MACRO_GET_SIZE;
            if (!Exchange(req, rsp, 150) || rsp[0] != CMD_MACRO_GET_SIZE) return false;
            m_macroBufSize = static_cast<uint16_t>((rsp[1] << 8) | rsp[2]);
            if (m_macroCount <= 0 || m_macroBufSize == 0 || m_macroBufSize > 4096) return false;

            std::vector<uint8_t> raw(m_macroBufSize, 0);
            for (uint16_t off = 0; off < m_macroBufSize; off += 28) {
                uint8_t chunk = static_cast<uint8_t>(std::min<int>(28, m_macroBufSize - off));
                std::memset(req, 0, sizeof(req));
                req[0] = CMD_MACRO_GET_BUF;
                req[1] = static_cast<uint8_t>((off >> 8) & 0xFF);
                req[2] = static_cast<uint8_t>(off & 0xFF);
                req[3] = chunk;
                if (!Exchange(req, rsp, 150) || rsp[0] != CMD_MACRO_GET_BUF) break;
                std::memcpy(raw.data() + off, rsp + 4, chunk);
            }

            state.macros.fill("");
            size_t pos = 0;
            int safeCount = std::clamp(m_macroCount, 0, Kb16State::kMaxMacros);
            for (int mi = 0; mi < safeCount && pos < raw.size(); ++mi) {
                std::string s;
                while (pos < raw.size() && raw[pos] != 0x00) {
                    uint8_t b = raw[pos++];
                    if (m_protoVer >= 11) {
                        // VIA v11+: 0x01 SS_QMK_PREFIX + action (1=TAP, 2=DOWN, 3=UP, 4=DELAY)
                        if (b == 0x01 && pos < raw.size()) {
                            uint8_t action = raw[pos++];
                            if ((action == 0x01 || action == 0x02 || action == 0x03) && pos < raw.size()) {
                                uint8_t kc = raw[pos++];
                                const char* pfx = (action == 0x02) ? "+" : (action == 0x03) ? "-" : "";
                                s += "{" + std::string(pfx) + DecodeKeycode(kc, m_protoVer) + "}";
                            }
                            else if (action == 0x04) {
                                std::string num;
                                while (pos < raw.size() && raw[pos] != '|' && raw[pos] != 0x00) {
                                    if (std::isdigit(static_cast<unsigned char>(raw[pos]))) {
                                        num.push_back(static_cast<char>(raw[pos]));
                                    }
                                    ++pos;
                                }
                                if (pos < raw.size() && raw[pos] == '|') ++pos;
                                if (!num.empty()) s += "${" + num + "}";
                            }
                        }
                        else if (b >= 0x20 && b <= 0x7E) {
                            s.push_back(static_cast<char>(b));
                        }
                    }
                    else {
                        // VIA v9 / v10 (stock DOIO KB16): 2-byte commands without 0x01 prefix
                        if ((b == 0x01 || b == 0x02 || b == 0x03) && pos < raw.size()) {
                            uint8_t kc = raw[pos++];
                            const char* pfx = (b == 0x02) ? "+" : (b == 0x03) ? "-" : "";
                            s += "{" + std::string(pfx) + DecodeKeycode(kc, m_protoVer) + "}";
                        }
                        else if (b >= 0x20 && b <= 0x7E) {
                            s.push_back(static_cast<char>(b));
                        }
                    }
                }
                if (pos < raw.size() && raw[pos] == 0x00) ++pos;
                state.macros[static_cast<size_t>(mi)] = s;
            }
            return true;
        }

        bool WriteMacros(const Kb16State& state) {
            if (!m_dev) return false;
            if (m_macroBufSize == 0) {
                uint8_t req[32] = { CMD_MACRO_GET_COUNT };
                uint8_t rsp[32] = {};
                if (Exchange(req, rsp, 150) && rsp[0] == CMD_MACRO_GET_COUNT) {
                    m_macroCount = std::clamp(static_cast<int>(rsp[1]), 0, Kb16State::kMaxMacros);
                }
                std::memset(req, 0, sizeof(req));
                req[0] = CMD_MACRO_GET_SIZE;
                if (Exchange(req, rsp, 150) && rsp[0] == CMD_MACRO_GET_SIZE) {
                    m_macroBufSize = static_cast<uint16_t>((rsp[1] << 8) | rsp[2]);
                }
            }
            if (m_macroBufSize == 0 || m_macroBufSize > 4096) return false;

            int count = (m_macroCount > 0)
                ? std::clamp(m_macroCount, 1, Kb16State::kMaxMacros)
                : Kb16State::kMaxMacros;
            std::vector<uint8_t> buf;
            buf.reserve(m_macroBufSize);

            auto emitKey = [&](uint8_t act, uint8_t kc) {
                if (kc == 0) return;
                if (m_protoVer >= 11) buf.push_back(0x01); // SS_QMK_PREFIX only exists in VIA v11+
                buf.push_back(act);                        // 0x01=TAP, 0x02=DOWN, 0x03=UP
                buf.push_back(kc);
                };

            for (int mi = 0; mi < count; ++mi) {
                const std::string& s = state.macros[static_cast<size_t>(mi)];
                size_t i = 0;
                while (i < s.size()) {
                    // Delay syntax: ${250} (supported on VIA v11+; skipped on VIA v9/v10)
                    if (s[i] == '$' && i + 1 < s.size() && s[i + 1] == '{') {
                        size_t end = s.find('}', i + 2);
                        if (end != std::string::npos) {
                            if (m_protoVer >= 11) {
                                int ms = 50;
                                try { ms = std::clamp(std::stoi(s.substr(i + 2, end - (i + 2))), 1, 9999); }
                                catch (...) {}
                                buf.push_back(0x01);
                                buf.push_back(0x04);
                                for (char ch : std::to_string(ms)) buf.push_back(static_cast<uint8_t>(ch));
                                buf.push_back('|');
                            }
                            i = end + 1;
                            continue;
                        }
                    }

                    // Keycode or chord syntax: {KC_PSCR}, {+KC_LCTL}, {-KC_LCTL}, {KC_LGUI,KC_LSFT,KC_S}
                    if (s[i] == '{') {
                        size_t end = s.find('}', i + 1);
                        if (end != std::string::npos) {
                            std::string inside = s.substr(i + 1, end - (i + 1));
                            std::vector<std::string> parts;
                            std::stringstream ss(inside);
                            std::string tok;
                            while (std::getline(ss, tok, ',')) {
                                tok = TrimAscii(tok);
                                if (!tok.empty()) parts.push_back(tok);
                            }
                            if (parts.size() == 1) {
                                uint8_t act = 0x01;
                                std::string kcStr = parts[0];
                                if (!kcStr.empty() && kcStr[0] == '+') { act = 0x02; kcStr.erase(0, 1); }
                                else if (!kcStr.empty() && kcStr[0] == '-') { act = 0x03; kcStr.erase(0, 1); }
                                uint16_t kc = EncodeKeycode(kcStr, m_protoVer);
                                if (kc > 0 && kc <= 0xFF) {
                                    emitKey(act, static_cast<uint8_t>(kc));
                                }
                            }
                            else if (parts.size() > 1) {
                                std::vector<uint8_t> chord;
                                for (const auto& p : parts) {
                                    uint16_t kc = EncodeKeycode(p, m_protoVer);
                                    if (kc > 0 && kc <= 0xFF) chord.push_back(static_cast<uint8_t>(kc));
                                }
                                for (uint8_t kc : chord) emitKey(0x02, kc);
                                for (auto it = chord.rbegin(); it != chord.rend(); ++it) emitKey(0x03, *it);
                            }
                            i = end + 1;
                            continue;
                        }
                    }

                    // Plain printable ASCII text
                    if (static_cast<unsigned char>(s[i]) >= 0x20 && static_cast<unsigned char>(s[i]) <= 0x7E) {
                        buf.push_back(static_cast<uint8_t>(s[i]));
                    }
                    ++i;
                }
                buf.push_back(0x00);
            }

            if (buf.size() > m_macroBufSize) buf.resize(m_macroBufSize);
            else buf.resize(m_macroBufSize, 0x00);
            if (!buf.empty()) buf.back() = 0x00;

            for (uint16_t off = 0; off < m_macroBufSize; off += 28) {
                uint8_t chunk = static_cast<uint8_t>(std::min<int>(28, m_macroBufSize - off));
                uint8_t req[32] = {};
                uint8_t rsp[32] = {};
                req[0] = CMD_MACRO_SET_BUF;
                req[1] = static_cast<uint8_t>((off >> 8) & 0xFF);
                req[2] = static_cast<uint8_t>(off & 0xFF);
                req[3] = chunk;
                std::memcpy(req + 4, buf.data() + off, chunk);
                if (!Exchange(req, rsp, 150) || rsp[0] == CMD_UNHANDLED) return false;
            }
            return true;
        }

        bool PollConsumerKey(uint16_t& outUsage, uint16_t& outQmk) {
            outUsage = 0;
            outQmk = 0;
            if (!m_consumerDev) return false;

            uint8_t buf[16] = {};
            int n = SDL_hid_read_timeout(m_consumerDev, buf, sizeof(buf), 0);
            if (n <= 0) return false;

            uint16_t usage = 0;
            if (n >= 3)      usage = static_cast<uint16_t>(buf[1] | (buf[2] << 8));
            else if (n == 2) usage = static_cast<uint16_t>(buf[0] | (buf[1] << 8));
            if (usage == 0) return false;

            outUsage = usage;
            switch (usage) {
            case 0x00E2: outQmk = 0x00A8; break;
            case 0x00E9: outQmk = 0x00A9; break;
            case 0x00EA: outQmk = 0x00AA; break;
            case 0x00B5: outQmk = 0x00AB; break;
            case 0x00B6: outQmk = 0x00AC; break;
            case 0x00B7: outQmk = 0x00AD; break;
            case 0x00CD: outQmk = 0x00AE; break;
            case 0x00B8: outQmk = 0x00AF; break;
            case 0x0183: outQmk = 0x00B0; break;
            case 0x018A: outQmk = 0x00B1; break;
            case 0x0192: outQmk = 0x00B2; break;
            case 0x0194: outQmk = 0x00B3; break;
            case 0x0221: outQmk = 0x00B4; break;
            case 0x0223: outQmk = 0x00B5; break;
            case 0x0224: outQmk = 0x00B6; break;
            case 0x0225: outQmk = 0x00B7; break;
            case 0x0226: outQmk = 0x00B8; break;
            case 0x0227: outQmk = 0x00B9; break;
            case 0x022A: outQmk = 0x00BA; break;
            case 0x00B3: outQmk = 0x00BB; break;
            case 0x00B4: outQmk = 0x00BC; break;
            case 0x006F: outQmk = 0x00BD; break;
            case 0x0070: outQmk = 0x00BE; break;
            default: break;
            }
            return true;
        }

        bool PollMatrixState(uint8_t rowBits[5]) {
            rowBits[0] = rowBits[1] = rowBits[2] = rowBits[3] = rowBits[4] = 0;
            if (!m_dev) return false;
            uint8_t req[32] = { CMD_GET_KB_VALUE, 0x03 };
            uint8_t rsp[32] = {};
            if (!Exchange(req, rsp, 20)) return false;
            if (rsp[0] != CMD_GET_KB_VALUE) return false;
            for (int r = 0; r < 5; ++r) rowBits[r] = rsp[2 + r];
            return true;
        }

    private:
        SDL_hid_device* m_dev = nullptr;
        SDL_hid_device* m_consumerDev = nullptr;
        std::string     m_path;
        std::string     m_productName;
        uint16_t        m_vid = 0;
        uint16_t        m_pid = 0;
        uint16_t        m_protoVer = 12;
        LightProto      m_lightProto = LightProto::None;
        EncoderMode     m_encMode = EncoderMode::Matrix4x8;
        bool            m_isV2Matrix = true;
        int             m_hwLayerCount = Kb16State::kMaxLayers;
        int             m_macroCount = 0;
        uint16_t        m_macroBufSize = 0;
        Uint32          m_lastChangeCount = 0;
        Uint64          m_lastScanMs = 0;

        static std::string WideToAscii(const wchar_t* ws) {
            if (!ws) return {};
            std::string s;
            while (*ws) {
                wchar_t c = *ws++;
                s.push_back((c >= 32 && c < 127) ? static_cast<char>(c) : '?');
            }
            return s;
        }

        struct Candidate {
            std::string path;
            std::string name;
            uint16_t    vid = 0;
            uint16_t    pid = 0;
            int         score = 0;
        };

        bool TryAutoConnect() {
            SDL_hid_device_info* list = SDL_hid_enumerate(0, 0);
            if (!list) return false;

            std::vector<Candidate> cands;
            for (SDL_hid_device_info* cur = list; cur; cur = cur->next) {
                bool isViaEndpoint = (cur->usage_page == VIA_USAGE_PAGE && cur->usage == VIA_USAGE_ID);
                if (!isViaEndpoint) continue;

                std::string prod = WideToAscii(cur->product_string);
                std::string mfg = WideToAscii(cur->manufacturer_string);
                std::string up = ToUpperAscii(prod + " " + mfg);

                int score = 10;
                if (cur->vendor_id == 0xD010) score += 100;
                if (cur->vendor_id == 0xFEED && cur->product_id == 0x6060) score += 90;
                if (up.find("DOIO") != std::string::npos) score += 80;
                if (up.find("KB16") != std::string::npos || up.find("MEGALODON") != std::string::npos) score += 80;

                Candidate c;
                c.path = cur->path ? cur->path : "";
                c.name = prod.empty() ? "DOIO KB16" : prod;
                c.vid = cur->vendor_id;
                c.pid = cur->product_id;
                c.score = score;
                if (!c.path.empty()) cands.push_back(std::move(c));
            }
            SDL_hid_free_enumeration(list);

            std::sort(cands.begin(), cands.end(), [](const Candidate& a, const Candidate& b) {
                return a.score > b.score;
                });

            for (const auto& c : cands) {
                SDL_hid_device* h = SDL_hid_open_path(c.path.c_str());
                if (!h) continue;

                m_dev = h;
                uint8_t req[32] = { CMD_GET_PROTO };
                uint8_t rsp[32] = {};
                if (Exchange(req, rsp, 180) && rsp[0] == CMD_GET_PROTO) {
                    m_path = c.path;
                    m_productName = c.name;
                    m_vid = c.vid;
                    m_pid = c.pid;
                    OpenConsumerEndpoint();
                    return true;
                }
                SDL_hid_close(h);
                m_dev = nullptr;
            }
            return false;
        }

        void OpenConsumerEndpoint() {
            if (m_consumerDev) {
                SDL_hid_close(m_consumerDev);
                m_consumerDev = nullptr;
            }
            SDL_hid_device_info* list = SDL_hid_enumerate(m_vid, m_pid);
            if (!list) return;
            for (SDL_hid_device_info* cur = list; cur; cur = cur->next) {
                if (cur->usage_page == 0x000C && cur->usage == 0x0001 && cur->path) {
                    SDL_hid_device* ch = SDL_hid_open_path(cur->path);
                    if (ch) {
                        SDL_hid_set_nonblocking(ch, 1);
                        m_consumerDev = ch;
                        break;
                    }
                }
            }
            SDL_hid_free_enumeration(list);
        }

        bool Exchange(const uint8_t req32[32], uint8_t rsp32[32], int timeoutMs = 150) {
            if (!m_dev) return false;
            uint8_t tx[33] = {};
            tx[0] = 0x00;
            std::memcpy(tx + 1, req32, 32);

            if (SDL_hid_write(m_dev, tx, sizeof(tx)) < 0) return false;

            uint8_t rx[33] = {};
            int n = SDL_hid_read_timeout(m_dev, rx, sizeof(rx), timeoutMs);
            if (n <= 0) return false;

            std::memset(rsp32, 0, 32);
            if (n == 33 && rx[0] == 0x00) {
                std::memcpy(rsp32, rx + 1, 32);
            }
            else {
                std::memcpy(rsp32, rx, std::min(n, 32));
            }
            return true;
        }

        bool SendRaw(std::initializer_list<uint8_t> bytes) {
            uint8_t req[32] = {};
            uint8_t rsp[32] = {};
            size_t i = 0;
            for (uint8_t b : bytes) { if (i < 32) req[i++] = b; }
            return Exchange(req, rsp, 120) && rsp[0] != CMD_UNHANDLED;
        }

        bool ReadMatrixKey(int layer, int row, int col, uint16_t& outKc) {
            uint8_t req[32] = { CMD_GET_KEYCODE, static_cast<uint8_t>(layer),
                                static_cast<uint8_t>(row), static_cast<uint8_t>(col) };
            uint8_t rsp[32] = {};
            if (!Exchange(req, rsp, 120) || rsp[0] != CMD_GET_KEYCODE) return false;
            outKc = static_cast<uint16_t>((rsp[4] << 8) | rsp[5]);
            return true;
        }

        bool WriteMatrixKey(int layer, int row, int col, uint16_t kc) {
            uint8_t req[32] = { CMD_SET_KEYCODE, static_cast<uint8_t>(layer),
                                static_cast<uint8_t>(row), static_cast<uint8_t>(col),
                                static_cast<uint8_t>((kc >> 8) & 0xFF), static_cast<uint8_t>(kc & 0xFF) };
            uint8_t rsp[32] = {};
            return Exchange(req, rsp, 120) && rsp[0] == CMD_SET_KEYCODE;
        }

        bool ReadEncoderKey(int layer, int encId, bool cw, uint16_t& outKc) {
            uint8_t req[32] = { CMD_GET_ENCODER, static_cast<uint8_t>(layer),
                                static_cast<uint8_t>(encId), static_cast<uint8_t>(cw ? 1 : 0) };
            uint8_t rsp[32] = {};
            if (!Exchange(req, rsp, 120) || rsp[0] != CMD_GET_ENCODER) return false;
            outKc = static_cast<uint16_t>((rsp[4] << 8) | rsp[5]);
            return true;
        }

        bool WriteEncoderKey(int layer, int encId, bool cw, uint16_t kc) {
            uint8_t req[32] = { CMD_SET_ENCODER, static_cast<uint8_t>(layer),
                                static_cast<uint8_t>(encId), static_cast<uint8_t>(cw ? 1 : 0),
                                static_cast<uint8_t>((kc >> 8) & 0xFF), static_cast<uint8_t>(kc & 0xFF) };
            uint8_t rsp[32] = {};
            return Exchange(req, rsp, 120) && rsp[0] == CMD_SET_ENCODER;
        }

        void ProbeAndReadLed(LedState& led) {
            m_lightProto = LightProto::None;
            uint8_t req[32] = {};
            uint8_t rsp[32] = {};

            auto tryV11Channel = [&](uint8_t ch, LightProto proto) -> bool {
                std::memset(req, 0, sizeof(req));
                req[0] = CMD_CUSTOM_GET; req[1] = ch; req[2] = 1;
                if (!Exchange(req, rsp, 120) || rsp[0] == CMD_UNHANDLED) return false;
                m_lightProto = proto;
                led.brightness = rsp[3];

                req[2] = 2; if (Exchange(req, rsp, 120) && rsp[0] != CMD_UNHANDLED) led.effect = rsp[3];
                req[2] = 3; if (Exchange(req, rsp, 120) && rsp[0] != CMD_UNHANDLED) led.speed = rsp[3];
                req[2] = 4; if (Exchange(req, rsp, 120) && rsp[0] != CMD_UNHANDLED) {
                    led.hue = rsp[3];
                    led.sat = rsp[4];
                }
                return true;
                };

            if (m_protoVer >= 11) {
                if (tryV11Channel(3, LightProto::ViaV11RgbMatrix)) return;
                if (tryV11Channel(2, LightProto::ViaV11RgbLight))  return;
            }

            std::memset(req, 0, sizeof(req));
            req[0] = CMD_CUSTOM_GET; req[1] = 0x80;
            if (Exchange(req, rsp, 120) && rsp[0] != CMD_UNHANDLED) {
                m_lightProto = LightProto::ViaV9RgbLight;
                led.brightness = rsp[2];
                req[1] = 0x81; if (Exchange(req, rsp, 120) && rsp[0] != CMD_UNHANDLED) led.effect = rsp[2];
                req[1] = 0x82; if (Exchange(req, rsp, 120) && rsp[0] != CMD_UNHANDLED) led.speed = rsp[2];
                req[1] = 0x83; if (Exchange(req, rsp, 120) && rsp[0] != CMD_UNHANDLED) {
                    led.hue = rsp[2];
                    led.sat = rsp[3];
                }
            }
        }
    };

} // namespace kb16