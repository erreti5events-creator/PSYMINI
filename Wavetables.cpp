#include "Wavetables.h"
#include <cmath>
#include <functional>

namespace
{
    constexpr int N = WavetableData::frameLength;
    constexpr double twoPi = 6.283185307179586;

    using Gen = std::function<float (double x, double t)>; // x = fase 0..1, t = posizione frame 0..1

    std::vector<std::vector<float>> makeFrames (int numFrames, const Gen& g)
    {
        std::vector<std::vector<float>> frames ((size_t) numFrames, std::vector<float> ((size_t) N));
        for (int f = 0; f < numFrames; ++f)
        {
            const double t = numFrames > 1 ? (double) f / (numFrames - 1) : 0.0;
            for (int i = 0; i < N; ++i)
                frames[(size_t) f][(size_t) i] = g ((double) i / N, t);
        }
        return frames;
    }

    // Sintesi additiva veloce con tabella seno (armonica k: indice (k*i) & (N-1))
    std::vector<std::vector<float>> makeAdditive (int numFrames, int maxHarm,
                                                  const std::function<float (int k, double t)>& amp)
    {
        static std::vector<float> sinTab = []
        {
            std::vector<float> s ((size_t) N);
            for (int i = 0; i < N; ++i) s[(size_t) i] = (float) std::sin (twoPi * i / N);
            return s;
        }();

        std::vector<std::vector<float>> frames ((size_t) numFrames, std::vector<float> ((size_t) N, 0.0f));
        std::vector<float> amps ((size_t) maxHarm + 1);
        for (int f = 0; f < numFrames; ++f)
        {
            const double t = numFrames > 1 ? (double) f / (numFrames - 1) : 0.0;
            for (int k = 1; k <= maxHarm; ++k) amps[(size_t) k] = amp (k, t);
            auto& fr = frames[(size_t) f];
            for (int k = 1; k <= maxHarm; ++k)
            {
                const float a = amps[(size_t) k];
                if (std::abs (a) < 1.0e-5f) continue;
                for (int i = 0; i < N; ++i)
                    fr[(size_t) i] += a * sinTab[(size_t) ((k * i) & (N - 1))];
            }
        }
        return frames;
    }

    inline double frac (double v) { return v - std::floor (v); }
    inline double lerp (double a, double b, double t) { return a + (b - a) * t; }
}

void WavetableData::allocate (int frames)
{
    numFrames = juce::jmax (1, frames);
    for (int L = 0; L < numLevels; ++L)
    {
        const int h = 1024 >> L;
        sizes[(size_t) L] = juce::jlimit (64, frameLength, 4 * h);
        levels[(size_t) L].assign ((size_t) numFrames * (size_t) sizes[(size_t) L], 0.0f);
    }
    displayFrames.assign ((size_t) numFrames * displayLen, 0.0f);
    spectra.assign ((size_t) numFrames * numBins * 2, 0.0f);
}

FFTBank::FFTBank()
{
    spec.assign ((size_t) N * 2, 0.0f);
    tmp.assign ((size_t) N * 2, 0.0f);
    for (int o = 6; o <= 11; ++o) inv[(size_t) o] = std::make_unique<juce::dsp::FFT> (o);

    for (int i = 0; i < N; ++i) spec[(size_t) i] = (float) std::cos (twoPi * i / N);
    std::fill (spec.begin() + N, spec.end(), 0.0f);
    fwd.performRealOnlyForwardTransform (spec.data());
    const float m = std::hypot (spec[2], spec[3]);
    fwdCorr = m > 0.0f ? (N * 0.5f) / m : 1.0f;

    for (int o = 6; o <= 11; ++o)
    {
        const int size = 1 << o;
        std::fill (tmp.begin(), tmp.end(), 0.0f);
        tmp[2] = size * 0.5f;
        tmp[(size_t) (2 * (size - 1))] = size * 0.5f;
        inv[(size_t) o]->performRealOnlyInverseTransform (tmp.data());
        float p = 0.0f;
        for (int i = 0; i < size; ++i) p = juce::jmax (p, std::abs (tmp[(size_t) i]));
        invCorr[(size_t) o] = p > 0.0f ? 1.0f / p : 1.0f;
    }
}

