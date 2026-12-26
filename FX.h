#pragma once
#include <juce_dsp/juce_dsp.h>
#include "PsyMiniDSP.h"

// Catena effetti stereo: Distortion -> Chorus -> Phaser -> Delay -> Reverb
struct FxParams
{
    bool distOn = false; int distType = 0; float distDrive = 0.3f, distMix = 1.0f;
    bool choOn = false;  float choRate = 0.6f, choDepth = 0.4f, choMix = 0.4f;
    bool phaOn = false;  float phaRate = 0.3f, phaDepth = 0.6f, phaFb = 0.4f, phaMix = 0.5f;
    bool dlyOn = false;  double dlySeconds = 0.25; float dlyFb = 0.35f, dlyMix = 0.25f, dlyTone = 0.6f; bool dlyPing = true;
    bool revOn = false;  float revSize = 0.6f, revDamp = 0.4f, revWidth = 1.0f, revMix = 0.2f;
};

class FxChain
{
public:
    void prepare (double sampleRate, int blockSize)
    {
        sr = sampleRate;
        const juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) juce::jmax (1, blockSize), 2 };
        chorus.prepare (spec);
        phaser.prepare (spec);
        reverb.prepare (spec);
        const int maxDelay = (int) (sampleRate * 2.1) + 4;
        for (auto& d : dly) d.assign ((size_t) maxDelay, 0.0f);
        dw = 0; dlyLp[0] = dlyLp[1] = 0.0f;
        dry.setSize (2, juce::jmax (1, blockSize));
        smoothDelay.reset (sampleRate, 0.25);
        smoothDelay.setCurrentAndTargetValue (0.25 * sampleRate);
        reset();
    }

    void reset()
    {
        chorus.reset(); phaser.reset(); reverb.reset();
        for (auto& d : dly) std::fill (d.begin(), d.end(), 0.0f);
    }

    void process (juce::AudioBuffer<float>& buf, int n, const FxParams& p)
    {
        if (buf.getNumChannels() < 2) return;
        float* L = buf.getWritePointer (0);
        float* R = buf.getWritePointer (1);

        if (p.distOn)
        {
            const float g = 1.0f + p.distDrive * 30.0f;
            for (int i = 0; i < n; ++i)
            {
                L[i] = L[i] + (shape (L[i] * g, p.distType, p.distDrive) - L[i]) * p.distMix;
                R[i] = R[i] + (shape (R[i] * g, p.distType, p.distDrive) - R[i]) * p.distMix;
            }
        }

        auto mixed = [&] (auto& proc, float mix)
        {
            if (dry.getNumSamples() < n) dry.setSize (2, n, false, false, true);
            for (int c = 0; c < 2; ++c) dry.copyFrom (c, 0, buf, c, 0, n);
            juce::dsp::AudioBlock<float> block (buf.getArrayOfWritePointers(), 2, (size_t) n);
            proc.process (juce::dsp::ProcessContextReplacing<float> (block));
            for (int c = 0; c < 2; ++c)
            {
                buf.applyGain (c, 0, n, mix);
                buf.addFrom (c, 0, dry, c, 0, n, 1.0f - mix);
            }
        };

        if (p.choOn)
        {
            chorus.setRate (p.choRate); chorus.setDepth (p.choDepth);
            chorus.setCentreDelay (7.0f); chorus.setFeedback (0.1f); chorus.setMix (1.0f);
            mixed (chorus, p.choMix);
        }
        if (p.phaOn)
        {
            phaser.setRate (p.phaRate); phaser.setDepth (p.phaDepth);
            phaser.setFeedback (juce::jlimit (-0.95f, 0.95f, p.phaFb)); phaser.setCentreFrequency (900.0f); phaser.setMix (1.0f);
            mixed (phaser, p.phaMix);
        }

        if (p.dlyOn)
        {
            smoothDelay.setTargetValue (juce::jlimit (1.0, sr * 2.0, p.dlySeconds * sr));
            const int size = (int) dly[0].size();
            const float toneCoef = 0.05f + p.dlyTone * 0.9f;
            for (int i = 0; i < n; ++i)
            {
                const double ds = smoothDelay.getNextValue();
                double rp = (double) dw - ds;
                if (rp < 0.0) rp += size;
                const int i0 = (int) rp, i1 = (i0 + 1) % size;
                const float fr = (float) (rp - i0);
                float dL = dly[0][(size_t) i0] + (dly[0][(size_t) i1] - dly[0][(size_t) i0]) * fr;
                float dR = dly[1][(size_t) i0] + (dly[1][(size_t) i1] - dly[1][(size_t) i0]) * fr;
                dlyLp[0] += (dL - dlyLp[0]) * toneCoef; dL = dlyLp[0];
                dlyLp[1] += (dR - dlyLp[1]) * toneCoef; dR = dlyLp[1];
                const float inL = L[i], inR = R[i];
                if (p.dlyPing)
                {
                    dly[0][(size_t) dw] = psy::fastTanh ((inL + inR) * 0.5f + dR * p.dlyFb);
                    dly[1][(size_t) dw] = psy::fastTanh (dL * p.dlyFb);
                }
                else
                {
                    dly[0][(size_t) dw] = psy::fastTanh (inL + dL * p.dlyFb);
                    dly[1][(size_t) dw] = psy::fastTanh (inR + dR * p.dlyFb);
                }
                dw = (dw + 1) % size;
                L[i] = inL + dL * p.dlyMix;
                R[i] = inR + dR * p.dlyMix;
            }
        }

        if (p.revOn)
        {
            juce::dsp::Reverb::Parameters rp;
            rp.roomSize = p.revSize; rp.damping = p.revDamp; rp.width = p.revWidth;
            rp.wetLevel = p.revMix; rp.dryLevel = 1.0f - p.revMix * 0.5f; rp.freezeMode = 0.0f;
            reverb.setParameters (rp);
            juce::dsp::AudioBlock<float> block (buf.getArrayOfWritePointers(), 2, (size_t) n);
            reverb.process (juce::dsp::ProcessContextReplacing<float> (block));
        }
    }

private:
    static float shape (float x, int type, float drive)
    {
        switch (type)
        {
            case 0:  return psy::fastTanh (x) * 0.8f;                                     // Soft
            case 1:  return juce::jlimit (-0.8f, 0.8f, x);                                // Hard
            case 2:  return std::sin (x * 0.7f) * 0.8f;                                   // Fold
            case 3:  return (x > 0 ? psy::fastTanh (x) : psy::fastTanh (x * 0.4f) * 1.6f) * 0.7f; // Tube asimmetrico
            default:                                                                      // Bitcrush
            {
                const float steps = std::pow (2.0f, 8.0f - drive * 6.5f);
                return std::round (psy::fastTanh (x * 0.3f) * steps) / steps * 0.8f;
            }
        }
    }

    double sr = 44100.0;
    juce::dsp::Chorus<float> chorus;
    juce::dsp::Phaser<float> phaser;
    juce::dsp::Reverb reverb;
    std::array<std::vector<float>, 2> dly;
    int dw = 0;
    float dlyLp[2] {};
    juce::AudioBuffer<float> dry;
    juce::SmoothedValue<double> smoothDelay;
};
