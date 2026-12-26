#include "PsyMiniProcessor.h"
#include "PsyMiniEditor.h"
#include "Presets.h"

namespace
{
    const juce::StringArray waveNames { "Triangle", "Shark", "Saw", "Square", "Wide Pulse", "Narrow Pulse" };
    const double divisionBeats[] { 16.0, 8.0, 4.0, 2.0, 1.0, 1.5, 2.0 / 3.0, 0.5, 0.75, 1.0 / 3.0, 0.25, 0.375, 1.0 / 6.0, 0.125 };
    const double seqRateBeats[] { 1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125, 0.75, 0.375 };

    juce::String timeText (float v, int)
    {
        return v < 1.0f ? juce::String (v * 1000.0f, v < 0.01f ? 1 : 0) + " ms" : juce::String (v, 2) + " s";
    }
    juce::String pctText (float v, int) { return juce::String (juce::roundToInt (v * 100.0f)) + "%"; }
    juce::String bipText (float v, int) { return (v > 0.0f ? "+" : "") + juce::String (juce::roundToInt (v * 100.0f)) + "%"; }

    inline float panL (float pan) { return std::cos ((pan + 1.0f) * 0.25f * psy::pi); }
    inline float panR (float pan) { return std::sin ((pan + 1.0f) * 0.25f * psy::pi); }

    struct HannTable
    {
        std::array<float, 1025> t {};
        HannTable() { for (int i = 0; i <= 1024; ++i) { const double s = std::sin (3.14159265358979 * i / 1024.0); t[(size_t) i] = (float) (s * s); } }
        float operator() (float x) const noexcept
        {
            const float p = juce::jlimit (0.0f, 1.0f, x) * 1024.0f;
            const int i = juce::jmin (1023, (int) p);
            return t[(size_t) i] + (t[(size_t) i + 1] - t[(size_t) i]) * (p - (float) i);
        }
    };
    const HannTable hann;
}

juce::StringArray PsyMiniProcessor::tableChoices()
{
    auto names = Wavetables::factoryNames();
    names.add ("User WAV");
    return names;
}
juce::StringArray PsyMiniProcessor::divisionNames()
{
    return { "4/1", "2/1", "1/1", "1/2", "1/4", "1/4D", "1/4T", "1/8", "1/8D", "1/8T", "1/16", "1/16D", "1/16T", "1/32" };
}
juce::StringArray PsyMiniProcessor::seqRateNames() { return { "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32", "1/8D", "1/16D" }; }

std::vector<juce::Point<float>> PsyMiniProcessor::shapePreset (int which)
{
    std::vector<juce::Point<float>> p;
    switch (which)
    {
        case 0: for (int i = 0; i <= 16; ++i) p.push_back ({ i / 16.0f, 0.5f + 0.5f * std::sin (6.2831853f * i / 16.0f) }); break;
        case 1: p = { { 0.0f, 0.0f }, { 0.5f, 1.0f }, { 1.0f, 0.0f } }; break;
        case 2: p = { { 0.0f, 1.0f }, { 1.0f, 0.0f } }; break;
        case 3: p = { { 0.0f, 1.0f }, { 0.499f, 1.0f }, { 0.5f, 0.0f }, { 1.0f, 0.0f } }; break;
        case 4: // trance gate 1/16 su un ciclo di 1 battuta (16 step)
        {
            const int pat[16] { 1, 0, 1, 1, 0, 1, 1, 0, 1, 0, 1, 1, 0, 1, 1, 1 };
            for (int i = 0; i < 16; ++i)
            {
                p.push_back ({ i / 16.0f, pat[i] ? 1.0f : 0.0f });
                p.push_back ({ i / 16.0f + 0.7f / 16.0f, pat[i] ? 1.0f : 0.0f });
                p.push_back ({ i / 16.0f + 0.75f / 16.0f, 0.0f });
            }
            p.push_back ({ 1.0f, 1.0f });
            break;
        }
        case 7: p = { { 0.0f, 0.0f }, { 1.0f, 1.0f } }; break;   // rampa in salita
        case 6: // gate invertito (1 = chiuso) per modulare l'ampiezza con quantita negativa
        {
            for (auto& pt : shapePreset (4)) p.push_back ({ pt.x, 1.0f - pt.y });
            break;
        }
        default:
        {
            psy::Rng r ((uint32_t) juce::Time::getMillisecondCounter() | 1u);
            for (int i = 0; i < 16; ++i) { const float y = r.uni(); p.push_back ({ i / 16.0f, y }); p.push_back ({ (i + 0.98f) / 16.0f, y }); }
            p.push_back ({ 1.0f, p.front().y });
            break;
        }
    }
    return p;
}

