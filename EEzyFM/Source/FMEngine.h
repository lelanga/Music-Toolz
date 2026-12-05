#pragma once
#include "Params.h"
#include <cmath>

namespace ez
{
// ---- Sine lookup (cycles in [0,1), linear interpolation) ---------------------
class SineTable
{
public:
    static float lookup (float phase) noexcept
    {
        static const SineTable t;
        phase -= std::floor (phase);
        const float idx = phase * (float) kSize;
        const int i = (int) idx;
        const float f = idx - (float) i;
        return t.table[(size_t) i] + f * (t.table[(size_t) i + 1] - t.table[(size_t) i]);
    }

private:
    static constexpr int kSize = 4096;
    SineTable()
    {
        for (int i = 0; i <= kSize; ++i)
            table[(size_t) i] = (float) std::sin (juce::MathConstants<double>::twoPi * i / kSize);
    }
    std::array<float, kSize + 1> table {};
};

// ---- ADSR: linear attack, exponential decay/release, retriggers from current level
struct EnvSettings { float attack = 0.002f, decay = 0.4f, sustain = 0.7f, release = 0.3f; };

class Envelope
{
public:
    void setSampleRate (double sr) noexcept { sampleRate = sr; }

    void set (const EnvSettings& s) noexcept
    {
        sustain = s.sustain;
        attackInc = 1.0f / juce::jmax (1.0f, s.attack * (float) sampleRate);
        decayCoef = coefFor (s.decay);
        releaseCoef = coefFor (s.release);
    }

    void noteOn() noexcept   { stage = Stage::attack; }
    void noteOff() noexcept  { if (stage != Stage::idle) stage = Stage::release; }
    void reset() noexcept    { stage = Stage::idle; level = 0.0f; }
    bool isActive() const noexcept { return stage != Stage::idle; }
    float current() const noexcept { return level; }

    float next() noexcept
    {
        switch (stage)
        {
            case Stage::attack:
                level += attackInc;
                if (level >= 1.0f) { level = 1.0f; stage = Stage::decay; }
                break;
            case Stage::decay:
                level = sustain + (level - sustain) * decayCoef;
                break;
            case Stage::release:
                level *= releaseCoef;
                if (level < 1.0e-4f) reset();
                break;
            case Stage::idle: break;
        }
        return level;
    }

private:
    // time = seconds to fall ~60 dB
    float coefFor (float seconds) const noexcept
    {
        return std::exp (std::log (0.001f) / juce::jmax (1.0f, seconds * (float) sampleRate));
    }

    enum class Stage { idle, attack, decay, release };
    Stage stage = Stage::idle;
    double sampleRate = 44100.0;
    float level = 0.0f, sustain = 0.7f, attackInc = 0.01f, decayCoef = 0.999f, releaseCoef = 0.999f;
};

// ---- Per-block snapshot of the patch, shared by all voices ------------------
struct OpSettings { float ratio = 1.0f, fineMul = 1.0f, level = 0.0f, velSens = 0.5f; EnvSettings env; };

struct PatchSnapshot
{
    std::array<OpSettings, kNumOps> ops;
    const Algorithm* algo = &algorithms()[0];
    float feedback = 0.0f;
};

// ---- Voice ------------------------------------------------------------------
// Per-note expression (MPE or global): pitch multiplier and FM "brightness" scale.
struct NoteExpression { float pitchRatio = 1.0f, brightness = 1.0f; };

class Voice
{
public:
    void prepare (double sr) noexcept
    {
        sampleRate = sr;
        for (auto& e : envs) e.setSampleRate (sr);
        reset();
    }

    void reset() noexcept
    {
        for (auto& e : envs) e.reset();
        phases.fill (0.0f);
        fbHist[0] = fbHist[1] = 0.0f;
        note = -1;
        held = active = false;
    }

    // fromHz > 0 glides from that pitch (portamento); otherwise starts at the note pitch.
    void start (int midiNote, int midiChannel, float velocity, bool retrigger, float glideSeconds, float fromHz, uint64_t stamp) noexcept
    {
        const bool wasActive = active;
        note = midiNote;
        channel = midiChannel;
        held = active = true;
        age = stamp;
        targetHz = noteHz (midiNote);
        const bool glide = glideSeconds > 0.0f && (wasActive || fromHz > 0.0f);
        currentHz = glide ? (wasActive ? currentHz : fromHz) : targetHz;
        glideCoef = glide ? std::exp (-1.0f / (glideSeconds * 0.25f * (float) sampleRate)) : 0.0f;

        if (retrigger || ! wasActive)
        {
            vel = velocity;
            if (! wasActive) { phases.fill (0.0f); fbHist[0] = fbHist[1] = 0.0f; }
            for (auto& e : envs) e.noteOn();
        }
    }

