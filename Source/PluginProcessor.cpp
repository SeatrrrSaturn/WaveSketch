#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "WaveShapes.h"
#include <cstdio>

//==============================================================================
namespace
{
    void setParam (juce::AudioProcessorValueTreeState& s, const char* id, float value)
    {
        if (auto* p = s.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
    }

    juce::NormalisableRange<float> skewRange (float lo, float hi, float skew)
    {
        return { lo, hi, 0.0f, skew };
    }
}

//==============================================================================
SketchVoice::SketchVoice (WaveSketchProcessor& p)
    : proc (p)
{
    for (auto& g : gainL) g = 0.707f;
    for (auto& g : gainR) g = 0.707f;
}

void SketchVoice::startNote (int midiNoteNumber, float velocity,
                             juce::SynthesiserSound*, int)
{
    currentMidiNote = midiNoteNumber;
    noteFreq = (float) juce::MidiMessage::getMidiNoteInHertz (midiNoteNumber);
    velocityGain = juce::jlimit (0.05f, 1.0f, velocity);

    auto& P = proc.voiceParams;
    for (int i = 0; i < maxUnison; ++i)
    {
        phase[i] = proc.rng.nextFloat();
        oscLevel[i] = 0;
        oscLevelMix[i] = 0.0f;
    }

    subPhase = 0.0f;
    lfoPhase = proc.rng.nextFloat();

    filterL.reset();
    filterR.reset();
    filterTick = 0;
    cutoffSm = juce::jlimit (20.0f, 18000.0f, P.cutoff);
    cutoffTarget = cutoffSm;

    ampEnv.setSampleRate (getSampleRate());
    ampEnv.setParameters ({ P.attack, P.decay, P.sustain, P.release });
    ampEnv.noteOn();
}

void SketchVoice::stopNote (float, bool allowTailOff)
{
    if (allowTailOff)
    {
        ampEnv.noteOff();
    }
    else
    {
        ampEnv.reset();
        clearCurrentNote();
        currentMidiNote = -1;
    }
}

//==============================================================================
void SketchVoice::renderNextBlock (juce::AudioBuffer<float>& out, int startSample, int numSamples)
{
    if (currentMidiNote < 0 || ! ampEnv.isActive())
        return;

    auto& P = proc.voiceParams;

    ampEnv.setParameters ({ P.attack, P.decay, P.sustain, P.release });

    const WaveTable* tableA = proc.blockTables[0].get();
    if (tableA == nullptr)
        return;

    const float morph = juce::jlimit (0.0f, 1.0f, P.morph) * 3.0f;
    const int slotA = juce::jlimit (0, 2, (int) morph);
    const float slotMix = juce::jlimit (0.0f, 1.0f, morph - (float) slotA);
    const WaveTable* tA = proc.blockTables[slotA].get();
    const WaveTable* tB = proc.blockTables[juce::jmin (WaveSketchProcessor::kSlots - 1, slotA + 1)].get();
    const bool blendSlots = slotMix > 0.002f && tB != nullptr;

    const int numUni = (int) juce::jlimit (1.0f, 8.0f, P.unison);
    const float baseFreq = noteFreq * std::pow (2.0f, P.pitch / 12.0f);
    const float invSr = 1.0f / (float) getSampleRate();

    const float srHz = juce::jmax (8000.0f, (float) getSampleRate());

    for (int u = 0; u < numUni; ++u)
    {
        const float off = numUni > 1 ? (2.0f * (float) u / (float) (numUni - 1) - 1.0f) : 0.0f;
        oscFreq[u] = baseFreq * std::pow (2.0f, off * P.detune / 1200.0f);
        oscLevel[u] = WaveTable::levelFor (oscFreq[u], srHz);
        oscLevelMix[u] = WaveTable::levelMixFor (oscFreq[u], srHz);

        const float pan = off * P.spread;
        gainL[u] = std::sqrt (0.5f * (1.0f - pan));
        gainR[u] = std::sqrt (0.5f * (1.0f + pan));
    }

    const float uniNorm = 1.0f / std::sqrt ((float) numUni);
    const float keyFactor = std::pow (2.0f, (float) (currentMidiNote - 60) / 12.0f * P.keytrack);
    const float baseCutoff = P.cutoff * keyFactor;
    cutoffTarget = juce::jlimit (20.0f, 18000.0f, baseCutoff);

    const int numChans = out.getNumChannels();
    const float twoPi = juce::MathConstants<float>::twoPi;
    const int lfoTarget = (int) P.lfoTarget;

    for (int i = 0; i < numSamples; ++i)
    {
        const float env = ampEnv.getNextSample();

        lfoPhase += P.lfoRate * invSr;
        lfoPhase -= std::floor (lfoPhase);
        const float lfo = std::sin (twoPi * lfoPhase);

        const float pitchMod = lfoTarget == 0 ? (1.0f + lfo * P.lfoDepth * 0.115f) : 1.0f;

        float monoL = 0.0f, monoR = 0.0f;

        for (int u = 0; u < numUni; ++u)
        {
            phase[u] += oscFreq[u] * pitchMod * invSr;
            phase[u] -= std::floor (phase[u]);

            const int lv = oscLevel[u];
            const float lm = oscLevelMix[u];
            const float s = blendSlots
                ? tA->readBlend (lv, lm, phase[u]) * (1.0f - slotMix)
                    + tB->readBlend (lv, lm, phase[u]) * slotMix
                : tA->readBlend (lv, lm, phase[u]);

            monoL += s * gainL[u];
            monoR += s * gainR[u];
        }

        monoL *= uniNorm;
        monoR *= uniNorm;

        if (P.subLevel > 0.001f)
        {
            subPhase += baseFreq * 0.5f * invSr;
            subPhase -= std::floor (subPhase);
            const float sub = std::sin (twoPi * subPhase) * P.subLevel;
            monoL += sub * 0.7f;
            monoR += sub * 0.7f;
        }

        if (++filterTick >= 16)
        {
            filterTick = 0;
            cutoffSm += (cutoffTarget - cutoffSm) * 0.12f;

            float fc = cutoffSm * (1.0f + P.filterEnv * 8.0f * env);
            if (lfoTarget == 1)
                fc *= std::exp2 (lfo * P.lfoDepth * 1.6f);

            fc = juce::jlimit (20.0f, 18000.0f, fc);
            filterL.setCoeffs (fc, (float) getSampleRate(), P.resonance);
            filterR.setCoeffs (fc, (float) getSampleRate(), P.resonance);
        }

        float yL = filterL.process (monoL, P.filterMode);
        float yR = filterR.process (monoR, P.filterMode);

        if (P.drive > 0.001f)
        {
            const float g = 1.0f + P.drive * 3.0f;
            const float comp = 1.0f / (1.0f + P.drive * 1.2f);
            yL = std::tanh (yL * g) * comp;
            yR = std::tanh (yR * g) * comp;
        }

        float trem = 1.0f;
        if (lfoTarget == 2)
            trem = 1.0f - P.lfoDepth * 0.5f * (1.0f - lfo);

        const float gain = env * velocityGain * trem;

        if (numChans >= 2)
        {
            out.addSample (0, startSample + i, yL * gain);
            out.addSample (1, startSample + i, yR * gain);
        }
        else if (numChans == 1)
        {
            out.addSample (0, startSample + i, 0.5f * (yL + yR) * gain);
        }
    }

    if (! ampEnv.isActive())
    {
        clearCurrentNote();
        currentMidiNote = -1;
    }
}

//==============================================================================
WaveSketchProcessor::WaveSketchProcessor()
    : AudioProcessor (BusesProperties()
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "WAVESKETCH", createParameterLayout())
{
    scopeData.assign ((size_t) scopeSize, 0.0f);

    writeDefaultTables();

    for (int i = 0; i < kNumVoices; ++i)
        synth.addVoice (new SketchVoice (*this));

    synth.addSound (new SketchSound());
    synth.setNoteStealingEnabled (true);
}

WaveSketchProcessor::~WaveSketchProcessor() = default;

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout WaveSketchProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    auto addFloat = [&] (const char* id, const char* name,
                         juce::NormalisableRange<float> range, float def, const char* suffix = "")
    {
        layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 },
                                                                 name, range, def, suffix));
    };

    addFloat (pid::morph, "Morph", { 0.0f, 1.0f }, 0.0f);
    addFloat (pid::unison, "Unison", { 1.0f, 8.0f, 1.0f }, 1.0f);
    addFloat (pid::detune, "Detune", { 0.0f, 40.0f }, 8.0f, " ct");
    addFloat (pid::spread, "Spread", { 0.0f, 1.0f }, 0.35f);
    addFloat (pid::sub, "Sub", { 0.0f, 1.0f }, 0.0f);
    addFloat (pid::pitch, "Pitch", { -24.0f, 24.0f, 1.0f }, 0.0f, " st");

    addFloat (pid::cutoff, "Cutoff", skewRange (20.0f, 16000.0f, 0.35f), 5000.0f, " Hz");
    addFloat (pid::reso, "Reso", { 0.0f, 1.0f }, 0.25f);
    addFloat (pid::fenv, "Env Amt", { 0.0f, 1.0f }, 0.15f);
    addFloat (pid::keytrack, "Key Trk", { 0.0f, 1.0f }, 0.3f);
    addFloat (pid::drive, "Drive", { 0.0f, 1.0f }, 0.05f);

    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { pid::ftype, 1 }, "Filter Type",
        juce::StringArray { "LP", "BP", "HP" }, 0));

    addFloat (pid::attack, "Attack", skewRange (0.002f, 4.0f, 0.4f), 0.02f, " s");
    addFloat (pid::decay, "Decay", skewRange (0.005f, 4.0f, 0.4f), 0.25f, " s");
    addFloat (pid::sustain, "Sustain", { 0.0f, 1.0f }, 0.7f);
    addFloat (pid::release, "Release", skewRange (0.005f, 6.0f, 0.4f), 0.35f, " s");

    addFloat (pid::lfoRate, "Rate", skewRange (0.05f, 15.0f, 0.5f), 1.5f, " Hz");
    addFloat (pid::lfoDepth, "Depth", { 0.0f, 1.0f }, 0.0f);

    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { pid::lfoTarget, 1 }, "LFO Target",
        juce::StringArray { "PITCH", "CUTOFF", "AMP" }, 1));

    addFloat (pid::level, "Level", { 0.0f, 1.0f }, 0.8f);

    return layout;
}

