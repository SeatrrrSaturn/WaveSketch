#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <atomic>

#include "WaveTable.h"

namespace pid
{
    inline constexpr auto morph     = "morph";
    inline constexpr auto unison    = "unison";
    inline constexpr auto detune    = "detune";
    inline constexpr auto spread    = "spread";
    inline constexpr auto sub       = "sub";
    inline constexpr auto pitch     = "pitch";
    inline constexpr auto cutoff    = "cutoff";
    inline constexpr auto reso      = "reso";
    inline constexpr auto fenv      = "fenv";
    inline constexpr auto keytrack  = "keytrack";
    inline constexpr auto drive     = "drive";
    inline constexpr auto ftype     = "ftype";
    inline constexpr auto attack    = "attack";
    inline constexpr auto decay     = "decay";
    inline constexpr auto sustain   = "sustain";
    inline constexpr auto release   = "release";
    inline constexpr auto lfoRate   = "lfo_rate";
    inline constexpr auto lfoDepth  = "lfo_depth";
    inline constexpr auto lfoTarget = "lfo_target";
    inline constexpr auto level     = "level";
}

//==============================================================================
struct SketchSound : public juce::SynthesiserSound
{
    bool appliesToNote (int) override    { return true; }
    bool appliesToChannel (int) override { return true; }
};

//==============================================================================
class WaveSketchProcessor;

/** Per-block snapshot of the parameters the synth voice reads. */
struct VoiceParams
{
    float morph = 0.0f;
    float unison = 1.0f;
    float detune = 0.0f;
    float spread = 0.0f;
    float subLevel = 0.0f;
    float pitch = 0.0f;
    float cutoff = 4000.0f;
    float resonance = 0.3f;
    float filterEnv = 0.2f;
    float keytrack = 0.3f;
    float drive = 0.0f;
    float lfoRate = 2.0f;
    float lfoDepth = 0.0f;
    float lfoTarget = 0.0f;
    int   filterMode = 0;

    float attack = 0.02f;
    float decay = 0.25f;
    float sustain = 0.7f;
    float release = 0.35f;
};

//==============================================================================
class SketchVoice : public juce::SynthesiserVoice
{
public:
    explicit SketchVoice (WaveSketchProcessor& p);

    bool canPlaySound (juce::SynthesiserSound* s) override
    {
        return dynamic_cast<SketchSound*> (s) != nullptr;
    }

    void startNote (int midiNoteNumber, float velocity,
                    juce::SynthesiserSound*, int currentPitchWheelPosition) override;
    void stopNote (float velocity, bool allowTailOff) override;
    void pitchWheelMoved (int) override {}
    void controllerMoved (int, int) override {}

    void renderNextBlock (juce::AudioBuffer<float>& outputBuffer,
                          int startSample, int numSamples) override;

private:
    /** Topology-preserving state variable filter (Zavalishin / TPT). */
    struct SVF
    {
        float ic1 = 0.0f, ic2 = 0.0f;
        float a1 = 0.0f, a2 = 0.0f, a3 = 0.0f, k = 1.0f;

        void reset() noexcept { ic1 = ic2 = 0.0f; }

        void setCoeffs (float fc, float sr, float q) noexcept
        {
            fc = juce::jlimit (15.0f, sr * 0.45f, fc);
            const float g = std::tan (juce::MathConstants<float>::pi * fc / sr);
            const float Q = 0.5f + q * 11.5f;
            k  = 1.0f / Q;
            a1 = 1.0f / (1.0f + g * (g + k));
            a2 = g * a1;
            a3 = g * a2;
        }

        inline float process (float x, int mode) noexcept
        {
            const float v3 = x - ic2;
            const float v1 = a1 * ic1 + a2 * v3;
            const float v2 = ic2 + a2 * ic1 + a3 * v3;
            ic1 = 2.0f * v1 - ic1;
            ic2 = 2.0f * v2 - ic2;

            if (mode == 0) return v2;                 // low pass
            if (mode == 1) return v1;                 // band pass
            return x - k * v1 - v2;                   // high pass
        }
    };

    WaveSketchProcessor& proc;

    juce::ADSR ampEnv;
    SVF filterL, filterR;

    static constexpr int maxUnison = 8;
    float phase[maxUnison] {};
    float oscFreq[maxUnison] {};
    float gainL[maxUnison] {}, gainR[maxUnison] {};
    int   oscLevel[maxUnison] {};
    float oscLevelMix[maxUnison] {};

    float noteFreq = 440.0f;
    float velocityGain = 1.0f;
    float subPhase = 0.0f;
    float lfoPhase = 0.0f;

    float cutoffSm = 4000.0f;
    float cutoffTarget = 4000.0f;
    int   filterTick = 0;

    int   currentMidiNote = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SketchVoice)
};

//==============================================================================
class WaveSketchProcessor final : public juce::AudioProcessor
{
public:
    static constexpr int kSlots     = 4;
    static constexpr int kTableSize = WaveTable::Size;
    static constexpr int kNumVoices = 16;

    WaveSketchProcessor();
    ~WaveSketchProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override  { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==========================================================================
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    static juce::StringArray getFactoryPresetNames();
    void applyFactoryPreset (int index);

    /** Replaces one slot's cycle. Message thread only; the audio thread picks it up next block. */
    void setSlotWave (int slot, const float* data, int numSamples);

    /** Raw 2048-point cycle, message thread only. */
    const float* getSlotWave (int slot) const { return rawWaves[slot]; }

    /** Copies the newest scope samples into dest. Message thread only. */
    void readScope (std::vector<float>& dest);

    void setScopeActive (bool on) { scopeActive.store (on); }
    int getVoiceCount() const
    {
        int n = 0;
        for (int i = 0; i < synth.getNumVoices(); ++i)
            if (synth.getVoice (i)->getCurrentlyPlayingNote() >= 0)
                ++n;
        return n;
    }

    //==========================================================================
    juce::AudioProcessorValueTreeState apvts;

    /** Audio-thread only: refreshed at the start of each block. */
    VoiceParams voiceParams;
    WaveTable::Ptr blockTables[kSlots];

private:
    juce::Synthesiser synth;
    WaveTable::Ptr tables[kSlots];
    float rawWaves[kSlots][kTableSize] {};

    friend class SketchVoice;
    juce::SpinLock tableLock;

    juce::SmoothedValue<float> masterLevel;

    juce::Random rng;

    static constexpr int scopeSize = 4096;
    juce::AbstractFifo scopeFifo { scopeSize };
    std::vector<float> scopeData;
    std::atomic<bool> scopeActive { false };

    void rebuildSlot (int slot);
    void writeDefaultTables();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WaveSketchProcessor)
};