juce::AudioProcessorValueTreeState::ParameterLayout PsyMiniProcessor::createLayout()
{
    using APF = juce::AudioParameterFloat;
    using APC = juce::AudioParameterChoice;
    using APB = juce::AudioParameterBool;
    using Attr = juce::AudioParameterFloatAttributes;
    using NR = juce::NormalisableRange<float>;
    juce::AudioProcessorValueTreeState::ParameterLayout l;

    auto fl = [&] (const juce::String& id, const juce::String& name, NR r, float def, std::function<juce::String (float, int)> txt)
    {
        l.add (std::make_unique<APF> (juce::ParameterID { id, 1 }, name, r, def, Attr().withStringFromValueFunction (txt)));
    };
    auto time = [&] (const juce::String& id, const juce::String& name, float def) { fl (id, name, NR (0.001f, 10.0f, 0.0f, 0.3f), def, timeText); };
    auto pct  = [&] (const juce::String& id, const juce::String& name, float def) { fl (id, name, NR (0.0f, 1.0f), def, pctText); };
    auto bip  = [&] (const juce::String& id, const juce::String& name, float def) { fl (id, name, NR (-1.0f, 1.0f), def, bipText); };
    auto intp = [&] (const juce::String& id, const juce::String& name, float lo, float hi, float def, const juce::String& suffix)
    {
        fl (id, name, NR (lo, hi, 1.0f), def, [suffix] (float v, int) { return (suffix == " oct" && v > 0 ? "+" : "") + juce::String (juce::roundToInt (v)) + suffix; });
    };
    auto choice = [&] (const juce::String& id, const juce::String& name, const juce::StringArray& c, int def)
    {
        l.add (std::make_unique<APC> (juce::ParameterID { id, 1 }, name, c, def));
    };
    auto toggle = [&] (const juce::String& id, const juce::String& name, bool def)
    {
        l.add (std::make_unique<APB> (juce::ParameterID { id, 1 }, name, def));
    };

    // --- Globali
    fl ("tune", "Tune", NR (-100.0f, 100.0f), 0.0f, [] (float v, int) { return juce::String (juce::roundToInt (v)) + " ct"; });
    fl ("glide", "Glide", NR (0.0f, 2.0f, 0.0f, 0.4f), 0.0f, [] (float v, int) { return v <= 0.0005f ? juce::String ("Off") : timeText (v, 0); });
    intp ("bend", "Bend Range", 1, 12, 2, " st");
    choice ("mode", "Voice Mode", { "Mono", "Legato", "Poly" }, 0);
    pct ("vel", "Velocity", 0.3f);
    fl ("master", "Master", NR (-36.0f, 6.0f), -6.0f, [] (float v, int) { return juce::String (v, 1) + " dB"; });
    pct ("noise", "Noise", 0.0f);
    for (int m = 1; m <= 4; ++m) pct ("macro" + juce::String (m), "Macro " + juce::String (m), 0.0f);

    // --- 3 oscillatori universali
    const juce::StringArray warps { "None", "Sync", "Bend", "Squeeze", "Formant", "Mirror", "Quantize", "Asym" };
    for (int k = 1; k <= 3; ++k)
    {
        const juce::String pre = "o" + juce::String (k), n = "Osc" + juce::String (k) + " ";
        choice (pre + "_type", n + "Type", { "Analog", "Wavetable", "Spectral", "Granular" }, k == 1 ? 0 : (k == 2 ? 1 : 3));
        pct (pre + "_level", n + "Level", k == 1 ? 0.8f : 0.0f);
        intp (pre + "_oct", n + "Octave", -3, 3, 0, " oct");
        fl (pre + "_semi", n + "Semi", NR (-24.0f, 24.0f), 0.0f, [] (float v, int) { return (v > 0 ? "+" : "") + juce::String (v, 1) + " st"; });
        fl (pre + "_fine", n + "Fine", NR (-100.0f, 100.0f), 0.0f, [] (float v, int) { return juce::String (juce::roundToInt (v)) + " ct"; });
        bip (pre + "_pan", n + "Pan", 0.0f);
        choice (pre + "_wave", n + "Wave", waveNames, 2);
        choice (pre + "_src", n + "Source", tableChoices(), k == 1 ? 0 : (k == 2 ? 4 : 3));
        pct (pre + "_pos", n + "Position", 0.0f);
        choice (pre + "_warp", n + "Warp", warps, 0);
        pct (pre + "_warpamt", n + "Warp Amount", 0.0f);
        choice (pre + "_spec", n + "Spectral Mode", SpectralModes::names(), 0);
        pct (pre + "_specamt", n + "Spectral Amount", 0.0f);
        intp (pre + "_uni", n + "Unison", 1, 8, 1, " v");
        pct (pre + "_unidet", n + "Unison Detune", 0.25f);
        pct (pre + "_spread", n + "Spread", 0.7f);
        fl (pre + "_gsize", n + "Grain Size", NR (0.005f, 0.5f, 0.0f, 0.4f), 0.08f, timeText);
        fl (pre + "_gdens", n + "Grain Density", NR (1.0f, 150.0f, 0.0f, 0.4f), 30.0f, [] (float v, int) { return juce::String (v, 1) + " /s"; });
        pct (pre + "_gspray", n + "Grain Spray", 0.1f);
        pct (pre + "_gjit", n + "Grain Pitch Jitter", 0.0f);
    }

    // --- Filtro + inviluppi
    choice ("flt_type", "Filter Type", { "Ladder 24", "Ladder 12", "SVF LP", "SVF BP", "SVF HP", "Notch", "Comb" }, 0);
    fl ("cutoff", "Cutoff", NR (20.0f, 20000.0f, 0.0f, 0.23f), 1800.0f, [] (float v, int)
        { return v >= 1000.0f ? juce::String (v / 1000.0f, 2) + " kHz" : juce::String (juce::roundToInt (v)) + " Hz"; });
    pct ("reso", "Resonance", 0.25f);
    bip ("contour", "Filter Env Amount", 0.45f);
    pct ("kbd", "Keyboard Track", 0.33f);
    pct ("drive", "Drive", 0.2f);
    const float envDef[3][4] { { 0.003f, 0.3f, 0.85f, 0.15f }, { 0.005f, 0.35f, 0.2f, 0.3f }, { 0.001f, 0.25f, 0.0f, 0.2f } };
    const char* envName[3] { "Amp", "Filter", "Env3" };
    for (int e = 0; e < 3; ++e)
    {
        const juce::String pre = "e" + juce::String (e + 1), n = juce::String (envName[e]) + " ";
        time (pre + "a", n + "Attack", envDef[e][0]); time (pre + "d", n + "Decay", envDef[e][1]);
        pct (pre + "s", n + "Sustain", envDef[e][2]);  time (pre + "r", n + "Release", envDef[e][3]);
    }

    // --- LFO
    for (int k = 1; k <= 3; ++k)
    {
        const juce::String pre = "l" + juce::String (k), n = "LFO " + juce::String (k) + " ";
        choice (pre + "_type", n + "Type", { "Drawn", "S&H", "Smooth Rnd" }, 0);
        fl (pre + "_rate", n + "Rate", NR (0.02f, 40.0f, 0.0f, 0.3f), 2.0f, [] (float v, int) { return juce::String (v, 2) + " Hz"; });
        toggle (pre + "_sync", n + "Sync", true);
        choice (pre + "_div", n + "Division", divisionNames(), k == 1 ? 4 : (k == 2 ? 2 : 13));
        choice (pre + "_mode", n + "Mode", { "Free", "Retrig", "One Shot" }, 0);
        toggle (pre + "_step", n + "Step", false);
    }

    // --- Matrice di modulazione (anche alimentata dal drag & drop)
    for (int s = 1; s <= Mod::numSlots; ++s)
    {
        const juce::String pre = "mm" + juce::String (s);
        choice (pre + "_src", "Mod " + juce::String (s) + " Source", Mod::srcNames(), 0);
        choice (pre + "_dst", "Mod " + juce::String (s) + " Dest", Mod::dstNames(), 0);
        bip (pre + "_amt", "Mod " + juce::String (s) + " Amount", 0.0f);
    }

    // --- Sequencer / Arp / Scale
    choice ("seq_mode", "Seq Mode", { "Off", "Arpeggiator", "Step Seq", "Generative" }, 0);
    choice ("seq_rate", "Seq Rate", seqRateNames(), 3);
    intp ("seq_len", "Seq Length", 1, 16, 16, "");
    fl ("seq_gate", "Seq Gate", NR (0.05f, 1.0f), 0.5f, pctText);
    fl ("seq_swing", "Swing", NR (0.0f, 0.7f), 0.0f, pctText);
    choice ("arp_dir", "Arp Direction", { "Up", "Down", "Up/Down", "Random", "As Played" }, 0);
    intp ("arp_oct", "Arp Octaves", 1, 4, 1, "");
    toggle ("seq_latch", "Latch", false);
    choice ("scale_root", "Scale Root", Scales::rootNames(), 4);
    choice ("scale_type", "Scale", Scales::names(), 4);
    toggle ("scale_lock", "Scale Lock", false);
    pct ("gen_density", "Gen Density", 0.75f);
    intp ("gen_range", "Gen Range", 1, 14, 7, "");
    pct ("gen_mutate", "Gen Mutation", 0.15f);

    // --- FX
    toggle ("fx_dist_on", "Dist On", false);
    choice ("fx_dist_type", "Dist Type", { "Soft", "Hard", "Fold", "Tube", "Crush" }, 0);
    pct ("fx_dist_drive", "Dist Drive", 0.3f); pct ("fx_dist_mix", "Dist Mix", 1.0f);
    toggle ("fx_cho_on", "Chorus On", false);
    fl ("fx_cho_rate", "Chorus Rate", NR (0.05f, 5.0f, 0.0f, 0.5f), 0.6f, [] (float v, int) { return juce::String (v, 2) + " Hz"; });
    pct ("fx_cho_depth", "Chorus Depth", 0.4f); pct ("fx_cho_mix", "Chorus Mix", 0.4f);
    toggle ("fx_pha_on", "Phaser On", false);
    fl ("fx_pha_rate", "Phaser Rate", NR (0.02f, 5.0f, 0.0f, 0.5f), 0.3f, [] (float v, int) { return juce::String (v, 2) + " Hz"; });
    pct ("fx_pha_depth", "Phaser Depth", 0.6f); bip ("fx_pha_fb", "Phaser Feedback", 0.4f); pct ("fx_pha_mix", "Phaser Mix", 0.5f);
    toggle ("fx_dly_on", "Delay On", false);
    choice ("fx_dly_div", "Delay Time", divisionNames(), 8);
    pct ("fx_dly_fb", "Delay Feedback", 0.35f); pct ("fx_dly_mix", "Delay Mix", 0.25f); pct ("fx_dly_tone", "Delay Tone", 0.6f);
    toggle ("fx_dly_ping", "Ping Pong", true);
    toggle ("fx_rev_on", "Reverb On", false);
    pct ("fx_rev_size", "Reverb Size", 0.6f); pct ("fx_rev_damp", "Reverb Damping", 0.4f);
    pct ("fx_rev_width", "Reverb Width", 1.0f); pct ("fx_rev_mix", "Reverb Mix", 0.2f);

    return l;
}

