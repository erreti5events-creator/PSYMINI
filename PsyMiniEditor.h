#pragma once
#include "PsyComponents.h"

class PsyMiniEditor : public juce::AudioProcessorEditor,
                      public juce::DragAndDropContainer,
                      private juce::Timer
{
public:
    explicit PsyMiniEditor (PsyMiniProcessor&);
    ~PsyMiniEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void setPage (int page);

    void dragOperationStarted (const juce::DragAndDropTarget::SourceDetails&) override;
    void dragOperationEnded (const juce::DragAndDropTarget::SourceDetails&) override;

private:
    void timerCallback() override;
    void refreshPresetBox();
    void updateModCache (bool force);
    KnobUnit& knob (int page, const juce::String& id, const juce::String& label);
    ToggleUnit& toggle (int page, const juce::String& id, const juce::String& label);
    void own (int page, juce::Component& c);
    void repaintKnobs();

    PsyMiniProcessor& proc;
    PsyLookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };

    std::map<juce::String, std::unique_ptr<KnobUnit>> knobs;
    std::map<juce::String, std::unique_ptr<ToggleUnit>> toggles;
    std::vector<std::unique_ptr<juce::Component>> owned;
    std::vector<std::pair<int, juce::Component*>> pageComps;
    int page = 0;

    juce::TextButton tabs[4];
    juce::ComboBox presetBox;
    juce::TextButton prevPreset { "<" }, nextPreset { ">" }, savePreset { "SAVE" };
    int lastPresetCounter = -1;
    juce::int64 lastModHash = 0;

    std::vector<std::unique_ptr<ModChip>> chips;
    std::unique_ptr<OscCard> oscCards[3];
    EnvCard envCard;
    LfoCard lfoCard;
    ScopeView scope;
    StepEditor stepEditor;
    juce::TextButton rndAll { "RANDOM" }, rndNotes { "RND NOTES" }, mutateBtn { "MUTATE" }, shiftL { "<<" }, shiftR { ">>" }, clearBtn { "CLEAR" };

    // matrice
    std::vector<std::unique_ptr<ComboUnit>> mmSrc, mmDst;
    std::vector<std::unique_ptr<juce::Slider>> mmAmt;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> mmAtt;
    std::vector<std::unique_ptr<juce::TextButton>> mmDel;

    struct Card { int page; juce::String title; juce::Rectangle<int> r; };
    std::vector<Card> cards;
    std::vector<std::tuple<int, juce::String, juce::Rectangle<int>>> captions;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PsyMiniEditor)
};
