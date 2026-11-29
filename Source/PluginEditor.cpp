#include "PluginEditor.h"
#include "WaveShapes.h"

//==============================================================================
namespace
{
    juce::String fmtHz (double v)
    {
        if (v >= 1000.0)
            return juce::String (v / 1000.0, 2) + " kHz";
        return juce::String ((int) std::round (v)) + " Hz";
    }

    juce::String fmtTime (double v)
    {
        if (v < 1.0)
            return juce::String ((int) std::round (v * 1000.0)) + " ms";
        return juce::String (v, 2) + " s";
    }

    juce::String fmtPct (double v)   { return juce::String ((int) std::round (v * 100.0)) + " %"; }
    juce::String fmtInt (double v)   { return juce::String ((int) std::round (v)); }
    juce::String fmtCents (double v) { return juce::String ((int) std::round (v)) + " ct"; }
    juce::String fmtSemis (double v)
    {
        const int n = (int) std::round (v);
        return (n > 0 ? "+" : "") + juce::String (n) + " st";
    }
}

//==============================================================================
WaveSketchEditor::WaveSketchEditor (WaveSketchProcessor& p)
    : AudioProcessorEditor (p), proc (p), scope (p)
{
    setLookAndFeel (&laf);
    juce::LookAndFeel::setDefaultLookAndFeel (&laf);

    addAndMakeVisible (canvas);
    addAndMakeVisible (scope);

    canvas.onBeginEdit   = [this]
    {
        pushUndo (currentSlot);
        // whatever you draw is what you hear: snap the morph to the edited slot
        if (auto* m = proc.apvts.getParameter (pid::morph))
            m->setValueNotifyingHost (m->convertTo0to1 ((float) currentSlot / 3.0f));
    };
    canvas.onEdit        = [this] { applyCanvas (false); };
    canvas.onEditFinished = [this] { applyCanvas (true); };

    // ---- preset box -------------------------------------------------------
    presetBox.addItemList (WaveSketchProcessor::getFactoryPresetNames(), 1);
    presetBox.setSelectedItemIndex (0, juce::dontSendNotification);
    addAndMakeVisible (presetBox);
    presetBox.onChange = [this]
    {
        const int idx = presetBox.getSelectedItemIndex();
        if (idx >= 0)
        {
            proc.applyFactoryPreset (idx);
            syncCanvas();
            repaint();
        }
    };

    // ---- slot buttons -----------------------------------------------------
    const juce::String slotNames[4] { "A", "B", "C", "D" };
    for (int i = 0; i < 4; ++i)
    {
        auto* b = addButton (slotButtons, slotNames[i], 101, true);
        b->setTooltip ("Wave slot " + slotNames[i]);
        b->onClick = [this, i]
        {
            currentSlot = i;
            syncCanvas();
            // make the edited slot the one you actually hear
            if (auto* m = proc.apvts.getParameter (pid::morph))
                m->setValueNotifyingHost (m->convertTo0to1 ((float) i / 3.0f));
            repaint();
        };
    }

    // ---- shape buttons ----------------------------------------------------
    static const int shapeTypes[6] { shapes::sine, shapes::triangle, shapes::saw,
                                     shapes::square, shapes::pulse, shapes::noise };
    for (int i = 0; i < 6; ++i)
    {
        auto* b = addButton (shapeButtons, shapes::name (shapeTypes[i]), 0, false);
        b->onClick = [this, i] { applyShape (shapeTypes[i]); };
    }

    // ---- edit buttons -----------------------------------------------------
    static const char* editNames[5] { "SMOOTH", "NORMALISE", "REVERSE", "CLEAR", "UNDO" };
    for (int i = 0; i < 5; ++i)
    {
        auto* b = addButton (editButtons, editNames[i], 0, false);
        b->onClick = [this, i]
        {
            switch (i)
            {
                case 0: pushUndo (currentSlot); canvas.smoothWave(); break;
                case 1: pushUndo (currentSlot); canvas.normaliseWave(); break;
                case 2: pushUndo (currentSlot); canvas.reverseWave(); break;
                case 3: pushUndo (currentSlot); canvas.clearWave(); break;
                default: undoLastEdit(); break;
            }
        };
    }

    // ---- filter mode ------------------------------------------------------
    static const char* modeNames[3] { "LP", "BP", "HP" };
    for (int i = 0; i < 3; ++i)
    {
        auto* b = addButton (filterModeButtons, modeNames[i], 201, true);
        b->onClick = [this, i]
        {
            if (auto* p = proc.apvts.getParameter (pid::ftype))
                p->setValueNotifyingHost (p->convertTo0to1 ((float) i));
        };
    }

    // ---- lfo targets ------------------------------------------------------
    static const char* targetNames[3] { "PITCH", "CUT", "AMP" };
    for (int i = 0; i < 3; ++i)
    {
        auto* b = addButton (lfoTargetButtons, targetNames[i], 202, true);
        b->onClick = [this, i]
        {
            if (auto* p = proc.apvts.getParameter (pid::lfoTarget))
                p->setValueNotifyingHost (p->convertTo0to1 ((float) i));
        };
    }

    buildKnobs();
    syncCanvas();

    proc.apvts.addParameterListener (pid::ftype, this);
    proc.apvts.addParameterListener (pid::lfoTarget, this);

    slotButtons[0]->setToggleState (true, juce::dontSendNotification);
    setRadioState (filterModeButtons, (int) proc.apvts.getRawParameterValue (pid::ftype)->load());
    setRadioState (lfoTargetButtons, (int) proc.apvts.getRawParameterValue (pid::lfoTarget)->load());

    startTimerHz (8);
    setResizable (false, false);
    setSize (1120, 736);
}