//==============================================================================
PsyMiniProcessor::PsyMiniProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PsyMini", createLayout())
{
    for (auto* prm : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm))
            params[rp->getParameterID()] = apvts.getRawParameterValue (rp->getParameterID());

    for (auto& id : Mod::dstIds())
        dstParams.push_back (id.isEmpty() || id == "pitch" ? nullptr : apvts.getParameter (id));

    factory = Wavetables::buildFactory();
    for (int i = 0; i < 16; ++i) { steps[(size_t) i].gate = 1; steps[(size_t) i].degree = 0; }
    for (int k = 0; k < 3; ++k) lfoShapes[(size_t) k].setPoints (shapePreset (k == 0 ? 0 : (k == 1 ? 1 : 2)));
    for (auto& og : grainView) for (auto& g : og) g = -1.0f;
    refreshUserPresets();
}

bool PsyMiniProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void PsyMiniProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    gainSmooth.reset (sr, 0.02);
    gainSmooth.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (p ("master")));
    fx.prepare (sr, samplesPerBlock);
    allNotesOff();
    for (auto& v : voices) v.hardReset();
}

const WavetableData* PsyMiniProcessor::getTable (int osc) const noexcept
{
    const int idx = (int) params.at ("o" + juce::String (osc + 1) + "_src")->load();
    if (idx >= 0 && idx < (int) factory.size()) return factory[(size_t) idx].get();
    if (auto* u = userTable[osc].load (std::memory_order_acquire)) return u;
    return factory.empty() ? nullptr : factory[0].get();
}

bool PsyMiniProcessor::loadUserWavetable (int slot, const juce::File& file, juce::String& error)
{
    auto wt = Wavetables::loadFromFile (file, error);
    if (wt == nullptr) return false;
    const juce::ScopedLock sl (pathLock);
    userTable[slot].store (wt.get(), std::memory_order_release);
    userTables.push_back (std::move (wt));
    userWavPath[slot] = file.getFullPathName();
    return true;
}

//==============================================================================
// Modulazione
int PsyMiniProcessor::addModulation (int src, int dst, float amount)
{
    if (src <= 0 || dst <= 0) return -1;
    int slot = -1;
    for (int s = 0; s < Mod::numSlots && slot < 0; ++s)
        if ((int) p ("mm" + juce::String (s + 1) + "_src") == src && (int) p ("mm" + juce::String (s + 1) + "_dst") == dst) slot = s;
    for (int s = 0; s < Mod::numSlots && slot < 0; ++s)
        if ((int) p ("mm" + juce::String (s + 1) + "_src") == 0 || (int) p ("mm" + juce::String (s + 1) + "_dst") == 0) slot = s;
    if (slot < 0) return -1;
    const juce::String pre = "mm" + juce::String (slot + 1);
    auto set = [&] (const juce::String& id, float v) { if (auto* rp = apvts.getParameter (id)) rp->setValueNotifyingHost (rp->convertTo0to1 (v)); };
    set (pre + "_src", (float) src);
    set (pre + "_dst", (float) dst);
    set (pre + "_amt", amount);
    modChanged++;
    return slot;
}

void PsyMiniProcessor::setModAmount (int slot, float amount)
{
    if (auto* rp = apvts.getParameter ("mm" + juce::String (slot + 1) + "_amt")) rp->setValueNotifyingHost (rp->convertTo0to1 (amount));
    modChanged++;
}

void PsyMiniProcessor::removeModulation (int slot)
{
    const juce::String pre = "mm" + juce::String (slot + 1);
    for (auto suf : { "_src", "_dst", "_amt" })
        if (auto* rp = apvts.getParameter (pre + suf)) rp->setValueNotifyingHost (rp->convertTo0to1 (0.0f));
    modChanged++;
}

std::vector<PsyMiniProcessor::ModInfo> PsyMiniProcessor::getModulations() const
{
    std::vector<ModInfo> out;
    for (int s = 0; s < Mod::numSlots; ++s)
    {
        const juce::String pre = "mm" + juce::String (s + 1);
        const int src = (int) p (pre + "_src"), dst = (int) p (pre + "_dst");
        if (src > 0 && dst > 0) out.push_back ({ s, src, dst, p (pre + "_amt") });
    }
    return out;
}

float PsyMiniProcessor::modValue (int dst, const float* d) const noexcept
{
    if (! blk.modded[dst] || d[dst] == 0.0f) return blk.base[dst];
    return dstParams[(size_t) dst]->convertFrom0to1 (juce::jlimit (0.0f, 1.0f, blk.baseNorm[dst] + d[dst]));
}

//==============================================================================
void PsyMiniProcessor::allNotesOff()
{
    noteStack.clear();
    sustainedNotes.clear();
    heldKeys.clear();
    physicalKeys.clear();
    latchArmed = false;
    seqNote = -1; seqNoteTie = false;
    currentStep = -1;
    for (auto& v : voices) { v.gate = false; for (auto& e : v.env) e.noteOff(); }
}

void PsyMiniProcessor::voiceOn (int note, float vel, bool legato)
{
    note = juce::jlimit (0, 127, note);
    sustainedNotes.erase (note);
    const bool snap = blk.glideCoef <= 0.0f && ! legato;

    for (int k = 0; k < 3; ++k)
        if (blk.lfoMode[k] > 0 && ! legato) lfos[k].retrigger();

    auto start = [&] (psy::Voice& v, bool retrig)
    {
        if (snap || v.note < 0) v.pitch = (float) note;
        v.target = (float) note;
        v.slide = legato;
        v.note = note; v.velocity = vel; v.gate = true; v.active = true; v.age = ++ageCounter;
        if (retrig)
        {
            v.random = voiceRng.bip();
            const bool silent = v.env[0].value < 0.001f;
            for (auto& e : v.env) e.noteOn();
            if (silent)
                for (int k = 0; k < psy::numOsc; ++k)
                {
                    for (int u = 0; u < psy::maxUnison; ++u) v.phase[k][u] = voiceRng.uni();
                    v.grainTimer[k] = 0.0;
                }
        }
    };

    if (blk.mode == 2) // Poly
    {
        psy::Voice* v = nullptr;
        for (auto& c : voices) if (c.active && c.note == note) { v = &c; break; }
        if (v == nullptr) for (auto& c : voices) if (! c.active) { v = &c; break; }
        if (v == nullptr) { v = &voices[0]; for (auto& c : voices) if (c.age < v->age) v = &c; }
        start (*v, true);
    }
    else
    {
        noteStack.erase (std::remove (noteStack.begin(), noteStack.end(), note), noteStack.end());
        noteStack.push_back (note);
        auto& v = voices[0];
        const bool wasGated = v.gate;
        start (v, ! (legato && wasGated) && (blk.mode == 0 || ! wasGated));
    }
}

