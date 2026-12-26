#pragma once
#include "Wavetables.h"
#include <atomic>

// Oscillatore spettrale (stile "spectral warp" di Vital):
// prende lo spettro del frame sorgente, lo deforma e risintetizza una tabella dinamica
// i cui frame percorrono l'asse AMOUNT (0..1) -> l'amount e modulabile per-voce.
namespace SpectralModes
{
    inline juce::StringArray names()
    {
        return { "Stretch", "Shift", "Spectral LP", "Spectral HP", "Comb", "Odd/Even", "Formant", "Phase Disperse", "Smear" };
    }
}

class SpectralEngine
{
public:
    static constexpr int frames = 12;

    SpectralEngine()
    {
        for (auto& b : buf) { b = std::make_unique<WavetableData>(); b->allocate (frames); b->name = "Spectral"; }
        X.assign ((size_t) WavetableData::numBins * 2, 0.0f);
        Y.assign ((size_t) WavetableData::numBins * 2, 0.0f);
        for (int k = 0; k < WavetableData::numBins; ++k)
        {
            seed = seed * 1664525u + 1013904223u;
            smear[(size_t) k] = (float) (seed >> 8) / 16777216.0f * 2.0f - 1.0f;
        }
    }

    const WavetableData* table() const noexcept { return buf[(size_t) active.load (std::memory_order_acquire)].get(); }

    // chiamata a inizio blocco (thread audio). Ricostruisce solo se qualcosa e cambiato.
    void update (const WavetableData* src, float pos, int mode, int blockSamples)
    {
        cooldown -= blockSamples;
        if (src == nullptr || src->spectra.empty()) return;
        const float qpos = std::round (juce::jlimit (0.0f, 1.0f, pos) * 128.0f) / 128.0f;
        const bool changed = src != lastSrc || mode != lastMode || std::abs (qpos - lastPos) > 1.0e-4f;
        if (! changed || (cooldown > 0 && src == lastSrc && mode == lastMode)) return;
        cooldown = 512;
        lastSrc = src; lastMode = mode; lastPos = qpos;

        // spettro sorgente interpolato tra due frame
        const float fpos = qpos * (float) (src->numFrames - 1);
        const int f0 = (int) fpos, f1 = juce::jmin (f0 + 1, src->numFrames - 1);
        const float fr = fpos - (float) f0;
        const float* a = src->spectra.data() + (size_t) f0 * WavetableData::numBins * 2;
        const float* b = src->spectra.data() + (size_t) f1 * WavetableData::numBins * 2;
        for (int k = 0; k < WavetableData::numBins * 2; ++k) X[(size_t) k] = a[k] + (b[k] - a[k]) * fr;

        auto& dst = *buf[(size_t) (1 - active.load())];
        for (int f = 0; f < frames; ++f)
        {
            const float amt = (float) f / (frames - 1);
            warp (mode, amt);
            bank.synthesize (dst, f, Y.data(), true);
            if (f == 0)
                for (int k = 0; k < 64; ++k)
                    displayMagsBase[(size_t) k] = std::hypot (Y[(size_t) (2 * k)], Y[(size_t) (2 * k + 1)]);
        }
        active.store (1 - active.load(), std::memory_order_release);
    }

    // magnitudini delle prime 64 armoniche per il display, ad un amount dato
    void displayMags (float amt, std::array<float, 64>& out)
    {
        warpInto (lastMode < 0 ? 0 : lastMode, amt, Ydisp);
        for (int k = 0; k < 64; ++k) out[(size_t) k] = std::hypot (Ydisp[(size_t) (2 * k)], Ydisp[(size_t) (2 * k + 1)]);
    }

private:
    void warp (int mode, float a) { warpInto (mode, a, Y); }

    void warpInto (int mode, float a, std::vector<float>& out)
    {
        constexpr int NB = WavetableData::numBins;
        out.assign ((size_t) NB * 2, 0.0f);
        auto add = [&] (int dk, float re, float im) { if (dk >= 1 && dk < NB) { out[(size_t) (2 * dk)] += re; out[(size_t) (2 * dk + 1)] += im; } };
        for (int k = 1; k < NB; ++k)
        {
            float re = X[(size_t) (2 * k)], im = X[(size_t) (2 * k + 1)];
            switch (mode)
            {
                case 0: add ((int) std::round (std::pow ((double) k, 1.0 + a * 0.8)), re, im); break;            // Stretch
                case 1: add (k + (int) std::round (a * 32.0f), re, im); break;                                    // Shift
                case 2: { const float c = 1.0f + std::pow (1.0f - a, 3.0f) * 1022.0f;                            // LP
                          const float g = k <= c ? 1.0f : std::exp (-((float) k - c) * 0.35f); add (k, re * g, im * g); break; }
                case 3: { const float c = 1.0f + std::pow (a, 2.0f) * 60.0f;                                      // HP
                          const float g = (float) k >= c ? 1.0f : std::exp (((float) k - c) * 0.6f); add (k, re * g, im * g); break; }
                case 4: { const float g = 1.0f - a * (0.5f + 0.5f * std::cos (6.2831853f * k / (2.0f + (1.0f - a) * 14.0f))); // Comb
                          add (k, re * g, im * g); break; }
                case 5: { const float g = (k % 2 == 0) ? 1.0f - a : 1.0f; add (k, re * g, im * g); break; }     // Odd/Even
                case 6: { const float sk = k * (1.0f + a * 1.5f);                                                 // Formant
                          const int i0 = (int) sk; const float fr = sk - (float) i0;
                          float m = 0.0f;
                          if (i0 + 1 < NB) m = (1.0f - fr) * std::hypot (X[(size_t) (2 * i0)], X[(size_t) (2 * i0 + 1)])
                                               + fr * std::hypot (X[(size_t) (2 * i0 + 2)], X[(size_t) (2 * i0 + 3)]);
                          const float ph = std::atan2 (im, re);
                          add (k, m * std::cos (ph), m * std::sin (ph)); break; }
                case 7: { const float rot = a * 3.14159265f * (float) (k * k) / 64.0f;                            // Phase disperse
                          const float c = std::cos (rot), s = std::sin (rot);
                          add (k, re * c - im * s, re * s + im * c); break; }
                default: { const float g = juce::jmax (0.0f, 1.0f + a * smear[(size_t) k] * 1.5f); add (k, re * g, im * g); break; }
            }
        }
    }

    std::array<std::unique_ptr<WavetableData>, 2> buf;
    std::atomic<int> active { 0 };
    FFTBank bank;
    std::vector<float> X, Y, Ydisp;
    std::array<float, WavetableData::numBins> smear {};
    std::array<float, 64> displayMagsBase {};
    uint32_t seed = 987654u;
    const WavetableData* lastSrc = nullptr;
    int lastMode = -1, cooldown = 0;
    float lastPos = -1.0f;
};
