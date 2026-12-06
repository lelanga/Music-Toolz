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
    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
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

struct Card : juce::Component
{
    Card (juce::String t, juce::Colour a) : title (std::move (t)), accent (a) {}
    void paint (juce::Graphics&) override;
    void resized() override; // lays out owned items in one evenly spaced row
    juce::Rectangle<int> content() const { return getLocalBounds().reduced (10).withTrimmedTop (22); }
    template <typename T, typename... Args> T& add (Args&&... args)
    {
        auto* c = new T (std::forward<Args> (args)...);
        items.add (c);
        addAndMakeVisible (c);
        return *c;
    }
    juce::String title;
    juce::Colour accent;
    juce::OwnedArray<juce::Component> items;
};

// Row of style pills bound to the Style parameter.
class StyleBar : public juce::Component
{
public:
    explicit StyleBar (APVTS&);
    void resized() override;
private:
    juce::OwnedArray<juce::TextButton> pills;
    juce::ParameterAttachment attachment;
};

// Scrolling output / gain-reduction history with ceiling, short-term loudness and target lines.
class Display : public juce::Component
{
public:
    explicit Display (EEzyLProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void tick();
private:
    static constexpr int kPoints = 600; // 6 s at 100 points per second
    static constexpr float kTop = 0.0f, kBottom = -48.0f;
    float yFor (float db) const;
    EEzyLProcessor& proc;
    juce::Rectangle<float> graph;
    std::array<EEzyLProcessor::HistoryPoint, kPoints> ring {};
    std::array<EEzyLProcessor::HistoryPoint, 256> pullBuf {};
    int write = 0;
};

// LUFS (BS.1770 / EBU R128) readouts with the target status.
class LoudnessPanel : public juce::Component
{
public:
    explicit LoudnessPanel (EEzyLProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void tick() { repaint(); }
private:
    EEzyLProcessor& proc;
    juce::TextButton resetButton { "Reset" };
};

class Meters : public juce::Component
{
public:
    void paint (juce::Graphics&) override;
    void update (EEzyLProcessor::Meters&);
private:
    float inL = 0, inR = 0, outL = 0, outR = 0, gr = 0, clip = 0, inHold = 0, outHold = 0, grHold = 0, clipHold = 0;
    int holdTicks = 0;
};
} // namespace ui

class EEzyLEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit EEzyLEditor (EEzyLProcessor&);
    ~EEzyLEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    static constexpr int kBaseW = 1100, kBaseH = 700;
    void timerCallback() override;
    void stepPreset (int delta);
    void setEasy (bool easy);
    void showStatus (const juce::String&, int ticks = 90);

    EEzyLProcessor& proc;
    ui::LookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 700 };
    juce::Component content;
    juce::ComboBox presetBox;
    juce::TextButton prevButton { "<" }, nextButton { ">" }, easyButton { "Easy" }, expertButton { "Expert" }, learnButton { "Learn" };
    juce::Label status;
    ui::StyleBar styleBar;
    ui::Display display;
    ui::LoudnessPanel loudness;
    ui::Meters meters;
    ui::Card easyLimit, easyLoud, easyColour;
    ui::Card exLimit, exClip, exSat, exTone, exLoud, exOut;
    int statusTicks = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EEzyLEditor)
};
