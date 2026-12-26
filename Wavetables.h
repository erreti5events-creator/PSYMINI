#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <vector>
#include <memory>

// Wavetable con mip-map band-limited (11 livelli: 1024, 512 ... 1 armoniche)
// + spettri dei frame (per l'oscillatore spettrale) + audio "raw" (per il granulare)
struct WavetableData
{
    static constexpr int numLevels   = 11;
    static constexpr int frameLength = 2048;
    static constexpr int numBins     = 1024;   // armoniche 0..1023
    static constexpr int displayLen  = 128;
    static constexpr int overviewLen = 256;

    int numFrames = 0;
    juce::String name;
    std::array<std::vector<float>, numLevels> levels;
    std::array<int, numLevels> sizes {};
    std::vector<float> displayFrames;          // numFrames * displayLen
    std::vector<float> spectra;                // numFrames * numBins * 2 (re, im)
    std::vector<float> raw;                    // audio continuo per il granulare
    std::vector<float> overview;               // overviewLen picchi del raw
    bool isSample = false;                     // true = file lungo (non ciclico)
    double rawSampleRate = 44100.0;

    void allocate (int frames);

    const float* frame (int level, int f) const noexcept
    {
        return levels[(size_t) level].data() + (size_t) f * (size_t) sizes[(size_t) level];
    }

    float read (double phase, float pos, double maxHarm) const noexcept
    {
        int level = 0;
        while (level < numLevels - 1 && (double) (1024 >> level) > maxHarm) ++level;

        const float fpos = juce::jlimit (0.0f, 1.0f, pos) * (float) (numFrames - 1);
        const int f0 = (int) fpos;
        const int f1 = juce::jmin (f0 + 1, numFrames - 1);
        const float ff = fpos - (float) f0;

        const int size = sizes[(size_t) level];
        const double idx = phase * size;
        const int i0 = ((int) idx) & (size - 1);
        const int i1 = (i0 + 1) & (size - 1);
        const float fr = (float) (idx - std::floor (idx));

        const float* a = frame (level, f0);
        const float* b = frame (level, f1);
        const float va = a[i0] + (a[i1] - a[i0]) * fr;
        const float vb = b[i0] + (b[i1] - b[i0]) * fr;
        return va + (vb - va) * ff;
    }
};

// FFT inverse pre-allocate per sintetizzare i mip-map da uno spettro
class FFTBank
{
public:
    FFTBank();
    // bins: numBins coppie (re, im) in ampiezza di armonica. Scrive il frame f di dst. Ritorna il fattore di normalizzazione usato.
    float synthesize (WavetableData& dst, int f, const float* bins, bool normalize);
    void analyze (const float* frame2048, float* binsOut);   // frame -> numBins (re, im)
private:
    juce::dsp::FFT fwd { 11 };
    std::array<std::unique_ptr<juce::dsp::FFT>, 12> inv;
    std::array<float, 12> invCorr {};
    float fwdCorr = 1.0f;
    std::vector<float> spec, tmp;
};

namespace Wavetables
{
    juce::StringArray factoryNames();
    std::vector<std::unique_ptr<WavetableData>> buildFactory();
    std::unique_ptr<WavetableData> buildFromFrames (const std::vector<std::vector<float>>& frames, const juce::String& name);
    std::unique_ptr<WavetableData> loadFromFile (const juce::File& file, juce::String& error);
}