//==============================================================================
void WaveSketchProcessor::writeDefaultTables()
{
    shapes::make (shapes::sine,     rawWaves[0], kTableSize, rng);
    shapes::make (shapes::triangle, rawWaves[1], kTableSize, rng);
    shapes::make (shapes::saw,      rawWaves[2], kTableSize, rng);
    shapes::make (shapes::square,   rawWaves[3], kTableSize, rng);

    for (int s = 0; s < kSlots; ++s)
        rebuildSlot (s);
}

void WaveSketchProcessor::rebuildSlot (int slot)
{
    auto table = new WaveTable();
    table->build (rawWaves[slot], kTableSize);

    {
        const juce::SpinLock::ScopedLockType lock (tableLock);
        tables[slot] = table;
    }
}

void WaveSketchProcessor::setSlotWave (int slot, const float* data, int numSamples)
{
    if (slot < 0 || slot >= kSlots)
        return;

    const int n = juce::jmin (numSamples, kTableSize);
    for (int i = 0; i < n; ++i)
        rawWaves[slot][i] = juce::jlimit (-1.0f, 1.0f, data[i]);

    rebuildSlot (slot);
}

//==============================================================================
void WaveSketchProcessor::prepareToPlay (double sampleRate, int)
{
    synth.setCurrentPlaybackSampleRate (sampleRate);

    masterLevel.reset (sampleRate, 0.02);
    masterLevel.setCurrentAndTargetValue (
        apvts.getRawParameterValue (pid::level)->load());
}

