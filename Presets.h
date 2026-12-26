#pragma once
#include <juce_core/juce_core.h>
#include <vector>
#include <utility>

// Preset factory v3. Valori reali (indice per i choice, 0/1 per i toggle).
// Le quantita di modulazione sono nello spazio normalizzato del parametro (come Vital).
// Sorgenti: 1 EnvAmp 2 EnvFilt 3 Env3 4-6 LFO1-3 7 Vel 8 Note 9 MW 10 AT 11 Rnd 12 SeqLane 13-16 Macro1-4
// Forme LFO: 0 sin 1 tri 2 saw giu 3 square 4 gate 5 random 6 gate invertito 7 rampa su
namespace Presets
{
    using KV = std::vector<std::pair<juce::String, float>>;

    struct FactoryPreset
    {
        const char* category;
        const char* name;
        KV values;
        std::vector<int> deg, gate, acc, tie;
        std::vector<float> lane;
        std::vector<int> lfo;
    };

    inline KV mm (int n, int src, const char* dstId, float amt)
    {
        const juce::String p = "mm" + juce::String (n);
        return { { p + "_src", (float) src }, { p + "_dst", (float) Mod::dstOf (dstId) }, { p + "_amt", amt } };
    }
    inline KV cat (std::initializer_list<KV> parts)
    {
        KV out;
        for (auto& p : parts) out.insert (out.end(), p.begin(), p.end());
        return out;
    }
    // macro standard: M1 Bright, M2 Morph (osc con wavetable), M3 Space, M4 Echo
    inline KV macros (const char* morphDst = "o1_pos")
    {
        return cat ({ mm (13, 13, "cutoff", 0.35f), mm (14, 14, morphDst, 0.8f), mm (15, 15, "fx_rev_mix", 0.5f), mm (16, 16, "fx_dly_mix", 0.5f),
                      { { "fx_rev_on", 1 }, { "fx_dly_on", 1 }, { "fx_rev_mix", 0.0f }, { "fx_dly_mix", 0.0f } } });
    }
    inline const std::vector<int> rolling { 0, 1, 1, 1, 0, 1, 1, 1, 0, 1, 1, 1, 0, 1, 1, 1 };

