#pragma once
#include "Params.h"
#include "Import.h"
#include "EEzyUI.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include <memory>

class LogDrumProcessor : public juce::AudioProcessor
{
public:
    LogDrumProcessor();
    ~LogDrumProcessor() override = default;
    void prepareToPlay (double sr, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& l) const override { return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo(); }
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "EEzy Log Drum"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 3.0; }
    int getNumPrograms() override { return (int) lp::presets().size(); }
    int getCurrentProgram() override { return program; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int i) override { return juce::isPositiveAndBelow (i, getNumPrograms()) ? lp::presets()[(size_t) i].name : ""; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // Message thread only.
    limp::Result importFile (const juce::File&);            // applies the result; returns it for the report
    bool savePreset (const juce::File&, const juce::String& name);
    void randomize (juce::Random&);
    void clearSample();
    const ld::Sample* currentSample() const { return user.load(); }
    juce::String patchName() const { return patch; }

    juce::AudioProcessorValueTreeState apvts;
    juce::MidiKeyboardState keyboard;
    std::atomic<bool> easyMode { true };
    std::atomic<int> editorsOpen { 0 }, audition { 0 };
    ui::IOMeters::Source meters;
    std::atomic<float> lastPitch { 45.0f };

private:
    void setUser (std::unique_ptr<ld::Sample>);
    void stepPattern (long k, const ld::Params&);

    ld::Core core;
    int program = 0;
    juce::String patch { "Log Classic" };
    std::atomic<const ld::Sample*> user { nullptr };
    std::vector<std::unique_ptr<ld::Sample>> retained;
    int quietBlocks = 0;
    double rate = 48000.0;
    // pattern player
    std::array<int, 16> patHeld {}; int patCount = 0; float patVel = 0.9f; int patNote = -1;
    bool clockRunning = false; double clockPpq = 0; long nextK = 0; double expectPpq = -1;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LogDrumProcessor)
};
