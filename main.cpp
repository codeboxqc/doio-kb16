
// main.cpp — DOIO KB16 Live RGB Studio (Pure SDL3 + C++17, Visual Studio 2022)
// Only dependency: SDL3 (SDL3.lib + SDL3.dll)

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include "kb16_model.hpp"
#include "kb16_device.hpp"
#include "kb16_win_tools.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <deque>
#include <mutex>
#include <string>
#include <vector>

using namespace kb16;

float macroScrollY = 0.0f;


namespace {

    constexpr float kPi = 3.14159265358979323846f;

    // ─── Colorful SDL3 Geometry Primitives ──────────────────────────────────────

    inline SDL_FColor ToFColor(SDL_Color c) {
        return { c.r / 255.0f, c.g / 255.0f, c.b / 255.0f, c.a / 255.0f };
    }

    inline SDL_Color MakeCol(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255) {
        return SDL_Color{ r, g, b, a };
    }

    inline SDL_Color MixCol(SDL_Color a, SDL_Color b, float t) {
        t = std::clamp(t, 0.0f, 1.0f);
        return {
            static_cast<uint8_t>(a.r + (b.r - a.r) * t),
            static_cast<uint8_t>(a.g + (b.g - a.g) * t),
            static_cast<uint8_t>(a.b + (b.b - a.b) * t),
            static_cast<uint8_t>(a.a + (b.a - a.a) * t)
        };
    }

    void FillGradRect(SDL_Renderer* ren, SDL_FRect r, SDL_Color top, SDL_Color bot) {
        SDL_FColor ct = ToFColor(top), cb = ToFColor(bot);
        SDL_Vertex v[4] = {
            { { r.x,       r.y       }, ct, { 0, 0 } },
            { { r.x + r.w, r.y       }, ct, { 0, 0 } },
            { { r.x + r.w, r.y + r.h }, cb, { 0, 0 } },
            { { r.x,       r.y + r.h }, cb, { 0, 0 } },
        };
        const int idx[6] = { 0, 1, 2, 0, 2, 3 };
        SDL_RenderGeometry(ren, nullptr, v, 4, idx, 6);
    }

    void FillRoundRect(SDL_Renderer* ren, SDL_FRect r, float rad, SDL_Color col) {
        rad = std::min(rad, std::min(r.w, r.h) * 0.5f);
        if (rad < 1.0f) {
            SDL_SetRenderDrawColor(ren, col.r, col.g, col.b, col.a);
            SDL_RenderFillRect(ren, &r);
            return;
        }
        constexpr int kSeg = 5;
        std::vector<SDL_Vertex> verts;
        std::vector<int> indices;
        SDL_FColor fc = ToFColor(col);
        verts.push_back({ { r.x + r.w * 0.5f, r.y + r.h * 0.5f }, fc, { 0, 0 } });

        const float cx[4] = { r.x + r.w - rad, r.x + rad, r.x + rad, r.x + r.w - rad };
        const float cy[4] = { r.y + r.h - rad, r.y + r.h - rad, r.y + rad, r.y + rad };
        const float a0[4] = { 0.0f, kPi * 0.5f, kPi, kPi * 1.5f };

        for (int corner = 0; corner < 4; ++corner) {
            for (int i = 0; i <= kSeg; ++i) {
                float a = a0[corner] + (kPi * 0.5f) * (static_cast<float>(i) / kSeg);
                verts.push_back({ { cx[corner] + std::cos(a) * rad, cy[corner] + std::sin(a) * rad }, fc, { 0, 0 } });
            }
        }
        int ringCount = static_cast<int>(verts.size()) - 1;
        for (int i = 1; i <= ringCount; ++i) {
            indices.push_back(0);
            indices.push_back(i);
            indices.push_back(i == ringCount ? 1 : i + 1);
        }
        SDL_RenderGeometry(ren, nullptr, verts.data(), static_cast<int>(verts.size()),
            indices.data(), static_cast<int>(indices.size()));
    }

    void DrawRoundOutline(SDL_Renderer* ren, SDL_FRect r, float rad, float thick, SDL_Color col) {
        rad = std::min(rad, std::min(r.w, r.h) * 0.5f);
        constexpr int kSeg = 5;
        std::vector<SDL_FPoint> outer, inner;
        const float cx[4] = { r.x + r.w - rad, r.x + rad, r.x + rad, r.x + r.w - rad };
        const float cy[4] = { r.y + r.h - rad, r.y + r.h - rad, r.y + rad, r.y + rad };
        const float a0[4] = { 0.0f, kPi * 0.5f, kPi, kPi * 1.5f };
        float rIn = std::max(0.0f, rad - thick);

        for (int c = 0; c < 4; ++c) {
            for (int i = 0; i <= kSeg; ++i) {
                float a = a0[c] + (kPi * 0.5f) * (static_cast<float>(i) / kSeg);
                float cs = std::cos(a), sn = std::sin(a);
                outer.push_back({ cx[c] + cs * rad, cy[c] + sn * rad });
                inner.push_back({ cx[c] + cs * rIn, cy[c] + sn * rIn });
            }
        }
        SDL_FColor fc = ToFColor(col);
        std::vector<SDL_Vertex> verts;
        std::vector<int> idx;
        int n = static_cast<int>(outer.size());
        for (int i = 0; i < n; ++i) {
            verts.push_back({ outer[i], fc, { 0, 0 } });
            verts.push_back({ inner[i], fc, { 0, 0 } });
        }
        for (int i = 0; i < n; ++i) {
            int j = (i + 1) % n;
            int o0 = i * 2, i0 = i * 2 + 1, o1 = j * 2, i1 = j * 2 + 1;
            idx.push_back(o0); idx.push_back(o1); idx.push_back(i1);
            idx.push_back(o0); idx.push_back(i1); idx.push_back(i0);
        }
        SDL_RenderGeometry(ren, nullptr, verts.data(), static_cast<int>(verts.size()),
            idx.data(), static_cast<int>(idx.size()));
    }

    void FillGlowRect(SDL_Renderer* ren, SDL_FRect r, float spread, Rgb led, float strength = 1.0f) {
        for (int step = 3; step >= 1; --step) {
            float ex = spread * (step / 3.0f);
            uint8_t a = static_cast<uint8_t>(std::clamp((4 - step) * 28.0f * strength, 0.0f, 180.0f));
            FillRoundRect(ren, { r.x - ex, r.y - ex, r.w + ex * 2.0f, r.h + ex * 2.0f },
                10.0f + ex * 0.5f, MakeCol(led.r, led.g, led.b, a));
        }
    }

    void FillCircle(SDL_Renderer* ren, float cx, float cy, float rad, SDL_Color col, int segs = 28) {
        SDL_FColor fc = ToFColor(col);
        std::vector<SDL_Vertex> v;
        std::vector<int> idx;
        v.push_back({ { cx, cy }, fc, { 0, 0 } });
        for (int i = 0; i < segs; ++i) {
            float a = (2.0f * kPi * i) / segs;
            v.push_back({ { cx + std::cos(a) * rad, cy + std::sin(a) * rad }, fc, { 0, 0 } });
        }
        for (int i = 1; i <= segs; ++i) {
            idx.push_back(0);
            idx.push_back(i);
            idx.push_back(i == segs ? 1 : i + 1);
        }
        SDL_RenderGeometry(ren, nullptr, v.data(), static_cast<int>(v.size()),
            idx.data(), static_cast<int>(idx.size()));
    }

    void DrawRing(SDL_Renderer* ren, float cx, float cy, float rIn, float rOut, SDL_Color col, int segs = 32) {
        SDL_FColor fc = ToFColor(col);
        std::vector<SDL_Vertex> v;
        std::vector<int> idx;
        for (int i = 0; i < segs; ++i) {
            float a = (2.0f * kPi * i) / segs;
            float cs = std::cos(a), sn = std::sin(a);
            v.push_back({ { cx + cs * rOut, cy + sn * rOut }, fc, { 0, 0 } });
            v.push_back({ { cx + cs * rIn,  cy + sn * rIn  }, fc, { 0, 0 } });
        }
        for (int i = 0; i < segs; ++i) {
            int j = (i + 1) % segs;
            int o0 = i * 2, i0 = i * 2 + 1, o1 = j * 2, i1 = j * 2 + 1;
            idx.push_back(o0); idx.push_back(o1); idx.push_back(i1);
            idx.push_back(o0); idx.push_back(i1); idx.push_back(i0);
        }
        SDL_RenderGeometry(ren, nullptr, v.data(), static_cast<int>(v.size()),
            idx.data(), static_cast<int>(idx.size()));
    }

    void DrawArc(SDL_Renderer* ren, float cx, float cy, float rIn, float rOut,
        float aStart, float aEnd, SDL_Color col, int segs = 18) {
        SDL_FColor fc = ToFColor(col);
        std::vector<SDL_Vertex> v;
        std::vector<int> idx;
        v.reserve((segs + 1) * 2);
        idx.reserve(segs * 6);
        for (int i = 0; i <= segs; ++i) {
            float a = aStart + (aEnd - aStart) * (static_cast<float>(i) / segs);
            float cs = std::cos(a), sn = std::sin(a);
            v.push_back({ { cx + cs * rOut, cy + sn * rOut }, fc, { 0, 0 } });
            v.push_back({ { cx + cs * rIn,  cy + sn * rIn  }, fc, { 0, 0 } });
        }
        for (int i = 0; i < segs; ++i) {
            int o0 = i * 2, i0 = i * 2 + 1, o1 = (i + 1) * 2, i1 = (i + 1) * 2 + 1;
            idx.push_back(o0); idx.push_back(o1); idx.push_back(i1);
            idx.push_back(o0); idx.push_back(i1); idx.push_back(i0);
        }
        SDL_RenderGeometry(ren, nullptr, v.data(), static_cast<int>(v.size()),
            idx.data(), static_cast<int>(idx.size()));
    }

    void DrawPressAnimOverlay(SDL_Renderer* ren, float cx, float cy, float rad,
        float t, uint8_t animId, Rgb col) {
        if (t <= 0.0f || t >= 1.0f) return;
        float fade = 1.0f - t;
        if (animId == static_cast<uint8_t>(KeyAnimId::Ripple)) {
            float r1 = rad * (0.75f + t * 0.95f);
            uint8_t a1 = static_cast<uint8_t>(std::clamp(fade * 235.0f, 0.0f, 255.0f));
            DrawRing(ren, cx, cy, std::max(1.0f, r1 - 3.5f), r1, MakeCol(col.r, col.g, col.b, a1), 28);
            if (t > 0.15f) {
                float r2 = rad * (0.55f + (t - 0.15f) * 0.85f);
                uint8_t a2 = static_cast<uint8_t>(std::clamp((1.0f - t) * 160.0f, 0.0f, 255.0f));
                DrawRing(ren, cx, cy, std::max(1.0f, r2 - 2.0f), r2, MakeCol(255, 255, 255, a2), 24);
            }
        }
        else if (animId == static_cast<uint8_t>(KeyAnimId::Spark)) {
            float ease = 1.0f - fade * fade;
            uint8_t a = static_cast<uint8_t>(std::clamp(fade * 255.0f, 0.0f, 255.0f));
            for (int i = 0; i < 8; ++i) {
                float ang = (2.0f * kPi * i) / 8.0f + 0.35f;
                float dist = rad * (0.45f + ease * 0.95f);
                float sx = cx + std::cos(ang) * dist;
                float sy = cy + std::sin(ang) * dist;
                float sr = std::max(1.5f, 4.2f * fade);
                SDL_Color sc = (i % 2 == 0) ? MakeCol(col.r, col.g, col.b, a) : MakeCol(255, 250, 190, a);
                FillCircle(ren, sx, sy, sr, sc, 10);
            }
        }
        else if (animId == static_cast<uint8_t>(KeyAnimId::Rainbow)) {
            Rgb rb = HsvToRgb(static_cast<uint8_t>(static_cast<int>(t * 512.0f) & 0xFF), 255, 255);
            uint8_t a = static_cast<uint8_t>(std::clamp(fade * 220.0f, 0.0f, 255.0f));
            DrawRing(ren, cx, cy, rad * 0.82f, rad * (0.98f + t * 0.25f), MakeCol(rb.r, rb.g, rb.b, a), 28);
        }
    }

    


    void DrawText(SDL_Renderer* ren, float x, float y, const std::string& text,
        SDL_Color col, float scale = 1.25f) {
        if (text.empty()) return;
        SDL_SetRenderDrawColor(ren, col.r, col.g, col.b, col.a);
        if (std::abs(scale - 1.0f) < 0.001f) {
            SDL_RenderDebugText(ren, x, y, text.c_str());
            return;
        }

        // SDL3 multiplies the active clip rect by render scale — divide it first so clipped text is never cut off!
        bool hadClip = SDL_RenderClipEnabled(ren);
        SDL_Rect savedClip{};
        if (hadClip) {
            SDL_GetRenderClipRect(ren, &savedClip);
            int x0 = static_cast<int>(std::floor(savedClip.x / scale));
            int y0 = static_cast<int>(std::floor(savedClip.y / scale));
            int x1 = static_cast<int>(std::ceil((savedClip.x + savedClip.w) / scale));
            int y1 = static_cast<int>(std::ceil((savedClip.y + savedClip.h) / scale));
            SDL_Rect scaledClip{ x0, y0, std::max(0, x1 - x0), std::max(0, y1 - y0) };
            SDL_SetRenderScale(ren, scale, scale);
            SDL_SetRenderClipRect(ren, &scaledClip);
        }
        else {
            SDL_SetRenderScale(ren, scale, scale);
        }

        SDL_RenderDebugText(ren, x / scale, y / scale, text.c_str());

        SDL_SetRenderScale(ren, 1.0f, 1.0f);
        if (hadClip) {
            SDL_SetRenderClipRect(ren, &savedClip);
        }
    }

    void DrawTextCentered(SDL_Renderer* ren, SDL_FRect box, const std::string& text,
        SDL_Color col, float scale = 1.25f) {
        if (text.empty()) return;
        float baseW = static_cast<float>(text.size()) * SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE;
        float maxW = std::max(8.0f, box.w - 6.0f);
        if (baseW * scale > maxW) {
            scale = std::max(0.7f, maxW / baseW);
        }
        float tw = baseW * scale;
        float th = SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE * scale;
        DrawText(ren, box.x + (box.w - tw) * 0.5f, box.y + (box.h - th) * 0.5f, text, col, scale);
    }


    // ─── Minimal Immediate-Mode UI Helpers ──────────────────────────────────────

    struct UiInput {
        SDL_FPoint mouse{ 0, 0 };
        bool       down = false;
        bool       clicked = false;
        bool       released = false;
        float      wheelY = 0.0f;
    };