    inline const std::vector<FactoryPreset>& factory()
    {
        static const std::vector<FactoryPreset> list {
            { "Init", "Init", {}, {}, {}, {}, {}, {}, {} },

            { "Bass", "HiTech Rolling",
              cat ({ macros ("o2_pos"),
                     { { "mode", 0 }, { "o1_type", 0 }, { "o1_wave", 2 }, { "o1_level", 0.7f }, { "o1_oct", -1 },
                       { "o2_type", 1 }, { "o2_src", 4 }, { "o2_level", 0.55f }, { "o2_pos", 0.3f }, { "o2_oct", -1 },
                       { "cutoff", 260.0f }, { "reso", 0.35f }, { "contour", 0.6f }, { "kbd", 0.4f }, { "drive", 0.45f },
                       { "e1a", 0.001f }, { "e1d", 0.13f }, { "e1s", 0.0f }, { "e1r", 0.04f },
                       { "e2a", 0.001f }, { "e2d", 0.09f }, { "e2s", 0.0f }, { "e2r", 0.05f }, { "e3d", 0.03f },
                       { "seq_mode", 2 }, { "seq_rate", 3 }, { "seq_gate", 0.55f }, { "scale_root", 4 }, { "scale_type", 4 },
                       { "fx_dist_on", 1 }, { "fx_dist_type", 3 }, { "fx_dist_drive", 0.25f }, { "fx_dist_mix", 0.7f }, { "master", -8.0f } },
                     mm (1, 3, "pitch", 0.08f), mm (2, 12, "cutoff", 0.12f) }),
              { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 7, 0 }, rolling,
              { 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 1 }, {},
              { 0.2f, 0.8f, 0.4f, 0.6f, 0.2f, 0.9f, 0.3f, 0.5f, 0.2f, 0.7f, 0.4f, 0.6f, 0.2f, 1.0f, 0.5f, 0.3f }, {} },

            { "Bass", "Squelch Acid",
              cat ({ macros(),
                     { { "mode", 0 }, { "o1_type", 0 }, { "o1_wave", 2 }, { "o1_level", 0.9f }, { "o1_oct", -1 },
                       { "cutoff", 380.0f }, { "reso", 0.82f }, { "contour", 0.7f }, { "kbd", 0.3f }, { "drive", 0.5f },
                       { "e2a", 0.001f }, { "e2d", 0.22f }, { "e2s", 0.0f }, { "e2r", 0.1f },
                       { "e1a", 0.001f }, { "e1d", 0.4f }, { "e1s", 0.6f }, { "e1r", 0.05f }, { "vel", 0.4f },
                       { "seq_mode", 2 }, { "seq_rate", 3 }, { "seq_gate", 0.6f }, { "scale_root", 4 }, { "scale_type", 3 },
                       { "fx_dist_on", 1 }, { "fx_dist_type", 3 }, { "fx_dist_drive", 0.45f }, { "fx_dly_mix", 0.18f }, { "fx_dly_fb", 0.3f }, { "master", -11.0f } },
                     mm (1, 7, "cutoff", 0.18f), mm (2, 7, "contour", 0.15f) }),
              { 0, 0, 7, 0, 1, 0, 0, 3, 0, 0, 7, 4, 0, 1, 0, 5 },
              { 1, 1, 1, 0, 1, 1, 1, 1, 1, 0, 1, 1, 1, 1, 0, 1 },
              { 1, 0, 0, 0, 1, 0, 1, 0, 0, 0, 1, 0, 1, 0, 0, 1 },
              { 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 1, 0, 0, 0, 0, 0 }, {}, {} },

            { "Bass", "Gurgle Machine",
              cat ({ macros(),
                     { { "mode", 0 }, { "o1_type", 1 }, { "o1_src", 3 }, { "o1_level", 0.9f }, { "o1_oct", -1 }, { "o1_warp", 4 }, { "o1_warpamt", 0.25f },
                       { "cutoff", 900.0f }, { "reso", 0.45f }, { "contour", 0.35f }, { "drive", 0.4f },
                       { "e2d", 0.08f }, { "e2s", 0.1f }, { "e1a", 0.001f }, { "e1d", 0.09f }, { "e1s", 0.0f }, { "e1r", 0.03f },
                       { "l1_type", 1 }, { "l1_div", 13 }, { "l2_type", 2 }, { "l2_div", 10 },
                       { "seq_mode", 2 }, { "seq_rate", 5 }, { "seq_gate", 0.7f }, { "scale_root", 6 }, { "scale_type", 3 }, { "master", 0.0f } },
                     mm (1, 4, "o1_pos", 0.6f), mm (2, 5, "o1_warpamt", 0.5f), mm (3, 12, "cutoff", 0.2f) }),
              { 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 3, 0, 0, 0, 1, 0 },
              { 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1 },
              { 1, 0, 0, 0, 0, 1, 0, 0, 1, 0, 0, 0, 0, 0, 1, 0 }, {},
              { 0.1f, 0.5f, 0.9f, 0.3f, 0.6f, 0.2f, 1.0f, 0.4f, 0.7f, 0.1f, 0.8f, 0.3f, 0.5f, 0.9f, 0.2f, 0.6f }, {} },

            { "Bass", "Spectral Stretch",
              cat ({ macros(),
                     { { "mode", 0 }, { "o1_type", 2 }, { "o1_src", 0 }, { "o1_pos", 0.66f }, { "o1_spec", 0 }, { "o1_level", 0.9f }, { "o1_oct", -1 },
                       { "cutoff", 700.0f }, { "reso", 0.3f }, { "contour", 0.45f }, { "drive", 0.4f },
                       { "e1a", 0.001f }, { "e1d", 0.12f }, { "e1s", 0.0f }, { "e1r", 0.04f }, { "e2d", 0.1f }, { "e2s", 0.0f },
                       { "e3d", 0.06f }, { "l3_type", 1 }, { "l3_div", 10 },
                       { "seq_mode", 2 }, { "seq_rate", 3 }, { "seq_gate", 0.55f }, { "scale_root", 4 }, { "scale_type", 4 },
                       { "fx_dist_on", 1 }, { "fx_dist_type", 0 }, { "fx_dist_drive", 0.2f }, { "master", -6.0f } },
                     mm (1, 3, "o1_specamt", 0.8f), mm (2, 6, "o1_specamt", 0.3f) }),
              {}, rolling, { 0, 1, 0, 0, 0, 1, 0, 1, 0, 1, 0, 0, 0, 1, 0, 0 }, {}, {}, {} },

            { "Bass", "Zap Bass",
              cat ({ macros(),
                     { { "mode", 0 }, { "o1_type", 0 }, { "o1_wave", 0 }, { "o1_level", 0.9f }, { "o1_oct", -1 },
                       { "o2_type", 0 }, { "o2_wave", 2 }, { "o2_level", 0.5f }, { "o2_oct", -1 },
                       { "cutoff", 500.0f }, { "reso", 0.3f }, { "contour", 0.5f }, { "e2d", 0.1f }, { "e2s", 0.0f },
                       { "e1a", 0.001f }, { "e1d", 0.15f }, { "e1s", 0.0f }, { "e1r", 0.05f }, { "e3a", 0.001f }, { "e3d", 0.035f }, { "e3s", 0.0f },
                       { "seq_mode", 2 }, { "seq_rate", 3 }, { "seq_gate", 0.5f }, { "scale_root", 4 }, { "scale_type", 4 }, { "master", 0.0f } },
                     mm (1, 3, "pitch", 0.9f) }),
              {}, rolling, {}, {}, {}, {} },

            { "Bass", "Sub Rumble",
              cat ({ macros(),
                     { { "mode", 1 }, { "o1_type", 1 }, { "o1_src", 0 }, { "o1_pos", 0.0f }, { "o1_level", 1.0f }, { "o1_oct", -1 },
                       { "o2_type", 0 }, { "o2_wave", 0 }, { "o2_level", 0.3f }, { "o2_oct", -1 },
                       { "cutoff", 600.0f }, { "reso", 0.1f }, { "contour", 0.1f }, { "drive", 0.35f },
                       { "e1a", 0.002f }, { "e1d", 0.5f }, { "e1s", 0.9f }, { "e1r", 0.12f }, { "glide", 0.03f } } }),
              {}, {}, {}, {}, {}, {} },

            { "Lead", "Phrygian Arp",
              cat ({ macros(),
                     { { "mode", 2 }, { "o1_type", 1 }, { "o1_src", 5 }, { "o1_level", 0.8f }, { "o1_pos", 0.35f }, { "o1_uni", 5 }, { "o1_unidet", 0.3f },
                       { "cutoff", 2400.0f }, { "reso", 0.3f }, { "contour", 0.35f }, { "e2d", 0.2f }, { "e2s", 0.2f },
                       { "e1a", 0.002f }, { "e1d", 0.18f }, { "e1s", 0.2f }, { "e1r", 0.2f },
                       { "seq_mode", 1 }, { "seq_rate", 3 }, { "seq_gate", 0.5f }, { "arp_dir", 2 }, { "arp_oct", 2 },
                       { "scale_root", 4 }, { "scale_type", 4 }, { "scale_lock", 1 },
                       { "fx_dly_div", 8 }, { "fx_dly_mix", 0.3f }, { "fx_dly_fb", 0.45f }, { "fx_rev_mix", 0.22f },
                       { "l1_div", 2 }, { "master", 0.0f } },
                     mm (1, 4, "cutoff", 0.15f), mm (2, 7, "o1_pos", 0.3f) }),
              {}, {}, {}, {}, {}, { 1 } },

            { "Arp", "Hungarian Rain",
              cat ({ macros(),
                     { { "mode", 2 }, { "o1_level", 0.0f }, { "o2_type", 1 }, { "o2_src", 2 }, { "o2_level", 0.8f }, { "o2_uni", 3 }, { "o2_unidet", 0.2f },
                       { "cutoff", 3500.0f }, { "reso", 0.2f }, { "contour", 0.25f },
                       { "e1a", 0.002f }, { "e1d", 0.25f }, { "e1s", 0.0f }, { "e1r", 0.3f },
                       { "seq_mode", 1 }, { "seq_rate", 4 }, { "seq_gate", 0.4f }, { "arp_dir", 3 }, { "arp_oct", 3 },
                       { "scale_root", 9 }, { "scale_type", 6 }, { "scale_lock", 1 },
                       { "fx_dly_div", 7 }, { "fx_dly_mix", 0.35f }, { "fx_dly_fb", 0.5f }, { "fx_rev_mix", 0.3f }, { "fx_rev_size", 0.8f },
                       { "l1_div", 2 }, { "master", 0.0f } },
                     mm (1, 4, "o2_pos", 0.5f), mm (2, 7, "cutoff", 0.15f), mm (14, 14, "o2_pos", 0.6f) }),
              {}, { 1, 1, 0, 1, 1, 0, 1, 1, 1, 0, 1, 1, 0, 1, 1, 1 }, {}, {}, {}, { 0 } },

            { "Arp", "Goa Sequence",
              cat ({ macros(),
                     { { "mode", 0 }, { "o1_type", 0 }, { "o1_wave", 3 }, { "o1_level", 0.8f }, { "o2_type", 0 }, { "o2_wave", 2 }, { "o2_level", 0.6f }, { "o2_fine", 12.0f },
                       { "cutoff", 1200.0f }, { "reso", 0.55f }, { "contour", 0.4f }, { "e2d", 0.15f }, { "e2s", 0.1f },
                       { "e1a", 0.001f }, { "e1d", 0.2f }, { "e1s", 0.3f }, { "e1r", 0.1f },
                       { "seq_mode", 1 }, { "seq_rate", 3 }, { "seq_gate", 0.45f }, { "arp_oct", 2 }, { "scale_root", 4 }, { "scale_type", 4 },
                       { "fx_dly_div", 8 }, { "fx_dly_mix", 0.3f }, { "l1_div", 1 } },
                     mm (1, 4, "cutoff", 0.25f) }),
              {}, {}, {}, {}, {}, { 1 } },

            { "Generative", "Psy Seq Machine",
              cat ({ macros ("o2_pos"),
                     { { "mode", 0 }, { "o1_type", 0 }, { "o1_level", 0.3f }, { "o2_type", 1 }, { "o2_src", 9 }, { "o2_level", 0.8f }, { "o2_warp", 2 }, { "o2_warpamt", 0.2f },
                       { "cutoff", 700.0f }, { "reso", 0.5f }, { "contour", 0.5f }, { "e2d", 0.12f }, { "e2s", 0.05f }, { "drive", 0.4f },
                       { "e1a", 0.001f }, { "e1d", 0.14f }, { "e1s", 0.0f }, { "e1r", 0.05f },
                       { "seq_mode", 3 }, { "seq_rate", 3 }, { "seq_gate", 0.55f }, { "gen_density", 0.7f }, { "gen_mutate", 0.2f }, { "gen_range", 9 },
                       { "scale_root", 4 }, { "scale_type", 4 }, { "fx_dly_div", 8 }, { "fx_dly_mix", 0.2f }, { "master", 0.0f } },
                     mm (1, 12, "o2_pos", 0.6f), mm (2, 11, "cutoff", 0.1f), mm (3, 7, "contour", 0.2f) }),
              { 0, 0, 3, 0, 0, 5, 0, 1, 0, 0, 7, 0, 3, 0, 1, 0 },
              { 1, 1, 1, 0, 1, 1, 0, 1, 1, 1, 1, 0, 1, 1, 0, 1 },
              { 1, 0, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 0, 1, 0 },
              { 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0 },
              { 0.2f, 0.6f, 0.9f, 0.1f, 0.4f, 0.8f, 0.3f, 0.7f, 0.5f, 0.2f, 1.0f, 0.4f, 0.6f, 0.9f, 0.1f, 0.5f }, {} },

            { "Generative", "Random Glitch Bass",
              cat ({ macros(),
                     { { "mode", 0 }, { "o1_type", 1 }, { "o1_src", 8 }, { "o1_level", 0.9f }, { "o1_oct", -1 },
                       { "o2_type", 1 }, { "o2_src", 4 }, { "o2_level", 0.4f }, { "o2_oct", -1 },
                       { "cutoff", 1100.0f }, { "reso", 0.4f }, { "contour", 0.4f }, { "e2d", 0.06f }, { "e2s", 0.0f },
                       { "e1a", 0.001f }, { "e1d", 0.07f }, { "e1s", 0.0f }, { "e1r", 0.02f },
                       { "l3_type", 1 }, { "l3_div", 13 }, { "l2_type", 2 }, { "l2_div", 10 },
                       { "seq_mode", 3 }, { "seq_rate", 5 }, { "seq_gate", 0.6f }, { "gen_density", 0.55f }, { "gen_mutate", 0.35f }, { "gen_range", 5 },
                       { "scale_root", 4 }, { "scale_type", 3 },
                       { "fx_dist_on", 1 }, { "fx_dist_type", 4 }, { "fx_dist_drive", 0.35f }, { "fx_dist_mix", 0.5f } },
                     mm (1, 12, "o1_pos", 0.9f), mm (2, 6, "o1_pan", 0.5f), mm (3, 5, "o2_pos", 0.6f), mm (4, 11, "cutoff", 0.15f) }),
              {}, {}, {}, {}, {}, {} },

            { "Lead", "Hypersaw",
              cat ({ macros(),
                     { { "mode", 2 }, { "o1_type", 1 }, { "o1_src", 0 }, { "o1_pos", 0.66f }, { "o1_level", 0.9f }, { "o1_uni", 8 }, { "o1_unidet", 0.45f }, { "o1_spread", 1.0f },
                       { "o2_type", 1 }, { "o2_src", 0 }, { "o2_pos", 0.66f }, { "o2_level", 0.4f }, { "o2_oct", 1 }, { "o2_uni", 6 }, { "o2_unidet", 0.35f },
                       { "cutoff", 6000.0f }, { "reso", 0.15f }, { "contour", 0.2f }, { "e1a", 0.01f }, { "e1d", 0.5f }, { "e1s", 0.8f }, { "e1r", 0.45f },
                       { "fx_cho_on", 1 }, { "fx_rev_mix", 0.3f }, { "fx_rev_size", 0.75f } } }),
              {}, {}, {}, {}, {}, {} },

            { "Lead", "Formant Talker",
              cat ({ macros(),
                     { { "mode", 1 }, { "glide", 0.07f }, { "o1_type", 1 }, { "o1_src", 3 }, { "o1_level", 1.0f }, { "o1_uni", 2 }, { "o1_unidet", 0.1f },
                       { "cutoff", 4000.0f }, { "reso", 0.2f }, { "contour", 0.1f }, { "drive", 0.35f },
                       { "e1a", 0.005f }, { "e1d", 0.3f }, { "e1s", 0.8f }, { "e1r", 0.2f }, { "l1_div", 4 }, { "fx_dly_div", 8 }, { "fx_dly_mix", 0.2f } },
                     mm (1, 4, "o1_pos", 0.8f), mm (2, 9, "pitch", 0.02f) }),
              {}, {}, {}, {}, {}, { 1 } },

            { "Pluck", "FM Metal Pluck",
              cat ({ macros(),
                     { { "mode", 2 }, { "o1_type", 1 }, { "o1_src", 4 }, { "o1_level", 0.9f }, { "o1_warp", 1 },
                       { "cutoff", 3000.0f }, { "reso", 0.2f }, { "contour", 0.3f }, { "e1a", 0.001f }, { "e1d", 0.28f }, { "e1s", 0.0f }, { "e1r", 0.25f },
                       { "e3a", 0.001f }, { "e3d", 0.15f }, { "e3s", 0.0f },
                       { "fx_dly_div", 8 }, { "fx_dly_mix", 0.25f }, { "fx_rev_mix", 0.2f }, { "master", 0.0f } },
                     mm (1, 3, "o1_pos", 0.8f), mm (2, 3, "o1_warpamt", 0.5f) }),
              {}, {}, {}, {}, {}, {} },

            { "Pad", "Trance Gate Pad",
              cat ({ macros(),
                     { { "mode", 2 }, { "o1_type", 1 }, { "o1_src", 7 }, { "o1_level", 0.8f }, { "o1_uni", 4 }, { "o1_unidet", 0.3f }, { "o1_pos", 0.4f },
                       { "cutoff", 3000.0f }, { "reso", 0.2f }, { "contour", 0.0f }, { "e1a", 0.3f }, { "e1d", 1.0f }, { "e1s", 0.9f }, { "e1r", 1.2f },
                       { "l1_div", 2 }, { "l1_step", 0 }, { "l2_div", 1 },
                       { "fx_cho_on", 1 }, { "fx_rev_mix", 0.45f }, { "fx_rev_size", 0.85f } },
                     mm (1, 4, "master", -0.9f), mm (2, 5, "o1_pos", 0.4f) }),
              {}, {}, {}, {}, {}, { 6, 0 } },

            { "Pad", "Granular Psy Atmos",
              cat ({ macros(),
                     { { "mode", 2 }, { "o1_type", 3 }, { "o1_src", 3 }, { "o1_level", 0.9f }, { "o1_gsize", 0.18f }, { "o1_gdens", 40.0f },
                       { "o1_gspray", 0.4f }, { "o1_gjit", 0.15f }, { "o1_spread", 0.9f },
                       { "o2_type", 3 }, { "o2_src", 2 }, { "o2_level", 0.5f }, { "o2_oct", 1 }, { "o2_gsize", 0.09f }, { "o2_gdens", 25.0f }, { "o2_gspray", 0.6f },
                       { "cutoff", 5000.0f }, { "reso", 0.15f }, { "contour", 0.0f },
                       { "e1a", 0.8f }, { "e1d", 1.0f }, { "e1s", 0.9f }, { "e1r", 2.5f },
                       { "l1_div", 0 }, { "l2_type", 2 }, { "l2_div", 3 },
                       { "fx_rev_mix", 0.5f }, { "fx_rev_size", 0.9f }, { "fx_dly_div", 8 }, { "fx_dly_mix", 0.25f }, { "master", -2.0f } },
                     mm (1, 5, "o1_pos", 0.5f), mm (2, 4, "o2_pos", 0.6f), mm (3, 5, "o1_gspray", 0.3f) }),
              {}, {}, {}, {}, {}, { 0 } },

            { "Arp", "Grain Cloud Arp",
              cat ({ macros(),
                     { { "mode", 2 }, { "o1_type", 3 }, { "o1_src", 5 }, { "o1_level", 0.9f }, { "o1_gsize", 0.04f }, { "o1_gdens", 80.0f },
                       { "o1_gspray", 0.2f }, { "o1_spread", 0.8f }, { "o1_pos", 0.3f },
                       { "cutoff", 4000.0f }, { "reso", 0.25f }, { "contour", 0.2f },
                       { "e1a", 0.002f }, { "e1d", 0.2f }, { "e1s", 0.0f }, { "e1r", 0.25f }, { "e3d", 0.3f },
                       { "seq_mode", 1 }, { "seq_rate", 3 }, { "arp_dir", 2 }, { "arp_oct", 2 }, { "scale_root", 4 }, { "scale_type", 7 }, { "scale_lock", 1 },
                       { "fx_dly_div", 8 }, { "fx_dly_mix", 0.3f }, { "fx_rev_mix", 0.25f }, { "master", 0.0f } },
                     mm (1, 3, "o1_pos", 0.5f), mm (2, 7, "o1_gsize", 0.2f) }),
              {}, {}, {}, {}, {}, {} },

            { "FX", "Laser Rise",
              cat ({ macros ("o2_pos"),
                     { { "mode", 0 }, { "o1_type", 0 }, { "o1_wave", 2 }, { "o1_level", 0.6f }, { "noise", 0.3f },
                       { "o2_type", 1 }, { "o2_src", 5 }, { "o2_level", 0.6f },
                       { "cutoff", 800.0f }, { "reso", 0.6f }, { "contour", 0.0f }, { "e1a", 0.01f }, { "e1s", 1.0f }, { "e1r", 1.5f },
                       { "l1_div", 1 }, { "l1_mode", 2 }, { "l2_sync", 0 }, { "l2_rate", 7.0f },
                       { "fx_dly_div", 10 }, { "fx_dly_mix", 0.3f }, { "fx_rev_mix", 0.45f } },
                     mm (1, 4, "pitch", 0.5f), mm (2, 4, "cutoff", 0.45f), mm (3, 4, "o2_pos", 0.5f), mm (4, 5, "pitch", 0.01f) }),
              {}, {}, {}, {}, {}, { 7, 0 } },

            { "FX", "Darkpsy Drone",
              cat ({ macros(),
                     { { "mode", 0 }, { "o1_type", 0 }, { "o1_wave", 2 }, { "o1_level", 0.4f }, { "o1_oct", -2 },
                       { "o2_type", 2 }, { "o2_src", 7 }, { "o2_spec", 4 }, { "o2_specamt", 0.5f }, { "o2_level", 0.5f }, { "o2_oct", -1 },
                       { "noise", 0.4f }, { "flt_type", 6 }, { "cutoff", 110.0f }, { "reso", 0.85f }, { "contour", 0.0f },
                       { "e1a", 1.5f }, { "e1s", 1.0f }, { "e1r", 3.0f }, { "l1_type", 2 }, { "l1_div", 3 },
                       { "fx_pha_on", 1 }, { "fx_rev_mix", 0.4f }, { "fx_rev_size", 0.9f } },
                     mm (1, 4, "cutoff", 0.15f), mm (2, 4, "o2_specamt", 0.5f) }),
              {}, {}, {}, {}, {}, {} },

            { "Seq", "HiTech Triplet Loop",
              cat ({ macros ("o2_pos"),
                     { { "mode", 0 }, { "o1_level", 0.0f }, { "o2_type", 1 }, { "o2_src", 9 }, { "o2_level", 0.9f }, { "o2_warp", 7 }, { "o2_warpamt", 0.3f }, { "o2_oct", -1 },
                       { "cutoff", 650.0f }, { "reso", 0.5f }, { "contour", 0.55f }, { "e2d", 0.07f }, { "e2s", 0.0f }, { "drive", 0.5f },
                       { "e1a", 0.001f }, { "e1d", 0.08f }, { "e1s", 0.0f }, { "e1r", 0.03f }, { "l2_type", 2 }, { "l2_div", 12 },
                       { "seq_mode", 2 }, { "seq_rate", 4 }, { "seq_len", 12 }, { "seq_gate", 0.6f }, { "scale_root", 4 }, { "scale_type", 6 }, { "master", -4.0f } },
                     mm (1, 5, "o2_warpamt", 0.5f), mm (2, 12, "o2_pos", 0.5f) }),
              { 0, 0, 2, 0, 7, 0, 0, 3, 0, 1, 0, 4 },
              { 1, 0, 1, 1, 1, 0, 1, 1, 0, 1, 1, 1 },
              { 1, 0, 0, 0, 1, 0, 0, 1, 0, 0, 0, 1 }, {},
              { 0.1f, 0.5f, 0.8f, 0.3f, 1.0f, 0.4f, 0.6f, 0.2f, 0.9f, 0.3f, 0.7f, 0.5f }, {} },
        };
        return list;
    }
}
