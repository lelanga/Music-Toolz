#pragma once
#include "CompDsp.h"

class EEzyCompProcessor : public juce::AudioProcessor
{
public:
    EEzyCompProcessor();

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
    struct HistoryPoint { float inDb, outDb, grDb; };
    static constexpr int kHistorySize = 1024;
    juce::AbstractFifo historyFifo { kHistorySize };
    std::array<HistoryPoint, kHistorySize> history {};
    int pullHistory (HistoryPoint* dest, int max) noexcept;

    struct Meters { std::atomic<float> inL { 0 }, inR { 0 }, outL { 0 }, outR { 0 }, gr { 0 }, level { -120 }; };
    Meters meters;
    std::atomic<int> editorsOpen { 0 }; // count, so overlapping editor lifetimes stay correct
    float getAutoGainDb() const noexcept { return autoGainDb.load(); }
    int getLatencyMs() const noexcept { return (int) cp::lookaheadMs (laIndex); }

    // Smart Set: listens for a few seconds and returns the threshold that gives the style's target reduction.
    void startLearning() noexcept;
    void cancelLearning() noexcept { learning = false; learnCount = 0; }
    bool isLearning() const noexcept { return learning.load(); }
    float learnProgress() const noexcept { return (float) learnCount.load() / (float) kLearnPoints; }
    std::optional<float> takeLearnedThreshold();

    // Editor mode (Easy / Expert), saved with the state, not automatable.
    std::atomic<bool> easyMode { true };

    juce::AudioProcessorValueTreeState apvts;

private:
    static constexpr int kLearnPoints = 300; // history points (100 per second) of non-silent audio
    void updateLookahead (int index);

    std::atomic<float> *pStyle, *pThr, *pRatio, *pKnee, *pAttack, *pRelease, *pSmart, *pRange, *pLook, *pPunch, *pDrive,
        *pMode, *pLink, *pSideOff, *pScHpf, *pScExt, *pScListen, *pWidth, *pMonoBass, *pIn, *pMix, *pOut, *pAuto, *pSafe, *pDelta;

    std::array<cp::Detector, 2> det;
    std::array<cp::HighPass, 2> scFilter;
    cp::HighPass sideFilter;
    float scHz = 0.0f, monoHz = 0.0f;
    std::array<float, 2> dcX {}, dcY {};

    std::vector<float> delay; // interleaved stereo ring
    int delayMask = 0, delayWrite = 0, laIndex = 0, laSamples = 0;

    juce::SmoothedValue<float> inGain, outGain, mixAmt, widthAmt, autoGain;
    double inPower = 0.0, outPower = 0.0, sampleRate = 44100.0;
    std::atomic<float> autoGainDb { 0.0f };

    int stride = 441, strideCount = 0;
    float hIn = 0, hOut = 0, hGr = 0, hLevel = -120;

    std::atomic<bool> learning { false };
    std::atomic<int> learnCount { 0 };
    std::array<int, 120> learnHist {}; // 1 dB bins from -90 dB

    std::atomic<int> currentProgram { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EEzyCompProcessor)
};