WaveSketchEditor::~WaveSketchEditor()
{
    stopTimer();
    proc.apvts.removeParameterListener (pid::ftype, this);
    proc.apvts.removeParameterListener (pid::lfoTarget, this);
    juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
    setLookAndFeel (nullptr);
}

//==============================================================================
juce::TextButton* WaveSketchEditor::addButton (juce::OwnedArray<juce::TextButton>& group,
                                               const juce::String& text, int radioGroup, bool toggle)
{
    auto* b = group.add (new juce::TextButton (text));
    b->setClickingTogglesState (toggle);
    if (radioGroup > 0)
        b->setRadioGroupId (radioGroup);
    addAndMakeVisible (b);
    return b;
}

LabelledKnob* WaveSketchEditor::addKnob (const char* paramId, const juce::String& label,
                                         juce::Colour accent, bool bipolar,
                                         std::function<juce::String (double)> formatter)
{
    auto* k = knobs.add (new LabelledKnob (label, accent, bipolar, std::move (formatter)));
    addAndMakeVisible (k);
    attachments.add (new juce::AudioProcessorValueTreeState::SliderAttachment (proc.apvts, paramId, k->slider));
    return k;
}

void WaveSketchEditor::buildKnobs()
{
    kUnison   = addKnob (pid::unison,  "UNISON", sk::accent, false, fmtInt);
    kDetune   = addKnob (pid::detune,  "DETUNE", sk::accent, false, fmtCents);
    kSpread   = addKnob (pid::spread,  "SPREAD", sk::accent, false, fmtPct);
    kSub      = addKnob (pid::sub,     "SUB",    sk::accent, false, fmtPct);
    kPitch    = addKnob (pid::pitch,   "PITCH",  sk::accent, true,  fmtSemis);

    kCutoff   = addKnob (pid::cutoff,   "CUTOFF",  sk::second, false, fmtHz);
    kReso     = addKnob (pid::reso,     "RESO",    sk::second, false, fmtPct);
    kEnvAmt   = addKnob (pid::fenv,     "ENV AMT", sk::second, false, fmtPct);
    kKeytrack = addKnob (pid::keytrack, "KEY TRK", sk::second, false, fmtPct);
    kDrive    = addKnob (pid::drive,    "DRIVE",   sk::second, false, fmtPct);

    kAttack   = addKnob (pid::attack,  "ATTACK",  sk::accent, false, fmtTime);
    kDecay    = addKnob (pid::decay,   "DECAY",   sk::accent, false, fmtTime);
    kSustain  = addKnob (pid::sustain, "SUSTAIN", sk::accent, false, fmtPct);
    kRelease  = addKnob (pid::release, "RELEASE", sk::accent, false, fmtTime);

    kLfoRate  = addKnob (pid::lfoRate,  "RATE",  sk::second, false, [](double v) { return juce::String (v, 2) + " Hz"; });
    kLfoDepth = addKnob (pid::lfoDepth, "DEPTH", sk::second, false, fmtPct);

    kLevel    = addKnob (pid::level, "LEVEL", sk::accent, false, fmtPct);
    kMorph    = addKnob (pid::morph, "MORPH", sk::accent, false, fmtPct);
}

