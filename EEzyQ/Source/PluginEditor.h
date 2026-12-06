#pragma once
#include "PluginProcessor.h"
#include <juce_dsp/juce_dsp.h>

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
    juce::Rectangle<int> content() const { return getLocalBounds().reduced (10).withTrimmedTop (22); }
    juce::String title;
    juce::Colour accent;
};

// Interactive frequency-response + analyzer display.
class SpectrumView : public juce::Component
{
public:
    SpectrumView (EEzyQProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseMove (const juce::MouseEvent&) override;

    void tick(); // called by the editor timer: analyzer + curve refresh
    int smartClean(); // returns number of bands placed, or -1 if there is no analysed audio yet

    std::function<void (int)> onSelect;
    int selected = 0;

private:
    static constexpr int kFftOrder = 12, kFftSize = 1 << kFftOrder, kPoints = 320;

    float xForFreq (float f) const;
    float freqForX (float x) const;
    float yForDb (float db) const;
    float dbForY (float y) const;
    float yForSpectrum (float db) const;
    int bandAt (juce::Point<float>) const;
    juce::Point<float> nodePos (int band) const;
    float param (int band, const char* name) const;
    void setParam (int band, const char* name, float value);
    void computeSpectrum (std::vector<float>& ring, int& writePos, int& fresh, std::array<float, kPoints>& out, bool& has);
    void updateCurve();
    void showBandMenu (int band);

    EEzyQProcessor& proc;
    juce::Rectangle<float> plot;
    juce::dsp::FFT fft { kFftOrder };
    juce::dsp::WindowingFunction<float> window { (size_t) kFftSize, juce::dsp::WindowingFunction<float>::hann };
    std::vector<float> preRing, postRing, fftData, pullBuf;
    int preWrite = 0, postWrite = 0, preFresh = 0, postFresh = 0;
    std::array<float, kPoints> preDb {}, postDb {}, avgDb {}, curveDb {}, detect {};
    std::array<std::array<float, kPoints>, eq::kNumBands> bandDb {};
    std::array<float, kPoints> pointFreq {};
    bool hasPre = false, hasPost = false, detectFresh = false;
    int avgFrames = 0;
    juce::String curveKey;
    int dragging = -1, hover = -1;
};

class BandStrip : public Card
{
public:
    BandStrip (APVTS&);
    void resized() override;
    void select (int band);
    std::function<void (int)> onSelect;
    void refreshPills();
    void setEasy (bool);
private:
    bool easy = true;
    APVTS& state;
    int band = 0;
    juce::OwnedArray<juce::TextButton> pills;
    juce::OwnedArray<juce::Component> controls;
};
} // namespace ui

// Peak bars for input (grey) and output (teal), L/R each.
class IoBars : public juce::Component
{
public:
    void update (EEzyQProcessor& p)
    {
        for (size_t i = 0; i < 4; ++i)
        {
            const float v = p.ioPeak[i].exchange (0.0f);
            lvl[i] = juce::jmax (v, lvl[i] * 0.88f);
            hold[i < 2 ? 0 : 1] = juce::jmax (hold[i < 2 ? 0 : 1], lvl[i]);
        }
        if (++ticks > 45) { ticks = 0; hold[0] = hold[1] = 0.0f; }
        repaint();
    }
    void paint (juce::Graphics&) override;
private:
    std::array<float, 4> lvl {}; std::array<float, 2> hold {}; int ticks = 0;
};

class EEzyQEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit EEzyQEditor (EEzyQProcessor&);
    ~EEzyQEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    static constexpr int kBaseW = 1000, kBaseH = 640;
    void timerCallback() override;
    void stepPreset (int delta);

    EEzyQProcessor& proc;
    ui::LookAndFeel lnf;
    juce::Component content;
    juce::ComboBox presetBox;
    juce::TextButton prevButton { "<" }, nextButton { ">" }, cleanButton { "Smart Clean" }, easyButton { "Easy" }, expertButton { "Expert" };
    void setEasy (bool);
    juce::Label status;
    ui::Choice analyzerChoice;
    ui::SpectrumView spectrum;
    ui::BandStrip strip;
    ui::Card outCard { "OUTPUT", juce::Colours::white };
    ui::Toggle autoGainToggle;
    ui::Knob outKnob;
    ui::Knob widthKnob;
    IoBars bars;
    juce::Label autoGainLabel;
    float meter = 0.0f;
    int statusTicks = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EEzyQEditor)
};
