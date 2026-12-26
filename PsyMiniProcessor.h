#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <atomic>
#include <set>
#include "PsyMiniDSP.h"
#include "Wavetables.h"
#include "Spectral.h"
#include "Scales.h"
#include "FX.h"

struct ScopeBuffer
{
    static constexpr int size = 8192;
    static constexpr int peakSize = 512;
    static constexpr int peakChunk = 256;

    std::array<float, size> data {};
    std::atomic<int> writePos { 0 };
    std::array<float, peakSize> peaks {};
    std::atomic<int> peakPos { 0 };
    float peakAcc = 0.0f;
    int peakCount = 0;

    void push (const float* l, const float* r, int n) noexcept
    {
        int w = writePos.load (std::memory_order_relaxed);
        int pp = peakPos.load (std::memory_order_relaxed);
        for (int i = 0; i < n; ++i)
        {
            const float x = 0.5f * (l[i] + r[i]);
            data[(size_t) w] = x;
            w = (w + 1) & (size - 1);
            peakAcc = juce::jmax (peakAcc, std::abs (x));
            if (++peakCount >= peakChunk)
            {
                peaks[(size_t) pp] = peakAcc;
                pp = (pp + 1) & (peakSize - 1);
                peakAcc = 0.0f; peakCount = 0;
            }
        }
        writePos.store (w, std::memory_order_release);
        peakPos.store (pp, std::memory_order_release);
    }
    void copyLatest (float* dest, int n) const noexcept
    {
        const int w = writePos.load (std::memory_order_acquire);
        for (int i = 0; i < n; ++i) dest[i] = data[(size_t) ((w - n + i) & (size - 1))];
    }
    void copyPeaks (float* dest) const noexcept
    {
        const int p = peakPos.load (std::memory_order_acquire);
        for (int i = 0; i < peakSize; ++i) dest[i] = peaks[(size_t) ((p + i) & (peakSize - 1))];
    }
};

struct StepData
{
    std::atomic<int> degree { 0 }, gate { 1 }, accent { 0 }, tie { 0 };
    std::atomic<float> prob { 1.0f }, lane { 0.5f };
};

// Forma LFO disegnabile: punti (x 0..1, y 0..1) -> tabelle 256 (lineare e a gradini), doppio buffer
struct LfoShape
{
    std::vector<juce::Point<float>> points;   // solo thread GUI / stato
    std::array<std::array<float, 256>, 2> lin {}, stp {};
    std::atomic<int> active { 0 };
    std::atomic<int> version { 0 };

    void setPoints (std::vector<juce::Point<float>> pts)
    {
        std::sort (pts.begin(), pts.end(), [] (auto& a, auto& b) { return a.x < b.x; });
        if (pts.empty()) pts = { { 0.0f, 0.5f }, { 1.0f, 0.5f } };
        pts.front().x = 0.0f;
        if (pts.size() < 2 || pts.back().x < 1.0f) pts.push_back ({ 1.0f, pts.back().y });
        pts.back().x = 1.0f;
        points = pts;
        const int w = 1 - active.load();
        for (int i = 0; i < 256; ++i)
        {
            const float x = (float) i / 255.0f;
            size_t j = 0;
            while (j + 1 < points.size() - 1 && points[j + 1].x <= x) ++j;
            const auto& a = points[j];
            const auto& b = points[juce::jmin (j + 1, points.size() - 1)];
            const float t = b.x > a.x ? juce::jlimit (0.0f, 1.0f, (x - a.x) / (b.x - a.x)) : 0.0f;
            lin[(size_t) w][(size_t) i] = a.y + (b.y - a.y) * t;
            stp[(size_t) w][(size_t) i] = (x >= b.x && j + 1 == points.size() - 1) ? b.y : a.y;
        }
        active.store (w, std::memory_order_release);
        version++;
    }
    const float* table (bool step) const noexcept
    {
        const int a = active.load (std::memory_order_acquire);
        return step ? stp[(size_t) a].data() : lin[(size_t) a].data();
    }
};