//==============================================================================
void WaveSketchEditor::resized()
{
    presetBox.setBounds (916, 17, 180, 24);

    canvas.setBounds (26, 96, 676, 258);
    scope.setBounds (26, 400, 1068, 60);

    // tools panel -----------------------------------------------------------
    for (int i = 0; i < 4; ++i)
        slotButtons[i]->setBounds (734 + i * 92, 98, 84, 26);

    for (int i = 0; i < 6; ++i)
    {
        const int col = i % 3;
        const int row = i / 3;
        shapeButtons[i]->setBounds (734 + col * 123, 150 + row * 32, 114, 26);
    }

    for (int i = 0; i < 5; ++i)
        editButtons[i]->setBounds (734 + i * 73, 236, 65, 24);

    kMorph->setBounds (734, 264, 86, 90);

    // knob rows -------------------------------------------------------------
    for (int i = 0; i < 5; ++i)
    {
        LabelledKnob* order[5] { kUnison, kDetune, kSpread, kSub, kPitch };
        order[i]->setBounds (26 + i * 55, 516, 55, 94);
    }

    LabelledKnob* filterKnobs[5] { kCutoff, kReso, kEnvAmt, kKeytrack, kDrive };
    for (int i = 0; i < 5; ++i)
        filterKnobs[i]->setBounds (334 + i * 60, 516, 60, 94);

    LabelledKnob* ampKnobs[4] { kAttack, kDecay, kSustain, kRelease };
    for (int i = 0; i < 4; ++i)
        ampKnobs[i]->setBounds (668 + i * 55, 516, 55, 94);

    kLfoRate->setBounds (920, 516, 86, 84);
    kLfoDepth->setBounds (920, 600, 86, 84);
    for (int i = 0; i < 3; ++i)
        lfoTargetButtons[i]->setBounds (920 + i * 30, 690, 26, 20);

    for (int i = 0; i < 3; ++i)
        filterModeButtons[i]->setBounds (334 + i * 104, 618, 94, 22);

    kLevel->setBounds (1038, 516, 56, 96);
}

//==============================================================================
void WaveSketchEditor::drawPanel (juce::Graphics& g, juce::Rectangle<int> area, const juce::String& title)
{
    auto r = area.toFloat();
    g.setColour (sk::panel);
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (sk::border);
    g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 1.0f);

    g.setColour (sk::accent.withAlpha (0.85f));
    g.fillRect (area.getX() + 12, area.getY() + 15, 2, 9);

    sk::drawTracked (g, title, juce::Font (juce::FontOptions{}.withHeight (9.6f)),
                     sk::dim, { (float) area.getX() + 20.0f, (float) area.getY() + 11.0f,
                                (float) area.getWidth() - 32.0f, 16.0f },
                     juce::Justification::centredLeft, 1.4f);
}