void WaveSketchProcessor::releaseResources()
{
    synth.allNotesOff (0, false);
}

bool WaveSketchProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo()
        || out == juce::AudioChannelSet::mono();
}

//==============================================================================
void WaveSketchProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();

    auto get = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };

    voiceParams.morph      = get (pid::morph);
    voiceParams.unison     = get (pid::unison);
    voiceParams.detune     = get (pid::detune);
    voiceParams.spread     = get (pid::spread);
    voiceParams.subLevel   = get (pid::sub);
    voiceParams.pitch      = get (pid::pitch);
    voiceParams.cutoff     = get (pid::cutoff);
    voiceParams.resonance  = get (pid::reso);
    voiceParams.filterEnv  = get (pid::fenv);
    voiceParams.keytrack   = get (pid::keytrack);
    voiceParams.drive      = get (pid::drive);
    voiceParams.filterMode = (int) get (pid::ftype);
    voiceParams.attack     = get (pid::attack);
    voiceParams.decay      = get (pid::decay);
    voiceParams.sustain    = get (pid::sustain);
    voiceParams.release    = get (pid::release);
    voiceParams.lfoRate    = get (pid::lfoRate);
    voiceParams.lfoDepth   = get (pid::lfoDepth);
    voiceParams.lfoTarget  = get (pid::lfoTarget);

    {
        const juce::SpinLock::ScopedLockType lock (tableLock);
        for (int s = 0; s < kSlots; ++s)
            blockTables[s] = tables[s];
    }

    synth.renderNextBlock (buffer, midi, 0, buffer.getNumSamples());

    masterLevel.setTargetValue (get (pid::level));
    const int numSamples = buffer.getNumSamples();
    const int numChans = buffer.getNumChannels();

    for (int i = 0; i < numSamples; ++i)
    {
        const float g = masterLevel.getNextValue();
        for (int ch = 0; ch < numChans; ++ch)
            buffer.getWritePointer (ch)[i] *= g;
    }

    if (scopeActive.load() && numChans >= 1)
    {
        int start1, size1, start2, size2;
        scopeFifo.prepareToWrite (numSamples, start1, size1, start2, size2);

        const float* l = buffer.getReadPointer (0);
        const float* r = numChans > 1 ? buffer.getReadPointer (1) : l;

        for (int i = 0; i < size1; ++i)
            scopeData[(size_t) (start1 + i)] = 0.5f * (l[i] + r[i]);
        for (int i = 0; i < size2; ++i)
            scopeData[(size_t) (start2 + i)] = 0.5f * (l[size1 + i] + r[size1 + i]);

        scopeFifo.finishedWrite (size1 + size2);
    }
}