    void release() noexcept { held = false; for (auto& e : envs) e.noteOff(); }
    bool isActive() const noexcept { return active; }
    bool isHeld() const noexcept { return held; }
    int getNote() const noexcept { return note; }
    int getChannel() const noexcept { return channel; }
    uint64_t getAge() const noexcept { return age; }
    float getCurrentHz() const noexcept { return currentHz; }

    // Adds into out (mono).
    void render (const PatchSnapshot& p, const NoteExpression& ex, float* out, int numSamples) noexcept
    {
        const auto& a = *p.algo;
        int liveMask = 0; // operators with non-zero output gain; silent ones are skipped entirely
        for (int i = 0; i < kNumOps; ++i)
        {
            const auto idx = (size_t) i;
            envs[idx].set (p.ops[idx].env);
            const float vs = p.ops[idx].velSens;
            const bool carrier = (a.carrierMask >> i) & 1u;
            opGain[idx] = p.ops[idx].level * (1.0f - vs + vs * vel) * (carrier ? 1.0f : ex.brightness);
            if (opGain[idx] > 0.0f) liveMask |= 1 << i;
        }

        const int numCarriers = juce::jmax (1, countBits (a.carrierMask));
        const float outScale = 1.0f / (float) numCarriers;
        const float fbAmt = p.feedback * p.feedback * 0.5f; // in cycles; squared for finer control
        const float pitchScale = ex.pitchRatio / (float) sampleRate;
        std::array<float, kNumOps> inc {};
        for (size_t i = 0; i < (size_t) kNumOps; ++i) inc[i] = p.ops[i].ratio * p.ops[i].fineMul;

        for (int s = 0; s < numSamples; ++s)
        {
            if (glideCoef > 0.0f)
            {
                currentHz = targetHz + (currentHz - targetHz) * glideCoef;
                if (std::abs (currentHz - targetHz) < 1.0e-3f) { currentHz = targetHz; glideCoef = 0.0f; }
            }
            const float baseInc = currentHz * pitchScale;

            std::array<float, kNumOps> o {};
            float mix = 0.0f;
            for (int i = kNumOps - 1; i >= 0; --i)
            {
                const auto idx = (size_t) i;
                const float env = envs[idx].next();
                if (! ((liveMask >> i) & 1)) continue;

                float mod = 0.0f;
                for (int j = i + 1; j < kNumOps; ++j)
                    if (a.modMask[idx] & (1u << j)) mod += o[(size_t) j];
                if (i == kNumOps - 1)
                    mod += fbAmt * (fbHist[0] + fbHist[1]);

                o[idx] = SineTable::lookup (phases[idx] + mod * kModDepth) * env * opGain[idx];
                phases[idx] += baseInc * inc[idx];
                phases[idx] -= (float) (int) phases[idx];

                if ((a.carrierMask >> i) & 1u) mix += o[idx];
            }
            fbHist[1] = fbHist[0];
            fbHist[0] = o[kNumOps - 1];
            out[s] += mix * outScale;
        }

        // Voice ends when every audible (carrier with gain) envelope has finished.
        bool anyCarrier = false;
        for (int i = 0; i < kNumOps; ++i)
            if (((a.carrierMask & liveMask) >> i) & 1 && envs[(size_t) i].isActive()) anyCarrier = true;
        if (! anyCarrier) reset();
    }

private:
    static constexpr float kModDepth = 1.5f; // max phase deviation in cycles per unit of modulator output

    static int countBits (unsigned v) noexcept { int c = 0; for (; v; v &= v - 1) ++c; return c; }
    static float noteHz (int n) noexcept { return 440.0f * std::exp2 ((float) (n - 69) / 12.0f); }

    double sampleRate = 44100.0;
    std::array<Envelope, kNumOps> envs;
    std::array<float, kNumOps> phases {}, opGain {};
    float fbHist[2] {};
    float vel = 1.0f, currentHz = 440.0f, targetHz = 440.0f, glideCoef = 0.0f;
    int note = -1, channel = 1;
    bool held = false, active = false;
    uint64_t age = 0;
};
} // namespace ez