void FFTBank::analyze (const float* frame, float* binsOut)
{
    std::fill (spec.begin(), spec.end(), 0.0f);
    std::copy (frame, frame + N, spec.begin());
    fwd.performRealOnlyForwardTransform (spec.data());
    for (int k = 0; k < WavetableData::numBins * 2; ++k) binsOut[k] = spec[(size_t) k] * fwdCorr;
}

float FFTBank::synthesize (WavetableData& wt, int f, const float* bins, bool normalize)
{
    float peak = 0.0f;
    for (int L = 0; L < WavetableData::numLevels; ++L)
    {
        const int size = wt.sizes[(size_t) L];
        int order = 6;
        while ((1 << order) < size) ++order;
        const int maxBin = juce::jmin (1024 >> L, size / 2 - 1, WavetableData::numBins - 1);
        const float scale = (float) size / (float) N;
        std::fill (tmp.begin(), tmp.begin() + 2 * size, 0.0f);
        for (int k = 1; k <= maxBin; ++k)
        {
            const float re = bins[2 * k] * scale, im = bins[2 * k + 1] * scale;
            tmp[(size_t) (2 * k)] = re;              tmp[(size_t) (2 * k + 1)] = im;
            tmp[(size_t) (2 * (size - k))] = re;     tmp[(size_t) (2 * (size - k) + 1)] = -im;
        }
        inv[(size_t) order]->performRealOnlyInverseTransform (tmp.data());
        float* dst = wt.levels[(size_t) L].data() + (size_t) f * (size_t) size;
        const float c = invCorr[(size_t) order];
        for (int i = 0; i < size; ++i) dst[i] = tmp[(size_t) i] * c;
        if (L == 0) for (int i = 0; i < size; ++i) peak = juce::jmax (peak, std::abs (dst[i]));
    }
    const float norm = normalize ? (peak > 1.0e-6f ? 1.0f / peak : 0.0f) : 1.0f;
    if (normalize)
        for (int L = 0; L < WavetableData::numLevels; ++L)
        {
            const int size = wt.sizes[(size_t) L];
            float* dst = wt.levels[(size_t) L].data() + (size_t) f * (size_t) size;
            for (int i = 0; i < size; ++i) dst[i] *= norm;
        }
    const float* full = wt.frame (0, f);
    const int step = N / WavetableData::displayLen;
    for (int i = 0; i < WavetableData::displayLen; ++i)
        wt.displayFrames[(size_t) (f * WavetableData::displayLen + i)] = full[i * step];
    return norm;
}