namespace Mod
{
    enum Src { None = 0, Env1, Env2, Env3, Lfo1, Lfo2, Lfo3, Velocity, Note, ModWheel, Aftertouch, Random, SeqLane,
               Macro1, Macro2, Macro3, Macro4, NumSrc };
    inline juce::StringArray srcNames()
    {
        return { "-", "Env Amp", "Env Filter", "Env 3", "LFO 1", "LFO 2", "LFO 3", "Velocity", "Note", "Mod Wheel",
                 "Aftertouch", "Random", "Seq Lane", "Macro 1", "Macro 2", "Macro 3", "Macro 4" };
    }
    inline bool isGlobal (int s)
    {
        return (s >= Lfo1 && s <= Lfo3) || s == ModWheel || s == Aftertouch || s >= SeqLane;
    }
    constexpr int numSlots = 16;

    // destinazioni: indice -> parameter ID ("pitch" e speciale)
    inline const juce::StringArray& dstIds()
    {
        static const juce::StringArray ids = []
        {
            juce::StringArray a { "", "pitch" };
            for (int k = 1; k <= 3; ++k)
                for (auto suf : { "_level", "_semi", "_pos", "_warpamt", "_specamt", "_unidet", "_pan", "_gsize", "_gdens", "_gspray" })
                    a.add ("o" + juce::String (k) + suf);
            for (auto id : { "cutoff", "reso", "drive", "contour", "noise", "master", "fx_dist_drive", "fx_dly_mix", "fx_rev_mix",
                             "l1_rate", "l2_rate", "l3_rate" })
                a.add (id);
            return a;
        }();
        return ids;
    }
    inline juce::StringArray dstNames()
    {
        juce::StringArray n { "-", "Pitch" };
        const char* osc[] { "Level", "Semi", "Position", "Warp Amt", "Spectral Amt", "Unison Det", "Pan", "Grain Size", "Grain Density", "Grain Spray" };
        for (int k = 1; k <= 3; ++k) for (auto s : osc) n.add ("Osc" + juce::String (k) + " " + s);
        for (auto s : { "Cutoff", "Resonance", "Drive", "Filter Env Amt", "Noise", "Amp", "FX Dist Drive", "FX Delay Mix",
                        "FX Reverb Mix", "LFO 1 Rate", "LFO 2 Rate", "LFO 3 Rate" })
            n.add (s);
        return n;
    }
    inline int dstOf (const juce::String& paramId) { return dstIds().indexOf (paramId); }
    inline int numDst() { return dstIds().size(); }
}

class PsyMiniProcessor : public juce::AudioProcessor
{
public:
    PsyMiniProcessor();
    ~PsyMiniProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "PsyMini"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentPreset; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static juce::StringArray tableChoices();
    static juce::StringArray divisionNames();
    static juce::StringArray seqRateNames();

    bool loadUserWavetable (int slot, const juce::File& file, juce::String& error);
    const WavetableData* getTable (int osc) const noexcept;

    // modulazione (thread GUI)
    int addModulation (int src, int dst, float amount);
    void setModAmount (int slot, float amount);
    void removeModulation (int slot);
    struct ModInfo { int slot, src, dst; float amount; };
    std::vector<ModInfo> getModulations() const;

    // LFO disegnabili
    std::array<LfoShape, 3> lfoShapes;
    static std::vector<juce::Point<float>> shapePreset (int which);   // 0 sin 1 tri 2 saw 3 sqr 4 gate 5 rnd

    // sequencer
    void randomizePattern (bool keepRhythm);
    void mutatePattern (float amount);
    void clearPattern();
    void shiftPattern (int dir);

    // preset
    void loadPreset (int index);
    bool saveUserPreset (const juce::String& name);
    juce::StringArray getPresetNames() const;
    int getNumFactoryPresets() const;
    void refreshUserPresets();
    static juce::File userPresetFolder();
    juce::ValueTree captureState();
    void restoreState (const juce::ValueTree& tree);

