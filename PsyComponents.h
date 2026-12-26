#pragma once
#include "PsyMiniProcessor.h"

namespace Ui
{
    const juce::Colour bg       { 0xff111216 };
    const juce::Colour card     { 0xff1a1c22 };
    const juce::Colour cardEdge { 0xff2a2d37 };
    const juce::Colour text     { 0xffe6e8ee };
    const juce::Colour dim      { 0xff8a8f9c };
    const juce::Colour track    { 0xff2c303b };
    const juce::Colour accent   { 0xffffa51f };
    const juce::Colour green    { 0xff59f5a5 };
    const juce::Colour screen   { 0xff0b0f0d };
    const juce::Colour pink     { 0xffff4fa3 };

    juce::Colour sourceColour (int src);
    juce::Font font (float size, bool bold = true);
    void drawCard (juce::Graphics&, juce::Rectangle<int> r, const juce::String& title);
}

class PsyLookAndFeel : public juce::LookAndFeel_V4
{
public:
    PsyLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float minPos, float maxPos,
                           juce::Slider::SliderStyle, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getLabelFont (juce::Label&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getTextButtonFont (juce::TextButton&, int) override;
    juce::Font getPopupMenuFont() override;
};

//==============================================================================
// Knob con anelli di modulazione e drop target per il drag & drop delle sorgenti
class ModKnob : public juce::Slider, public juce::DragAndDropTarget
{
public:
    ModKnob (PsyMiniProcessor& p, const juce::String& paramId);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    bool isInterestedInDragSource (const SourceDetails&) override;
    void itemDragEnter (const SourceDetails&) override { hover = true; repaint(); }
    void itemDragExit (const SourceDetails&) override { hover = false; repaint(); }
    void itemDropped (const SourceDetails&) override;

    static std::vector<PsyMiniProcessor::ModInfo> modCache;   // aggiornato dall'editor
    static bool dragActive;
    const int dst;
private:
    PsyMiniProcessor& proc;
    juce::String pid;
    bool hover = false;
};

class KnobUnit : public juce::Component
{
public:
    KnobUnit (PsyMiniProcessor& p, const juce::String& paramId, const juce::String& label);
    void resized() override;
    ModKnob knob;
    juce::Label label;
private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
};

class ToggleUnit : public juce::ToggleButton
{
public:
    ToggleUnit (PsyMiniProcessor& p, const juce::String& paramId, const juce::String& text);
private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> att;
};

class ComboUnit : public juce::ComboBox
{
public:
    ComboUnit (PsyMiniProcessor& p, const juce::String& paramId, const juce::StringArray& items);
private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> att;
};

// Chip sorgente di modulazione trascinabile
class ModChip : public juce::Component, public juce::SettableTooltipClient
{
public:
    ModChip (PsyMiniProcessor& p, int src);
    void paint (juce::Graphics&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    const int src;
private:
    PsyMiniProcessor& proc;
};

//==============================================================================
class OscDisplay : public juce::Component
{
public:
    OscDisplay (PsyMiniProcessor& p, int k) : proc (p), osc (k) {}
    void paint (juce::Graphics&) override;
private:
    PsyMiniProcessor& proc;
    int osc;
    std::array<float, 64> mags {};
};

class OscCard : public juce::Component
{
public:
    OscCard (PsyMiniProcessor& p, int k);
    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh();
    OscDisplay display;
private:
    PsyMiniProcessor& proc;
    int osc, lastType = -1;
    juce::String pre;
    ComboUnit typeBox, srcBox;
    juce::TextButton loadButton { "LOAD" };
    std::unique_ptr<juce::FileChooser> chooser;
    std::map<juce::String, std::unique_ptr<KnobUnit>> units;
};

//==============================================================================
class EnvView : public juce::Component
{
public:
    explicit EnvView (PsyMiniProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    int index = 0;
private:
    PsyMiniProcessor& proc;
};

class EnvCard : public juce::Component
{
public:
    explicit EnvCard (PsyMiniProcessor& p);
    void paint (juce::Graphics&) override;
    void resized() override;
    void select (int i);
    EnvView view;
private:
    PsyMiniProcessor& proc;
    juce::TextButton tabs[3];
    std::vector<std::unique_ptr<KnobUnit>> units;   // 3 x 4
    int sel = 0;
};

class LfoEditor : public juce::Component
{
public:
    explicit LfoEditor (PsyMiniProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { dragIndex = -1; }
    void mouseDoubleClick (const juce::MouseEvent&) override;
    int index = 0, grid = 16;
private:
    juce::Rectangle<float> plot() const { return getLocalBounds().toFloat().reduced (8.0f, 8.0f); }
    juce::Point<float> toScreen (juce::Point<float> p) const;
    juce::Point<float> fromScreen (juce::Point<float> s) const;
    int hit (juce::Point<float> s) const;
    PsyMiniProcessor& proc;
    int dragIndex = -1;
};

class LfoCard : public juce::Component
{
public:
    explicit LfoCard (PsyMiniProcessor& p);
    void paint (juce::Graphics&) override;
    void resized() override;
    void select (int i);
    void refresh();
    LfoEditor editor;
private:
    PsyMiniProcessor& proc;
    juce::TextButton tabs[3];
    std::vector<std::unique_ptr<KnobUnit>> units;          // per lfo: type, rate, div, mode
    std::vector<std::unique_ptr<ToggleUnit>> toggles;      // per lfo: sync, step
    juce::TextButton shapes[6];
    juce::ComboBox gridBox;
    int sel = 0;
};

//==============================================================================
class ScopeView : public juce::Component
{
public:
    explicit ScopeView (PsyMiniProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
private:
    PsyMiniProcessor& proc;
    std::vector<float> buf = std::vector<float> (4096);
    std::vector<float> peaks = std::vector<float> (ScopeBuffer::peakSize);
};

class StepEditor : public juce::Component
{
public:
    explicit StepEditor (PsyMiniProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
private:
    enum Row { NoteRow, GateRow, AccentRow, TieRow, ProbRow, LaneRow, NoRow };
    juce::Rectangle<float> rowArea (int row) const;
    int rowAt (float y) const;
    int stepAt (float x) const;
    void edit (const juce::MouseEvent&, bool first);
    PsyMiniProcessor& proc;
    int dragRow = NoRow, paintValue = 0;
    static constexpr float labelW = 74.0f;
};