namespace Wavetables
{
juce::StringArray factoryNames()
{
    return { "Basic Morph", "PWM", "Harmonic Sweep", "Formant Vox", "FM Digital",
             "Sync Saw", "Sine Fold", "Odd Hollow", "Bit Crush", "Phase Dist" };
}

std::unique_ptr<WavetableData> buildFromFrames (const std::vector<std::vector<float>>& frames, const juce::String& name)
{
    auto wt = std::make_unique<WavetableData>();
    wt->name = name;
    const int nf = juce::jmax (1, (int) frames.size());
    wt->allocate (nf);
    FFTBank bank;
    std::vector<float> bins ((size_t) WavetableData::numBins * 2);
    std::vector<float> fr ((size_t) N, 0.0f);
    for (int f = 0; f < nf; ++f)
    {
        const auto& src = frames[(size_t) juce::jmin (f, (int) frames.size() - 1)];
        std::fill (fr.begin(), fr.end(), 0.0f);
        for (int i = 0; i < N && i < (int) src.size(); ++i) fr[(size_t) i] = src[(size_t) i];
        bank.analyze (fr.data(), bins.data());
        bins[0] = bins[1] = 0.0f;
        const float norm = bank.synthesize (*wt, f, bins.data(), true);
        float* sp = wt->spectra.data() + (size_t) f * WavetableData::numBins * 2;
        for (int k = 0; k < WavetableData::numBins * 2; ++k) sp[k] = bins[(size_t) k] * norm;
    }
    wt->raw = wt->levels[0];
    wt->isSample = false;
    wt->rawSampleRate = 48000.0;
    wt->overview.assign (WavetableData::overviewLen, 0.0f);
    const size_t chunk = juce::jmax ((size_t) 1, wt->raw.size() / WavetableData::overviewLen);
    for (size_t i = 0; i < wt->raw.size(); ++i)
    {
        auto& o = wt->overview[juce::jmin ((size_t) WavetableData::overviewLen - 1, i / chunk)];
        o = juce::jmax (o, std::abs (wt->raw[i]));
    }
    return wt;
}

std::vector<std::unique_ptr<WavetableData>> buildFactory()
{
    std::vector<std::unique_ptr<WavetableData>> out;
    const auto names = factoryNames();
    constexpr int F = 64;

    // 1. Basic Morph: sine -> triangle -> saw -> square
    out.push_back (buildFromFrames (makeFrames (F, [] (double x, double t)
    {
        const double sine = std::sin (twoPi * x);
        const double tri  = 1.0 - 4.0 * std::abs (frac (x + 0.25) - 0.5);
        const double saw  = 2.0 * frac (x + 0.5) - 1.0;
        const double sq   = x < 0.5 ? 1.0 : -1.0;
        const double s = t * 3.0;
        if (s < 1.0) return (float) lerp (sine, tri, s);
        if (s < 2.0) return (float) lerp (tri, saw, s - 1.0);
        return (float) lerp (saw, sq, s - 2.0);
    }), names[0]));

    // 2. PWM
    out.push_back (buildFromFrames (makeFrames (F, [] (double x, double t)
    {
        const double w = 0.5 - 0.47 * t;
        return x < w ? 1.0f : -1.0f;
    }), names[1]));

    // 3. Harmonic Sweep: picco formantico che scorre sulle armoniche
    out.push_back (buildFromFrames (makeAdditive (F, 96, [] (int k, double t)
    {
        const double c = 1.0 + t * 60.0;
        const double g = std::exp (-((k - c) * (k - c)) / (2.0 * 9.0));
        return (float) (g + 0.25 / k);
    }), names[2]));

    // 4. Formant Vox: A - E - I - O - U
    out.push_back (buildFromFrames (makeAdditive (F, 160, [] (int k, double t)
    {
        static const double vf[5][3] = { { 730, 1090, 2440 }, { 530, 1840, 2480 }, { 270, 2290, 3010 },
                                         { 570, 840, 2410 },  { 300, 870, 2240 } };
        const double s = t * 4.0;
        const int a = juce::jmin (3, (int) s);
        const double fr = s - a;
        const double f0 = 110.0, hz = k * f0;
        double amp = 0.0;
        const double gains[3] = { 1.0, 0.6, 0.35 };
        for (int i = 0; i < 3; ++i)
        {
            const double F0 = lerp (vf[a][i], vf[a + 1][i], fr);
            const double bw = 70.0 + 40.0 * i;
            amp += gains[i] * std::exp (-((hz - F0) * (hz - F0)) / (2.0 * bw * bw));
        }
        return (float) (amp + 0.08 / k);
    }), names[3]));

    // 5. FM Digital
    out.push_back (buildFromFrames (makeFrames (F, [] (double x, double t)
    {
        const double idx = t * 7.0;
        return (float) std::sin (twoPi * x + idx * std::sin (twoPi * 2.0 * x));
    }), names[4]));

    // 6. Sync Saw (hard sync)
    out.push_back (buildFromFrames (makeFrames (F, [] (double x, double t)
    {
        const double r = 1.0 + t * 7.0;
        return (float) (2.0 * frac (x * r) - 1.0);
    }), names[5]));

    // 7. Sine Fold
    out.push_back (buildFromFrames (makeFrames (F, [] (double x, double t)
    {
        const double gain = 1.0 + t * 9.0;
        return (float) std::sin (gain * std::sin (twoPi * x));
    }), names[6]));

    // 8. Odd Hollow: solo armoniche dispari con movimento
    out.push_back (buildFromFrames (makeAdditive (F, 63, [] (int k, double t)
    {
        if ((k & 1) == 0) return 0.0f;
        return (float) ((1.0 / k) * (0.5 + 0.5 * std::cos (k * t * juce::MathConstants<double>::pi * 0.5)));
    }), names[7]));

    // 9. Bit Crush
    out.push_back (buildFromFrames (makeFrames (F, [] (double x, double t)
    {
        const double steps = std::pow (2.0, 7.0 - t * 6.0);       // 128 -> 2 livelli
        const double hold  = std::round (1.0 + t * 63.0);            // sample&hold
        const double xs = std::floor (x * N / hold) * hold / N;
        const double s = std::sin (twoPi * xs);
        return (float) (std::round (s * steps) / steps);
    }), names[8]));

    // 10. Phase Distortion (stile CZ)
    out.push_back (buildFromFrames (makeFrames (F, [] (double x, double t)
    {
        const double d = 0.5 - 0.48 * t;
        const double xp = x < d ? x * 0.5 / d : 0.5 + (x - d) * 0.5 / (1.0 - d);
        return (float) -std::cos (twoPi * xp);
    }), names[9]));

    return out;
}

std::unique_ptr<WavetableData> loadFromFile (const juce::File& file, juce::String& error)
{
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (file));
    if (reader == nullptr) { error = "Formato non supportato"; return {}; }