    struct ScrollDrag {
        int   activeId = -1;
        float grabOffset = 0.0f;
    };

    bool UiPillButton(SDL_Renderer* ren, const UiInput& in, SDL_FRect box, const std::string& label,
        SDL_Color base, bool selected = false, float textScale = 1.15f) {
        bool hot = SDL_PointInRectFloat(&in.mouse, &box);
        SDL_Color bg = selected ? MixCol(base, MakeCol(255, 255, 255), 0.25f)
            : hot ? MixCol(base, MakeCol(255, 255, 255), 0.14f)
            : base;
        FillRoundRect(ren, box, 7.0f, bg);
        DrawRoundOutline(ren, box, 7.0f, selected ? 2.0f : 1.0f,
            selected ? MakeCol(255, 240, 120) : MixCol(bg, MakeCol(255, 255, 255), 0.28f));

        float lum = (bg.r * 0.299f + bg.g * 0.587f + bg.b * 0.114f);
        SDL_Color tc = (lum > 160.0f) ? MakeCol(16, 18, 28) : MakeCol(242, 246, 255);
        DrawTextCentered(ren, box, label, tc, textScale);
        return hot && in.clicked;
    }

    bool UiSlider(SDL_Renderer* ren, const UiInput& in, SDL_FRect track, const char* label,
        uint8_t& val, SDL_Color fillCol, int& activeSliderId, int myId) {
        DrawText(ren, track.x, track.y - 16.0f,
            std::string(label) + ": " + std::to_string(val), MakeCol(215, 222, 240), 1.15f);

        bool hot = SDL_PointInRectFloat(&in.mouse, &track);
        if (hot && in.clicked) activeSliderId = myId;
        if (in.released && activeSliderId == myId) activeSliderId = -1;

        bool changed = false;
        if (activeSliderId == myId && in.down) {
            float t = std::clamp((in.mouse.x - track.x) / std::max(1.0f, track.w), 0.0f, 1.0f);
            uint8_t nv = static_cast<uint8_t>(t * 255.0f + 0.5f);
            if (nv != val) { val = nv; changed = true; }
        }

        float pct = val / 255.0f;
        FillRoundRect(ren, track, 6.0f, MakeCol(28, 32, 48));
        if (pct > 0.01f) {
            FillRoundRect(ren, { track.x, track.y, std::max(10.0f, track.w * pct), track.h }, 6.0f, fillCol);
        }
        DrawRoundOutline(ren, track, 6.0f, 1.0f, MakeCol(90, 102, 136));
        float kx = track.x + track.w * pct;
        FillCircle(ren, kx, track.y + track.h * 0.5f, 8.0f, MakeCol(245, 248, 255));
        DrawRing(ren, kx, track.y + track.h * 0.5f, 5.0f, 8.0f, fillCol);
        return changed;
    }

    // Large, working 18px-wide interactive scrollbar (^ / v buttons, track click-to-jump, smooth drag thumb)
    void UiScrollbar(SDL_Renderer* ren, const UiInput& in, SDL_FRect box,
        float& scrollY, float contentH, float viewH,
        ScrollDrag& drag, int myId, SDL_Color accentCol, float dt) {
        float maxScroll = std::max(0.0f, contentH - viewH);
        scrollY = std::clamp(scrollY, 0.0f, maxScroll);

        FillRoundRect(ren, box, 6.0f, MakeCol(18, 22, 36));
        DrawRoundOutline(ren, box, 6.0f, 1.0f, MakeCol(58, 70, 104));

        float btnH = std::min(22.0f, box.h * 0.22f);
        SDL_FRect upBtn{ box.x + 1.0f, box.y + 1.0f, box.w - 2.0f, btnH };
        SDL_FRect dnBtn{ box.x + 1.0f, box.y + box.h - btnH - 1.0f, box.w - 2.0f, btnH };
        SDL_FRect track{ box.x + 2.0f, upBtn.y + upBtn.h + 3.0f,
                         box.w - 4.0f, std::max(24.0f, dnBtn.y - (upBtn.y + upBtn.h) - 6.0f) };

        bool canScroll = (maxScroll > 1.0f);
        bool upHot = canScroll && SDL_PointInRectFloat(&in.mouse, &upBtn);
        bool dnHot = canScroll && SDL_PointInRectFloat(&in.mouse, &dnBtn);

        SDL_Color btnBase = canScroll ? MakeCol(44, 54, 84) : MakeCol(26, 30, 44);
        FillRoundRect(ren, upBtn, 5.0f, upHot ? MixCol(btnBase, accentCol, 0.48f) : btnBase);
        DrawTextCentered(ren, upBtn, "^", canScroll ? MakeCol(240, 246, 255) : MakeCol(85, 95, 120), 1.15f);

        FillRoundRect(ren, dnBtn, 5.0f, dnHot ? MixCol(btnBase, accentCol, 0.48f) : btnBase);
        DrawTextCentered(ren, dnBtn, "v", canScroll ? MakeCol(240, 246, 255) : MakeCol(85, 95, 120), 1.15f);

        if (upHot && in.clicked)                          scrollY -= 48.0f;
        else if (upHot && in.down && drag.activeId == -1) scrollY -= 420.0f * dt;

        if (dnHot && in.clicked)                          scrollY += 48.0f;
        else if (dnHot && in.down && drag.activeId == -1) scrollY += 420.0f * dt;

        if (!canScroll) {
            if (drag.activeId == myId) drag.activeId = -1;
            return;
        }

        float thumbH = std::clamp(track.h * (viewH / std::max(1.0f, contentH)), 42.0f, track.h);
        float usable = std::max(1.0f, track.h - thumbH);
        float thumbY = track.y + (scrollY / maxScroll) * usable;
        SDL_FRect thumb{ track.x, thumbY, track.w, thumbH };

        bool thumbHot = SDL_PointInRectFloat(&in.mouse, &thumb);
        bool trackHot = SDL_PointInRectFloat(&in.mouse, &track);

        if (in.clicked) {
            if (thumbHot) {
                drag.activeId = myId;
                drag.grabOffset = in.mouse.y - thumb.y;
            }
            else if (trackHot) {
                drag.activeId = myId;
                drag.grabOffset = thumbH * 0.5f;
                float t = std::clamp((in.mouse.y - track.y - drag.grabOffset) / usable, 0.0f, 1.0f);
                scrollY = t * maxScroll;
            }
        }
        if (in.released && drag.activeId == myId) {
            drag.activeId = -1;
        }
        if (drag.activeId == myId && in.down) {
            float t = std::clamp((in.mouse.y - track.y - drag.grabOffset) / usable, 0.0f, 1.0f);
            scrollY = t * maxScroll;
        }

        scrollY = std::clamp(scrollY, 0.0f, maxScroll);
        thumb.y = track.y + (scrollY / maxScroll) * usable;

        bool dragging = (drag.activeId == myId);
        SDL_Color thumbCol = dragging ? MixCol(accentCol, MakeCol(255, 255, 255), 0.25f)
            : thumbHot ? MixCol(accentCol, MakeCol(255, 255, 255), 0.14f)
            : MixCol(accentCol, MakeCol(70, 84, 122), 0.32f);
        FillRoundRect(ren, thumb, 6.0f, thumbCol);
        DrawRoundOutline(ren, thumb, 6.0f, dragging ? 1.5f : 1.0f,
            dragging ? MakeCol(255, 242, 130) : MixCol(thumbCol, MakeCol(255, 255, 255), 0.35f));

        float midY = thumb.y + thumb.h * 0.5f;
        SDL_SetRenderDrawColor(ren, 18, 22, 36, 185);
        for (int g = -1; g <= 1; ++g) {
            SDL_RenderLine(ren, thumb.x + 3.0f, midY + g * 4.0f, thumb.x + thumb.w - 3.0f, midY + g * 4.0f);
        }
    }

    // ─── Pleasant SDL3 Synth Chime for Key Tester ───────────────────────────────

