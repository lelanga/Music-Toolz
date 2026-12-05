#pragma once
#include <juce_dsp/juce_dsp.h>

namespace ez
{
// Stereo cross-feedback ("ping-pong") delay with a damped feedback path.
class StereoDelay
{
public:
    void prepare (double sr, int maxBlock)
    {
        sampleRate = sr;
        const int size = (int) std::ceil (sr * 1.6) + maxBlock;
        for (auto& b : buf) b.assign ((size_t) size, 0.0f);
        writePos = 0;
        time.reset (sr, 0.08);
        damp[0] = damp[1] = 0.0f;
    }

    void reset() { for (auto& b : buf) std::fill (b.begin(), b.end(), 0.0f); damp[0] = damp[1] = 0.0f; }

    void process (juce::AudioBuffer<float>& io, float seconds, float feedback, float mix)
    {
        time.setTargetValue (seconds * (float) sampleRate);
        if (mix <= 0.0f && ! time.isSmoothing()) { time.skip (io.getNumSamples()); return; }

        const int size = (int) buf[0].size();
        auto* l = io.getWritePointer (0);
        auto* r = io.getWritePointer (1);
        for (int i = 0; i < io.getNumSamples(); ++i)
        {
            const float d = juce::jlimit (1.0f, (float) size - 2.0f, time.getNextValue());
            const float rp = (float) writePos - d + (float) size;
            const int i0 = (int) rp % size, i1 = (i0 + 1) % size;
            const float f = rp - std::floor (rp);
            const float dl = buf[0][(size_t) i0] + f * (buf[0][(size_t) i1] - buf[0][(size_t) i0]);
            const float dr = buf[1][(size_t) i0] + f * (buf[1][(size_t) i1] - buf[1][(size_t) i0]);

            damp[0] += 0.35f * (dl - damp[0]);
            damp[1] += 0.35f * (dr - damp[1]);
            buf[0][(size_t) writePos] = l[i] + damp[1] * feedback; // cross-feed for ping-pong
            buf[1][(size_t) writePos] = r[i] + damp[0] * feedback;
            writePos = (writePos + 1) % size;

            l[i] += mix * dl;
            r[i] += mix * dr;
        }
    }

private:
    std::array<std::vector<float>, 2> buf;
    int writePos = 0;
    double sampleRate = 44100.0;
    float damp[2] {};
    juce::SmoothedValue<float> time;
};

// Soft-clip saturation (rational tanh approximation) with dry/wet mix and level compensation.
class Saturator
{
public:
    void process (juce::AudioBuffer<float>& io, float driveDb, float mix) const noexcept
    {
        if (mix <= 0.0f) return;
        const float drive = juce::Decibels::decibelsToGain (driveDb);
        const float makeup = 1.0f / std::pow (drive, 0.6f);
        for (int c = 0; c < io.getNumChannels(); ++c)
        {
            auto* x = io.getWritePointer (c);
            for (int i = 0; i < io.getNumSamples(); ++i)
                x[i] += mix * (shape (x[i] * drive) * makeup - x[i]);
        }
    }

private:
    static float shape (float x) noexcept
    {
        x = juce::jlimit (-3.0f, 3.0f, x);
        const float x2 = x * x;
        return x * (27.0f + x2) / (27.0f + 9.0f * x2);
    }
};
} // namespace ez