    const int len = (int) std::min<juce::int64> (reader->lengthInSamples, (juce::int64) N * 256);
    if (len < 16) { error = "File troppo corto"; return {}; }

    juce::AudioBuffer<float> buf ((int) reader->numChannels, len);
    reader->read (&buf, 0, len, 0, true, true);

    std::vector<float> mono ((size_t) len, 0.0f);
    for (int ch = 0; ch < buf.getNumChannels(); ++ch)
        for (int i = 0; i < len; ++i)
            mono[(size_t) i] += buf.getSample (ch, i) / (float) buf.getNumChannels();

    std::vector<std::vector<float>> frames;
    if (len % N == 0 || len > 2 * N)
    {
        const int nf = juce::jmax (1, len / N);
        for (int f = 0; f < nf; ++f)
            frames.emplace_back (mono.begin() + f * N, mono.begin() + (f + 1) * N);
    }
    else
    {
        // ciclo singolo di lunghezza arbitraria: ricampiona a 2048
        std::vector<float> fr ((size_t) N);
        for (int i = 0; i < N; ++i)
        {
            const double p = (double) i * len / N;
            const int i0 = (int) p;
            const int i1 = (i0 + 1) % len;
            const float a = (float) (p - i0);
            fr[(size_t) i] = mono[(size_t) i0] + (mono[(size_t) i1] - mono[(size_t) i0]) * a;
        }
        frames.push_back (std::move (fr));
    }
    auto wt = buildFromFrames (frames, file.getFileNameWithoutExtension());
    const int rawLen = (int) std::min<juce::int64> (reader->lengthInSamples, (juce::int64) (reader->sampleRate * 30.0));
    juce::AudioBuffer<float> rb ((int) reader->numChannels, juce::jmax (1, rawLen));
    reader->read (&rb, 0, rawLen, 0, true, true);
    wt->raw.assign ((size_t) rawLen, 0.0f);
    float peak = 1.0e-6f;
    for (int ch = 0; ch < rb.getNumChannels(); ++ch)
        for (int i = 0; i < rawLen; ++i) wt->raw[(size_t) i] += rb.getSample (ch, i) / (float) rb.getNumChannels();
    for (auto v : wt->raw) peak = juce::jmax (peak, std::abs (v));
    for (auto& v : wt->raw) v /= peak;
    wt->isSample = ! (len % N == 0 && len >= N) && len > 2 * N;
    wt->rawSampleRate = reader->sampleRate;
    wt->overview.assign (WavetableData::overviewLen, 0.0f);
    const size_t chunk = juce::jmax ((size_t) 1, wt->raw.size() / WavetableData::overviewLen);
    for (size_t i = 0; i < wt->raw.size(); ++i)
    {
        auto& o = wt->overview[juce::jmin ((size_t) WavetableData::overviewLen - 1, i / chunk)];
        o = juce::jmax (o, std::abs (wt->raw[i]));
    }
    return wt;

}
}