void PsyMiniProcessor::voiceOff (int note)
{
    if (blk.mode == 2)
    {
        for (auto& v : voices)
            if (v.gate && v.note == note) { v.gate = false; for (auto& e : v.env) e.noteOff(); }
        return;
    }
    noteStack.erase (std::remove (noteStack.begin(), noteStack.end(), note), noteStack.end());
    auto& v = voices[0];
    if (v.note != note) return;
    if (! noteStack.empty())
    {
        v.note = noteStack.back();
        v.target = (float) v.note;
        if (blk.glideCoef <= 0.0f) v.pitch = v.target;
    }
    else { v.gate = false; for (auto& e : v.env) e.noteOff(); }
}

void PsyMiniProcessor::keyDown (int note, float vel)
{
    if (blk.scaleLock) note = Scales::snap (note, blk.root, blk.scale);

    if (blk.seqMode == 0) { voiceOn (note, vel); return; }

    const bool wasEmpty = heldKeys.empty();
    if (blk.latch && latchArmed) { heldKeys.clear(); latchArmed = false; }
    heldKeys.erase (std::remove (heldKeys.begin(), heldKeys.end(), note), heldKeys.end());
    heldKeys.push_back (note);
    physicalKeys.push_back (note);
    if (wasEmpty && ! hostPlaying) { stepPos = 0.0; lastStep = -1; arpIndex = 0; arpDirUp = 1; }
}

void PsyMiniProcessor::keyUp (int note)
{
    if (blk.scaleLock) note = Scales::snap (note, blk.root, blk.scale);

    if (blk.seqMode == 0)
    {
        if (sustainDown) { sustainedNotes.insert (note); return; }
        voiceOff (note);
        return;
    }
    physicalKeys.erase (std::remove (physicalKeys.begin(), physicalKeys.end(), note), physicalKeys.end());
    const bool anyPhysical = ! physicalKeys.empty();
    if (blk.latch) { if (! anyPhysical) latchArmed = true; return; }
    releaseHeld (note);
}

void PsyMiniProcessor::releaseHeld (int note)
{
    heldKeys.erase (std::remove (heldKeys.begin(), heldKeys.end(), note), heldKeys.end());
    if (heldKeys.empty()) seqStop();
}

void PsyMiniProcessor::seqStop()
{
    if (seqNote >= 0) voiceOff (seqNote);
    seqNote = -1; seqNoteTie = false;
    currentStep = -1;
}

void PsyMiniProcessor::handleMidi (const juce::MidiMessage& m)
{
    if (m.isNoteOn())             keyDown (m.getNoteNumber(), m.getFloatVelocity());
    else if (m.isNoteOff())       keyUp (m.getNoteNumber());
    else if (m.isPitchWheel())    bendNorm = (float) (m.getPitchWheelValue() - 8192) / 8192.0f;
    else if (m.isChannelPressure()) aftertouch = (float) m.getChannelPressureValue() / 127.0f;
    else if (m.isAftertouch())    aftertouch = (float) m.getAfterTouchValue() / 127.0f;
    else if (m.isController())
    {
        const int cc = m.getControllerNumber();
        if (cc == 1) modWheel = (float) m.getControllerValue() / 127.0f;
        else if (cc == 64)
        {
            const bool down = m.getControllerValue() >= 64;
            if (sustainDown && ! down)
            {
                sustainDown = false;
                auto held = sustainedNotes;
                sustainedNotes.clear();
                for (int n : held) voiceOff (n);
            }
            sustainDown = down;
        }
        else if (cc == 120 || cc == 123) allNotesOff();
    }
    else if (m.isAllNotesOff() || m.isAllSoundOff()) allNotesOff();
}

//==============================================================================
// Sequencer
void PsyMiniProcessor::seqTrigger (int idx)
{
    auto& st = steps[(size_t) idx];
    const int prevNote = seqNote;
    const bool prevTie = seqNoteTie;
    const bool play = st.gate.load() != 0 && seqRng.uni() <= st.prob.load();

    seqLaneValue = st.lane.load();
    if (! play)
    {
        if (prevNote >= 0) voiceOff (prevNote);
        seqNote = -1; seqNoteTie = false;
        return;
    }

    const int deg = st.degree.load();
    int note = 60;
    if (blk.seqMode == 1) // Arpeggiatore
    {
        std::vector<int> base = heldKeys;
        if (blk.arpDir != 4) std::sort (base.begin(), base.end());
        arpNotes.clear();
        for (int o = 0; o < blk.arpOct; ++o)
            for (int n : base) arpNotes.push_back (n + 12 * o);
        const int count = (int) arpNotes.size();
        if (count == 0) return;
        int pick = 0;
        switch (blk.arpDir)
        {
            case 0: case 4: pick = arpIndex % count; arpIndex = (arpIndex + 1) % count; break;
            case 1: pick = count - 1 - (arpIndex % count); arpIndex = (arpIndex + 1) % count; break;
            case 2:
            {
                if (count == 1) { pick = 0; break; }
                arpIndex = juce::jlimit (0, count - 1, arpIndex);
                pick = arpIndex;
                if (arpIndex + arpDirUp >= count || arpIndex + arpDirUp < 0) arpDirUp = -arpDirUp;
                arpIndex += arpDirUp;
                break;
            }
            default: pick = (int) (seqRng.uni() * count) % count; break;
        }
        note = arpNotes[(size_t) pick];
        if (deg != 0) note = Scales::noteOfDegree (Scales::degreeOf (note, blk.root, blk.scale) + deg, blk.root, blk.scale);
    }
    else
    {
        const int baseNote = heldKeys.empty() ? 48 : heldKeys.back();
        note = Scales::noteOfDegree (Scales::degreeOf (baseNote, blk.root, blk.scale) + deg, blk.root, blk.scale);
    }

    const float vel = st.accent.load() != 0 ? 1.0f : 0.7f;
    if (prevTie && prevNote >= 0)
    {
        voiceOn (note, vel, true);
        if (prevNote != note) voiceOff (prevNote);
    }
    else
    {
        if (prevNote >= 0) voiceOff (prevNote);
        voiceOn (note, vel);
    }
    seqNote = note;
    seqNoteStep = (int) lastStep;
    seqNoteTie = st.tie.load() != 0;
}

void PsyMiniProcessor::seqTick()
{
    if (heldKeys.empty()) { stepPos += stepInc; return; }

    const int64_t absStep = (int64_t) std::floor (stepPos);
    const double frac = stepPos - (double) absStep;
    const int len = juce::jmax (1, blk.seqLen);
    const int idx = (int) (((absStep % len) + len) % len);
    const double onOff = (absStep & 1) ? blk.swing * 0.5 : 0.0;

    if (absStep != lastStep && frac >= onOff)
    {
        lastStep = absStep;
        if (idx == 0 && blk.seqMode == 3 && absStep > 0 && blk.genMutate > 0.0f)
            mutatePattern (blk.genMutate);
        seqTrigger (idx);
        currentStep = idx;
    }

    if (seqNote >= 0 && ! seqNoteTie && seqNoteStep == (int) absStep
        && frac >= onOff + (double) blk.seqGate * (1.0 - onOff) * 0.999)
    {
        voiceOff (seqNote);
        seqNote = -1;
    }
    stepPos += stepInc;
}

void PsyMiniProcessor::mutatePattern (float amount)
{
    const int range = (int) p ("gen_range");
    const float density = p ("gen_density");
    for (auto& st : steps)
    {
        if (seqRng.uni() > amount) continue;
        const float r = seqRng.uni();
        int deg = 0;
        if (r > 0.4f) deg = (int) std::round (seqRng.bip() * range * 0.5f + range * 0.25f);
        st.degree = juce::jlimit (-14, 14, deg);
        st.gate = seqRng.uni() < density ? 1 : 0;
        st.accent = seqRng.uni() < 0.25f ? 1 : 0;
        st.tie = seqRng.uni() < 0.12f ? 1 : 0;
        st.lane = seqRng.uni();
    }
}