void WaveSketchProcessor::readScope (std::vector<float>& dest)
{
    int start1, size1, start2, size2;
    const int ready = scopeFifo.getNumReady();
    scopeFifo.prepareToRead (ready, start1, size1, start2, size2);

    dest.resize ((size_t) (size1 + size2));
    for (int i = 0; i < size1; ++i)
        dest[(size_t) i] = scopeData[(size_t) (start1 + i)];
    for (int i = 0; i < size2; ++i)
        dest[(size_t) (size1 + i)] = scopeData[(size_t) (start2 + i)];

    scopeFifo.finishedRead (size1 + size2);
}

//==============================================================================
juce::AudioProcessorEditor* WaveSketchProcessor::createEditor()
{
    return new WaveSketchEditor (*this);
}

//==============================================================================
void WaveSketchProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();

    juce::ValueTree tableNode ("TABLES");
    juce::MemoryBlock blob ((size_t) kSlots * kTableSize * sizeof (float));
    auto* dst = static_cast<float*> (blob.getData());

    for (int s = 0; s < kSlots; ++s)
        std::copy (rawWaves[s], rawWaves[s] + kTableSize, dst + s * kTableSize);

    tableNode.setProperty ("data", juce::var (blob), nullptr);
    state.appendChild (tableNode, nullptr);

    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void WaveSketchProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return;

    auto state = juce::ValueTree::fromXml (*xml);
    if (! state.isValid())
        return;

    if (auto tableNode = state.getChildWithName ("TABLES"); tableNode.isValid())
    {
        if (auto* blob = tableNode.getProperty ("data").getBinaryData())
        {
            if ((int) blob->getSize() >= kSlots * kTableSize * (int) sizeof (float))
            {
                const auto* src = static_cast<const float*> (blob->getData());
                for (int s = 0; s < kSlots; ++s)
                {
                    std::copy (src + s * kTableSize, src + (s + 1) * kTableSize, rawWaves[s]);
                    rebuildSlot (s);
                }
            }
        }

        state.removeChild (tableNode, nullptr);
    }

    apvts.replaceState (state);
}

//==============================================================================
juce::StringArray WaveSketchProcessor::getFactoryPresetNames()
{
    return { "Init Sine", "Sketch Saw", "Rubber Bass", "Air Pad", "Glass Bell", "Noise Wash" };
}

