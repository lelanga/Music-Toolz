#pragma once
#include "EQDsp.h"

class EEzyQProcessor : public juce::AudioProcessor
{
public:
    EEzyQProcessor();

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
    static constexpr int kFifoSize = 16384;
    struct AnalyzerFifo
    {
        juce::AbstractFifo fifo { kFifoSize };
        std::array<float, kFifoSize> data {};
        void push (const float* l, const float* r, int n) noexcept;
        int pull (float* dest, int maxSamples) noexcept;
    };
    AnalyzerFifo preFifo, postFifo;
    std::atomic<bool> editorOpen { false };
    float getDynOffsetDb (int band) const noexcept { return bands[(size_t) band].getDynOffsetDb(); }
    float getAndResetPeak() noexcept { return peak.exchange (0.0f); }
    std::array<std::atomic<float>, 4> ioPeak {}; // inL, inR, outL, outR (UI resets)
    std::atomic<bool> easyMode { true };
    float getAutoGainDb() const noexcept { return autoGainDb.load(); }
    double getCurrentSampleRate() const noexcept { return sampleRate; }

    juce::AudioProcessorValueTreeState apvts;

private:
    struct BandParams { std::atomic<float> *on, *type, *freq, *gain, *q, *slope, *place, *dynThr, *dynRange, *solo; };

    std::array<BandParams, eq::kNumBands> bandParams {};
    std::atomic<float> *pOutGain, *pAutoGain, *pAnalyzer, *pWidth;
    std::array<eq::Band, eq::kNumBands> bands;
    std::array<eq::Biquad, 2> soloFilter;
    juce::SmoothedValue<float> outGain, autoGain;
    double inPower = 0.0, outPower = 0.0;
    double sampleRate = 44100.0;
    std::atomic<float> peak { 0.0f }, autoGainDb { 0.0f };
    std::atomic<int> currentProgram { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EEzyQProcessor)
};
