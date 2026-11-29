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
        fft.performRealOnlyForwardTransform (time.data(), false);

        const std::vector<float> spectrum = time;
        const int maxHarmonic = n / 2;

        std::vector<float> scratch ((size_t) n * 2, 0.0f);
        std::vector<float> rebuilt ((size_t) n, 0.0f);
        float scale = 1.0f;
        const int nyquistBin = n / 2;

        for (int level = 0; level < Levels; ++level)
        {
            const int harmonicLimit = juce::jmax (1, nyquistBin >> level);

            scratch = spectrum;
            scratch[0] = 0.0f;   // remove DC
            scratch[1] = 0.0f;

            // keep bins 0..limit and their conjugates, zero everything above,
            // keeping the spectrum perfectly symmetric so the inverse is real
            if (harmonicLimit < nyquistBin)
            {
                scratch[(size_t) nyquistBin * 2]     = 0.0f;
                scratch[(size_t) nyquistBin * 2 + 1] = 0.0f;

                for (int k = harmonicLimit + 1; k < nyquistBin; ++k)
                {
                    scratch[(size_t) k * 2]     = 0.0f;
                    scratch[(size_t) k * 2 + 1] = 0.0f;
                    const int m = n - k;
                    scratch[(size_t) m * 2]     = 0.0f;
                    scratch[(size_t) m * 2 + 1] = 0.0f;
                }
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
        const float wrapped = phase - std::floor (phase);
        const float p = wrapped * (float) Size;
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

    /** Level whose harmonic limit keeps the table below Nyquist for this pitch.
        t = log2 (2048 * hz / sampleRate); level L holds (2048 >> (L+1)) harmonics. */
    static float levelPosFor (float hz, float sampleRate) noexcept
    {
        const float t = std::log2 (2048.0f * juce::jmax (20.0f, hz) / juce::jmax (8000.0f, sampleRate));
        return juce::jlimit (0.0f, (float) (Levels - 2), t);
    }

    static int levelFor (float hz, float sampleRate) noexcept
    {
        // bias by half a level so the brighter (alias-prone) table only gets a small share
        return (int) std::floor (levelPosFor (hz, sampleRate) + 0.5f);
    }

    static float levelMixFor (float hz, float sampleRate) noexcept
    {
        const float t = levelPosFor (hz, sampleRate) + 0.5f;
        return juce::jlimit (0.0f, 1.0f, t - std::floor (t));
    }

    std::array<std::vector<float>, Levels> mips;
};
