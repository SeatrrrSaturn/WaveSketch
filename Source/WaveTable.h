#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <cmath>
#include <vector>

/** An immutable, band-limited (mip-mapped) single-cycle wave table.
    The user drawing is analysed once with an FFT and resynthesised at 11
    harmonic limits, so high notes never alias. */
class WaveTable : public juce::ReferenceCountedObject
{
public:
    static constexpr int Size   = 2048;
    static constexpr int Levels = 11;
    using Ptr = juce::ReferenceCountedObjectPtr<WaveTable>;

    WaveTable()
    {
        for (auto& m : mips)
            m.assign ((size_t) Size, 0.0f);
    }

    /** Rebuilds every mip level from a raw 2048-point cycle. Message thread only. */
    void build (const float* src, int numSamples)
    {
        const int n = Size;
        const int count = juce::jmin (numSamples, n);

        std::vector<float> time ((size_t) n * 2, 0.0f);

        double mean = 0.0;
        for (int i = 0; i < count; ++i)
            mean += src[i];
        mean /= juce::jmax (1, count);

        float sourcePeak = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            const float v = i < count ? (float) (src[i] - mean) : 0.0f;
            time[(size_t) i] = v;
            sourcePeak = juce::jmax (sourcePeak, std::abs (v));
        }

        juce::dsp::FFT fft (11);
        fft.performRealOnlyForwardTransform (time.data(), true);

        const std::vector<float> spectrum = time;
        const int maxHarmonic = n / 2;

        std::vector<float> scratch ((size_t) n * 2, 0.0f);
        std::vector<float> rebuilt ((size_t) n, 0.0f);
        float scale = 1.0f;

        for (int level = 0; level < Levels; ++level)
        {
            const int harmonicLimit = juce::jmax (1, maxHarmonic >> level);

            scratch = spectrum;
            scratch[0] = 0.0f;   // remove DC
            scratch[1] = 0.0f;

            for (int k = harmonicLimit + 1; k <= maxHarmonic; ++k)
            {
                scratch[(size_t) k * 2]     = 0.0f;
                scratch[(size_t) k * 2 + 1] = 0.0f;
            }

            fft.performRealOnlyInverseTransform (scratch.data());

            float peak = 0.0f;
            for (int i = 0; i < n; ++i)
            {
                rebuilt[(size_t) i] = scratch[(size_t) i];
                peak = juce::jmax (peak, std::abs (rebuilt[(size_t) i]));
            }

            if (level == 0 && peak > 1.0e-6f && sourcePeak > 1.0e-6f)
                scale = sourcePeak / peak;

            for (int i = 0; i < n; ++i)
                mips[(size_t) level][(size_t) i] = rebuilt[(size_t) i] * scale;
        }
    }

    inline float read (int level, float phase) const noexcept
    {
        const float* t = mips[(size_t) level].data();
        float p = phase * (float) Size;
        p -= std::floor (p);
        const int i0 = (int) p;
        const float frac = p - (float) i0;
        const int i1 = (i0 + 1) & (Size - 1);
        const float a = t[i0];
        return a + frac * (t[i1] - a);
    }

    inline float readBlend (int level, float levelMix, float phase) const noexcept
    {
        const float a = read (level, phase);
        if (levelMix <= 0.0f)
            return a;
        return a + levelMix * (read (level + 1, phase) - a);
    }

    static int levelFor (float hz) noexcept
    {
        const float lv = std::log2 (juce::jmax (20.0f, hz) / 20.0f);
        return juce::jlimit (0, Levels - 2, (int) std::floor (lv));
    }

    static float levelMixFor (float hz) noexcept
    {
        const float lv = std::log2 (juce::jmax (20.0f, hz) / 20.0f);
        const float frac = lv - std::floor (lv);
        return juce::jlimit (0.0f, 1.0f, frac);
    }

    std::array<std::vector<float>, Levels> mips;
};
