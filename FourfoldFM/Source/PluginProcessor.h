#pragma once
#include "FMEngine.h"
#include "Effects.h"

class FourfoldProcessor : public juce::AudioProcessor
{
public:
    FourfoldProcessor();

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
    double getTailLengthSeconds() const override { return 4.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram.load(); }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;

private:
    struct OpParams { std::atomic<float> *ratio, *fine, *level, *vel, *attack, *decay, *sustain, *release; };

    void updateSnapshot();
    void handleMidi (const juce::MidiMessage&);
    void noteOn (int note, float velocity);
    void noteOff (int note);
    void renderVoices (float* out, int numSamples);
    void allVoicesOff();

    std::array<OpParams, ff::kNumOps> opParams {};
    std::atomic<float> *pAlgo, *pFeedback, *pVoices, *pMode, *pGlide, *pBend, *pFltType, *pCutoff, *pRes,
                       *pDlyTime, *pDlyFb, *pDlyMix, *pRevSize, *pRevDamp, *pRevMix, *pGain, *pCeiling;

    ff::PatchSnapshot patch;
    std::array<ff::Voice, ff::kMaxVoices> voices;
    std::array<bool, ff::kMaxVoices> sustainedByPedal {};
    juce::Array<int> monoNoteStack;
    float lastVelocity = 1.0f, bendRatio = 1.0f, bendNormalised = 0.0f;
    bool sustainPedal = false;
    int numVoices = 8;
    ff::VoiceMode mode = ff::VoiceMode::poly;
    uint64_t noteStamp = 0;

    juce::AudioBuffer<float> monoBuffer;
    juce::dsp::StateVariableTPTFilter<float> filter;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> cutoff;
    ff::StereoDelay delay;
    juce::Reverb reverb;
    juce::dsp::Gain<float> outGain;
    juce::dsp::Limiter<float> limiter;
    double sampleRate = 44100.0;

    std::atomic<int> currentProgram { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FourfoldProcessor)
};
