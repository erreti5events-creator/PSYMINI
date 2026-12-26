#pragma once
#include <juce_core/juce_core.h>
#include <vector>
#include <cmath>

namespace Scales
{
    struct Scale { const char* name; std::vector<int> steps; };

    inline const std::vector<Scale>& all()
    {
        static const std::vector<Scale> s {
            { "Chromatic",         { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 } },
            { "Minor",             { 0, 2, 3, 5, 7, 8, 10 } },
            { "Major",             { 0, 2, 4, 5, 7, 9, 11 } },
            { "Phrygian",          { 0, 1, 3, 5, 7, 8, 10 } },
            { "Phrygian Dominant", { 0, 1, 4, 5, 7, 8, 10 } },
            { "Harmonic Minor",    { 0, 2, 3, 5, 7, 8, 11 } },
            { "Hungarian Minor",   { 0, 2, 3, 6, 7, 8, 11 } },
            { "Double Harmonic",   { 0, 1, 4, 5, 7, 8, 11 } },
            { "Persian",           { 0, 1, 4, 5, 6, 8, 11 } },
            { "Dorian",            { 0, 2, 3, 5, 7, 9, 10 } },
            { "Locrian",           { 0, 1, 3, 5, 6, 8, 10 } },
            { "Minor Pentatonic",  { 0, 3, 5, 7, 10 } },
            { "Blues",             { 0, 3, 5, 6, 7, 10 } },
            { "Japanese In",       { 0, 1, 5, 7, 8 } },
            { "Whole Tone",        { 0, 2, 4, 6, 8, 10 } },
        };
        return s;
    }

    inline juce::StringArray names()
    {
        juce::StringArray n;
        for (auto& s : all()) n.add (s.name);
        return n;
    }

    inline juce::StringArray rootNames() { return { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }; }

    inline int floorDiv (int a, int b) { return (int) std::floor ((double) a / b); }

    // grado assoluto (rispetto alla root in ottava 0) di una nota MIDI, arrotondato al grado inferiore
    inline int degreeOf (int note, int root, int scaleIdx)
    {
        const auto& st = all()[(size_t) juce::jlimit (0, (int) all().size() - 1, scaleIdx)].steps;
        const int n = note - root;
        const int oct = floorDiv (n, 12);
        const int pc = n - oct * 12;
        int idx = 0;
        for (int i = 0; i < (int) st.size(); ++i) if (st[(size_t) i] <= pc) idx = i;
        return oct * (int) st.size() + idx;
    }

    inline int noteOfDegree (int degree, int root, int scaleIdx)
    {
        const auto& st = all()[(size_t) juce::jlimit (0, (int) all().size() - 1, scaleIdx)].steps;
        const int N = (int) st.size();
        const int oct = floorDiv (degree, N);
        const int idx = degree - oct * N;
        return root + oct * 12 + st[(size_t) idx];
    }

    inline int snap (int note, int root, int scaleIdx) { return noteOfDegree (degreeOf (note, root, scaleIdx), root, scaleIdx); }

    inline juce::String noteName (int note)
    {
        return rootNames()[((note % 12) + 12) % 12] + juce::String (floorDiv (note, 12) - 1);
    }
}