    class KeySynth {
    public:
        void Init() {
            SDL_AudioSpec spec{};
            spec.channels = 1;
            spec.format = SDL_AUDIO_F32;
            spec.freq = 44100;
            m_stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr);
            if (m_stream) SDL_ResumeAudioStreamDevice(m_stream);
        }
        void Shutdown() {
            if (m_stream) { SDL_DestroyAudioStream(m_stream); m_stream = nullptr; }
        }
        void PlayKeyNote(int idx) {
            if (!m_stream || !enabled) return;
            static const float kNotes[16] = {
                261.63f, 293.66f, 329.63f, 392.00f,
                440.00f, 523.25f, 587.33f, 659.25f,
                783.99f, 880.00f, 1046.50f, 1174.66f,
                1318.51f, 1567.98f, 1760.00f, 2093.00f
            };
            size_t noteIdx = (idx >= 0) ? (static_cast<size_t>(idx) % 16u) : 0u;
            float freq = kNotes[noteIdx];
            constexpr size_t kSamples = 4410;
            std::vector<float> buf(kSamples, 0.0f);
            for (size_t i = 0; i < kSamples; ++i) {
                float t = static_cast<float>(i) / 44100.0f;
                float env = std::exp(-t * 28.0f) * std::min(1.0f, t * 250.0f);
                buf[i] = 0.16f * env * (std::sin(2.0f * kPi * freq * t)
                    + 0.25f * std::sin(4.0f * kPi * freq * t));
            }
            SDL_PutAudioStreamData(m_stream, buf.data(), static_cast<int>(buf.size() * sizeof(float)));
        }
        bool enabled = true;
    private:
        SDL_AudioStream* m_stream = nullptr;
    };




    // ─── Async Native File Dialog Bridge ────────────────────────────────────────

    struct PendingDialog {
        std::mutex  mtx;
        bool        ready = false;
        bool        isSave = false;
        std::string path;
    };

    static const SDL_DialogFileFilter kJsonFilters[] = {
        { "DOIO Config JSON", "json" },
        { "All Files",        "*"    }
    };

    void SDLCALL OnOpenDialog(void* ud, const char* const* filelist, int /*filter*/) {
        auto* pd = static_cast<PendingDialog*>(ud);
        if (!filelist || !filelist[0]) return;
        std::lock_guard<std::mutex> lk(pd->mtx);
        pd->isSave = false;
        pd->path = filelist[0];
        pd->ready = true;
    }

    void SDLCALL OnSaveDialog(void* ud, const char* const* filelist, int /*filter*/) {
        auto* pd = static_cast<PendingDialog*>(ud);
        if (!filelist || !filelist[0]) return;
        std::lock_guard<std::mutex> lk(pd->mtx);
        pd->isSave = true;
        pd->path = filelist[0];
        if (pd->path.size() < 5 || ToLowerAscii(pd->path.substr(pd->path.size() - 5)) != ".json") {
            pd->path += ".json";
        }
        pd->ready = true;
    }

    // ─── Main Studio Application ────────────────────────────────────────────────

    enum class Tab { Keys = 0, Macros, Test, WinTools };

    enum class TextFocus { None = 0, KeySearch, MacroEdit, WinToolSearch };

    struct StudioApp {
        SDL_Window* win = nullptr;
        SDL_Renderer* ren = nullptr;
        Kb16State     state;
        Kb16Device    dev;
        KeySynth      synth;
        PendingDialog dialog;
        std::string   prefPath;

        // UI State
        Tab         tab = Tab::Keys;
        int         selectedSlot = 0;
        KeyCat      selectedCat = KeyCat::All;
        TextFocus   focus = TextFocus::None;
        std::string keySearch;
        float       keyScrollY = 0.0f;

        int         selectedMacro = 0;
        WinToolCat  selectedWinCat = WinToolCat::All;
        std::string winToolSearch;
        float       winToolScrollY = 0.0f;
        int         selectedWinToolIdx = 0;
        float       testScrollY = 0.0f;
        int         activeSlider = -1;
        ScrollDrag  scrollDrag{};
        float       frameDt = 1.0f / 60.0f;
        bool        pickingColor = false;
        bool        liveLedSync = true;
        bool        ledDirty = false;
        Uint64      lastLedSendMs = 0;

        // Live Hardware Switch Matrix & Test Log
        std::array<bool, 25>    physDown{};
        std::array<float, 25>   physHitTime{};
        std::array<float, 3>    knobAngle{};
        std::array<float, 3>    knobTargetAngle{};
        std::array<float, 3>    knobClickAnim{};
        std::array<float, 3>    knobTurnDir{};
        std::array<float, 3>    knobTurnFlash{};
        Uint64                  lastFrameMs = 0;
        Uint64                  lastMatrixPollMs = 0;
        std::array<uint8_t, 5>  lastRawRows{};
        std::string             lastDebugKey = "Key: (waiting...)";
        std::string             lastDebugMatrix = "Matrix[0..4]: 00 00 00 00 00";
        std::deque<std::string> testLog;

        // Status Toast Banner
        std::string toastText = "Plug in DOIO KB16 — auto-detect active (No map.exe / No Admin)";
        SDL_Color   toastCol = MakeCol(70, 175, 255);
        Uint64      toastUntilMs = 0;
        Uint64      resetConfirmUntilMs = 0;

        // 2.5s Cool Chipset Transfer Animation (for Read / Default / Flash)
        Uint64      chipAnimStartMs = 0;
        Uint64      chipAnimUntilMs = 0;
        std::string chipAnimTitle;
        SDL_Color   chipAnimCol     = MakeCol(70, 225, 195);

        void StartChipsetAnim(const std::string& title, SDL_Color col, Uint64 durMs = 2500) {
            chipAnimStartMs = SDL_GetTicks();
            chipAnimUntilMs = chipAnimStartMs + durMs;
            chipAnimTitle   = title;
            chipAnimCol     = col;
        }

        void SetToast(const std::string& msg, SDL_Color col = MakeCol(70, 210, 145), Uint64 durMs = 4500) {
            toastText = msg;
            toastCol = col;
            toastUntilMs = SDL_GetTicks() + durMs;
        }

        void SetFocus(TextFocus f) {
            if (focus == f) return;
            focus = f;
            if (focus != TextFocus::None) SDL_StartTextInput(win);
            else                          SDL_StopTextInput(win);
        }

        void ApplyKeyToSelected(const std::string& code) {
            if (!state.SetSlot(state.activeLayer, selectedSlot, code, true)) return;
            if (dev.IsConnected()) {
                if (dev.WriteSlot(state.activeLayer, selectedSlot, code)) {
                    SetToast("Live updated " + Kb16State::SlotName(selectedSlot) + " -> " + code,
                        MakeCol(60, 220, 140), 2500);
                }
                else {
                    SetToast("Write failed — check USB cable", MakeCol(245, 95, 95), 3500);
                }
            }
            else {
                SetToast("Assigned " + Kb16State::SlotName(selectedSlot) + " -> " + code + " (offline)",
                    MakeCol(245, 190, 75), 2500);
            }
            SaveAutoSession();
        }

        void DoUndo() {
            UndoItem u;
            if (!state.Undo(u)) return;
            if (dev.IsConnected()) dev.WriteSlot(u.layer, u.slot, u.before);
            SetToast("Undo: " + Kb16State::SlotName(u.slot) + " -> " + u.before, MakeCol(130, 175, 255), 2200);
            SaveAutoSession();
        }

        void DoRedo() {
            UndoItem u;
            if (!state.Redo(u)) return;
            if (dev.IsConnected()) dev.WriteSlot(u.layer, u.slot, u.after);
            SetToast("Redo: " + Kb16State::SlotName(u.slot) + " -> " + u.after, MakeCol(130, 175, 255), 2200);
            SaveAutoSession();
        }

        void SaveAutoSession() {
            if (!prefPath.empty()) state.SaveJson(prefPath + "last_kb16.json");
        }

        void PushLog(const std::string& line) {
            char buf[96];
            float sec = SDL_GetTicks() / 1000.0f;
            std::snprintf(buf, sizeof(buf), "[%6.2fs] %s", sec, line.c_str());
            testLog.push_front(buf);
            if (testLog.size() > 120) testLog.pop_back();
        }

        void TriggerKnobEvent(int kIdx, int action, float timeSec, const char* source, bool logAndChime) {
            if (kIdx < 0 || kIdx >= 3 || action < 0 || action >= 3) return;
            int slot = Kb16State::kKeyCount + kIdx * 3 + action;
            physHitTime[slot] = timeSec;
            if (action == 0) {
                knobTargetAngle[kIdx] -= 0.65f;
                knobTurnDir[kIdx] = -1.0f;
                knobTurnFlash[kIdx] = 1.0f;
            }
            else if (action == 1) {
                knobClickAnim[kIdx] = 1.0f;
            }
            else {
                knobTargetAngle[kIdx] += 0.65f;
                knobTurnDir[kIdx] = 1.0f;
                knobTurnFlash[kIdx] = 1.0f;
            }
            if (logAndChime) {
                synth.PlayKeyNote(slot);
                PushLog(std::string(source) + " " + Kb16State::SlotName(slot) + " -> " + state.Get(state.activeLayer, slot));
            }
        }

        static uint16_t ScancodeToQmk(SDL_Scancode sc, SDL_Keymod mod) {
            uint16_t base = 0;
            if (sc >= SDL_SCANCODE_A && sc <= SDL_SCANCODE_KP_DECIMAL) {
                base = static_cast<uint16_t>(sc);
            }
            else if (sc >= SDL_SCANCODE_LCTRL && sc <= SDL_SCANCODE_RGUI) {
                base = static_cast<uint16_t>(sc);
            }
            else {
                switch (sc) {
                case SDL_SCANCODE_APPLICATION:          base = 0x0065; break;
                case SDL_SCANCODE_MENU:                 base = 0x0076; break;
                case SDL_SCANCODE_UNDO:                 base = 0x007A; break;
                case SDL_SCANCODE_CUT:                  base = 0x007B; break;
                case SDL_SCANCODE_COPY:                 base = 0x007C; break;
                case SDL_SCANCODE_PASTE:                base = 0x007D; break;
                case SDL_SCANCODE_FIND:                 base = 0x007E; break;
                case SDL_SCANCODE_MUTE:                 base = 0x00A8; break;
                case SDL_SCANCODE_VOLUMEUP:             base = 0x00A9; break;
                case SDL_SCANCODE_VOLUMEDOWN:           base = 0x00AA; break;
                case SDL_SCANCODE_MEDIA_NEXT_TRACK:     base = 0x00AB; break;
                case SDL_SCANCODE_MEDIA_PREVIOUS_TRACK: base = 0x00AC; break;
                case SDL_SCANCODE_MEDIA_STOP:           base = 0x00AD; break;
                case SDL_SCANCODE_MEDIA_PLAY:           base = 0x00AE; break;
                case SDL_SCANCODE_MEDIA_PLAY_PAUSE:     base = 0x00AE; break;
                case SDL_SCANCODE_MEDIA_FAST_FORWARD:   base = 0x00BB; break;
                case SDL_SCANCODE_MEDIA_REWIND:         base = 0x00BC; break;
                case SDL_SCANCODE_AC_SEARCH:            base = 0x00B4; break;
                case SDL_SCANCODE_AC_HOME:              base = 0x00B5; break;
                case SDL_SCANCODE_AC_BACK:              base = 0x00B6; break;
                case SDL_SCANCODE_AC_FORWARD:           base = 0x00B7; break;
                case SDL_SCANCODE_AC_STOP:              base = 0x00B8; break;
                case SDL_SCANCODE_AC_REFRESH:           base = 0x00B9; break;
                case SDL_SCANCODE_AC_BOOKMARKS:         base = 0x00BA; break;
                default: break;
                }
            }
            if (base == 0) return 0;
            if (base >= 0x00E0 && base <= 0x00E7) return base;
            uint16_t m = 0;
            if (mod & SDL_KMOD_CTRL)  m |= 0x0100;
            if (mod & SDL_KMOD_SHIFT) m |= 0x0200;
            if (mod & SDL_KMOD_ALT)   m |= 0x0400;
            if (mod & SDL_KMOD_GUI)   m |= 0x0800;
            return static_cast<uint16_t>(m | base);
        }

        bool MatchKnobTurnFromQmk(uint16_t raw, SDL_Scancode sc, float timeSec, std::string& outMatch) {
            outMatch.clear();
            for (int i = 0; i < Kb16State::kKeyCount; ++i) {
                if (physDown[i]) return false;
            }
            if (raw == 0) return false;

            auto tryLayer = [&](int li) -> bool {
                for (int k = 0; k < 3; ++k) {
                    int baseSlot = Kb16State::kKeyCount + k * 3;
                    for (int a : { 0, 2 }) {
                        const std::string& code = state.Get(li, baseSlot + a);
                        uint16_t slotQmk = EncodeKeycode(code, 12);
                        bool hit = (slotQmk != 0 && slotQmk == raw)
                            || (code == "QK_GESC" && (sc == SDL_SCANCODE_ESCAPE || sc == SDL_SCANCODE_GRAVE))
                            || (code == "KC_UNDO" && (sc == SDL_SCANCODE_UNDO || raw == 0x011D));
                        if (hit) {
                            char mb[48];
                            std::snprintf(mb, sizeof(mb), "L%d K%d %s", li, k + 1, a == 0 ? "CCW" : "CW");
                            outMatch = mb;
                            TriggerKnobEvent(k, a, timeSec, "Turn", tab == Tab::Test);
                            return true;
                        }
                    }
                }
                return false;
                };

            if (tryLayer(state.activeLayer)) return true;
            for (int li = 0; li < state.layerCount; ++li) {
                if (li != state.activeLayer && tryLayer(li)) return true;
            }
            return false;
        }

        bool MatchKnobTurnFromKey(SDL_Scancode sc, SDL_Keymod mod, float timeSec, std::string& outMatch) {
            return MatchKnobTurnFromQmk(ScancodeToQmk(sc, mod), sc, timeSec, outMatch);
        }

        bool MatchKnobTurnFromWheel(float wheelY, float timeSec) {
            const char* target = (wheelY > 0.0f) ? "MS_WHLU" : "MS_WHLD";
            for (int k = 0; k < 3; ++k) {
                int baseSlot = Kb16State::kKeyCount + k * 3;
                for (int a : { 0, 2 }) {
                    if (state.Get(state.activeLayer, baseSlot + a) == target) {
                        TriggerKnobEvent(k, a, timeSec, "Turn", tab == Tab::Test);
                        return true;
                    }
                }
            }
            return false;
        }

        void UpdateKnobAnimations(float dt) {
            for (int k = 0; k < 3; ++k) {
                knobAngle[k] += (knobTargetAngle[k] - knobAngle[k]) * std::min(1.0f, dt * 16.0f);
                knobTurnFlash[k] = std::max(0.0f, knobTurnFlash[k] - dt * 2.6f);
                int clickSlot = Kb16State::kKeyCount + k * 3 + 1;
                if (physDown[clickSlot]) knobClickAnim[k] = 1.0f;
                else                     knobClickAnim[k] = std::max(0.0f, knobClickAnim[k] - dt * 3.8f);
            }
        }

        // ─── Top Bar ────────────────────────────────────────────────────────────
        void DrawTopBar(const UiInput& in, float winW, float timeSec) {
            SDL_FRect bar{ 0, 0, winW, 56.0f };
            FillGradRect(ren, bar, MakeCol(22, 26, 44), MakeCol(16, 18, 32));

            Rgb accent = state.led.EvalColor(0.5f, 0.5f, timeSec);
            SDL_SetRenderDrawColor(ren, accent.r, accent.g, accent.b, 200);
            SDL_FRect line{ 0, 54.0f, winW, 2.0f };
            SDL_RenderFillRect(ren, &line);

            DrawText(ren, 16.0f, 11.0f, "DOIO KB16 STUDIO", MakeCol(245, 248, 255), 1.65f);

            bool conn = dev.IsConnected();
            SDL_Color dotCol = conn ? MakeCol(55, 235, 130) : MakeCol(245, 165, 55);
            FillCircle(ren, 23.0f, 40.0f, 5.0f, dotCol);
            std::string badge = conn
                ? (dev.ProductName() + " | " + (state.isV2Matrix ? "V2 5x7" : "V1 4x8")
                    + " | VIA v" + std::to_string(dev.ProtocolVer()) + " | " + dev.LightingName())
                : "Searching USB HID (0xFF60)... Demo Mode";
            DrawText(ren, 34.0f, 35.0f, badge, conn ? MakeCol(135, 245, 185) : MakeCol(235, 185, 105), 1.1f);

            float rx = winW - 14.0f;
            auto placeRight = [&](float w, const char* txt, SDL_Color col) -> bool {
                rx -= w;
                bool hit = UiPillButton(ren, in, { rx, 12.0f, w, 32.0f }, txt, col, false, 1.1f);
                rx -= 8.0f;
                return hit;
                };

            if (placeRight(74.0f, "Flash", conn ? MakeCol(215, 65, 135) : MakeCol(70, 74, 92))) {
                StartChipsetAnim("FLASHING CHIPSET...", MakeCol(235, 75, 165));
                if (conn) {
                    if (dev.FlashAll(state)) SetToast("Flashed all layers, macros & LEDs to DOIO KB16!");
                    else                     SetToast("Flash failed — check USB connection", MakeCol(245, 85, 85));
                }
                else {
                    SetToast("No DOIO KB16 connected yet — plug in USB!", MakeCol(245, 175, 60));
                }
            }

            bool confirmingReset = (SDL_GetTicks() < resetConfirmUntilMs);
            if (placeRight(78.0f, confirmingReset ? "Confirm?" : "Default",
                confirmingReset ? MakeCol(235, 55, 65) : MakeCol(175, 70, 65))) {
                if (!confirmingReset) {
                    resetConfirmUntilMs = SDL_GetTicks() + 4000;
                    SetToast(conn
                        ? "Click 'Confirm?' within 4s to load & flash Default layout to pad!"
                        : "Click 'Confirm?' within 4s to load Default layout!",
                        MakeCol(250, 155, 65), 4000);
                }
                else {
                    resetConfirmUntilMs = 0;
                    StartChipsetAnim("LOADING DEFAULT...", MakeCol(250, 165, 65));
                    if (conn) {
                        if (dev.ResetToFirmwareDefaults(state)) {
                            SaveAutoSession();
                            SetToast("DOIO KB16 reset to Default (9 layers + macros + LED)!",
                                MakeCol(60, 235, 145), 6000);
                        }
                        else {
                            SaveAutoSession();
                            SetToast("Loaded Default locally, but some USB writes failed",
                                MakeCol(245, 130, 75), 5000);
                        }
                    }
                    else {
                        state.LoadFactoryDefaults();
                        SaveAutoSession();
                        SetToast("Loaded Default (9 layers + macros + LED) — connect pad & Flash",
                            MakeCol(60, 225, 160), 5000);
                    }
                }
            }

            if (placeRight(68.0f, "Read", conn ? MakeCol(42, 165, 145) : MakeCol(58, 125, 195))) {
                StartChipsetAnim("READING CHIPSET...", MakeCol(55, 220, 195));
                std::string msg = dev.PollHotplug(state, true);
                if (!msg.empty()) SetToast(msg, MakeCol(60, 225, 150));
                else if (conn && dev.ReadAll(state)) SetToast("Re-read keys, knobs, macros & live LEDs!");
                else SetToast("DOIO KB16 not found on USB Raw HID", MakeCol(245, 175, 60));
            }
            if (placeRight(66.0f, "Save", MakeCol(58, 120, 215))) {
                SDL_ShowSaveFileDialog(OnSaveDialog, &dialog, win, kJsonFilters, 2, "kb16_config.json");
            }
            if (placeRight(66.0f, "Open", MakeCol(95, 90, 215))) {
                SDL_ShowOpenFileDialog(OnOpenDialog, &dialog, win, kJsonFilters, 2, nullptr, false);
            }
            if (placeRight(54.0f, "Redo", state.redoStack.empty() ? MakeCol(45, 50, 68) : MakeCol(75, 105, 160))) {
                DoRedo();
            }
            if (placeRight(54.0f, "Undo", state.undoStack.empty() ? MakeCol(45, 50, 68) : MakeCol(75, 105, 160))) {
                DoUndo();
            }
        }

         



       
            // ─── Left Panel: Live RGB DOIO KB16 Hardware Visual ─────────────────────
        void DrawKb16Pad(const UiInput& in, SDL_FRect area, float timeSec) {
            static const SDL_Color kLayerCols[9] = {
                {  55, 155, 250, 255 }, {  50, 210, 130, 255 }, { 245, 155,  50, 255 },
                { 240,  75, 145, 255 }, { 160,  95, 250, 255 }, {  45, 215, 215, 255 },
                { 245, 215,  55, 255 }, { 235, 100,  75, 255 }, { 135, 215,  70, 255 }
            };

            DrawText(ren, area.x + 6.0f, area.y + 8.0f, "LAYER:", MakeCol(175, 185, 215), 1.2f);
            float lx = area.x + 76.0f;
            float availLayerW = std::max(100.0f, (area.w - 84.0f) - 76.0f);
            float lGap = 4.0f;
            float lw = std::clamp((availLayerW - (state.layerCount - 1) * lGap) / std::max(1, state.layerCount),
                26.0f, 38.0f);
            for (int li = 0; li < state.layerCount; ++li) {
                bool active = (state.activeLayer == li);
                SDL_Color c = active ? kLayerCols[li % 9] : MixCol(kLayerCols[li % 9], MakeCol(28, 32, 46), 0.72f);
                if (UiPillButton(ren, in, { lx, area.y + 2.0f, lw, 28.0f },
                    "L" + std::to_string(li + 1), c, active, lw < 32.0f ? 0.95f : 1.15f)) {
                    state.activeLayer = li;
                    state.ApplyLayerLedScheme(li);
                }
                lx += lw + lGap;
            }
            if (UiPillButton(ren, in, { area.x + area.w - 76.0f, area.y + 2.0f, 70.0f, 28.0f },
                state.isV2Matrix ? "V2 5x7" : "V1 4x8",
                state.isV2Matrix ? MakeCol(52, 165, 195) : MakeCol(135, 105, 195),
                false, 1.0f)) {
                state.isV2Matrix = !state.isV2Matrix;
                dev.SetV2Matrix(state.isV2Matrix);
                if (dev.IsConnected()) dev.ReadAll(state, false);
                SetToast(state.isV2Matrix ? "Switched to KB16B-02 V2 (5x7 matrix)" : "Switched to KB16-01 V1 (4x8 matrix)");
            }

            float padTop = area.y + 42.0f;
            float availW = area.w - 16.0f;
            float availH = area.h - 60.0f;
            float bodyW = std::min(availW, availH * 1.38f);
            float bodyH = bodyW / 1.38f;
            if (bodyH > availH) { bodyH = availH; bodyW = bodyH * 1.38f; }

            SDL_FRect body{
                area.x + (area.w - bodyW) * 0.5f,
                padTop + (availH - bodyH) * 0.46f,
                bodyW, bodyH
            };

            Rgb haloCol = state.led.EvalColor(0.5f, 0.5f, timeSec);
            FillGlowRect(ren, body, 18.0f, haloCol, 0.85f);

            FillRoundRect(ren, body, 18.0f, MakeCol(26, 30, 44));
            DrawRoundOutline(ren, body, 18.0f, 2.5f, MixCol(MakeCol(haloCol.r, haloCol.g, haloCol.b), MakeCol(120, 130, 165), 0.45f));

            SDL_FRect plate{ body.x + 12.0f, body.y + 12.0f, body.w - 24.0f, body.h - 24.0f };
            FillRoundRect(ren, plate, 12.0f, MakeCol(17, 20, 31));

            // ── 4x4 Mechanical Key Grid ──
            float gridGap = std::max(7.0f, plate.w * 0.018f);
            float gridPad = 10.0f;
            float keySz = std::min((plate.h - gridPad * 2.0f - gridGap * 3.0f) / 4.0f,
                (plate.w * 0.62f - gridPad * 2.0f - gridGap * 3.0f) / 4.0f);
            float gx0 = plate.x + gridPad;
            float gy0 = plate.y + (plate.h - (keySz * 4.0f + gridGap * 3.0f)) * 0.5f;

            for (int r = 0; r < 4; ++r) {
                for (int c = 0; c < 4; ++c) {
                    int slot = r * 4 + c;
                    SDL_FRect kbox{
                        gx0 + c * (keySz + gridGap),
                        gy0 + r * (keySz + gridGap),
                        keySz, keySz
                    };

                    float nx = (c + 0.5f) / 5.5f;
                    float ny = (r + 0.5f) / 4.0f;
                    Rgb ledCol = state.led.EvalColor(nx, ny, timeSec);

                    bool sel = (selectedSlot == slot);
                    bool hot = SDL_PointInRectFloat(&in.mouse, &kbox);
                    bool pressed = physDown[slot];

                    FillGlowRect(ren, kbox, 6.0f, ledCol, pressed ? 1.6f : 0.95f);

                    SDL_Color capOuter = pressed ? MakeCol(255, 255, 255)
                        : sel ? MakeCol(255, 220, 75)
                        : MixCol(MakeCol(34, 38, 56), MakeCol(ledCol.r, ledCol.g, ledCol.b), 0.38f);
                    FillRoundRect(ren, kbox, 9.0f, capOuter);

                    float inset = std::max(4.0f, kbox.w * 0.09f);
                    SDL_FRect dish{ kbox.x + inset, kbox.y + inset * 0.7f,
                                    kbox.w - inset * 2.0f, kbox.h - inset * 2.0f };
                    SDL_Color dishCol = pressed ? MakeCol(90, 245, 165)
                        : sel ? MakeCol(58, 52, 24)
                        : MixCol(MakeCol(22, 26, 40), MakeCol(ledCol.r, ledCol.g, ledCol.b),
                            hot ? 0.42f : 0.20f);
                    FillRoundRect(ren, dish, 6.0f, dishCol);

                    SDL_FRect ledStrip{ dish.x + 8.0f, dish.y + 3.0f, dish.w - 16.0f, 3.0f };
                    FillRoundRect(ren, ledStrip, 1.5f, MakeCol(ledCol.r, ledCol.g, ledCol.b, 240));

                    if (sel || hot) {
                        DrawRoundOutline(ren, kbox, 9.0f, sel ? 2.5f : 1.5f,
                            sel ? MakeCol(255, 232, 95) : MakeCol(235, 245, 255, 200));
                    }

                    std::string kc = state.Get(state.activeLayer, slot);
                    std::string lbl = ShortLabel(kc);
                    auto mrc = Kb16State::SlotToMatrix(slot, state.isV2Matrix);
                    char coord[8];
                    std::snprintf(coord, sizeof(coord), "%d,%d", mrc.row, mrc.col);
                    DrawText(ren, dish.x + 4.0f, dish.y + 8.0f, coord, MakeCol(130, 145, 178, 170), 0.9f);
                    if (!state.GetSlotRunCmd(state.activeLayer, slot).empty()) {
                        DrawText(ren, dish.x + dish.w - 25.0f, dish.y + 8.0f, "RUN", MakeCol(70, 240, 215), 0.85f);
                    }

                    SDL_Color txtCol = (kc == "KC_NO" || kc == "KC_TRNS")
                        ? MakeCol(135, 145, 170)
                        : MakeCol(246, 250, 255);
                    float tScale = (lbl.size() <= 2) ? 1.55f : (lbl.size() <= 4 ? 1.25f : 1.0f);
                    DrawTextCentered(ren, { dish.x, dish.y + 8.0f, dish.w, dish.h - 10.0f }, lbl, txtCol, tScale);

                    if (hot && in.clicked) {
                        selectedSlot = slot;
                        if (tab == Tab::Test) {
                            synth.PlayKeyNote(slot);
                            PushLog("Click " + Kb16State::SlotName(slot) + " (" + kc + ")");
                        }
                    }
                }
            }

            // ── Mini OLED + 3 Rotary Knobs ──
            float rightX = gx0 + 4.0f * (keySz + gridGap) + 8.0f;
            float rightW = (plate.x + plate.w - 10.0f) - rightX;

            SDL_FRect oled{ rightX, gy0, rightW, keySz * 0.96f };
            FillRoundRect(ren, oled, 8.0f, MakeCol(8, 13, 22));
            DrawRoundOutline(ren, oled, 8.0f, 1.5f, MakeCol(65, 155, 235));
            Rgb oledGlow = state.led.EvalColor(0.85f, 0.15f, timeSec);
            DrawText(ren, oled.x + 8.0f, oled.y + 7.0f,
                "DOIO KB16  L" + std::to_string(state.activeLayer + 1),
                MakeCol(95, 225, 255), 1.05f);
            DrawText(ren, oled.x + 8.0f, oled.y + 23.0f,
                Kb16State::SlotName(selectedSlot),
                MakeCol(225, 235, 255), 1.0f);
            std::string curCode = state.Get(state.activeLayer, selectedSlot);
            if (curCode.size() > 14) curCode = curCode.substr(0, 14);
            DrawText(ren, oled.x + 8.0f, oled.y + 39.0f, curCode,
                MakeCol(oledGlow.r, oledGlow.g, oledGlow.b), 1.05f);

            auto drawKnob = [&](int kIdx, float cx, float cy, float rad, const char* title) {
                int baseSlot = Kb16State::kKeyCount + kIdx * 3;
                bool anySel = (selectedSlot >= baseSlot && selectedSlot < baseSlot + 3);
                Rgb kLed = state.led.EvalColor(0.85f, 0.35f + kIdx * 0.25f, timeSec);

                float dx = in.mouse.x - cx;
                float dy = in.mouse.y - cy;
                bool knobHot = (dx * dx + dy * dy) <= (rad + 6.0f) * (rad + 6.0f);
                if (knobHot && in.clicked) {
                    selectedSlot = baseSlot + 1;
                    TriggerKnobEvent(kIdx, 1, timeSec, "Click", tab == Tab::Test);
                }
                if (knobHot && std::abs(in.wheelY) > 0.01f) {
                    int act = (in.wheelY > 0.0f) ? 2 : 0;
                    selectedSlot = baseSlot + act;
                    TriggerKnobEvent(kIdx, act, timeSec, "Turn", tab == Tab::Test);
                }

                float clickAnim = knobClickAnim[kIdx];
                float turnFlash = knobTurnFlash[kIdx];
                float drawRad = rad * (1.0f - clickAnim * 0.07f);

                uint8_t ringAlpha = static_cast<uint8_t>(std::clamp(175.0f + (clickAnim + turnFlash) * 80.0f, 0.0f, 255.0f));
                DrawRing(ren, cx, cy, rad + 1.0f, rad + 6.0f, MakeCol(kLed.r, kLed.g, kLed.b, ringAlpha));
                if (anySel || knobHot) {
                    DrawRing(ren, cx, cy, rad + 5.0f, rad + 8.0f,
                        anySel ? MakeCol(255, 232, 95) : MakeCol(220, 235, 255, 180));
                }

                if (clickAnim > 0.02f) {
                    float pulseR = rad + 6.0f + (1.0f - clickAnim) * 10.0f;
                    uint8_t pa = static_cast<uint8_t>(clickAnim * 210.0f);
                    DrawRing(ren, cx, cy, pulseR, pulseR + 3.0f, MakeCol(105, 255, 185, pa));
                }

                if (turnFlash > 0.02f) {
                    uint8_t ta = static_cast<uint8_t>(turnFlash * 245.0f);
                    SDL_Color arcCol = (knobTurnDir[kIdx] > 0.0f)
                        ? MakeCol(90, 235, 255, ta)
                        : MakeCol(255, 145, 75, ta);
                    float a0 = (knobTurnDir[kIdx] > 0.0f) ? (-kPi * 0.45f) : (kPi * 0.55f);
                    float a1 = (knobTurnDir[kIdx] > 0.0f) ? (kPi * 0.45f) : (kPi * 1.45f);
                    DrawArc(ren, cx, cy, rad + 2.0f, rad + 8.5f, a0, a1, arcCol, 16);
                }

                SDL_Color outerMetal = MixCol(MakeCol(42, 47, 64), MakeCol(115, 245, 185), clickAnim * 0.55f);
                SDL_Color innerCap = MixCol(MakeCol(26, 30, 44), MakeCol(80, 235, 165), clickAnim * 0.65f);
                if (turnFlash > 0.02f) {
                    innerCap = MixCol(innerCap, MakeCol(kLed.r, kLed.g, kLed.b), turnFlash * 0.35f);
                }
                FillCircle(ren, cx, cy, drawRad, outerMetal);
                FillCircle(ren, cx, cy, drawRad * 0.78f, innerCap);
                DrawRing(ren, cx, cy, drawRad * 0.76f, drawRad * 0.82f,
                    MixCol(MakeCol(95, 110, 145), MakeCol(255, 255, 255), std::max(clickAnim, turnFlash) * 0.6f));

                float ang = -kPi * 0.5f + knobAngle[kIdx];
                float nx = cx + std::cos(ang) * (drawRad * 0.56f);
                float ny = cy + std::sin(ang) * (drawRad * 0.56f);
                SDL_Color notchCol = (turnFlash > 0.05f || clickAnim > 0.05f)
                    ? MakeCol(255, 255, 255)
                    : MakeCol(kLed.r, kLed.g, kLed.b);
                SDL_SetRenderDrawColor(ren, notchCol.r, notchCol.g, notchCol.b, 220);
                SDL_RenderLine(ren, cx + std::cos(ang) * (drawRad * 0.28f),
                    cy + std::sin(ang) * (drawRad * 0.28f), nx, ny);
                FillCircle(ren, nx, ny, 3.4f, notchCol);

                DrawTextCentered(ren, { cx - drawRad, cy - 8.0f, drawRad * 2.0f, 16.0f }, title,
                    clickAnim > 0.3f ? MakeCol(16, 22, 32) : MakeCol(235, 240, 255), 1.05f);

                float bw = std::max(28.0f, (rad * 2.35f - 6.0f) / 3.0f);
                float bx = cx - (bw * 3.0f + 6.0f) * 0.5f;
                float by = cy + rad + 8.0f;
                const char* tags[3] = { "<", "O", ">" };
                for (int a = 0; a < 3; ++a) {
                    int s = baseSlot + a;
                    bool isSel = (selectedSlot == s);
                    bool isDown = physDown[s];

                    std::string shortK = ShortLabel(state.Get(state.activeLayer, s));
                    if (shortK.size() > 4) shortK = shortK.substr(0, 4);
                    SDL_Color bc = isDown ? MakeCol(90, 245, 165)
                        : isSel ? MakeCol(235, 190, 45)
                        : MakeCol(40, 48, 72);

                    SDL_FRect btn{ bx + a * (bw + 3.0f), by, bw, 20.0f };
                    if (UiPillButton(ren, in, btn, shortK.empty() ? tags[a] : shortK, bc, isSel || isDown, 0.9f)) {
                        selectedSlot = s;
                        TriggerKnobEvent(kIdx, a, timeSec, "Click", tab == Tab::Test);
                    }
                }
                };

            float smallR = std::min(rightW * 0.21f, keySz * 0.44f);
            float k1y = oled.y + oled.h + smallR + 18.0f;
            drawKnob(0, rightX + rightW * 0.26f, k1y, smallR, "K1");
            drawKnob(1, rightX + rightW * 0.74f, k1y, smallR, "K2");

            float bigR = std::min(rightW * 0.31f, keySz * 0.68f);
            float k3y = plate.y + plate.h - bigR - 36.0f;
            drawKnob(2, rightX + rightW * 0.50f, k3y, bigR, "K3");

            SDL_FRect info{ body.x, body.y + body.h + 8.0f, body.w, 22.0f };
            FillRoundRect(ren, info, 6.0f, MakeCol(22, 26, 40));
            uint16_t hex = EncodeKeycode(state.Get(state.activeLayer, selectedSlot), dev.ProtocolVer());
            char infoBuf[128];
            std::snprintf(infoBuf, sizeof(infoBuf), "Selected: %s  |  %s (0x%04X)",
                Kb16State::SlotName(selectedSlot).c_str(),
                state.Get(state.activeLayer, selectedSlot).c_str(), hex);
            DrawTextCentered(ren, info, infoBuf, MakeCol(215, 228, 255), 1.02f);

            SDL_FRect dbg{ body.x, body.y + body.h + 33.0f, body.w, 20.0f };
            FillRoundRect(ren, dbg, 5.0f, MakeCol(14, 18, 30));
            std::string dbgLine = lastDebugKey + "  |  " + lastDebugMatrix;
            if (dbgLine.size() > 74) dbgLine = dbgLine.substr(0, 74);
            DrawTextCentered(ren, dbg, dbgLine, MakeCol(125, 235, 195), 0.92f);

            // 2.5s Cool Chipset Animation Overlay (triggered by Read / Default / Flash)
            Uint64 nowChip = SDL_GetTicks();
            if (nowChip < chipAnimUntilMs && chipAnimUntilMs > chipAnimStartMs) {
                float p = static_cast<float>(nowChip - chipAnimStartMs)
                        / static_cast<float>(chipAnimUntilMs - chipAnimStartMs);
                float fade = (p > 0.82f) ? ((1.0f - p) / 0.18f) : 1.0f;
                uint8_t ovA = static_cast<uint8_t>(std::clamp(135.0f * fade, 0.0f, 255.0f));
                FillRoundRect(ren, plate, 12.0f, MakeCol(8, 12, 22, ovA));

                // Sweeping circuit bus traces + glowing data packets
                for (int lane = 0; lane < 5; ++lane) {
                    float ly = plate.y + 24.0f + lane * ((plate.h - 48.0f) / 4.0f);
                    SDL_SetRenderDrawColor(ren, chipAnimCol.r, chipAnimCol.g, chipAnimCol.b,
                                           static_cast<uint8_t>(90 * fade));
                    SDL_RenderLine(ren, plate.x + 14.0f, ly, plate.x + plate.w - 14.0f, ly);

                    float phase = std::fmod(p * 2.4f + lane * 0.21f, 1.0f);
                    float px = plate.x + 18.0f + phase * (plate.w - 36.0f);
                    FillCircle(ren, px, ly, 4.5f, MakeCol(255, 255, 255, static_cast<uint8_t>(240 * fade)), 12);
                    FillCircle(ren, px, ly, 9.0f, MakeCol(chipAnimCol.r, chipAnimCol.g, chipAnimCol.b,
                                                          static_cast<uint8_t>(120 * fade)), 14);
                }

                // Central MCU Chipset Badge
                float cw = std::min(250.0f, plate.w * 0.56f);
                float ch = 72.0f;
                SDL_FRect chip{ plate.x + (plate.w - cw) * 0.5f, plate.y + (plate.h - ch) * 0.5f, cw, ch };
                FillRoundRect(ren, chip, 10.0f, MakeCol(16, 22, 38, static_cast<uint8_t>(238 * fade)));
                DrawRoundOutline(ren, chip, 10.0f, 2.0f,
                                 MakeCol(chipAnimCol.r, chipAnimCol.g, chipAnimCol.b, static_cast<uint8_t>(245 * fade)));
                DrawTextCentered(ren, { chip.x, chip.y + 10.0f, chip.w, 22.0f }, chipAnimTitle,
                                 MakeCol(245, 250, 255, static_cast<uint8_t>(255 * fade)), 1.15f);

                // Progress bar inside chip
                SDL_FRect barBg{ chip.x + 16.0f, chip.y + 42.0f, chip.w - 32.0f, 10.0f };
                FillRoundRect(ren, barBg, 5.0f, MakeCol(28, 36, 56, static_cast<uint8_t>(240 * fade)));
                FillRoundRect(ren, { barBg.x, barBg.y, std::max(8.0f, barBg.w * p), barBg.h }, 5.0f,
                              MakeCol(chipAnimCol.r, chipAnimCol.g, chipAnimCol.b, static_cast<uint8_t>(245 * fade)));
            }
        }
         




        // ─── Right Panel: 5 Colorful Tabs ───────────────────────────────────────
        // ─── Right Panel: 4 Colorful Tabs ───────────────────────────────────────
        void DrawRightPanel(const UiInput& in, SDL_FRect area, float timeSec) {
            FillRoundRect(ren, area, 12.0f, MakeCol(20, 23, 36));
            DrawRoundOutline(ren, area, 12.0f, 1.5f, MakeCol(52, 60, 88));

            struct TabDef { Tab id; const char* name; SDL_Color col; };
            const TabDef tabs[4] = {
                { Tab::Keys,     "1. KEYS",    MakeCol(58, 150, 245) },
                { Tab::Macros,   "2. MACROS",  MakeCol(45, 195, 210) },
                { Tab::Test,     "3. TEST",    MakeCol(55, 200, 125) },
                { Tab::WinTools, "4. WIN RUN", MakeCol(240, 150,  50) }
            };
            float pad = 12.0f;
            float tw = (area.w - pad * 2.0f - 18.0f) / 4.0f;
            for (int i = 0; i < 4; ++i) {
                bool act = (tab == tabs[i].id);
                SDL_Color c = act ? tabs[i].col : MixCol(tabs[i].col, MakeCol(26, 30, 44), 0.72f);
                if (UiPillButton(ren, in, { area.x + pad + i * (tw + 6.0f), area.y + pad, tw, 32.0f },
                    tabs[i].name, c, act, 1.05f)) {
                    tab = tabs[i].id;
                    scrollDrag.activeId = -1;
                    SetFocus(TextFocus::None);
                }
            }

            SDL_FRect body{ area.x + pad, area.y + pad + 42.0f, area.w - pad * 2.0f, area.h - pad * 2.0f - 42.0f };
            switch (tab) {
            case Tab::Keys:     DrawKeysTab(in, body, timeSec); break;
            case Tab::Macros:   DrawMacrosTab(in, body); break;
            case Tab::Test:     DrawTestTab(in, body, timeSec); break;
            case Tab::WinTools: DrawWinToolsTab(in, body); break;
            }
        } 


        // ── Tab 1: Colorful Keycode Picker (All / Number / Letter / Key + Big Working Scrollbar) ──
        void DrawKeysTab(const UiInput& in, SDL_FRect area, float /*timeSec*/) {
            SDL_FRect searchBox{ area.x, area.y, area.w - 76.0f, 30.0f };
            bool searchHot = SDL_PointInRectFloat(&in.mouse, &searchBox);
            if (in.clicked) {
                if (searchHot) SetFocus(TextFocus::KeySearch);
                else if (focus == TextFocus::KeySearch) SetFocus(TextFocus::None);
            }
            bool isFoc = (focus == TextFocus::KeySearch);
            FillRoundRect(ren, searchBox, 7.0f, MakeCol(14, 17, 28));
            DrawRoundOutline(ren, searchBox, 7.0f, isFoc ? 2.0f : 1.0f,
                isFoc ? MakeCol(95, 195, 255) : MakeCol(62, 72, 104));
            std::string disp = keySearch.empty() ? (isFoc ? "_" : "Search keycode (e.g. shift, enter, copy, vol)...")
                : (keySearch + (isFoc ? "_" : ""));
            DrawText(ren, searchBox.x + 10.0f, searchBox.y + 10.0f, disp,
                keySearch.empty() ? MakeCol(115, 128, 158) : MakeCol(240, 246, 255), 1.05f);

            if (UiPillButton(ren, in, { area.x + area.w - 68.0f, area.y, 68.0f, 30.0f },
                "Clear", MakeCol(65, 72, 98), false, 1.05f)) {
                keySearch.clear();
                keyScrollY = 0.0f;
            }

            struct QuickBtn { KeyCat cat; const char* label; };
            const QuickBtn quickBtns[4] = {
                { KeyCat::All,    "All"           },
                { KeyCat::Number, "Number (0-9)"  },
                { KeyCat::Letter, "Letter (A-Z)"  },
                { KeyCat::Key,    "Key (Shift..)" }
            };
            float qY = area.y + 36.0f;
            float qw = (area.w - 3.0f * 6.0f) / 4.0f;
            for (int i = 0; i < 4; ++i) {
                KeyCat kc = quickBtns[i].cat;
                Rgb cc = CategoryColor(kc);
                bool act = (selectedCat == kc);
                SDL_Color bc = act ? MakeCol(cc.r, cc.g, cc.b)
                    : MixCol(MakeCol(cc.r, cc.g, cc.b), MakeCol(28, 32, 48), 0.62f);
                if (UiPillButton(ren, in, { area.x + i * (qw + 6.0f), qY, qw, 28.0f },
                    quickBtns[i].label, bc, act, 0.98f)) {
                    selectedCat = kc;
                    keyScrollY = 0.0f;
                }
            }

            const KeyCat extraCats[10] = {
                KeyCat::Mod,   KeyCat::Nav, KeyCat::Fn,    KeyCat::Num,   KeyCat::Media,
                KeyCat::Mouse, KeyCat::RGB, KeyCat::Layer, KeyCat::Macro, KeyCat::Sym
            };
            float catY = qY + 34.0f;
            float cw = (area.w - 4.0f * 5.0f) / 5.0f;
            for (int i = 0; i < 10; ++i) {
                int row = i / 5, col = i % 5;
                KeyCat kc = extraCats[i];
                Rgb cc = CategoryColor(kc);
                bool act = (selectedCat == kc);
                SDL_Color bc = act ? MakeCol(cc.r, cc.g, cc.b)
                    : MixCol(MakeCol(cc.r, cc.g, cc.b), MakeCol(26, 30, 44), 0.72f);
                if (UiPillButton(ren, in, { area.x + col * (cw + 5.0f), catY + row * 26.0f, cw, 22.0f },
                    CategoryName(kc), bc, act, 0.96f)) {
                    selectedCat = kc;
                    keyScrollY = 0.0f;
                }
            }

            float gridY = catY + 58.0f;
            SDL_FRect grid{ area.x, gridY, area.w, std::max(80.0f, area.h - (gridY - area.y)) };
            FillRoundRect(ren, grid, 8.0f, MakeCol(14, 16, 26));
            DrawRoundOutline(ren, grid, 8.0f, 1.0f, MakeCol(45, 55, 84));

            std::string q = ToLowerAscii(keySearch);
            std::vector<const KeyDef*> filtered;
            for (const auto& def : KeycodeDb()) {
                if (!MatchesKeyCat(def, selectedCat)) continue;
                if (!q.empty()) {
                    std::string hay = ToLowerAscii(std::string(def.code) + " " + def.label);
                    if (hay.find(q) == std::string::npos) continue;
                }
                filtered.push_back(&def);
            }

            constexpr float kSbW = 18.0f;
            SDL_FRect itemsRect{ grid.x + 2.0f, grid.y + 2.0f, grid.w - kSbW - 8.0f, grid.h - 4.0f };
            SDL_FRect sbRect{ grid.x + grid.w - kSbW - 4.0f, grid.y + 4.0f, kSbW, grid.h - 8.0f };

            constexpr int kCols = 5;
            float gap = 6.0f;
            float bw = (itemsRect.w - 12.0f - gap * (kCols - 1)) / kCols;
            float bh = 34.0f;
            int totalRows = (static_cast<int>(filtered.size()) + kCols - 1) / kCols;
            float contentH = totalRows * (bh + gap) + 14.0f;
            float maxScroll = std::max(0.0f, contentH - itemsRect.h);

            if (SDL_PointInRectFloat(&in.mouse, &grid) && std::abs(in.wheelY) > 0.01f) {
                keyScrollY = std::clamp(keyScrollY - in.wheelY * 48.0f, 0.0f, maxScroll);
            }

            Rgb catRgb = CategoryColor(selectedCat);
            UiScrollbar(ren, in, sbRect, keyScrollY, contentH, itemsRect.h,
                scrollDrag, 1, MakeCol(catRgb.r, catRgb.g, catRgb.b), frameDt);

            SDL_Rect clip{ static_cast<int>(itemsRect.x), static_cast<int>(itemsRect.y),
                           static_cast<int>(itemsRect.w), static_cast<int>(itemsRect.h) };
            SDL_SetRenderClipRect(ren, &clip);

            const std::string& curAssigned = state.Get(state.activeLayer, selectedSlot);
            uint16_t curQmk = EncodeKeycode(curAssigned, dev.ProtocolVer());
            for (size_t i = 0; i < filtered.size(); ++i) {
                int r = static_cast<int>(i) / kCols;
                int c = static_cast<int>(i) % kCols;
                SDL_FRect btn{
                    itemsRect.x + 6.0f + c * (bw + gap),
                    itemsRect.y + 6.0f + r * (bh + gap) - keyScrollY,
                    bw, bh
                };
                if (btn.y + btn.h < itemsRect.y || btn.y > itemsRect.y + itemsRect.h) continue;

                const KeyDef* def = filtered[i];
                Rgb cc = CategoryColor(def->cat);
                uint16_t defQmk = EncodeKeycode(def->code, dev.ProtocolVer());
                bool isCur = (curAssigned == def->code) || (curQmk != 0 && curQmk == defQmk);
                SDL_Color bc = isCur ? MakeCol(240, 195, 50)
                    : MixCol(MakeCol(cc.r, cc.g, cc.b), MakeCol(30, 35, 52), 0.58f);

                UiInput clippedIn = in;
                if (!SDL_PointInRectFloat(&in.mouse, &itemsRect) || scrollDrag.activeId != -1) {
                    clippedIn.clicked = false;
                }
                if (UiPillButton(ren, clippedIn, btn, def->label, bc, isCur, 1.1f)) {
                    ApplyKeyToSelected(def->code);
                }
            }
            SDL_SetRenderClipRect(ren, nullptr);
        }




        void DrawMacrosTab(const UiInput& in, SDL_FRect area) {
            std::string topHdr = "Select Macro Slot (M0 - M15)";
            if (dev.IsConnected()) {
                topHdr += "  |  VIA v" + std::to_string(dev.ProtocolVer())
                    + " (" + std::to_string(dev.MacroBufSize()) + "B buf)";
            }
            DrawText(ren, area.x, area.y + 2.0f, topHdr, MakeCol(190, 205, 235), 1.1f);

            // 2 rows x 8 macro slot buttons
            float mw = (area.w - 7.0f * 5.0f) / 8.0f;
            for (int i = 0; i < Kb16State::kMaxMacros; ++i) {
                int r = i / 8, c = i % 8;
                bool act = (selectedMacro == i);
                bool has = !state.macros[i].empty();
                SDL_Color bc = act ? MakeCol(45, 210, 235)
                    : has ? MakeCol(42, 110, 145)
                    : MakeCol(34, 38, 56);
                if (UiPillButton(ren, in, { area.x + c * (mw + 5.0f), area.y + 24.0f + r * 30.0f, mw, 26.0f },
                    "M" + std::to_string(i), bc, act, 1.05f)) {
                    selectedMacro = i;
                }
            }

            // Editable VIA Macro String Box
            float ey = area.y + 90.0f;
            std::string hdr = "Macro M" + std::to_string(selectedMacro)
                + " (" + std::to_string(state.macros[selectedMacro].size())
                + " chars) — click box to type or click chips:";
            DrawText(ren, area.x, ey, hdr, MakeCol(185, 225, 245), 1.0f);

            SDL_FRect editBox{ area.x, ey + 18.0f, area.w, 56.0f };
            bool eHot = SDL_PointInRectFloat(&in.mouse, &editBox);
            if (in.clicked) {
                if (eHot) SetFocus(TextFocus::MacroEdit);
                else if (focus == TextFocus::MacroEdit) SetFocus(TextFocus::None);
            }
            bool isFoc = (focus == TextFocus::MacroEdit);
            FillRoundRect(ren, editBox, 8.0f, MakeCol(12, 15, 24));
            DrawRoundOutline(ren, editBox, 8.0f, isFoc ? 2.0f : 1.0f,
                isFoc ? MakeCol(65, 225, 240) : MakeCol(65, 78, 110));

            std::string txt = state.macros[selectedMacro] + (isFoc ? "_" : "");
            if (txt.empty()) {
                DrawText(ren, editBox.x + 10.0f, editBox.y + 10.0f, "(empty — type text or click actions below)",
                    MakeCol(110, 122, 150), 1.05f);
            }
            else {
                size_t maxChars = std::max<size_t>(24, static_cast<size_t>((editBox.w - 20.0f) / 8.8f));
                DrawText(ren, editBox.x + 10.0f, editBox.y + 8.0f, txt.substr(0, maxChars), MakeCol(235, 248, 255), 1.08f);
                if (txt.size() > maxChars) {
                    DrawText(ren, editBox.x + 10.0f, editBox.y + 24.0f, txt.substr(maxChars, maxChars), MakeCol(235, 248, 255), 1.08f);
                }
                if (txt.size() > maxChars * 2) {
                    DrawText(ren, editBox.x + 10.0f, editBox.y + 40.0f, txt.substr(maxChars * 2, maxChars), MakeCol(235, 248, 255), 1.08f);
                }
            }

            // 48 Quick-Insert Macro Actions
            struct Chip { const char* label; const char* insert; SDL_Color col; };
            static const Chip chips[] = {
                { "PrtSc",     "{KC_PSCR}",                           MakeCol(45, 195, 225) },
                { "Alt+PrtSc", "{KC_LALT,KC_PSCR}",                   MakeCol(45, 195, 225) },
                { "Win+PrtSc", "{KC_LGUI,KC_PSCR}",                   MakeCol(45, 195, 225) },
                { "Win+Snip",  "{KC_LGUI,KC_LSFT,KC_S}",              MakeCol(45, 195, 225) },

                { "Copy",      "{KC_LCTL,KC_C}",                      MakeCol(62, 145, 235) },
                { "Paste",     "{KC_LCTL,KC_V}",                      MakeCol(62, 145, 235) },
                { "Cut",       "{KC_LCTL,KC_X}",                      MakeCol(62, 145, 235) },
                { "Paste Txt", "{KC_LCTL,KC_LSFT,KC_V}",              MakeCol(62, 145, 235) },
                { "Undo",      "{KC_LCTL,KC_Z}",                      MakeCol(62, 145, 235) },
                { "Redo",      "{KC_LCTL,KC_Y}",                      MakeCol(62, 145, 235) },
                { "Save",      "{KC_LCTL,KC_S}",                      MakeCol(62, 145, 235) },
                { "Sel All",   "{KC_LCTL,KC_A}",                      MakeCol(62, 145, 235) },

                { "Alt+Tab",   "{KC_LALT,KC_TAB}",                    MakeCol(150,  95, 235) },
                { "Alt+F4",    "{KC_LALT,KC_F4}",                     MakeCol(150,  95, 235) },
                { "Task Mgr",  "{KC_LCTL,KC_LSFT,KC_ESC}",            MakeCol(150,  95, 235) },
                { "Win+Run",   "{KC_LGUI,KC_R}",                      MakeCol(150,  95, 235) },
                { "Desktop",   "{KC_LGUI,KC_D}",                      MakeCol(150,  95, 235) },
                { "Lock PC",   "{KC_LGUI,KC_L}",                      MakeCol(150,  95, 235) },
                { "Explorer",  "{KC_LGUI,KC_E}",                      MakeCol(150,  95, 235) },
                { "Win+Tab",   "{KC_LGUI,KC_TAB}",                    MakeCol(150,  95, 235) },

                { "New Tab",   "{KC_LCTL,KC_T}",                      MakeCol(95, 130, 245) },
                { "Close Tab", "{KC_LCTL,KC_W}",                      MakeCol(95, 130, 245) },
                { "Reopen Tb", "{KC_LCTL,KC_LSFT,KC_T}",              MakeCol(95, 130, 245) },
                { "Find",      "{KC_LCTL,KC_F}",                      MakeCol(95, 130, 245) },

                { "Enter",     "{KC_ENT}",                            MakeCol(52, 185, 145) },
                { "Space",     "{KC_SPC}",                            MakeCol(52, 185, 145) },
                { "Tab",       "{KC_TAB}",                            MakeCol(52, 185, 145) },
                { "Esc",       "{KC_ESC}",                            MakeCol(52, 185, 145) },
                { "Backspace", "{KC_BSPC}",                           MakeCol(52, 185, 145) },
                { "Delete",    "{KC_DEL}",                            MakeCol(52, 185, 145) },
                { "Home",      "{KC_HOME}",                           MakeCol(52, 185, 145) },
                { "End",       "{KC_END}",                            MakeCol(52, 185, 145) },

                { "Up",        "{KC_UP}",                             MakeCol(52, 200, 175) },
                { "Down",      "{KC_DOWN}",                           MakeCol(52, 200, 175) },
                { "Left",      "{KC_LEFT}",                           MakeCol(52, 200, 175) },
                { "Right",     "{KC_RGHT}",                           MakeCol(52, 200, 175) },

                { "Play/Pse",  "{KC_MPLY}",                           MakeCol(235,  88, 145) },
                { "Mute",      "{KC_MUTE}",                           MakeCol(235,  88, 145) },
                { "Vol +",     "{KC_VOLU}",                           MakeCol(235,  88, 145) },
                { "Vol -",     "{KC_VOLD}",                           MakeCol(235,  88, 145) },

                { "Delay 50",  "${50}",                               MakeCol(235, 145,  55) },
                { "Delay 100", "${100}",                              MakeCol(235, 145,  55) },
                { "Delay 250", "${250}",                              MakeCol(235, 145,  55) },
                { "Delay 500", "${500}",                              MakeCol(235, 145,  55) },

                { "git stat",  "git status{KC_ENT}",                  MakeCol(215,  85, 175) },
                { "git pull",  "git pull{KC_ENT}",                    MakeCol(215,  85, 175) },
                { "VS Build",  "{KC_LCTL,KC_LSFT,KC_B}",              MakeCol(215,  85, 175) },
                { "VS Format", "{KC_LCTL,KC_K}${50}{KC_LCTL,KC_D}",   MakeCol(215,  85, 175) }
            };
            constexpr int kChipCount = static_cast<int>(sizeof(chips) / sizeof(chips[0]));

            float cy = editBox.y + editBox.h + 10.0f;
            DrawText(ren, area.x, cy, "Quick-Insert Actions (48 — scroll for more):", MakeCol(175, 190, 220), 1.0f);

            float by = area.y + area.h - 36.0f;
            float gridY = cy + 18.0f;
            SDL_FRect grid{ area.x, gridY, area.w, std::max(80.0f, by - gridY - 8.0f) };
            FillRoundRect(ren, grid, 8.0f, MakeCol(14, 16, 26));
            DrawRoundOutline(ren, grid, 8.0f, 1.0f, MakeCol(45, 55, 84));

            constexpr float kSbW = 18.0f;
            SDL_FRect itemsRect{ grid.x + 2.0f, grid.y + 2.0f, grid.w - kSbW - 8.0f, grid.h - 4.0f };
            SDL_FRect sbRect{ grid.x + grid.w - kSbW - 4.0f, grid.y + 4.0f, kSbW, grid.h - 8.0f };

            constexpr int kCols = 4;
            float gap = 5.0f;
            float cw = (itemsRect.w - 12.0f - gap * (kCols - 1)) / kCols;
            float ch = 28.0f;
            int totalRows = (kChipCount + kCols - 1) / kCols;
            float contentH = totalRows * (ch + gap) + 12.0f;
            float maxScroll = std::max(0.0f, contentH - itemsRect.h);

            if (SDL_PointInRectFloat(&in.mouse, &grid) && std::abs(in.wheelY) > 0.01f) {
                macroScrollY = std::clamp(macroScrollY - in.wheelY * 44.0f, 0.0f, maxScroll);
            }

            UiScrollbar(ren, in, sbRect, macroScrollY, contentH, itemsRect.h,
                scrollDrag, 4, MakeCol(45, 195, 210), frameDt);

            SDL_Rect clip{ static_cast<int>(itemsRect.x), static_cast<int>(itemsRect.y),
                           static_cast<int>(itemsRect.w), static_cast<int>(itemsRect.h) };
            SDL_SetRenderClipRect(ren, &clip);

            for (int i = 0; i < kChipCount; ++i) {
                int r = i / kCols;
                int c = i % kCols;
                SDL_FRect btn{
                    itemsRect.x + 6.0f + c * (cw + gap),
                    itemsRect.y + 6.0f + r * (ch + gap) - macroScrollY,
                    cw, ch
                };
                if (btn.y + btn.h < itemsRect.y || btn.y > itemsRect.y + itemsRect.h) continue;

                UiInput clippedIn = in;
                if (!SDL_PointInRectFloat(&in.mouse, &itemsRect) || scrollDrag.activeId != -1) {
                    clippedIn.clicked = false;
                }
                if (UiPillButton(ren, clippedIn, btn, chips[i].label,
                    MixCol(chips[i].col, MakeCol(24, 28, 42), 0.38f), false, 0.98f)) {
                    state.macros[selectedMacro] += chips[i].insert;
                    state.dirty = true;
                    SaveAutoSession();
                }
            }
            SDL_SetRenderClipRect(ren, nullptr);

            // Bottom Macro Action Buttons
            float bw = (area.w - 16.0f) / 3.0f;
            if (UiPillButton(ren, in, { area.x, by, bw, 34.0f }, "Assign to Key", MakeCol(58, 165, 240))) {
                ApplyKeyToSelected("QK_MACRO_" + std::to_string(selectedMacro));
                if (dev.IsConnected()) {
                    if (dev.WriteMacros(state)) {
                        SetToast("Assigned M" + std::to_string(selectedMacro) + " & wrote macros to DOIO KB16!");
                    }
                    else {
                        SetToast("Key assigned, but macro write failed (check USB / buffer size)", MakeCol(245, 130, 75));
                    }
                }
            }
            if (UiPillButton(ren, in, { area.x + bw + 8.0f, by, bw, 34.0f }, "Clear Slot", MakeCol(115, 70, 95))) {
                state.macros[selectedMacro].clear();
                state.dirty = true;
                SaveAutoSession();
            }
            if (UiPillButton(ren, in, { area.x + (bw + 8.0f) * 2.0f, by, bw, 34.0f },
                "Write Macros", dev.IsConnected() ? MakeCol(48, 195, 130) : MakeCol(62, 68, 86))) {
                if (dev.IsConnected()) {
                    if (dev.WriteMacros(state)) {
                        SetToast("All " + std::to_string(dev.MacroCount()) + " macros written to DOIO KB16 (VIA v"
                            + std::to_string(dev.ProtocolVer()) + ")!");
                    }
                    else {
                        SetToast("Macro write unsupported or failed", MakeCol(245, 95, 95));
                    }
                }
                else {
                    SetToast("Connect DOIO KB16 to flash macros", MakeCol(245, 175, 60));
                }
            }
        }



        

        // ── Tab 4: Live Hardware Matrix & Synth Key Tester (with Wide Working Scrollbar) ──
         // ── Tab 3: Live Hardware Matrix & Synth Key Tester (with Clipboard Copy) ──
        void DrawTestTab(const UiInput& in, SDL_FRect area, float /*timeSec*/) {
            std::string info = dev.IsConnected()
                ? "LIVE USB MATRIX — press keys (click any line below to copy)"
                : "Press keys or click pad buttons (click any line below to copy)";
            DrawText(ren, area.x, area.y + 4.0f, info,
                dev.IsConnected() ? MakeCol(85, 240, 155) : MakeCol(235, 190, 95), 1.0f);

            // 4 evenly spaced toolbar buttons
            float gap = 6.0f;
            float bw = (area.w - gap * 3.0f) / 4.0f;
            float by = area.y + 26.0f;

            if (UiPillButton(ren, in, { area.x, by, bw, 28.0f },
                synth.enabled ? "Chime: ON" : "Chime: OFF",
                synth.enabled ? MakeCol(52, 185, 140) : MakeCol(75, 80, 102), synth.enabled, 1.0f)) {
                synth.enabled = !synth.enabled;
            }

            if (UiPillButton(ren, in, { area.x + (bw + gap) * 1.0f, by, bw, 28.0f },
                "Copy Key", MakeCol(58, 145, 235), false, 1.0f)) {
                std::string txt = !testLog.empty() ? testLog.front() : lastDebugKey;
                if (!txt.empty() && SDL_SetClipboardText(txt.c_str())) {
                    SetToast("Copied key: " + txt, MakeCol(65, 235, 160), 3000);
                }
                else {
                    SetToast("Nothing to copy yet — press a key first", MakeCol(245, 175, 60), 2500);
                }
            }

            if (UiPillButton(ren, in, { area.x + (bw + gap) * 2.0f, by, bw, 28.0f },
                "Copy All", MakeCol(125, 95, 230), false, 1.0f)) {
                if (testLog.empty()) {
                    SetToast("Log is empty — nothing to copy", MakeCol(245, 175, 60), 2500);
                }
                else {
                    std::string all;
                    for (const auto& line : testLog) {
                        all += line + "\r\n";
                    }
                    if (SDL_SetClipboardText(all.c_str())) {
                        SetToast("Copied " + std::to_string(testLog.size()) + " log lines to clipboard!",
                            MakeCol(65, 235, 160), 3000);
                    }
                }
            }

            if (UiPillButton(ren, in, { area.x + (bw + gap) * 3.0f, by, bw, 28.0f },
                "Clear Log", MakeCol(85, 88, 118), false, 1.0f)) {
                testLog.clear();
                testScrollY = 0.0f;
            }

            // Scrollable clickable log box
            SDL_FRect logBox{ area.x, area.y + 64.0f, area.w, std::max(80.0f, area.h - 64.0f) };
            FillRoundRect(ren, logBox, 8.0f, MakeCol(12, 14, 22));
            DrawRoundOutline(ren, logBox, 8.0f, 1.0f, MakeCol(50, 62, 92));

            constexpr float kSbW = 18.0f;
            SDL_FRect itemsRect{ logBox.x + 2.0f, logBox.y + 2.0f, logBox.w - kSbW - 8.0f, logBox.h - 4.0f };
            SDL_FRect sbRect{ logBox.x + logBox.w - kSbW - 4.0f, logBox.y + 4.0f, kSbW, logBox.h - 8.0f };

            float lineH = 21.0f;
            float contentH = static_cast<float>(testLog.size()) * lineH + 16.0f;
            float maxScroll = std::max(0.0f, contentH - itemsRect.h);
            if (SDL_PointInRectFloat(&in.mouse, &logBox) && std::abs(in.wheelY) > 0.01f) {
                testScrollY = std::clamp(testScrollY - in.wheelY * 44.0f, 0.0f, maxScroll);
            }

            UiScrollbar(ren, in, sbRect, testScrollY, contentH, itemsRect.h,
                scrollDrag, 3, MakeCol(55, 200, 125), frameDt);

            if (testLog.empty()) {
                DrawTextCentered(ren, itemsRect, "Waiting for key presses...", MakeCol(110, 122, 150), 1.2f);
            }
            else {
                SDL_Rect clip{ static_cast<int>(itemsRect.x), static_cast<int>(itemsRect.y),
                               static_cast<int>(itemsRect.w), static_cast<int>(itemsRect.h) };
                SDL_SetRenderClipRect(ren, &clip);
                for (size_t i = 0; i < testLog.size(); ++i) {
                    float ly = itemsRect.y + 8.0f + static_cast<float>(i) * lineH - testScrollY;
                    if (ly + lineH < itemsRect.y || ly > itemsRect.y + itemsRect.h) continue;

                    const std::string& line = testLog[i];
                    SDL_FRect rowRect{ itemsRect.x + 4.0f, ly - 2.0f, itemsRect.w - 8.0f, lineH };
                    bool rowHot = (scrollDrag.activeId == -1)
                        && SDL_PointInRectFloat(&in.mouse, &itemsRect)
                        && SDL_PointInRectFloat(&in.mouse, &rowRect);
                    if (rowHot) {
                        FillRoundRect(ren, rowRect, 4.0f, MakeCol(36, 54, 82, 210));
                        if (in.clicked && SDL_SetClipboardText(line.c_str())) {
                            SetToast("Copied: " + line, MakeCol(65, 235, 160), 3000);
                        }
                    }

                    bool isPress = (line.find("DOWN") != std::string::npos || line.find("Click") != std::string::npos);
                    DrawText(ren, itemsRect.x + 10.0f, ly + 3.0f, line,
                        rowHot ? MakeCol(255, 250, 185)
                        : isPress ? MakeCol(105, 245, 165)
                        : MakeCol(160, 175, 210), 1.05f);
                }
                SDL_SetRenderClipRect(ren, nullptr);
            }
        }

        // ── Tab 5: 100 Windows Tools Launcher & Macro Builder (with Wide Working Scrollbar) ──
         // ── Tab 4: 100 Windows Tools Launcher (Crisp 1.0x Text + 18px Scrollbar) ──
        void DrawWinToolsTab(const UiInput& in, SDL_FRect area) {
            // 1) Search bar
            SDL_FRect searchBox{ area.x, area.y, area.w - 76.0f, 28.0f };
            bool searchHot = SDL_PointInRectFloat(&in.mouse, &searchBox);
            if (in.clicked) {
                if (searchHot) SetFocus(TextFocus::WinToolSearch);
                else if (focus == TextFocus::WinToolSearch) SetFocus(TextFocus::None);
            }
            bool isFoc = (focus == TextFocus::WinToolSearch);
            FillRoundRect(ren, searchBox, 7.0f, MakeCol(14, 17, 28));
            DrawRoundOutline(ren, searchBox, 7.0f, isFoc ? 2.0f : 1.0f,
                isFoc ? MakeCol(245, 175, 65) : MakeCol(62, 72, 104));
            std::string disp = winToolSearch.empty()
                ? (isFoc ? "_" : "Search 100 Win tools (sound, network, display)...")
                : (winToolSearch + (isFoc ? "_" : ""));
            size_t maxSearchCh = std::max<size_t>(16, static_cast<size_t>((searchBox.w - 18.0f) / 8.0f));
            if (disp.size() > maxSearchCh) disp = disp.substr(0, maxSearchCh);
            DrawText(ren, searchBox.x + 10.0f, searchBox.y + 10.0f, disp,
                winToolSearch.empty() ? MakeCol(115, 128, 158) : MakeCol(240, 246, 255), 1.0f);

            if (UiPillButton(ren, in, { area.x + area.w - 68.0f, area.y, 68.0f, 28.0f },
                "Clear", MakeCol(65, 72, 98), false, 1.0f)) {
                winToolSearch.clear();
                winToolScrollY = 0.0f;
            }

            // 2) Category filter chips (4 pills at crisp 1.0x scale)
            static const char* kCatLabels[4] = { "All (100)", "CPL (48)", "Ctrl (32)", "More (20)" };
            float catY = area.y + 34.0f;
            float cw = (area.w - 3.0f * 5.0f) / 4.0f;
            for (int i = 0; i < static_cast<int>(WinToolCat::COUNT); ++i) {
                WinToolCat cat = static_cast<WinToolCat>(i);
                bool act = (selectedWinCat == cat);
                SDL_Color bc = act ? MakeCol(235, 145, 50) : MakeCol(40, 46, 66);
                if (UiPillButton(ren, in, { area.x + i * (cw + 5.0f), catY, cw, 24.0f },
                    kCatLabels[i], bc, act, 1.0f)) {
                    selectedWinCat = cat;
                    winToolScrollY = 0.0f;
                }
            }

            // 3) Filter tool list
            const auto& db = WinToolsDb();
            std::string q = ToLowerAscii(winToolSearch);
            std::vector<int> filtered;
            filtered.reserve(db.size());
            for (int i = 0; i < static_cast<int>(db.size()); ++i) {
                if (selectedWinCat != WinToolCat::All && db[i].cat != selectedWinCat) continue;
                if (!q.empty()) {
                    std::string hay = ToLowerAscii(std::string(db[i].cmd) + " " + db[i].title);
                    if (hay.find(q) == std::string::npos) continue;
                }
                filtered.push_back(i);
            }
            if (selectedWinToolIdx < 0 || selectedWinToolIdx >= static_cast<int>(db.size())) {
                selectedWinToolIdx = 0;
            }

            // 4) Scrollable list box + 18px interactive scrollbar
            float listY = catY + 30.0f;
            float footerH = 68.0f;
            SDL_FRect listBox{ area.x, listY, area.w, std::max(80.0f, area.h - (listY - area.y) - footerH) };
            FillRoundRect(ren, listBox, 8.0f, MakeCol(12, 15, 24));
            DrawRoundOutline(ren, listBox, 8.0f, 1.0f, MakeCol(50, 62, 92));

            constexpr float kSbW = 18.0f;
            SDL_FRect itemsRect{ listBox.x + 2.0f, listBox.y + 2.0f, listBox.w - kSbW - 8.0f, listBox.h - 4.0f };
            SDL_FRect sbRect{ listBox.x + listBox.w - kSbW - 4.0f, listBox.y + 4.0f, kSbW, listBox.h - 8.0f };

            float rowH = 38.0f;
            float gap = 4.0f;
            float contentH = static_cast<float>(filtered.size()) * (rowH + gap) + 12.0f;
            float maxScroll = std::max(0.0f, contentH - itemsRect.h);
            if (SDL_PointInRectFloat(&in.mouse, &listBox) && std::abs(in.wheelY) > 0.01f) {
                winToolScrollY = std::clamp(winToolScrollY - in.wheelY * 48.0f, 0.0f, maxScroll);
            }

            UiScrollbar(ren, in, sbRect, winToolScrollY, contentH, itemsRect.h,
                scrollDrag, 2, MakeCol(240, 150, 50), frameDt);

            if (filtered.empty()) {
                DrawTextCentered(ren, itemsRect, "No matching Windows tools", MakeCol(125, 138, 168), 1.0f);
            }
            else {
                SDL_Rect clip{ static_cast<int>(itemsRect.x), static_cast<int>(itemsRect.y),
                               static_cast<int>(itemsRect.w), static_cast<int>(itemsRect.h) };
                SDL_SetRenderClipRect(ren, &clip);

                for (size_t fi = 0; fi < filtered.size(); ++fi) {
                    int idx = filtered[fi];
                    SDL_FRect row{
                        itemsRect.x + 4.0f,
                        itemsRect.y + 4.0f + fi * (rowH + gap) - winToolScrollY,
                        itemsRect.w - 8.0f,
                        rowH
                    };
                    if (row.y + row.h < itemsRect.y || row.y > itemsRect.y + itemsRect.h) continue;

                    bool isSel = (selectedWinToolIdx == idx);
                    bool hot = (scrollDrag.activeId == -1)
                        && SDL_PointInRectFloat(&in.mouse, &itemsRect)
                        && SDL_PointInRectFloat(&in.mouse, &row);
                    SDL_Color bg = isSel ? MakeCol(58, 72, 112) : (hot ? MakeCol(34, 42, 66) : MakeCol(22, 26, 40));
                    FillRoundRect(ren, row, 6.0f, bg);
                    if (isSel) DrawRoundOutline(ren, row, 6.0f, 1.5f, MakeCol(250, 195, 70));

                    std::string titleStr = db[idx].title;
                    std::string cmdStr = db[idx].cmd;
                    size_t maxCh = std::max<size_t>(20, static_cast<size_t>((row.w - 16.0f) / 8.0f));
                    if (titleStr.size() > maxCh) titleStr = titleStr.substr(0, maxCh - 2) + "..";
                    if (cmdStr.size() > maxCh) cmdStr = cmdStr.substr(0, maxCh - 2) + "..";

                    // Both lines drawn at native 1.0f scale (never blurred or clip-shifted)
                    DrawText(ren, row.x + 8.0f, row.y + 6.0f, titleStr, MakeCol(245, 248, 255), 1.0f);
                    DrawText(ren, row.x + 8.0f, row.y + 22.0f, cmdStr, MakeCol(105, 225, 255), 1.0f);

                    if (hot && in.clicked) {
                        selectedWinToolIdx = idx;
                    }
                }
                SDL_SetRenderClipRect(ren, nullptr);
            }

            // 5) Current key assignment strip + Remove button
            float infoY = listBox.y + listBox.h + 6.0f;
            const std::string& boundCmd = state.GetSlotRunCmd(state.activeLayer, selectedSlot);
            std::string boundText = boundCmd.empty()
                ? (Kb16State::SlotName(selectedSlot) + ": (nothing assigned)")
                : (Kb16State::SlotName(selectedSlot) + " opens -> " + boundCmd);
            size_t maxInfoCh = std::max<size_t>(20, static_cast<size_t>((area.w - 82.0f) / 8.0f));
            if (boundText.size() > maxInfoCh) boundText = boundText.substr(0, maxInfoCh - 2) + "..";
            DrawText(ren, area.x + 2.0f, infoY + 6.0f, boundText,
                boundCmd.empty() ? MakeCol(145, 158, 188) : MakeCol(85, 240, 205), 1.0f);
            if (!boundCmd.empty()) {
                if (UiPillButton(ren, in, { area.x + area.w - 72.0f, infoY, 72.0f, 20.0f },
                    "Remove", MakeCol(155, 60, 75), false, 1.0f)) {
                    state.SetSlotRunCmd(state.activeLayer, selectedSlot, "");
                    SaveAutoSession();
                    SetToast("Removed tool from " + Kb16State::SlotName(selectedSlot), MakeCol(195, 165, 245), 2500);
                }
            }

            // 6) Just 2 simple buttons: Assign to Key + Open Now
            const WinToolDef& curTool = db[selectedWinToolIdx];
            float by = area.y + area.h - 34.0f;
            float bw = (area.w - 8.0f) * 0.5f;

            if (UiPillButton(ren, in, { area.x, by, bw, 32.0f },
                "Assign to Key", MakeCol(45, 190, 130), false, 1.0f)) {
                ApplyKeyToSelected("KC_NO");
                state.SetSlotRunCmd(state.activeLayer, selectedSlot, curTool.cmd);
                SaveAutoSession();
                SetToast(Kb16State::SlotName(selectedSlot) + " -> press key to open " + curTool.title,
                    MakeCol(65, 235, 165), 4000);
            }

            if (UiPillButton(ren, in, { area.x + bw + 8.0f, by, bw, 32.0f },
                "Open Now", MakeCol(115, 95, 225), false, 1.0f)) {
                if (LaunchWinToolCommand(curTool.cmd)) {
                    SetToast("Opened: " + std::string(curTool.title), MakeCol(110, 235, 185), 3000);
                }
                else {
                    SetToast("Could not open: " + std::string(curTool.cmd), MakeCol(245, 95, 95), 3500);
                }
            }
        }





        // ─── Bottom Status Toast Bar ────────────────────────────────────────────
        void DrawStatusBar(float winW, float winH) {
            SDL_FRect bar{ 0, winH - 28.0f, winW, 28.0f };
            FillGradRect(ren, bar, MakeCol(16, 19, 32), MakeCol(12, 14, 24));
            SDL_SetRenderDrawColor(ren, 45, 54, 82, 255);
            SDL_RenderLine(ren, 0, bar.y, winW, bar.y);

            bool activeToast = (SDL_GetTicks() < toastUntilMs);
            DrawText(ren, 14.0f, bar.y + 8.0f, toastText,
                activeToast ? toastCol : MakeCol(150, 165, 198), 1.08f);

            const char* hint = "Drop .json to load  |  Ctrl+Z Undo  |  Ctrl+S Save";
            float hw = static_cast<float>(SDL_strlen(hint)) * SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE * 1.05f;
            DrawText(ren, winW - hw - 14.0f, bar.y + 8.0f, hint, MakeCol(115, 128, 158), 1.05f);
        }

        // ─── Poll Hardware Switch Matrix ────────────────────────────────────────
        void PollHardwareMatrix(float timeSec) {
            if (!dev.IsConnected()) {
                physDown.fill(false);
                return;
            }
            Uint64 interval = (tab == Tab::Test) ? 8 : 12;
            Uint64 now = SDL_GetTicks();
            if (now - lastMatrixPollMs < interval) return;
            lastMatrixPollMs = now;

            uint8_t rows[5] = {};
            if (!dev.PollMatrixState(rows)) return;

            std::string risingCoords;
            bool anyChange = false;
            for (int r = 0; r < 5; ++r) {
                uint8_t diff = rows[r] ^ lastRawRows[r];
                if (diff != 0) {
                    anyChange = true;
                    uint8_t rising = rows[r] & ~lastRawRows[r];
                    for (int c = 0; c < 8; ++c) {
                        if (rising & (1u << c)) {
                            char cb[12];
                            std::snprintf(cb, sizeof(cb), "(%d,%d) ", r, c);
                            risingCoords += cb;
                        }
                    }
                }
                lastRawRows[r] = rows[r];
            }
            if (anyChange) {
                char mb[96];
                std::snprintf(mb, sizeof(mb), "M:%02X %02X %02X %02X %02X %s",
                    rows[0], rows[1], rows[2], rows[3], rows[4], risingCoords.c_str());
                lastDebugMatrix = mb;
                if (!risingCoords.empty() && tab == Tab::Test) {
                    PushLog(std::string("RAW ") + mb);
                }
            }

            for (int slot = 0; slot < Kb16State::kKeyCount; ++slot) {
                auto rc = Kb16State::SlotToMatrix(slot, state.isV2Matrix);
                bool down = (rc.row >= 0 && rc.row < 5) && ((rows[rc.row] & (1u << rc.col)) != 0);
                if (down && !physDown[slot]) {
                    physHitTime[slot] = timeSec;
                    const std::string& runCmd = state.GetSlotRunCmd(state.activeLayer, slot);
                    if (!runCmd.empty()) {
                        LaunchWinToolCommand(runCmd);
                        SetToast("Launched: " + runCmd, MakeCol(70, 235, 195), 3000);
                    }
                    if (tab == Tab::Test) {
                        synth.PlayKeyNote(slot);
                        PushLog("HW DOWN " + Kb16State::SlotName(slot) + " -> " + state.Get(state.activeLayer, slot));
                    }
                }
                else if (!down && physDown[slot] && tab == Tab::Test) {
                    PushLog("HW UP   " + Kb16State::SlotName(slot));
                }
                physDown[slot] = down;
            }

            for (int k = 0; k < 3; ++k) {
                int base = Kb16State::kKeyCount + k * 3;
                if (dev.EncMode() == EncoderMode::ViaNative) {
                    int clkSlot = base + 1;
                    bool down = ((rows[k] & (1u << 4)) != 0);
                    if (down && !physDown[clkSlot]) {
                        TriggerKnobEvent(k, 1, timeSec, "HW", tab == Tab::Test);
                        const std::string& runCmd = state.GetSlotRunCmd(state.activeLayer, clkSlot);
                        if (!runCmd.empty()) {
                            LaunchWinToolCommand(runCmd);
                            SetToast("Launched: " + runCmd, MakeCol(70, 235, 195), 3000);
                        }
                    }
                    else if (!down && physDown[clkSlot] && tab == Tab::Test) {
                        PushLog("HW UP   " + Kb16State::SlotName(clkSlot));
                    }
                    physDown[clkSlot] = down;
                }
                else {
                    for (int a = 0; a < 3; ++a) {
                        int slot = base + a;
                        auto rc = Kb16State::SlotToMatrix(slot, state.isV2Matrix);
                        bool down = (rc.row >= 0 && rc.row < 5) && ((rows[rc.row] & (1u << rc.col)) != 0);
                        if (down && !physDown[slot]) {
                            TriggerKnobEvent(k, a, timeSec, "HW", tab == Tab::Test);
                            const std::string& runCmd = state.GetSlotRunCmd(state.activeLayer, slot);
                            if (!runCmd.empty()) {
                                LaunchWinToolCommand(runCmd);
                                SetToast("Launched: " + runCmd, MakeCol(70, 235, 195), 3000);
                            }
                        }
                        else if (!down && physDown[slot] && tab == Tab::Test) {
                            PushLog("HW UP   " + Kb16State::SlotName(slot));
                        }
                        physDown[slot] = down;
                    }
                }
            }
        }

        void CheckPendingDialog() {
            std::string path;
            bool isSave = false;
            {
                std::lock_guard<std::mutex> lk(dialog.mtx);
                if (!dialog.ready) return;
                path = dialog.path;
                isSave = dialog.isSave;
                dialog.ready = false;
            }
            if (isSave) {
                if (state.SaveJson(path)) SetToast("Saved config to " + path);
                else                      SetToast("Failed to save " + path, MakeCol(245, 95, 95));
            }
            else {
                if (state.LoadJson(path)) {
                    SetToast("Loaded " + path + (dev.IsConnected() ? " (click Flash All to push to pad)" : ""));
                    SaveAutoSession();
                }
                else {
                    SetToast("Could not parse JSON: " + path, MakeCol(245, 95, 95));
                }
            }
        }
    };

} // namespace

