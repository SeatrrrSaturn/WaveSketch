#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"

//==============================================================================
/** The drawing surface: one 2048-point cycle, editable with the mouse. */
class WaveCanvas : public juce::Component
{
public:
    WaveCanvas();

    void setData (int slotIndex, const float* data, int size);
    const std::vector<float>& getData() const { return samples; }
    int getSlot() const { return currentSlot; }

    void clearWave();
    void smoothWave();
    void normaliseWave();
    void reverseWave();

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;

    std::function<void()> onBeginEdit;
    std::function<void()> onEdit;
    std::function<void()> onEditFinished;

private:
    std::vector<float> samples;
    int currentSlot = 0;

    bool dragging = false;
    bool erasing = false;
    float lastX = 0.0f, lastY = 0.0f;
    juce::Point<float> cursor;

    int   indexForX (float x) const;
    float valueForY (float y) const;
    void  paintSegment (float x0, float y0, float x1, float y1);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WaveCanvas)
};

//==============================================================================
/** Rolling oscilloscope fed by the processor's lock-free sample FIFO. */
class ScopeDisplay : public juce::Component,
                     private juce::Timer
{
public:
    explicit ScopeDisplay (WaveSketchProcessor& p);
    ~ScopeDisplay() override;

    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;

    WaveSketchProcessor& proc;
    std::vector<float> history;
    std::vector<float> chunk;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ScopeDisplay)
};