    juce::AudioProcessorValueTreeState apvts;
    ScopeBuffer scope;
    std::array<SpectralEngine, psy::numOsc> spectral;
    std::atomic<float> displayFreq { 110.0f };
    std::atomic<float> srcDisplay[Mod::NumSrc] {};
    std::atomic<float> lfoPhase[3] {};
    std::atomic<float> grainView[psy::numOsc][psy::maxGrains] {};
    std::array<StepData, 16> steps;
    std::atomic<int> currentStep { -1 };
    std::atomic<int> presetChanged { 0 }, modChanged { 0 };
    int currentPreset = 0;

private:
    static constexpr int maxVoices = 8;

    void handleMidi (const juce::MidiMessage& m);
    void keyDown (int note, float vel);
    void keyUp (int note);
    void voiceOn (int note, float vel, bool legato = false);
    void voiceOff (int note);
    void releaseHeld (int note);
    void allNotesOff();
    void render (float* L, float* R, int start, int end);
    void renderOsc (psy::Voice& v, int k, float pitch, const float* modVals, float& outL, float& outR);
    void seqTick();
    void seqTrigger (int stepIdx);
    void seqStop();
    void readBlockParams();
    float modValue (int dst, const float* d) const noexcept;

    float p (const char* id) const noexcept { return params.at (id)->load (std::memory_order_relaxed); }
    float p (const juce::String& id) const noexcept { return params.at (id)->load (std::memory_order_relaxed); }
    std::map<juce::String, std::atomic<float>*> params;
    std::vector<juce::RangedAudioParameter*> dstParams;     // indice dst -> parametro

    std::vector<std::unique_ptr<WavetableData>> factory;
    std::vector<std::unique_ptr<WavetableData>> userTables;
    std::atomic<WavetableData*> userTable[psy::numOsc] { nullptr, nullptr, nullptr };
    juce::String userWavPath[psy::numOsc];
    juce::CriticalSection pathLock;
    juce::Array<juce::File> userPresetFiles;

    std::array<psy::Voice, maxVoices> voices;
    std::vector<int> noteStack;
    std::set<int> sustainedNotes;
    bool sustainDown = false;
    uint64_t ageCounter = 0;
    int lastMode = -1, lastSeqMode = -1;

    psy::Lfo lfos[3];
    double lfoInc[3] {};
    float modWheel = 0.0f, aftertouch = 0.0f, bendNorm = 0.0f, bendSemis = 0.0f;
    psy::Rng noiseRng { 22222u }, voiceRng { 4242u }, seqRng { 31337u }, grainRng { 5555u };

    juce::SmoothedValue<float> gainSmooth;
    double sr = 44100.0;
    FxChain fx;
    FxParams fxp;
    float lastD[64] {};

    // sequencer
    std::vector<int> heldKeys, physicalKeys, arpNotes;
    bool latchArmed = false;
    double stepPos = 0.0, stepInc = 0.0;
    int64_t lastStep = -1;
    int seqNote = -1, seqNoteStep = -1, arpIndex = 0, arpDirUp = 1;
    bool seqNoteTie = false;
    float seqLaneValue = 0.5f;
    bool hostPlaying = false, wasHostPlaying = false;
    double hostPpq = 0.0, bpm = 120.0;

    struct OscBlock
    {
        int type = 0, wave = 2, warp = 0, spec = 0, uni = 1, oct = 0;
        float fine = 0.0f, spread = 0.0f, gjit = 0.0f;
        const WavetableData* table = nullptr;
        const WavetableData* specTable = nullptr;
    };
    struct Block
    {
        int mode = 0, fltType = 0, lfoType[3] {}, lfoMode[3] {};
        bool lfoStep[3] {};
        const float* lfoTable[3] {};
        float vel = 0.0f, tune = 0.0f, glideCoef = 0.0f, kbd = 0.0f, macro[4] {};
        OscBlock osc[psy::numOsc];
        float base[64] {}, baseNorm[64] {};
        bool modded[64] {};
        int mmSrc[Mod::numSlots] {}, mmDst[Mod::numSlots] {};
        float mmAmt[Mod::numSlots] {};
        bool anyMod = false;
        int seqMode = 0, seqLen = 16, arpDir = 0, arpOct = 1, root = 0, scale = 0;
        float seqGate = 0.5f, swing = 0.0f, genMutate = 0.1f;
        bool latch = false, scaleLock = false;
    } blk;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PsyMiniProcessor)
};