// ─── Entry Point ────────────────────────────────────────────────────────────

int main(int /*argc*/, char* /*argv*/[]) {
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO)) {
        SDL_Log("SDL_Init failed: %s", SDL_GetError());
        return 1;
    }

    StudioApp app;
    app.win = SDL_CreateWindow("DOIO KB16 Live RGB Studio (SDL3 Direct USB HID)",
        1160, 680, SDL_WINDOW_RESIZABLE);
    if (!app.win) { SDL_Quit(); return 1; }

    app.ren = SDL_CreateRenderer(app.win, nullptr);
    if (!app.ren) { SDL_DestroyWindow(app.win); SDL_Quit(); return 1; }
    SDL_SetRenderVSync(app.ren, 1);
    SDL_SetRenderDrawBlendMode(app.ren, SDL_BLENDMODE_BLEND);

    if (char* p = SDL_GetPrefPath("DOIO", "KB16Studio")) {
        app.prefPath = p;
        SDL_free(p);
        app.state.LoadJson(app.prefPath + "last_kb16.json");
    }

    app.synth.Init();
    app.dev.Init();

    if (std::string msg = app.dev.PollHotplug(app.state, true); !msg.empty()) {
        app.SetToast(msg, MakeCol(55, 235, 145), 6000);
    }

    bool running = true;
    UiInput in{};

    while (running) {
        in.clicked = false;
        in.released = false;
        in.wheelY = 0.0f;

        int rw = 1160, rh = 680;
        SDL_GetWindowSize(app.win, &rw, &rh);
        float winW = static_cast<float>(std::max(780, rw));
        float winH = static_cast<float>(std::max(520, rh));
        float leftW = std::clamp(winW * 0.54f, 440.0f, 700.0f);

        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            switch (ev.type) {
            case SDL_EVENT_QUIT:
                running = false;
                break;

            case SDL_EVENT_MOUSE_MOTION:
                in.mouse = { ev.motion.x, ev.motion.y };
                break;

            case SDL_EVENT_MOUSE_BUTTON_DOWN:
                if (ev.button.button == SDL_BUTTON_LEFT) {
                    in.mouse = { ev.button.x, ev.button.y };
                    in.down = true;
                    in.clicked = true;
                }
                break;

            case SDL_EVENT_MOUSE_BUTTON_UP:
                if (ev.button.button == SDL_BUTTON_LEFT) {
                    in.mouse = { ev.button.x, ev.button.y };
                    in.down = false;
                    in.released = true;
                }
                break;

            case SDL_EVENT_MOUSE_WHEEL:
                in.mouse = { ev.wheel.mouse_x, ev.wheel.mouse_y };
                in.wheelY += ev.wheel.y;
                // Only match hardware knob wheel events when cursor is NOT scrolling the right panel lists
                if (app.dev.IsConnected() && in.mouse.x < leftW && std::abs(ev.wheel.y) > 0.01f) {
                    app.MatchKnobTurnFromWheel(ev.wheel.y, SDL_GetTicks() / 1000.0f);
                }
                break;

            case SDL_EVENT_TEXT_INPUT:
                if (app.focus == TextFocus::KeySearch) {
                    app.keySearch += ev.text.text;
                    app.keyScrollY = 0.0f;
                }
                else if (app.focus == TextFocus::MacroEdit) {
                    app.state.macros[app.selectedMacro] += ev.text.text;
                    app.state.dirty = true;
                }
                else if (app.focus == TextFocus::WinToolSearch) {
                    app.winToolSearch += ev.text.text;
                    app.winToolScrollY = 0.0f;
                }
                break;

            case SDL_EVENT_KEY_DOWN: {
                SDL_Keycode k = ev.key.key;
                bool ctrl = (ev.key.mod & SDL_KMOD_CTRL) != 0;

                if (app.focus != TextFocus::None) {
                    if (k == SDLK_BACKSPACE) {
                        std::string& dst = (app.focus == TextFocus::KeySearch) ? app.keySearch
                            : (app.focus == TextFocus::WinToolSearch) ? app.winToolSearch
                            : app.state.macros[app.selectedMacro];
                        if (!dst.empty()) dst.pop_back();
                    }
                    else if (k == SDLK_ESCAPE || k == SDLK_RETURN) {
                        app.SetFocus(TextFocus::None);
                    }
                    break;
                }

                if (ctrl && k == SDLK_Z) app.DoUndo();
                else if (ctrl && k == SDLK_Y) app.DoRedo();
                else if (ctrl && k == SDLK_S) {
                    SDL_ShowSaveFileDialog(OnSaveDialog, &app.dialog, app.win, kJsonFilters, 2, "kb16_config.json");
                }


                else if (ctrl && k == SDLK_V) {
                    if (char* clip = SDL_GetClipboardText()) {
                        std::string& dst = (app.focus == TextFocus::KeySearch) ? app.keySearch
                            : (app.focus == TextFocus::WinToolSearch) ? app.winToolSearch
                            : app.state.macros[app.selectedMacro];
                        dst += clip;
                        SDL_free(clip);
                    }
                }


                else if (ctrl && k == SDLK_O) {
                    SDL_ShowOpenFileDialog(OnOpenDialog, &app.dialog, app.win, kJsonFilters, 2, nullptr, false);
                }
                else if (!ev.key.repeat) {
                    float nowSec = SDL_GetTicks() / 1000.0f;
                    uint16_t qmk = StudioApp::ScancodeToQmk(ev.key.scancode, ev.key.mod);
                    std::string dec = qmk ? DecodeKeycode(qmk, 12) : "UNMAPPED";
                    std::string matchStr;
                    bool knobHit = app.MatchKnobTurnFromKey(ev.key.scancode, ev.key.mod, nowSec, matchStr);
                    const char* kn = SDL_GetKeyName(k);
                    char db[128];
                    std::snprintf(db, sizeof(db), "SC=0x%02X(%s) QMK=0x%04X(%s)%s%s",
                        static_cast<unsigned>(ev.key.scancode), kn ? kn : "?",
                        qmk, dec.c_str(),
                        matchStr.empty() ? "" : " -> ",
                        matchStr.c_str());
                    app.lastDebugKey = db;
                    if (!knobHit && app.tab == Tab::Test) {
                        app.synth.PlayKeyNote(static_cast<int>(k) & 15);
                        app.PushLog(std::string("KEY ") + db);
                    }
                }
                break;
            }

            case SDL_EVENT_DROP_FILE:
                if (ev.drop.data) {
                    std::string p = ev.drop.data;
                    if (app.state.LoadJson(p)) {
                        app.SetToast("Dropped & loaded: " + p);
                        app.SaveAutoSession();
                    }
                    else {
                        app.SetToast("Invalid JSON file dropped", MakeCol(245, 95, 95));
                    }
                }
                break;
            }
        }

        Uint64 nowMs = SDL_GetTicks();
        float dt = (app.lastFrameMs == 0) ? (1.0f / 60.0f) : std::min(0.05f, (nowMs - app.lastFrameMs) / 1000.0f);
        app.lastFrameMs = nowMs;
        app.frameDt = dt;
        float timeSec = nowMs / 1000.0f;

        if (std::string msg = app.dev.PollHotplug(app.state, false); !msg.empty()) {
            app.SetToast(msg, app.dev.IsConnected() ? MakeCol(55, 235, 145) : MakeCol(245, 150, 70), 5000);
        }
        app.CheckPendingDialog();
        app.PollHardwareMatrix(timeSec);
        {
            uint16_t ccUsage = 0, ccQmk = 0;
            while (app.dev.PollConsumerKey(ccUsage, ccQmk)) {
                std::string dec = ccQmk ? DecodeKeycode(ccQmk, 12) : "CC_RAW";
                std::string matchStr;
                bool knobHit = app.MatchKnobTurnFromQmk(ccQmk, SDL_SCANCODE_UNKNOWN, timeSec, matchStr);
                char db[128];
                std::snprintf(db, sizeof(db), "CC=0x%04X QMK=0x%04X(%s)%s%s",
                    ccUsage, ccQmk, dec.c_str(),
                    matchStr.empty() ? "" : " -> ", matchStr.c_str());
                app.lastDebugKey = db;
                if (!knobHit && app.tab == Tab::Test) {
                    app.synth.PlayKeyNote(ccUsage & 15);
                    app.PushLog(std::string("CC  ") + db);
                }
            }
        }
        app.UpdateKnobAnimations(dt);

        FillGradRect(app.ren, { 0, 0, winW, winH }, MakeCol(14, 17, 30), MakeCol(9, 11, 20));
        app.DrawTopBar(in, winW, timeSec);

        float contentY = 66.0f;
        float contentH = winH - contentY - 36.0f;
        SDL_FRect leftArea{ 14.0f, contentY, leftW - 18.0f, contentH };
        SDL_FRect rightArea{ leftW + 6.0f, contentY, winW - leftW - 20.0f, contentH };

        app.DrawKb16Pad(in, leftArea, timeSec);
        app.DrawRightPanel(in, rightArea, timeSec);
        app.DrawStatusBar(winW, winH);

        SDL_RenderPresent(app.ren);
    }

    app.SaveAutoSession();
    app.dev.Shutdown();
    app.synth.Shutdown();
    SDL_DestroyRenderer(app.ren);
    SDL_DestroyWindow(app.win);
    SDL_Quit();
    return 0;
}