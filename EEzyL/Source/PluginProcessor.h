#pragma once
#include "LimDsp.h"

class EEzyLProcessor : public juce::AudioProcessor
{
public:
    EEzyLProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram.load(); }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- UI feeds (lock-free) ----
    struct HistoryPoint { float inDb, outDb, grDb, shortLufs; };
    static constexpr int kHistorySize = 1024;
    juce::AbstractFifo historyFifo { kHistorySize };
    std::array<HistoryPoint, kHistorySize> history {};
    int pullHistory (HistoryPoint* dest, int max) noexcept;

    struct Meters
    {
        std::atomic<float> inL { 0 }, inR { 0 }, outL { 0 }, outR { 0 }, gr { 0 }, clip { 0 };
        std::atomic<float> momentary { -120 }, shortTerm { -120 }, integrated { -120 }, lra { 0 }, tpMax { -120 }, tpRecent { -120 },
                           rms { -120 }, correlation { 1 }, inShort { -120 }, ride { 0 }, matchDb { 0 }, airDb { 0 }, lowDb { 0 };
    };
    Meters meters;
    std::atomic<int> editorsOpen { 0 };
    std::atomic<bool> easyMode { true };

    float targetLufs() const noexcept; // NaN-free: returns 0 when the target is Off
    void resetMeters() noexcept { resetRequested = true; }

    // Learn: measure ~8 s of integrated loudness, then return the Gain that hits the target.
    void startLearning() noexcept;
    void cancelLearning() noexcept { learning = false; learnBlocks = 0; clearLearnRide = true; }
    bool isLearning() const noexcept { return learning.load(); }
    float learnProgress() const noexcept { return (float) learnBlocks.load() / (float) kLearnBlocks; }
    std::optional<float> takeLearnedGain();

    juce::AudioProcessorValueTreeState apvts;

private:
    static constexpr int kLearnBlocks = 100; // 10 s of audio, 100 ms blocks
    static constexpr float kMaxAttackMs = 7.0f; // attack 5 ms x style scale 1.4
    void updateLatency();
    void processColour (juce::dsp::AudioBlock<float>&, int numCh, bool satOn, bool clipOn, float satAmt, lm::ClipType, float clipThr, float& clipPeakIn, float& clipPeakOut) noexcept;

    std::atomic<float> *pStyle, *pGain, *pCeiling, *pTp, *pAttack, *pAutoAtt, *pRelease, *pAutoRel, *pLink, *pMode, *pSide, *pClip, *pClipType,
        *pOs, *pSatType, *pSat, *pAir, *pLow, *pWidth, *pMonoBass, *pTarget, *pCustom, *pRide, *pDither, *pDc, *pMatch, *pDelta;

    double sampleRate = 44100.0;
    int maxBlock = 512;

    // Tone / stereo
    std::array<lm::Biquad, 2> dc, airShelf;
    lm::Biquad lowShelf, sideHp, detHf, detLf;
    float envFull = 0, envHf = 0, envLf = 0, aEnv = 0, airGainDb = 0, lowGainDb = 0, monoHz = 0;
    int toneCounter = 0;

    // Oversampled colour stage
    std::array<std::unique_ptr<juce::dsp::Oversampling<float>>, 3> oversamplers;
    int osIndex = -1;
    std::array<lm::Saturator, 2> sat;
    std::vector<float> bypassDelay; // keeps latency constant when the colour stage is idle
    int bypassLen = 0, bypassPos = 0;

    lm::Limiter limiter;
    float autoW = 0.0f, crestPk = 0, crestRms = 0;
    std::vector<float> deltaL, deltaR;

    lm::LoudnessMeter inMeter, outMeter;
    std::atomic<bool> resetRequested { false };
    juce::SmoothedValue<float> gainSm, matchSm;
    float rideDb = 0.0f;

    // Dither
    uint32_t rng = 22222;
    std::array<float, 2> ditherErr {};

    int stride = 441, strideCount = 0;
    float hIn = 0, hOut = 0, hGr = 1;

    std::atomic<bool> learning { false };
    std::atomic<int> learnBlocks { 0 };
    std::atomic<float> learnedOffset { 0 };
    std::atomic<bool> clearLearnRide { false };
    float learnRide = 0.0f, learnSum = 0.0f;
    int learnSumCount = 0;
    float learnGainAtStart = 0.0f;

    std::atomic<int> currentProgram { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EEzyLProcessor)
};
