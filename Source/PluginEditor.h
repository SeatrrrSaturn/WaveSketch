#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "SketchLookAndFeel.h"
#include "WaveCanvas.h"

//==============================================================================
class WaveSketchEditor : public juce::AudioProcessorEditor,
                         private juce::AudioProcessorValueTreeState::Listener,
                         private juce::Timer
{
public:
    explicit WaveSketchEditor (WaveSketchProcessor&);
    ~WaveSketchEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    void parameterChanged (const juce::String& id, float newValue) override;
    void timerCallback() override;

    void buildKnobs();
    void layoutKnobs();
    void drawPanel (juce::Graphics&, juce::Rectangle<int>, const juce::String& title);

    void syncCanvas();
    void applyCanvas (bool force);
    void pushUndo (int slot);
    void undoLastEdit();
    void applyShape (int shapeType);
    void setRadioState (juce::OwnedArray<juce::TextButton>& group, int selected);

    juce::TextButton* addButton (juce::OwnedArray<juce::TextButton>& group,
                                 const juce::String& text, int radioGroup, bool toggle);

    LabelledKnob* addKnob (const char* paramId, const juce::String& label,
                           juce::Colour accent, bool bipolar,
                           std::function<juce::String (double)> formatter = {});

    WaveSketchProcessor& proc;

    ScopeDisplay scope;
    SketchLAF laf;

    WaveCanvas canvas;
    juce::ComboBox presetBox;

    juce::OwnedArray<juce::TextButton> slotButtons;
    juce::OwnedArray<juce::TextButton> shapeButtons;
    juce::OwnedArray<juce::TextButton> editButtons;
    juce::OwnedArray<juce::TextButton> filterModeButtons;
    juce::OwnedArray<juce::TextButton> lfoTargetButtons;

    juce::OwnedArray<LabelledKnob> knobs;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::SliderAttachment> attachments;

    LabelledKnob *kMorph = nullptr;
    LabelledKnob *kUnison = nullptr, *kDetune = nullptr, *kSpread = nullptr;
    LabelledKnob *kSub = nullptr, *kPitch = nullptr;
    LabelledKnob *kCutoff = nullptr, *kReso = nullptr, *kEnvAmt = nullptr;
    LabelledKnob *kKeytrack = nullptr, *kDrive = nullptr;
    LabelledKnob *kAttack = nullptr, *kDecay = nullptr, *kSustain = nullptr, *kRelease = nullptr;
    LabelledKnob *kLfoRate = nullptr, *kLfoDepth = nullptr, *kLevel = nullptr;

    int currentSlot = 0;
    std::vector<std::vector<float>> undoStacks[WaveSketchProcessor::kSlots];

    double lastApplyMs = 0.0;
    int displayedVoices = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WaveSketchEditor)
};