void WaveSketchEditor::paint (juce::Graphics& g)
{
    juce::ColourGradient bgGrad (juce::Colour (0xff101319), getWidth() * 0.5f, 0.0f,
                                 juce::Colour (0xff0a0b0e), getWidth() * 0.5f, (float) getHeight(), false);
    g.setGradientFill (bgGrad);
    g.fillRect (getLocalBounds().toFloat());

    // ---- header -----------------------------------------------------------
    {
        juce::Path logo;
        for (int i = 0; i <= 36; ++i)
        {
            const float x = 18.0f + (float) i;
            const float y = 27.0f - std::sin ((float) i / 36.0f * juce::MathConstants<float>::twoPi * 1.5f) * 7.0f;
            if (i == 0) logo.startNewSubPath (x, y);
            else        logo.lineTo (x, y);
        }
        g.setColour (sk::accent.withAlpha (0.22f));
        g.strokePath (logo, juce::PathStrokeType (3.0f));
        g.setColour (sk::accent);
        g.strokePath (logo, juce::PathStrokeType (1.2f));
    }

    sk::drawTracked (g, "WAVESKETCH", juce::Font (juce::FontOptions{}.withHeight (24.0f).withStyle ("Bold")),
                     sk::text, { 62.0f, 6.0f, 420.0f, 30.0f },
                     juce::Justification::centredLeft, 3.4f);

    sk::drawTracked (g, "DRAWABLE WAVETABLE SYNTHESIZER",
                     juce::Font (juce::FontOptions{}.withHeight (8.8f)),
                     juce::Colour (0xff7d8694),
                     { 63.0f, 34.0f, 460.0f, 14.0f }, juce::Justification::centredLeft, 2.2f);

    sk::drawTracked (g, "V1.0.0  /  SEATER SATURN", juce::Font (juce::FontOptions{}.withHeight (8.8f)),
                     sk::dim, { 900.0f, 34.0f, 206.0f, 14.0f },
                     juce::Justification::right, 1.4f);

    sk::drawTracked (g, "PRESET", juce::Font (juce::FontOptions{}.withHeight (8.8f)),
                     sk::dim, { 866.0f, 17.0f, 44.0f, 24.0f },
                     juce::Justification::centredRight, 1.2f);

    g.setColour (sk::border);
    g.drawLine (0.0f, 54.0f, (float) getWidth(), 54.0f, 1.0f);

    // ---- panels -----------------------------------------------------------
    drawPanel (g, { 14, 62, 700, 304 }, "CYCLE EDITOR  /  SLOT " + juce::String ("ABCD").substring (currentSlot, currentSlot + 1));
    sk::drawTracked (g, "2048 PTS  /  11 MIP LEVELS", juce::Font (juce::FontOptions{}.withHeight (8.6f)),
                     juce::Colour (0xff59616f), { 590.0f, 73.0f, 100.0f, 14.0f },
                     juce::Justification::right, 0.8f);

    drawPanel (g, { 722, 62, 384, 304 }, "WAVE SLOTS");

    sk::drawTracked (g, "SHAPES", juce::Font (juce::FontOptions{}.withHeight (8.8f)),
                     sk::dim, { 734.0f, 132.0f, 200.0f, 14.0f },
                     juce::Justification::centredLeft, 1.4f);
    sk::drawTracked (g, "EDIT BUFFER", juce::Font (juce::FontOptions{}.withHeight (8.8f)),
                     sk::dim, { 734.0f, 218.0f, 200.0f, 14.0f },
                     juce::Justification::centredLeft, 1.4f);

    sk::drawTracked (g, "LEFT DRAG: DRAW", juce::Font (juce::FontOptions{}.withHeight (8.4f)),
                     juce::Colour (0xff59616f), { 832.0f, 276.0f, 262.0f, 13.0f },
                     juce::Justification::centredLeft, 0.8f);
    sk::drawTracked (g, "RIGHT DRAG: ERASE", juce::Font (juce::FontOptions{}.withHeight (8.4f)),
                     juce::Colour (0xff59616f), { 832.0f, 292.0f, 262.0f, 13.0f },
                     juce::Justification::centredLeft, 0.8f);
    sk::drawTracked (g, "EDITS APPLY LIVE", juce::Font (juce::FontOptions{}.withHeight (8.4f)),
                     juce::Colour (0xff59616f), { 832.0f, 308.0f, 262.0f, 13.0f },
                     juce::Justification::centredLeft, 0.8f);

    drawPanel (g, { 14, 376, 1092, 100 }, "OUTPUT");
    sk::drawTracked (g, "STEREO  /  POST FILTER", juce::Font (juce::FontOptions{}.withHeight (8.6f)),
                     juce::Colour (0xff59616f), { 970.0f, 387.0f, 112.0f, 14.0f },
                     juce::Justification::right, 0.8f);

    drawPanel (g, { 14, 486, 300, 238 }, "OSC");
    drawPanel (g, { 322, 486, 326, 238 }, "FILTER");
    drawPanel (g, { 656, 486, 244, 238 }, "AMP ENV");
    drawPanel (g, { 908, 486, 110, 238 }, "LFO");
    drawPanel (g, { 1026, 486, 84, 238 }, "MASTER");

    sk::drawTracked (g, "POLY 16  /  VELOCITY SENSITIVE", juce::Font (juce::FontOptions{}.withHeight (8.4f)),
                     juce::Colour (0xff565e6c), { 670.0f, 620.0f, 220.0f, 14.0f },
                     juce::Justification::centredLeft, 0.6f);

    sk::drawTracked (g, juce::String (displayedVoices) + " VOICES", juce::Font (juce::FontOptions{}.withHeight (8.6f)),
                     juce::Colour (0xff565e6c), { 1032.0f, 622.0f, 72.0f, 14.0f },
                     juce::Justification::centred, 0.8f);
}

