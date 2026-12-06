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
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getLabelFont (juce::Label&) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;
};

struct Knob : juce::Component
{
    Knob (APVTS&, const juce::String& paramId, const juce::String& label, juce::Colour accent);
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

struct Toggle : juce::Component
{
    Toggle (APVTS&, const juce::String& paramId, const juce::String& label, juce::Colour accent);
    void resized() override;

    juce::ToggleButton button;
    juce::Label label;
    APVTS::ButtonAttachment attachment;
};

// Rounded panel with a coloured title; lays out its items in one weighted row.
struct Card : juce::Component
{
    Card (juce::String title, juce::Colour accent) : title (std::move (title)), accent (accent) {}
    void paint (juce::Graphics&) override;
    void resized() override;
    juce::Rectangle<int> content() const { return getLocalBounds().reduced (10).withTrimmedTop (22); }

    juce::String title;
    juce::Colour accent;
    juce::OwnedArray<juce::Component> items;
};

class AlgorithmView : public juce::Component
{
public:
    explicit AlgorithmView (APVTS& s);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void step (int delta);
    int shown = -1;
private:
    APVTS& state;
    juce::RangedAudioParameter* param;
};

class EnvelopeView : public juce::Component
{
public:
    EnvelopeView (APVTS&, int op, juce::Colour accent);
    void paint (juce::Graphics&) override;
    bool needsRepaint() const;
private:
    std::array<std::atomic<float>*, 5> params {}; // A, D, S, R, level
    std::array<float, 5> cached {};
    juce::Colour accent;
};

class Scope : public juce::Component
{
public:
    explicit Scope (EEzyProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void update();
private:
    EEzyProcessor& proc;
    std::array<float, EEzyProcessor::kScopeSize> data {};
    float meter = 0.0f;
};

class OperatorCard : public juce::Component
{
public:
    OperatorCard (APVTS&, int op);
    void paint (juce::Graphics&) override;
    void resized() override;
    EnvelopeView envelope;
    int role = -1; // 1 = carrier, 0 = modulator (repainted when the algorithm changes)
private:
    APVTS& state;
    int opNumber;
    juce::Colour accent;
    juce::OwnedArray<Knob> knobs;
};
} // namespace ui

class EEzyEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit EEzyEditor (EEzyProcessor&);
    ~EEzyEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    static constexpr int kBaseW = 1100, kBaseH = 700;
    void timerCallback() override;
    void buildPresetMenu();
    void stepPreset (int delta);
    void setEasy (bool);
    ui::Card* addCard (const juce::String& title, juce::Colour accent, std::initializer_list<juce::Component*> items);

    EEzyProcessor& proc;
    ui::LookAndFeel lnf;
    juce::Component content; // laid out at base size, scaled as a whole

    juce::ComboBox presetBox;
    juce::TextButton prevButton { "<" }, nextButton { ">" }, algoPrev { "<" }, algoNext { ">" };
    juce::Label voiceCount;
    juce::TextButton easyButton { "Easy" }, expertButton { "Expert" };
    ui::Card algoCard { "ALGORITHM", juce::Colours::white }, scopeCard { "OUTPUT", juce::Colours::white };
    ui::AlgorithmView algoView;
    ui::Knob feedbackKnob;
    ui::Scope scope;
    juce::OwnedArray<ui::OperatorCard> opCards;
    juce::OwnedArray<ui::Card> cards;
    ui::Card *voiceCard = nullptr, *mpeCard = nullptr, *masterCard = nullptr;
    std::array<ui::Card*, 5> fxCards {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EEzyEditor)
};