void WaveSketchProcessor::applyFactoryPreset (int index)
{
    auto fill = [this] (int slot, int shapeType)
    {
        shapes::make (shapeType, rawWaves[slot], kTableSize, rng);
        rebuildSlot (slot);
    };

    // every preset starts from a sane set of slots
    fill (0, shapes::sine);
    fill (1, shapes::triangle);
    fill (2, shapes::saw);
    fill (3, shapes::soft);

    setParam (apvts, pid::morph, 0.0f);
    setParam (apvts, pid::unison, 1.0f);
    setParam (apvts, pid::detune, 8.0f);
    setParam (apvts, pid::spread, 0.35f);
    setParam (apvts, pid::sub, 0.0f);
    setParam (apvts, pid::pitch, 0.0f);
    setParam (apvts, pid::cutoff, 5000.0f);
    setParam (apvts, pid::reso, 0.25f);
    setParam (apvts, pid::fenv, 0.15f);
    setParam (apvts, pid::keytrack, 0.3f);
    setParam (apvts, pid::drive, 0.05f);
    setParam (apvts, pid::ftype, 0.0f);
    setParam (apvts, pid::attack, 0.02f);
    setParam (apvts, pid::decay, 0.25f);
    setParam (apvts, pid::sustain, 0.7f);
    setParam (apvts, pid::release, 0.35f);
    setParam (apvts, pid::lfoRate, 1.5f);
    setParam (apvts, pid::lfoDepth, 0.0f);
    setParam (apvts, pid::lfoTarget, 1.0f);
    setParam (apvts, pid::level, 0.6f);

    switch (index)
    {
        case 1:     // Sketch Saw
            fill (2, shapes::sketch);
            setParam (apvts, pid::morph, 0.667f);
            setParam (apvts, pid::unison, 3.0f);
            setParam (apvts, pid::detune, 12.0f);
            setParam (apvts, pid::cutoff, 3500.0f);
            setParam (apvts, pid::fenv, 0.25f);
            break;

        case 2:     // Rubber Bass
            fill (0, shapes::pulse);
            fill (1, shapes::soft);
            setParam (apvts, pid::pitch, -12.0f);
            setParam (apvts, pid::sub, 0.65f);
            setParam (apvts, pid::cutoff, 320.0f);
            setParam (apvts, pid::reso, 0.62f);
            setParam (apvts, pid::fenv, 0.55f);
            setParam (apvts, pid::keytrack, 0.5f);
            setParam (apvts, pid::attack, 0.004f);
            setParam (apvts, pid::decay, 0.18f);
            setParam (apvts, pid::sustain, 0.45f);
            setParam (apvts, pid::release, 0.25f);
            setParam (apvts, pid::drive, 0.35f);
            break;

        case 3:     // Air Pad
            fill (1, shapes::sketch);
            fill (3, shapes::soft);
            setParam (apvts, pid::morph, 0.42f);
            setParam (apvts, pid::unison, 6.0f);
            setParam (apvts, pid::detune, 24.0f);
            setParam (apvts, pid::spread, 0.9f);
            setParam (apvts, pid::cutoff, 1100.0f);
            setParam (apvts, pid::reso, 0.2f);
            setParam (apvts, pid::fenv, 0.2f);
            setParam (apvts, pid::keytrack, 0.45f);
            setParam (apvts, pid::attack, 1.5f);
            setParam (apvts, pid::decay, 0.9f);
            setParam (apvts, pid::sustain, 0.85f);
            setParam (apvts, pid::release, 2.2f);
            setParam (apvts, pid::lfoRate, 0.45f);
            setParam (apvts, pid::lfoDepth, 0.12f);
            setParam (apvts, pid::lfoTarget, 1.0f);
            break;

        case 4:     // Glass Bell
            fill (3, shapes::soft);
            setParam (apvts, pid::morph, 1.0f);
            setParam (apvts, pid::pitch, 12.0f);
            setParam (apvts, pid::cutoff, 6500.0f);
            setParam (apvts, pid::reso, 0.75f);
            setParam (apvts, pid::fenv, 0.8f);
            setParam (apvts, pid::attack, 0.002f);
            setParam (apvts, pid::decay, 0.4f);
            setParam (apvts, pid::sustain, 0.12f);
            setParam (apvts, pid::release, 1.4f);
            break;

        case 5:     // Noise Wash
            fill (3, shapes::noise);
            setParam (apvts, pid::morph, 1.0f);
            setParam (apvts, pid::unison, 4.0f);
            setParam (apvts, pid::detune, 30.0f);
            setParam (apvts, pid::spread, 0.8f);
            setParam (apvts, pid::cutoff, 2400.0f);
            setParam (apvts, pid::reso, 0.15f);
            setParam (apvts, pid::fenv, 0.1f);
            setParam (apvts, pid::attack, 0.6f);
            setParam (apvts, pid::decay, 1.2f);
            setParam (apvts, pid::sustain, 0.7f);
            setParam (apvts, pid::release, 2.0f);
            setParam (apvts, pid::lfoDepth, 0.35f);
            setParam (apvts, pid::lfoTarget, 2.0f);
            setParam (apvts, pid::lfoRate, 0.8f);
            break;

        default:
            break;
    }
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new WaveSketchProcessor();
}