void PsyMiniProcessor::randomizePattern (bool keepRhythm)
{
    const int range = (int) p ("gen_range");
    const float density = p ("gen_density");
    psy::Rng r ((uint32_t) juce::Time::getMillisecondCounter() * 2654435761u + 1u);
    for (auto& st : steps)
    {
        const float x = r.uni();
        st.degree = x < 0.35f ? 0 : juce::jlimit (-14, 14, (int) std::round (r.bip() * range * 0.5f + range * 0.25f));
        if (! keepRhythm)
        {
            st.gate = r.uni() < density ? 1 : 0;
            st.accent = r.uni() < 0.25f ? 1 : 0;
            st.tie = r.uni() < 0.12f ? 1 : 0;
        }
        st.lane = r.uni();
    }
}

void PsyMiniProcessor::clearPattern()
{
    for (auto& st : steps) { st.degree = 0; st.gate = 1; st.accent = 0; st.tie = 0; st.prob = 1.0f; st.lane = 0.5f; }
}

void PsyMiniProcessor::shiftPattern (int dir)
{
    struct S { int d, g, a, t; float p, l; };
    std::array<S, 16> tmp;
    for (int i = 0; i < 16; ++i)
    {
        auto& st = steps[(size_t) i];
        tmp[(size_t) i] = { st.degree.load(), st.gate.load(), st.accent.load(), st.tie.load(), st.prob.load(), st.lane.load() };
    }
    for (int i = 0; i < 16; ++i)
    {
        const auto& s = tmp[(size_t) (((i - dir) % 16 + 16) % 16)];
        auto& st = steps[(size_t) i];
        st.degree = s.d; st.gate = s.g; st.accent = s.a; st.tie = s.t; st.prob = s.p; st.lane = s.l;
    }
}

//==============================================================================
void PsyMiniProcessor::readBlockParams()
{
    blk.mode = (int) p ("mode");
    blk.fltType = (int) p ("flt_type");
    blk.kbd = p ("kbd");
    blk.vel = p ("vel");
    blk.tune = p ("tune") / 100.0f;
    const float glide = p ("glide");
    blk.glideCoef = glide <= 0.0005f ? 0.0f : (float) std::exp (-1.0 / (glide * 0.25 * sr));
    bendSemis = bendNorm * p ("bend");
    for (int m = 0; m < 4; ++m) blk.macro[m] = p ("macro" + juce::String (m + 1));

    const int nd = Mod::numDst();
    for (int d = 0; d < nd; ++d)
    {
        blk.modded[d] = false;
        if (auto* rp = dstParams[(size_t) d])
        {
            blk.base[d] = params.at (Mod::dstIds()[d])->load();
            blk.baseNorm[d] = rp->convertTo0to1 (blk.base[d]);
        }
        else { blk.base[d] = 0.0f; blk.baseNorm[d] = 0.0f; }
    }
    blk.anyMod = false;
    for (int s = 0; s < Mod::numSlots; ++s)
    {
        const juce::String pre = "mm" + juce::String (s + 1);
        blk.mmSrc[s] = (int) p (pre + "_src");
        blk.mmDst[s] = juce::jlimit (0, nd - 1, (int) p (pre + "_dst"));
        blk.mmAmt[s] = p (pre + "_amt");
        if (blk.mmSrc[s] != 0 && blk.mmDst[s] != 0 && blk.mmAmt[s] != 0.0f) { blk.anyMod = true; blk.modded[blk.mmDst[s]] = true; }
        else blk.mmSrc[s] = 0;
    }

    // sorgenti globali (valori correnti) -> modulazioni a livello di blocco
    float gsrc[Mod::NumSrc] {};
    for (int k = 0; k < 3; ++k) gsrc[Mod::Lfo1 + k] = lfos[k].value;
    gsrc[Mod::ModWheel] = modWheel; gsrc[Mod::Aftertouch] = aftertouch; gsrc[Mod::SeqLane] = seqLaneValue;
    for (int m = 0; m < 4; ++m) gsrc[Mod::Macro1 + m] = blk.macro[m];
    float dg[64] {};
    for (int s = 0; s < Mod::numSlots; ++s)
        if (blk.mmSrc[s] != 0 && Mod::isGlobal (blk.mmSrc[s])) dg[blk.mmDst[s]] += blk.mmAmt[s] * gsrc[blk.mmSrc[s]];

    for (int k = 0; k < psy::numOsc; ++k)
    {
        const juce::String pre = "o" + juce::String (k + 1);
        auto& o = blk.osc[k];
        o.type = (int) p (pre + "_type");
        o.wave = (int) p (pre + "_wave");
        o.warp = (int) p (pre + "_warp");
        o.spec = (int) p (pre + "_spec");
        o.uni = juce::jlimit (1, psy::maxUnison, (int) p (pre + "_uni"));
        o.oct = (int) p (pre + "_oct");
        o.fine = p (pre + "_fine");
        o.spread = p (pre + "_spread");
        o.gjit = p (pre + "_gjit");
        o.table = getTable (k);
        if (o.type == 2)
        {
            const float pos = modValue (Mod::dstOf (pre + "_pos"), dg);
            spectral[(size_t) k].update (o.table, pos, o.spec, 512);
            o.specTable = spectral[(size_t) k].table();
        }
    }

    blk.seqMode = (int) p ("seq_mode");
    blk.seqLen = (int) p ("seq_len");
    blk.seqGate = p ("seq_gate");
    blk.swing = p ("seq_swing");
    blk.arpDir = (int) p ("arp_dir");
    blk.arpOct = (int) p ("arp_oct");
    blk.latch = p ("seq_latch") > 0.5f;
    blk.root = (int) p ("scale_root");
    blk.scale = (int) p ("scale_type");
    blk.scaleLock = p ("scale_lock") > 0.5f;
    blk.genMutate = p ("gen_mutate");

    for (auto& v : voices)
        for (int e = 0; e < 3; ++e)
        {
            const juce::String pre = "e" + juce::String (e + 1);
            v.env[e].set (p (pre + "a"), p (pre + "d"), p (pre + "s"), p (pre + "r"), sr);
        }
    gainSmooth.setTargetValue (juce::Decibels::decibelsToGain (p ("master"), -36.0f));

    for (int k = 0; k < 3; ++k)
    {
        const juce::String pre = "l" + juce::String (k + 1);
        blk.lfoType[k] = (int) p (pre + "_type");
        blk.lfoMode[k] = (int) p (pre + "_mode");
        blk.lfoStep[k] = p (pre + "_step") > 0.5f;
        blk.lfoTable[k] = lfoShapes[(size_t) k].table (blk.lfoStep[k]);
        double hz = modValue (Mod::dstOf (pre + "_rate"), dg);
        if (p (pre + "_sync") > 0.5f)
        {
            hz = bpm / 60.0 / divisionBeats[juce::jlimit (0, 13, (int) p (pre + "_div"))];
            const int rd = Mod::dstOf (pre + "_rate");
            if (blk.modded[rd]) hz *= std::exp2 (dg[rd] * 3.0f);
        }
        lfoInc[k] = hz / sr;
    }

    fxp.distOn = p ("fx_dist_on") > 0.5f; fxp.distType = (int) p ("fx_dist_type");
    fxp.distDrive = modValue (Mod::dstOf ("fx_dist_drive"), dg); fxp.distMix = p ("fx_dist_mix");
    fxp.choOn = p ("fx_cho_on") > 0.5f; fxp.choRate = p ("fx_cho_rate"); fxp.choDepth = p ("fx_cho_depth"); fxp.choMix = p ("fx_cho_mix");
    fxp.phaOn = p ("fx_pha_on") > 0.5f; fxp.phaRate = p ("fx_pha_rate"); fxp.phaDepth = p ("fx_pha_depth");
    fxp.phaFb = p ("fx_pha_fb"); fxp.phaMix = p ("fx_pha_mix");
    fxp.dlyOn = p ("fx_dly_on") > 0.5f;
    fxp.dlySeconds = 60.0 / bpm * divisionBeats[juce::jlimit (0, 13, (int) p ("fx_dly_div"))];
    fxp.dlyFb = p ("fx_dly_fb"); fxp.dlyMix = modValue (Mod::dstOf ("fx_dly_mix"), dg);
    fxp.dlyTone = p ("fx_dly_tone"); fxp.dlyPing = p ("fx_dly_ping") > 0.5f;
    fxp.revOn = p ("fx_rev_on") > 0.5f; fxp.revSize = p ("fx_rev_size"); fxp.revDamp = p ("fx_rev_damp");
    fxp.revWidth = p ("fx_rev_width"); fxp.revMix = modValue (Mod::dstOf ("fx_rev_mix"), dg);
}

void PsyMiniProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    buffer.clear();

    hostPlaying = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = juce::jlimit (20.0, 400.0, *b);
            hostPlaying = pos->getIsPlaying();
            if (auto q = pos->getPpqPosition()) hostPpq = *q;
        }

    readBlockParams();

    if (blk.mode != lastMode)
    {
        if (lastMode >= 0) { allNotesOff(); for (auto& v : voices) v.hardReset(); }
        lastMode = blk.mode;
    }
    if (blk.seqMode != lastSeqMode)
    {
        if (lastSeqMode >= 0) allNotesOff();
        lastSeqMode = blk.seqMode;
    }

    const double beatsPerStep = seqRateBeats[juce::jlimit (0, 7, (int) p ("seq_rate"))];
    stepInc = bpm / 60.0 / beatsPerStep / sr;
    if (hostPlaying)
    {
        stepPos = hostPpq / beatsPerStep;
        if (! wasHostPlaying) lastStep = (int64_t) std::floor (stepPos) - 1;
        for (int k = 0; k < 3; ++k)
            if (blk.lfoMode[k] == 0 && p ("l" + juce::String (k + 1) + "_sync") > 0.5f
                && ! blk.modded[Mod::dstOf ("l" + juce::String (k + 1) + "_rate")])
            {
                const double beats = divisionBeats[juce::jlimit (0, 13, (int) p ("l" + juce::String (k + 1) + "_div"))];
                const double ph = hostPpq / beats;
                lfos[k].phase = ph - std::floor (ph);
            }
    }
    wasHostPlaying = hostPlaying;

    float* L = buffer.getWritePointer (0);
    float* R = buffer.getWritePointer (1);
    int pos = 0;
    for (const auto meta : midi)
    {
        const int ev = juce::jlimit (0, n, meta.samplePosition);
        if (ev > pos) { render (L, R, pos, ev); pos = ev; }
        handleMidi (meta.getMessage());
    }
    if (pos < n) render (L, R, pos, n);

    fx.process (buffer, n, fxp);
    for (int i = 0; i < n; ++i)
    {
        L[i] = psy::fastTanh (L[i] * 0.9f) / 0.9f * 0.98f;
        R[i] = psy::fastTanh (R[i] * 0.9f) / 0.9f * 0.98f;
    }
    scope.push (L, R, n);

    // display
    const psy::Voice* shown = nullptr;
    for (auto& v : voices)
        if (v.active && (shown == nullptr || v.age > shown->age)) shown = &v;
    if (shown != nullptr)
    {
        int ko = 0;
        for (int k = 0; k < psy::numOsc; ++k) if (blk.base[Mod::dstOf ("o" + juce::String (k + 1) + "_level")] > 0.01f) { ko = k; break; }
        const auto& o = blk.osc[ko];
        displayFreq.store (440.0f * std::exp2 ((shown->pitch + o.oct * 12 + blk.base[Mod::dstOf ("o" + juce::String (ko + 1) + "_semi")] - 69.0f) / 12.0f));
        srcDisplay[Mod::Env1] = shown->env[0].value; srcDisplay[Mod::Env2] = shown->env[1].value; srcDisplay[Mod::Env3] = shown->env[2].value;
        srcDisplay[Mod::Velocity] = shown->velocity; srcDisplay[Mod::Note] = juce::jlimit (0.0f, 1.0f, (shown->pitch - 24.0f) / 72.0f);
        srcDisplay[Mod::Random] = 0.5f + 0.5f * shown->random;
        for (int k = 0; k < psy::numOsc; ++k)
            for (int g = 0; g < psy::maxGrains; ++g)
            {
                const auto& gr = shown->grains[k][g];
                float v = -1.0f;
                if (gr.on && blk.osc[k].table != nullptr)
                    v = blk.osc[k].table->isSample ? (float) (gr.phase / juce::jmax ((size_t) 1, blk.osc[k].table->raw.size())) : gr.frame;
                grainView[k][g] = v;
            }
    }
    else
    {
        for (int s : { (int) Mod::Env1, (int) Mod::Env2, (int) Mod::Env3 }) srcDisplay[s] = 0.0f;
        for (auto& og : grainView) for (auto& g : og) g = -1.0f;
    }
    for (int k = 0; k < 3; ++k) { srcDisplay[Mod::Lfo1 + k] = lfos[k].value; lfoPhase[k] = (float) lfos[k].phase; }
    srcDisplay[Mod::ModWheel] = modWheel; srcDisplay[Mod::Aftertouch] = aftertouch; srcDisplay[Mod::SeqLane] = seqLaneValue;
    for (int m = 0; m < 4; ++m) srcDisplay[Mod::Macro1 + m] = blk.macro[m];
}

