#pragma once
#include <cmath>
#include <algorithm>
#include <cstdint>
#include <array>
#include <vector>

namespace psy
{
constexpr float pi = 3.14159265358979f;

inline float fastTanh (float x) noexcept
{
    x = std::clamp (x, -3.0f, 3.0f);
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

inline float polyBlep (double t, double dt) noexcept
{
    if (t < dt)       { t /= dt;             return (float) (t + t - t * t - 1.0); }
    if (t > 1.0 - dt) { t = (t - 1.0) / dt;  return (float) (t * t + t + t + 1.0); }
    return 0.0f;
}

struct Rng
{
    uint32_t s = 0x9e3779b9u;
    explicit Rng (uint32_t seed = 0x9e3779b9u) : s (seed ? seed : 1u) {}
    inline uint32_t nextU() noexcept { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    inline float bip() noexcept { return (float) (nextU() >> 8) / 8388608.0f - 1.0f; }
    inline float uni() noexcept { return (float) (nextU() >> 8) / 16777216.0f; }
};

//==============================================================================
enum Wave { Triangle = 0, Shark, Saw, Square, WidePulse, NarrowPulse };

inline float analogOsc (int wave, double t, double dt) noexcept
{
    switch (wave)
    {
        case Triangle: return (float) (4.0 * std::abs (t - 0.5) - 1.0);
        case Shark:
        {
            constexpr double p = 0.82;
            return (float) (t < p ? -1.0 + 2.0 * t / p : 1.0 - 2.0 * (t - p) / (1.0 - p));
        }
        case Saw: return (float) (1.0 - 2.0 * t) + polyBlep (t, dt);
        default:
        {
            const double w = wave == Square ? 0.5 : (wave == WidePulse ? 0.30 : 0.10);
            float v = t < w ? 1.0f : -1.0f;
            v += polyBlep (t, dt);
            double t2 = t + (1.0 - w);
            if (t2 >= 1.0) t2 -= 1.0;
            v -= polyBlep (t2, dt);
            return v - (float) (2.0 * w - 1.0);
        }
    }
}

//==============================================================================
// Warp di fase stile Vital. Ritorna la fase deformata, scrive guadagno e fattore armonico.
enum Warp { WarpNone = 0, WarpSync, WarpBend, WarpSqueeze, WarpFormant, WarpMirror, WarpQuantize, WarpAsym };

inline double warpPhase (int mode, double t, float a, float& gain, float& harmMul) noexcept
{
    gain = 1.0f; harmMul = 1.0f;
    a = std::clamp (a, 0.0f, 1.0f);
    switch (mode)
    {
        case WarpSync:
        {
            const double r = 1.0 + a * 7.0; harmMul = (float) r;
            const double v = t * r; return v - std::floor (v);
        }
        case WarpBend:
        {
            const double e = 1.0 + a * 4.0; harmMul = 1.0f + a * 3.0f;
            return std::pow (t, e);
        }
        case WarpSqueeze:
        {
            const double e = 1.0 + a * 5.0; harmMul = 1.0f + a * 4.0f;
            return t < 0.5 ? 0.5 * std::pow (2.0 * t, e) : 1.0 - 0.5 * std::pow (2.0 * (1.0 - t), e);
        }
        case WarpFormant:
        {
            const double r = 1.0 + a * 7.0; harmMul = (float) r;
            gain = (float) std::sin (3.14159265358979 * t);
            const double v = t * r; return v - std::floor (v);
        }
        case WarpMirror:
        {
            const double m = t < 0.5 ? t * 2.0 : (1.0 - t) * 2.0;
            harmMul = 1.0f + a * 2.0f;
            return t + (m * 0.5 - t) * a;
        }
        case WarpQuantize:
        {
            const double steps = std::pow (2.0, 7.0 - a * 6.0);
            return std::floor (t * steps) / steps;
        }
        case WarpAsym:
        {
            const double d = 0.5 - 0.49 * a; harmMul = 1.0f + a * 5.0f;
            return t < d ? 0.5 * t / d : 0.5 + 0.5 * (t - d) / (1.0 - d);
        }
        default: return t;
    }
}

//==============================================================================
struct Envelope
{
    enum State { Idle, Attack, Decay, Sustain, Release };
    State state = Idle;
    float value = 0.0f, attackInc = 0.01f, decayCoef = 0.999f, releaseCoef = 0.999f, sustain = 1.0f;

    void set (float a, float d, float s, float r, double sr) noexcept
    {
        attackInc   = (float) (1.0 / (std::max (a, 0.0005f) * sr));
        decayCoef   = (float) std::exp (-4.6 / (std::max (d, 0.001f) * sr));
        releaseCoef = (float) std::exp (-4.6 / (std::max (r, 0.001f) * sr));
        sustain = s;
    }
    void noteOn() noexcept  { state = Attack; }
    void noteOff() noexcept { if (state != Idle) state = Release; }
    void reset() noexcept   { state = Idle; value = 0.0f; }
    bool isActive() const noexcept { return state != Idle; }

    float next() noexcept
    {
        switch (state)
        {
            case Attack:  value += attackInc; if (value >= 1.0f) { value = 1.0f; state = Decay; } break;
            case Decay:   value = sustain + (value - sustain) * decayCoef;
                          if (std::abs (value - sustain) < 1.0e-4f) { value = sustain; state = Sustain; } break;
            case Sustain: value = sustain; break;
            case Release: value *= releaseCoef; if (value < 1.0e-5f) { value = 0.0f; state = Idle; } break;
            case Idle: default: value = 0.0f; break;
        }
        return value;
    }
};

//==============================================================================
// Ladder ZDF 24/12 dB
struct Ladder
{
    float s[4] {};
    float y2 = 0.0f;
    void reset() noexcept { s[0] = s[1] = s[2] = s[3] = 0.0f; y2 = 0.0f; }

    inline float process (float x, float g, float k) noexcept
    {
        const float G  = g / (1.0f + g);
        const float G2 = G * G, G3 = G2 * G, G4 = G3 * G;
        const float S = (1.0f - G) * (G3 * s[0] + G2 * s[1] + G * s[2] + s[3]);
        float u = fastTanh ((x * (1.0f + 0.35f * k) - k * S) / (1.0f + k * G4));
        float in = u;
        for (int i = 0; i < 4; ++i)
        {
            const float v = (in - s[i]) * G;
            const float y = v + s[i];
            s[i] = y + v;
            in = y;
            if (i == 1) y2 = y;
        }
        return in;
    }
};

// SVF (Simper/TPT) 12 dB: LP/BP/HP/Notch
struct Svf
{
    float ic1 = 0.0f, ic2 = 0.0f;
    void reset() noexcept { ic1 = ic2 = 0.0f; }

    inline float process (float x, float g, float res, int mode) noexcept
    {
        const float k = 2.0f - 1.96f * std::clamp (res, 0.0f, 1.0f);
        const float a1 = 1.0f / (1.0f + g * (g + k));
        const float a2 = g * a1, a3 = g * a2;
        const float v0 = fastTanh (x);
        const float v3 = v0 - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        switch (mode)
        {
            case 0:  return v2;                              // LP
            case 1:  return v1 * k;                          // BP (normalizzato)
            case 2:  return v0 - k * v1 - v2;                // HP
            default: return v0 - k * v1;                     // Notch
        }
    }
};

// Comb accordato al cutoff (feedback positivo)
struct Comb
{
    static constexpr int size = 8192;
    std::vector<float> buf = std::vector<float> (size, 0.0f);
    int w = 0;
    float lp = 0.0f;
    void reset() noexcept { std::fill (buf.begin(), buf.end(), 0.0f); lp = 0.0f; }

    inline float process (float x, float delaySamples, float fb) noexcept
    {
        delaySamples = std::clamp (delaySamples, 2.0f, (float) size - 2.0f);
        float rp = (float) w - delaySamples;
        if (rp < 0.0f) rp += (float) size;
        const int i0 = (int) rp;
        const int i1 = (i0 + 1) & (size - 1);
        const float fr = rp - (float) i0;
        const float d = buf[(size_t) i0] + (buf[(size_t) i1] - buf[(size_t) i0]) * fr;
        lp += (d - lp) * 0.6f;
        const float y = fastTanh (x + fb * lp);
        buf[(size_t) w] = y;
        w = (w + 1) & (size - 1);
        return y;
    }
};

//==============================================================================
// LFO: tipo 0 = disegnato (tabella 256 punti, 0..1), 1 = S&H, 2 = Smooth Random. Uscita unipolare 0..1
struct Lfo
{
    double phase = 0.0;
    float sh = 0.5f, shPrev = 0.5f, value = 0.0f;
    bool done = false;
    Rng rng { 777u };

    void retrigger() noexcept { phase = 0.0; done = false; }

    float next (double inc, int type, int mode, const float* table) noexcept
    {
        if (! done)
        {
            phase += inc;
            if (phase >= 1.0)
            {
                if (mode == 2) { phase = 0.999999; done = true; }
                else { phase -= std::floor (phase); shPrev = sh; sh = rng.uni(); }
            }
        }
        const double t = phase;
        switch (type)
        {
            case 1: value = sh; break;
            case 2: { const float s = (float) (0.5 - 0.5 * std::cos (3.14159265358979 * t)); value = shPrev + (sh - shPrev) * s; break; }
            default:
            {
                const double x = t * 255.0;
                const int i0 = (int) x;
                const int i1 = std::min (i0 + 1, 255);
                const float fr = (float) (x - i0);
                value = table[i0] + (table[i1] - table[i0]) * fr;
                break;
            }
        }
        return value;
    }
};

//==============================================================================
constexpr int maxUnison = 8;
constexpr int numOsc = 3;
constexpr int maxGrains = 16;

struct Grain
{
    bool on = false;
    double phase = 0.0, inc = 0.0;   // phase: ciclo 0..1 (tabelle) oppure indice campione (sample)
    float frame = 0.0f, pan = 0.0f;
    int age = 0, length = 1;
};

struct Voice
{
    int note = -1;
    float velocity = 1.0f, random = 0.0f;
    bool gate = false, active = false, slide = false;
    uint64_t age = 0;
    double phase[numOsc][maxUnison] {};
    Grain grains[numOsc][maxGrains];
    double grainTimer[numOsc] {};
    float pitch = 60.0f, target = 60.0f;
    Envelope env[3];          // 0 = amp, 1 = filtro, 2 = mod
    Ladder ladder[2];
    Svf svf[2];
    Comb comb[2];

    void resetFilters() noexcept { for (int c = 0; c < 2; ++c) { ladder[c].reset(); svf[c].reset(); comb[c].reset(); } }
    void hardReset() noexcept
    {
        for (auto& e : env) e.reset();
        resetFilters();
        for (auto& og : grains) for (auto& g : og) g.on = false;
        gate = active = false; note = -1;
    }
};
}