//==============================================================================
void WaveSketchEditor::syncCanvas()
{
    canvas.setData (currentSlot, proc.getSlotWave (currentSlot), WaveSketchProcessor::kTableSize);
}

void WaveSketchEditor::applyCanvas (bool force)
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    if (! force && now - lastApplyMs < 45.0)
        return;

    lastApplyMs = now;
    proc.setSlotWave (currentSlot, canvas.getData().data(),
                      (int) canvas.getData().size());
}

void WaveSketchEditor::pushUndo (int slot)
{
    auto wave = proc.getSlotWave (slot);
    undoStacks[slot].push_back (std::vector<float> (wave, wave + WaveSketchProcessor::kTableSize));

    if (undoStacks[slot].size() > 24)
        undoStacks[slot].erase (undoStacks[slot].begin());
}

void WaveSketchEditor::undoLastEdit()
{
    auto& stack = undoStacks[currentSlot];
    if (stack.empty())
        return;

    auto& last = stack.back();
    canvas.setData (currentSlot, last.data(), (int) last.size());
    applyCanvas (true);
    stack.pop_back();
}

void WaveSketchEditor::applyShape (int shapeType)
{
    pushUndo (currentSlot);

    std::vector<float> temp ((size_t) WaveSketchProcessor::kTableSize, 0.0f);
    juce::Random rng (juce::Time::getMillisecondCounter());
    shapes::make (shapeType, temp.data(), (int) temp.size(), rng);

    canvas.setData (currentSlot, temp.data(), (int) temp.size());
    applyCanvas (true);
}

void WaveSketchEditor::setRadioState (juce::OwnedArray<juce::TextButton>& group, int selected)
{
    for (int i = 0; i < group.size(); ++i)
        group[i]->setToggleState (i == selected, juce::dontSendNotification);
}

//==============================================================================
void WaveSketchEditor::parameterChanged (const juce::String& id, float newValue)
{
    juce::Component::SafePointer<WaveSketchEditor> safe (this);

    juce::MessageManager::callAsync ([safe, id, newValue]
    {
        if (safe == nullptr)
            return;

        if (id == pid::ftype)
            safe->setRadioState (safe->filterModeButtons, (int) newValue);
        else if (id == pid::lfoTarget)
            safe->setRadioState (safe->lfoTargetButtons, (int) newValue);
    });
}

void WaveSketchEditor::timerCallback()
{
    const int voices = proc.getVoiceCount();
    if (voices != displayedVoices)
    {
        displayedVoices = voices;
        repaint (1026, 486, 84, 238);
    }
}

bool WaveSketchEditor::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress ('z', juce::ModifierKeys::commandModifier, 0))
    {
        undoLastEdit();
        return true;
    }
    return false;
}