void PsyMiniProcessor::renderOsc (psy::Voice& v, int k, float pitch, const float* d, float& outL, float& outR)
{
    const juce::String* none = nullptr; juce::ignoreUnused (none);
    static const int base0 = Mod::dstOf ("o1_level");
    const int b = base0 + k * 10;   // ordine: level, semi, pos, warpamt, specamt, unidet, pan, gsize, gdens, gspray
    const auto& o = blk.osc[k];
    const float level = modValue (b + 0, d);
    if (level <= 0.0001f) return;
    const float notePitch = pitch + (float) (o.oct * 12) + modValue (b + 1, d) + o.fine * 0.01f;
    const float pan = modValue (b + 6, d);
    const float pos = modValue (b + 2, d);

    if (o.type == 3) // ---------------- Granulare
    {
        const auto* t = o.table;
        if (t == nullptr || t->raw.empty()) return;
        const float size = modValue (b + 7, d), dens = modValue (b + 8, d), spray = modValue (b + 9, d);
        const int len = juce::jmax (64, (int) (size * sr));
        v.grainTimer[k] -= 1.0;
        if (v.grainTimer[k] <= 0.0)
        {
            v.grainTimer[k] += sr / juce::jmax (1.0f, dens) * (0.9 + 0.2 * grainRng.uni());
            for (auto& g : v.grains[k])
                if (! g.on)
                {
                    const float jit = o.gjit * o.gjit * 12.0f * grainRng.bip();
                    g.on = true; g.age = 0; g.length = len;
                    g.pan = juce::jlimit (-1.0f, 1.0f, pan + grainRng.bip() * o.spread);
                    if (t->isSample)
                    {
                        const double total = (double) t->raw.size();
                        double start = (pos + spray * grainRng.bip() * 0.25) * total;
                        start = std::fmod (std::fmod (start, total) + total, total);
                        g.phase = start;
                        g.inc = std::exp2 ((notePitch - 60.0f + jit) / 12.0f) * t->rawSampleRate / sr;
                    }
                    else
                    {
                        g.frame = juce::jlimit (0.0f, 1.0f, pos + spray * grainRng.bip() * 0.3f);
                        g.phase = grainRng.uni();
                        g.inc = juce::jmin (0.45, 440.0 * std::exp2 ((notePitch + jit - 69.0) / 12.0) / sr);
                    }
                    break;
                }
        }
        const float gnorm = level / std::sqrt (juce::jmax (1.0f, dens * size));
        for (auto& g : v.grains[k])
        {
            if (! g.on) continue;
            const float w = hann ((float) g.age / (float) g.length) * gnorm;
            float s;
            if (t->isSample)
            {
                const size_t total = t->raw.size();
                const size_t i0 = (size_t) g.phase % total, i1 = (i0 + 1) % total;
                const float fr = (float) (g.phase - std::floor (g.phase));
                s = t->raw[i0] + (t->raw[i1] - t->raw[i0]) * fr;
                g.phase += g.inc;
                if (g.phase >= (double) total) g.phase -= (double) total;
            }
            else
            {
                s = t->read (g.phase, g.frame, 0.5 / g.inc);
                g.phase += g.inc;
                if (g.phase >= 1.0) g.phase -= 1.0;
            }
            outL += s * w * panL (g.pan) * 1.414f;
            outR += s * w * panR (g.pan) * 1.414f;
            if (++g.age >= g.length) g.on = false;
        }
        return;
    }

    // ---------------- Analog / Wavetable / Spectral con unison
    const int nu = o.uni;
    const float det = modValue (b + 5, d) * 0.7f;
    const double f0 = 440.0 * std::exp2 ((notePitch - 69.0) / 12.0);
    const float norm = level / std::sqrt ((float) nu);
    const float wamt = o.type == 1 ? modValue (b + 3, d) : 0.0f;
    const float samt = o.type == 2 ? modValue (b + 4, d) : 0.0f;
    const WavetableData* tbl = o.type == 2 ? o.specTable : o.table;
    if (o.type != 0 && tbl == nullptr) return;

    for (int u = 0; u < nu; ++u)
    {
        const float off = nu > 1 ? (float) u / (nu - 1) * 2.0f - 1.0f : 0.0f;
        const double f = nu > 1 ? f0 * std::exp2 (off * det / 12.0) : f0;
        const double dt = juce::jmin (0.45, f / sr);
        double& ph = v.phase[k][u];
        float s;
        switch (o.type)
        {
            case 0: s = psy::analogOsc (o.wave, ph, dt) * 0.75f; break;
            case 1:
            {
                float wg, hm;
                const double wp = psy::warpPhase (o.warp, ph, wamt, wg, hm);
                s = tbl->read (wp, pos, 0.5 / (dt * hm)) * wg;
                break;
            }
            default: s = tbl->read (ph, samt, 0.5 / dt); break;
        }
        const float pu = juce::jlimit (-1.0f, 1.0f, pan + off * o.spread);
        outL += s * norm * panL (pu) * 1.414f;
        outR += s * norm * panR (pu) * 1.414f;
        ph += dt;
        if (ph >= 1.0) ph -= 1.0;
    }
}

void PsyMiniProcessor::render (float* L, float* R, int start, int end)
{
    const float srf = (float) sr;
    const float nyq = srf * 0.47f;
    const float polyScale = blk.mode == 2 ? 0.4f : 1.0f;
    const float slideCoef = (float) std::exp (-1.0 / (0.012 * sr));
    static const int dCut = Mod::dstOf ("cutoff"), dRes = Mod::dstOf ("reso"), dDrive = Mod::dstOf ("drive"),
                     dCont = Mod::dstOf ("contour"), dNoise = Mod::dstOf ("noise"), dAmp = Mod::dstOf ("master");
    const int nd = Mod::numDst();
    float src[Mod::NumSrc] {};
    float d[64] {};

    for (int i = start; i < end; ++i)
    {
        if (blk.seqMode != 0) seqTick();

        for (int k = 0; k < 3; ++k)
            src[Mod::Lfo1 + k] = lfos[k].next (lfoInc[k], blk.lfoType[k], blk.lfoMode[k], blk.lfoTable[k]);
        src[Mod::ModWheel] = modWheel;
        src[Mod::Aftertouch] = aftertouch;
        src[Mod::SeqLane] = seqLaneValue;
        for (int m = 0; m < 4; ++m) src[Mod::Macro1 + m] = blk.macro[m];

        const float gain = gainSmooth.getNextValue();
        const float noise = noiseRng.bip();

        float sumL = 0.0f, sumR = 0.0f;
        for (auto& v : voices)
        {
            if (! v.active) continue;
            const float coef = blk.glideCoef > 0.0f ? blk.glideCoef : (v.slide ? slideCoef : 0.0f);
            v.pitch = coef > 0.0f ? v.target + (v.pitch - v.target) * coef : v.target;

            const float ae = v.env[0].next(), fe = v.env[1].next(), me = v.env[2].next();

            if (blk.anyMod)
            {
                std::fill (d, d + nd, 0.0f);
                src[Mod::Env1] = ae; src[Mod::Env2] = fe; src[Mod::Env3] = me;
                src[Mod::Velocity] = v.velocity; src[Mod::Note] = (v.pitch - 60.0f) / 24.0f; src[Mod::Random] = v.random;
                for (int s = 0; s < Mod::numSlots; ++s)
                    if (blk.mmSrc[s] != 0) d[blk.mmDst[s]] += blk.mmAmt[s] * src[blk.mmSrc[s]];
            }

            const float pitch = v.pitch + bendSemis + blk.tune + d[1] * 24.0f;
            float oL = 0.0f, oR = 0.0f;
            for (int k = 0; k < psy::numOsc; ++k) renderOsc (v, k, pitch, d, oL, oR);
            const float nz = noise * modValue (dNoise, d) * 0.7f;
            oL += nz; oR += nz;

            const float drive = modValue (dDrive, d);
            const float driveGain = (0.6f + drive * 4.5f) * 0.5f;
            const float xL = oL * driveGain, xR = oR * driveGain;

            const float envAmt = modValue (dCont, d);
            const float cutoff = modValue (dCut, d);
            const float oct = envAmt * fe * 7.0f + blk.kbd * (v.pitch - 60.0f) / 12.0f;
            const float fc = juce::jlimit (15.0f, nyq, cutoff * std::exp2 (oct));
            const float res = modValue (dRes, d);
            float yL, yR;
            if (blk.fltType <= 1)
            {
                const float g = std::tan (psy::pi * fc / srf);
                yL = v.ladder[0].process (xL, g, res * 4.15f);
                yR = v.ladder[1].process (xR, g, res * 4.15f);
                if (blk.fltType == 1) { yL = v.ladder[0].y2; yR = v.ladder[1].y2; }
            }
            else if (blk.fltType <= 5)
            {
                const float g = std::tan (psy::pi * fc / srf);
                yL = v.svf[0].process (xL, g, res, blk.fltType - 2);
                yR = v.svf[1].process (xR, g, res, blk.fltType - 2);
            }
            else
            {
                const float ds = srf / juce::jmax (20.0f, fc);
                yL = v.comb[0].process (xL * 0.6f, ds, res * 0.97f);
                yR = v.comb[1].process (xR * 0.6f, ds, res * 0.97f);
            }

            const float velGain = 1.0f - blk.vel + blk.vel * v.velocity;
            float amp = ae * velGain;
            if (blk.modded[dAmp]) amp *= juce::Decibels::decibelsToGain (modValue (dAmp, d) - blk.base[dAmp], -60.0f);
            sumL += yL * amp; sumR += yR * amp;

            if (! v.env[0].isActive()) { v.active = false; v.gate = false; }
        }
        L[i] = sumL * polyScale * gain;
        R[i] = sumR * polyScale * gain;
    }
}

