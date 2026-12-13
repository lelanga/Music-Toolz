#pragma once
#include "Params.h"
#include "EEzyUI.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <memory>

class KickProcessor : public juce::AudioProcessor, private juce::Timer, private juce::AudioProcessorValueTreeState::Listener
{
public:
    KickProcessor();
    ~KickProcessor() override;
    void prepareToPlay (double sr, int) override { core.prepare (sr); }
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "EEzy Kick"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }
    int getNumPrograms() override { return (int) std::size (kickpresets::kList); }
    int getCurrentProgram() override { return program; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int i) override { return juce::isPositiveAndBelow (i, getNumPrograms()) ? kickpresets::kList[i].name : ""; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    bool loadUserFile (const juce::File&);
    void forceAlign() { alignDirty = true; }
    const kick::Sample* currentSample() const { return cur.load(); }
    std::pair<float, float> alignment() const { return { alignPol.load(), alignMs.load() }; }

    juce::AudioProcessorValueTreeState apvts;
    std::atomic<bool> easyMode { true };
    std::atomic<int> editorsOpen { 0 }, audition { 0 };
    ui::IOMeters::Source meters;

private:
    void parameterChanged (const juce::String&, float) override;
    void timerCallback() override;
    void updateCurrent();
    void setUser (std::unique_ptr<kick::Sample>, juce::MemoryBlock pcm);

    kick::Core core;
    int program = 0;
    std::atomic<const kick::Sample*> cur { nullptr }, user { nullptr };
    std::vector<std::unique_ptr<kick::Sample>> retained;
    juce::MemoryBlock userPcm; // int16 mono copy stored in the project
    std::atomic<bool> alignDirty { true };
    std::atomic<float> alignPol { 1.0f }, alignMs { 0.0f };
    int quietBlocks = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KickProcessor)
};
