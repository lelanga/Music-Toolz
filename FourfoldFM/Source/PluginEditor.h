#pragma once
#include "PluginProcessor.h"

namespace ui
{
using APVTS = juce::AudioProcessorValueTreeState;

class LookAndFeel : public juce::LookAndFeel_V4
{
public:
    LookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
};

struct Knob : juce::Component
{
    Knob (APVTS&, const juce::String& paramId, const juce::String& label);
    void resized() override;

    juce::Slider slider;
    juce::Label label;
    APVTS::SliderAttachment attachment;
};

struct Choice : juce::Component
{
    Choice (APVTS&, const juce::String& paramId, const juce::String& label);
    void resized() override;

    juce::ComboBox box;
    juce::Label label;
    APVTS::ComboBoxAttachment attachment;
};

class AlgorithmView : public juce::Component
{
public:
    explicit AlgorithmView (APVTS& s) : state (s) {}
    void paint (juce::Graphics&) override;
    int shown = -1;
private:
    APVTS& state;
};

class EnvelopeView : public juce::Component
{
public:
    EnvelopeView (APVTS&, int op);
    void paint (juce::Graphics&) override;
    bool refresh(); // true if parameters changed since last paint
private:
    std::array<std::atomic<float>*, 5> params {}; // A, D, S, R, level
    std::array<float, 5> cached {};
};

class OperatorPanel : public juce::Component
{
public:
    OperatorPanel (APVTS&, int op);
    void paint (juce::Graphics&) override;
    void resized() override;
    EnvelopeView envelope;
private:
    int opNumber;
    juce::OwnedArray<Knob> knobs;
};

struct Group : juce::Component
{
    explicit Group (juce::String t) : title (std::move (t)) {}
    void paint (juce::Graphics&) override;
    void resized() override;
    juce::String title;
    juce::OwnedArray<juce::Component> items;
};
} // namespace ui

class FourfoldEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit FourfoldEditor (FourfoldProcessor&);
    ~FourfoldEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    static constexpr int kBaseW = 1000, kBaseH = 640;
    void timerCallback() override;
    void buildPresetMenu();
    void stepPreset (int delta);

    FourfoldProcessor& proc;
    ui::LookAndFeel lnf;
    juce::Component content; // laid out at base size, scaled as a whole

    juce::Label title;
    juce::ComboBox presetBox;
    juce::TextButton prevButton { "<" }, nextButton { ">" };
    ui::AlgorithmView algoView;
    ui::Choice algoChoice;
    ui::Knob feedbackKnob;
    juce::OwnedArray<ui::OperatorPanel> opPanels;
    juce::OwnedArray<ui::Group> groups;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FourfoldEditor)
};
