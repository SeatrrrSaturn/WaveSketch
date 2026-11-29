#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <cmath>
#include <vector>

namespace shapes
{
    enum Type
    {
        sine = 0,
        triangle,
        saw,
        square,
        pulse,
        noise,
        soft,
        sketch,
        numTypes
    };

    inline const char* name (int t)
    {
        switch (t)
        {
            case sine:     return "SINE";
            case triangle: return "TRI";
            case saw:      return "SAW";
            case square:   return "SQR";
            case pulse:    return "PULSE";
            case noise:    return "NOISE";
            case soft:     return "SOFT";
            default:       return "SKETCH";
        }
    }

    inline float normalise (float* data, int size)
    {
        float peak = 0.0f;
        for (int i = 0; i < size; ++i)
            peak = std::max (peak, std::abs (data[i]));

        if (peak > 1.0e-6f)
            for (int i = 0; i < size; ++i)
                data[i] /= peak;

        return peak;
    }

    /** Circular box blur - used for the SOFT shape and for the editor's smooth tool. */
    inline void blur (float* data, int size, int radius)
    {
        if (radius <= 0 || size < 4)
            return;

        std::vector<float> tmp ((size_t) size);
        const int taps = radius * 2 + 1;

        for (int i = 0; i < size; ++i)
        {
            float sum = 0.0f;
            for (int k = -radius; k <= radius; ++k)
                sum += data[(size_t) ((i + k + size) % size)];
            tmp[(size_t) i] = sum / (float) taps;
        }

        for (int i = 0; i < size; ++i)
            data[i] = tmp[(size_t) i];
    }

    inline void make (int type, float* data, int size, juce::Random& rng)
    {
        const float twoPi = juce::MathConstants<float>::twoPi;

        for (int i = 0; i < size; ++i)
        {
            const float p = (float) i / (float) size;

            switch (type)
            {
                case sine:     data[i] = std::sin (twoPi * p); break;
                case triangle: data[i] = 4.0f * std::abs (p - 0.5f) - 1.0f; break;
                case saw:      data[i] = 2.0f * p - 1.0f; break;
                case square:   data[i] = p < 0.5f ? 1.0f : -1.0f; break;
                case pulse:    data[i] = p < 0.28f ? 1.0f : -1.0f; break;
                case noise:    data[i] = rng.nextFloat() * 2.0f - 1.0f; break;
                case soft:     data[i] = std::tanh (std::sin (twoPi * p) * 3.2f) * 0.85f; break;
                default:
                {
                    // smoothed random walk = a hand-drawn looking cycle
                    static float walk = 0.0f;
                    walk = juce::jlimit (-1.0f, 1.0f, walk + (rng.nextFloat() - 0.5f) * 0.35f);
                    data[i] = walk;
                    break;
                }
            }
        }

        if (type == noise || type == sketch)
            blur (data, size, type == noise ? 2 : 10);

        normalise (data, size);
    }

    /** Turns a drawn curve into a proper cycle: forces the loop to close smoothly. */
    inline void seal (float* data, int size, int edgeSamples)
    {
        const int n = juce::jlimit (1, size / 4, edgeSamples);

        for (int i = 0; i < n; ++i)
        {
            const float w = 0.5f * (1.0f - std::cos (juce::MathConstants<float>::pi * (float) i / (float) n));
            const float a = data[(size_t) i];
            const float b = data[(size_t) (size - 1 - i)];
            const float mid = 0.5f * (a + b);
            data[(size_t) i]              = a + w * (mid - a);
            data[(size_t) (size - 1 - i)] = b + w * (mid - b);
        }
    }
}
