#pragma once
#include "FMEngine.h"
#include "Effects.h"

class EEzyProcessor : public juce::AudioProcessor
{
public:
    EEzyProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    bool supportsMPE() const override { return true; }
    double getTailLengthSeconds() const override { return 4.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram.load(); }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // Lock-free UI feeds: output scope (mono) and peak meter.
    static constexpr int kScopeSize = 1024;
    void copyScope (std::array<float, kScopeSize>& dest) const noexcept;
    float getAndResetPeak() noexcept { return peak.exchange (0.0f); }
    std::atomic<bool> easyMode { true };
    int getActiveVoiceCount() const noexcept { return activeVoices.load(); }

    juce::AudioProcessorValueTreeState apvts;

private:
    struct OpParams { std::atomic<float> *ratio, *fine, *level, *vel, *attack, *decay, *sustain, *release; };
    struct ChannelState { float bendSemis = 0.0f, pressure = 0.0f, timbre = 0.5f; };

    void updateSnapshot();
    void handleMidi (const juce::MidiMessage&);
    void noteOn (int note, int channel, float velocity);
    void noteOff (int note, int channel);
    void renderVoices (float* out, int numSamples);
    void allVoicesOff();
    void resetChannels();
    ez::NoteExpression expressionFor (int channel) const noexcept;
    bool isMemberChannel (int channel) const noexcept { return mpeEnabled && channel > 1; }

    std::array<OpParams, ez::kNumOps> opParams {};
    std::atomic<float> *pAlgo, *pFeedback, *pVoices, *pMode, *pGlide, *pBend, *pFltType, *pCutoff, *pRes,
                       *pDlyTime, *pDlyFb, *pDlyMix, *pRevSize, *pRevDamp, *pRevMix, *pGain, *pCeiling, *pWidth, *pAutoLevel,
                       *pSatDrive, *pSatMix, *pChRate, *pChDepth, *pChMix, *pMpeOn, *pMpeBend, *pMpePress, *pMpeTimbre;

    ez::PatchSnapshot patch;
    std::array<ez::Voice, ez::kMaxVoices> voices;
    std::array<bool, ez::kMaxVoices> sustainedByPedal {};
    std::array<ChannelState, 17> channels {}; // index = MIDI channel 1..16
    juce::Array<int> monoNoteStack;
    float lastVelocity = 1.0f, lastNoteHz = 0.0f;
    float globalBendRange = 2.0f, mpeBendRange = 48.0f, pressureAmt = 0.5f, timbreAmt = 0.5f;
    bool sustainPedal = false, mpeEnabled = true;
    int numVoices = 8, lastChannel = 1;
    ez::VoiceMode mode = ez::VoiceMode::poly;
    uint64_t noteStamp = 0;

    juce::AudioBuffer<float> monoBuffer;
    ez::Saturator saturator;
    juce::dsp::StateVariableTPTFilter<float> filter;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> cutoff;
    juce::dsp::Chorus<float> chorus;
    ez::StereoDelay delay;
    juce::Reverb reverb;
    juce::dsp::Gain<float> outGain;
    juce::dsp::Limiter<float> limiter;
    double sampleRate = 44100.0;

    std::array<std::atomic<float>, kScopeSize> scope {};
    std::atomic<int> scopeWrite { 0 }, activeVoices { 0 };
    std::atomic<float> peak { 0.0f };
    std::atomic<int> currentProgram { 0 };
    juce::SmoothedValue<float> levelSm { 1.0f }, widthSm { 1.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EEzyProcessor)
};