//==============================================================================
juce::ValueTree PsyMiniProcessor::captureState()
{
    auto state = apvts.copyState();
    {
        const juce::ScopedLock sl (pathLock);
        for (int k = 0; k < psy::numOsc; ++k) state.setProperty ("userWav" + juce::String (k + 1), userWavPath[k], nullptr);
    }
    juce::ValueTree lt ("Lfos");
    for (auto& sh : lfoShapes)
    {
        juce::StringArray pts;
        for (auto& pt : sh.points) pts.add (juce::String (pt.x, 4) + "," + juce::String (pt.y, 4));
        juce::ValueTree l ("Lfo");
        l.setProperty ("pts", pts.joinIntoString (";"), nullptr);
        lt.appendChild (l, nullptr);
    }
    state.removeChild (state.getChildWithName ("Lfos"), nullptr);
    state.appendChild (lt, nullptr);
    juce::ValueTree st ("Steps");
    for (int i = 0; i < 16; ++i)
    {
        juce::ValueTree s ("Step");
        auto& d = steps[(size_t) i];
        s.setProperty ("deg", d.degree.load(), nullptr);  s.setProperty ("gate", d.gate.load(), nullptr);
        s.setProperty ("acc", d.accent.load(), nullptr);  s.setProperty ("tie", d.tie.load(), nullptr);
        s.setProperty ("prob", d.prob.load(), nullptr);   s.setProperty ("lane", d.lane.load(), nullptr);
        st.appendChild (s, nullptr);
    }
    state.removeChild (state.getChildWithName ("Steps"), nullptr);
    state.appendChild (st, nullptr);
    return state;
}

void PsyMiniProcessor::restoreState (const juce::ValueTree& treeIn)
{
    auto tree = treeIn.createCopy();
    const auto st = tree.getChildWithName ("Steps");
    if (st.isValid())
        for (int i = 0; i < juce::jmin (16, st.getNumChildren()); ++i)
        {
            const auto s = st.getChild (i);
            auto& d = steps[(size_t) i];
            d.degree = (int) s.getProperty ("deg", 0);   d.gate = (int) s.getProperty ("gate", 1);
            d.accent = (int) s.getProperty ("acc", 0);   d.tie = (int) s.getProperty ("tie", 0);
            d.prob = (float) s.getProperty ("prob", 1.0f); d.lane = (float) s.getProperty ("lane", 0.5f);
        }
    const auto lt = tree.getChildWithName ("Lfos");
    if (lt.isValid())
        for (int k = 0; k < juce::jmin (3, lt.getNumChildren()); ++k)
        {
            std::vector<juce::Point<float>> pts;
            for (auto& s : juce::StringArray::fromTokens (lt.getChild (k).getProperty ("pts").toString(), ";", ""))
                pts.push_back ({ s.upToFirstOccurrenceOf (",", false, false).getFloatValue(), s.fromFirstOccurrenceOf (",", false, false).getFloatValue() });
            lfoShapes[(size_t) k].setPoints (pts);
        }
    for (int k = 0; k < psy::numOsc; ++k)
    {
        const juce::String path = tree.getProperty ("userWav" + juce::String (k + 1)).toString();
        juce::String err;
        if (path.isNotEmpty() && juce::File (path).existsAsFile()) loadUserWavetable (k, juce::File (path), err);
    }
    apvts.replaceState (tree);
}

void PsyMiniProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = captureState();
    state.setProperty ("preset", currentPreset, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void PsyMiniProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            currentPreset = (int) tree.getProperty ("preset", 0);
            restoreState (tree);
            presetChanged++;
        }
}

juce::File PsyMiniProcessor::userPresetFolder()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("PsyMini").getChildFile ("Presets");
}

void PsyMiniProcessor::refreshUserPresets()
{
    userPresetFiles = userPresetFolder().findChildFiles (juce::File::findFiles, false, "*.psymini");
    userPresetFiles.sort();
}

int PsyMiniProcessor::getNumFactoryPresets() const { return (int) Presets::factory().size(); }

juce::StringArray PsyMiniProcessor::getPresetNames() const
{
    juce::StringArray names;
    for (auto& fp : Presets::factory()) names.add (juce::String (fp.category) + " / " + fp.name);
    for (auto& f : userPresetFiles) names.add ("User / " + f.getFileNameWithoutExtension());
    return names;
}

int PsyMiniProcessor::getNumPrograms() { return juce::jmax (1, getNumFactoryPresets() + userPresetFiles.size()); }
const juce::String PsyMiniProcessor::getProgramName (int i) { return getPresetNames()[i]; }
void PsyMiniProcessor::setCurrentProgram (int i) { loadPreset (i); }

void PsyMiniProcessor::loadPreset (int index)
{
    const auto& fac = Presets::factory();
    if (index < 0) return;
    if (index < (int) fac.size())
    {
        const auto& fp = fac[(size_t) index];
        for (auto* prm : getParameters())
            if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm))
                rp->setValueNotifyingHost (rp->getDefaultValue());
        for (auto& kv : fp.values)
            if (auto* rp = apvts.getParameter (kv.first))
                rp->setValueNotifyingHost (rp->convertTo0to1 (kv.second));
        clearPattern();
        for (int i = 0; i < 16; ++i)
        {
            auto& st = steps[(size_t) i];
            if (i < (int) fp.deg.size())  st.degree = fp.deg[(size_t) i];
            if (i < (int) fp.gate.size()) st.gate = fp.gate[(size_t) i];
            if (i < (int) fp.acc.size())  st.accent = fp.acc[(size_t) i];
            if (i < (int) fp.tie.size())  st.tie = fp.tie[(size_t) i];
            if (i < (int) fp.lane.size()) st.lane = fp.lane[(size_t) i];
        }
        for (int k = 0; k < 3; ++k)
            lfoShapes[(size_t) k].setPoints (shapePreset (k < (int) fp.lfo.size() ? fp.lfo[(size_t) k] : (k == 0 ? 0 : (k == 1 ? 1 : 2))));
    }
    else
    {
        const int u = index - (int) fac.size();
        if (u >= userPresetFiles.size()) return;
        if (auto xml = juce::XmlDocument::parse (userPresetFiles[u]))
            restoreState (juce::ValueTree::fromXml (*xml));
    }
    currentPreset = index;
    presetChanged++;
    modChanged++;
}

bool PsyMiniProcessor::saveUserPreset (const juce::String& name)
{
    auto folder = userPresetFolder();
    folder.createDirectory();
    const auto safe = juce::File::createLegalFileName (name.trim().isEmpty() ? "My Preset" : name.trim());
    auto file = folder.getChildFile (safe + ".psymini");
    auto state = captureState();
    if (auto xml = state.createXml())
    {
        if (! xml->writeTo (file)) return false;
        refreshUserPresets();
        const int idx = userPresetFiles.indexOf (file);
        if (idx >= 0) currentPreset = getNumFactoryPresets() + idx;
        presetChanged++;
        return true;
    }
    return false;
}

juce::AudioProcessorEditor* PsyMiniProcessor::createEditor() { return new PsyMiniEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PsyMiniProcessor(); }
