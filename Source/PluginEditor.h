#pragma once
#include "PluginProcessor.h"

class MemphisEditor : public juce::AudioProcessorEditor,
                      public juce::FileDragAndDropTarget
{
public:
    explicit MemphisEditor (MemphisProcessor&);
    ~MemphisEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int x, int y) override;

private:
    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;

    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<SliderAtt> att;
    };

    void initKnob (Knob&, const juce::String& name, const juce::String& suffix = {});
    void placeKnob (Knob&, juce::Rectangle<int>);
    void selectPad (int);
    void refreshPads();
    void rebuildPadAttachments();

    juce::LookAndFeel_V4 laf;
    MemphisProcessor& proc;
    int selected = 0;

    std::array<juce::TextButton, MemphisProcessor::numPads> padButtons;
    std::array<bool, MemphisProcessor::numPads> padDown {};
    juce::TextButton loadButton { "Carregar sample no pad" };
    std::unique_ptr<juce::FileChooser> chooser;

    Knob kTune, kDecay, kLevel, kPan, kChoke;
    Knob kBits, kRate, kDrive, kCut, kMaster;
    juce::ToggleButton btnRev { "Reverse" }, btnGate { "Gate" };
    std::unique_ptr<ButtonAtt> attRev, attGate;

    juce::Rectangle<int> padHeader, globalHeader;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MemphisEditor)
};
