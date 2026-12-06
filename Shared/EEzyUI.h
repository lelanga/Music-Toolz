#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

namespace eezy_anon
{
namespace col
{
    const juce::Colour bgTop    { 0xff12151c };
    const juce::Colour bgBottom { 0xff0b0d11 };
    const juce::Colour card     { 0xff171a21 };
    const juce::Colour cardEdge { 0xff262b35 };
    const juce::Colour well     { 0xff0d0f13 };
    const juce::Colour text     { 0xffe6e9ef };
    const juce::Colour dim      { 0xff7d8596 };
    const juce::Colour track    { 0xff2a2f3a };
    const juce::Colour accent   { 0xff35d0c0 };
    const std::array<juce::Colour, 8> band {
        juce::Colour (0xff35d0c0), juce::Colour (0xff4cc3ff), juce::Colour (0xff8a7dff), juce::Colour (0xffff6bd0),
        juce::Colour (0xffff6b7a), juce::Colour (0xffffb547), juce::Colour (0xffb5e655), juce::Colour (0xff3fd08a) };
}


inline juce::Label& styleCaption (juce::Label& l, const juce::String& text)
{
    l.setText (text, juce::dontSendNotification);
    l.setJustificationType (juce::Justification::centred);
    l.setColour (juce::Label::textColourId, col::dim);
    l.setFont (juce::FontOptions (10.5f));
    l.setInterceptsMouseClicks (false, false);
    return l;
}

} // namespace eezy_anon
using namespace eezy_anon;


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


// ---- LookAndFeel (shared EEzy design language) -------------------------------
inline LookAndFeel::LookAndFeel()
{
    setColour (juce::Slider::textBoxTextColourId, col::text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Label::textColourId, col::text);
    setColour (juce::ComboBox::backgroundColourId, col::well);
    setColour (juce::ComboBox::outlineColourId, col::cardEdge);
    setColour (juce::ComboBox::textColourId, col::text);
    setColour (juce::ComboBox::arrowColourId, col::dim);
    setColour (juce::PopupMenu::backgroundColourId, col::card);
    setColour (juce::PopupMenu::textColourId, col::text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, col::accent.withAlpha (0.25f));
    setColour (juce::PopupMenu::highlightedTextColourId, col::text);
    setColour (juce::PopupMenu::headerTextColourId, col::band[5]);
    setColour (juce::TextButton::buttonColourId, col::well);
    setColour (juce::TextButton::textColourOffId, col::text);
    setColour (juce::TextButton::textColourOnId, col::bgBottom);
}

inline void LookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider& s)
{
    const auto accent = s.findColour (juce::Slider::rotarySliderFillColourId);
    const auto bounds = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (4.0f);
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto c = bounds.getCentre();
    const float angle = start + pos * (end - start);
    const float stroke = juce::jmax (2.5f, radius * 0.13f);
    const float arcR = radius - stroke;

    // Bipolar parameters (gain) draw from the centre.
    const bool bipolar = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
    const float from = bipolar ? start + (float) s.valueToProportionOfLength (0.0) * (end - start) : start;

    juce::Path track, value;
    track.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, start, end, true);
    value.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, juce::jmin (from, angle), juce::jmax (from, angle), true);
    const juce::PathStrokeType arcStroke (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    g.setColour (col::track);
    g.strokePath (track, arcStroke);
    g.setColour (accent.withAlpha (0.18f));
    g.strokePath (value, juce::PathStrokeType (stroke * 2.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (accent);
    g.strokePath (value, arcStroke);

    const float capR = arcR - stroke * 1.4f;
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2c313c), c.x, c.y - capR, juce::Colour (0xff1a1d24), c.x, c.y + capR, false));
    g.fillEllipse (c.x - capR, c.y - capR, capR * 2.0f, capR * 2.0f);
    g.setColour (juce::Colours::white.withAlpha (0.06f));
    g.drawEllipse (c.x - capR, c.y - capR, capR * 2.0f, capR * 2.0f, 1.0f);
    const auto dot = c.getPointOnCircumference (capR * 0.68f, angle);
    const float dotR = juce::jmax (1.8f, capR * 0.13f);
    g.setColour (accent.brighter (0.3f));
    g.fillEllipse (dot.x - dotR, dot.y - dotR, dotR * 2.0f, dotR * 2.0f);
}

inline void LookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool)
{
    const auto accent = b.findColour (juce::ToggleButton::tickColourId);
    const auto r = b.getLocalBounds().toFloat().withSizeKeepingCentre (40.0f, 20.0f);
    const bool on = b.getToggleState();
    g.setColour (on ? accent.withAlpha (highlighted ? 0.55f : 0.45f) : col::track);
    g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    const float d = r.getHeight() - 6.0f;
    g.setColour (on ? accent : col::dim);
    g.fillEllipse (on ? r.getRight() - d - 3.0f : r.getX() + 3.0f, r.getY() + 3.0f, d, d);
}

inline void LookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    const auto r = juce::Rectangle<int> (w, h).toFloat().reduced (0.5f);
    g.setColour (box.findColour (juce::ComboBox::backgroundColourId));
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (box.findColour (juce::ComboBox::outlineColourId));
    g.drawRoundedRectangle (r, 6.0f, 1.0f);
    juce::Path arrow;
    const float ax = (float) w - 14.0f, ay = (float) h * 0.5f;
    arrow.startNewSubPath (ax - 4.0f, ay - 2.0f);
    arrow.lineTo (ax, ay + 2.0f);
    arrow.lineTo (ax + 4.0f, ay - 2.0f);
    g.setColour (box.findColour (juce::ComboBox::arrowColourId));
    g.strokePath (arrow, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

inline void LookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& bg, bool highlighted, bool down)
{
    const auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const bool on = b.getToggleState();
    auto fill = on ? bg : (down ? col::track.brighter (0.2f) : highlighted ? col::track : col::well);
    g.setColour (fill);
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (on ? bg.brighter (0.3f) : col::cardEdge);
    g.drawRoundedRectangle (r, 6.0f, 1.0f);
}

inline juce::Font LookAndFeel::getComboBoxFont (juce::ComboBox& b) { return juce::FontOptions (juce::jmin (14.0f, (float) b.getHeight() * 0.55f)); }
inline juce::Font LookAndFeel::getTextButtonFont (juce::TextButton&, int h) { return juce::FontOptions (juce::jmin (13.0f, (float) h * 0.55f), juce::Font::bold); }

inline juce::Label* LookAndFeel::createSliderTextBox (juce::Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    l->setFont (juce::FontOptions (12.5f));
    l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
    l->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    return l;
}

// ---- Controls ---------------------------------------------------------------
inline Knob::Knob (APVTS& s, const juce::String& paramId, const juce::String& text, juce::Colour accent)
    : slider (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow), attachment (s, paramId, slider)
{
    slider.setColour (juce::Slider::rotarySliderFillColourId, accent);
    slider.setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
    if (auto* p = s.getParameter (paramId))
        slider.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
    addAndMakeVisible (slider);
    addAndMakeVisible (styleCaption (label, text));
}

inline void Knob::resized()
{
    auto r = getLocalBounds();
    label.setBounds (r.removeFromTop (13));
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, r.getWidth(), 14);
    slider.setBounds (r);
}

// Items must exist before the attachment syncs the selection, hence the comma expression.
inline Choice::Choice (APVTS& s, const juce::String& paramId, const juce::String& text)
    : attachment ((box.addItemList (s.getParameter (paramId)->getAllValueStrings(), 1), s), paramId, box)
{
    box.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (box);
    addAndMakeVisible (styleCaption (label, text));
}

inline void Choice::resized()
{
    auto r = getLocalBounds();
    label.setBounds (r.removeFromTop (13));
    box.setBounds (r.withSizeKeepingCentre (r.getWidth(), juce::jmin (26, r.getHeight())));
}

inline Toggle::Toggle (APVTS& s, const juce::String& paramId, const juce::String& text, juce::Colour accent)
    : attachment (s, paramId, button)
{
    button.setColour (juce::ToggleButton::tickColourId, accent);
    addAndMakeVisible (button);
    addAndMakeVisible (styleCaption (label, text));
}

inline void Toggle::resized()
{
    auto r = getLocalBounds();
    label.setBounds (r.removeFromTop (13));
    button.setBounds (r.withSizeKeepingCentre (r.getWidth(), 28));
}

inline void Card::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (col::card);
    g.fillRoundedRectangle (r, 10.0f);
    g.setColour (col::cardEdge);
    g.drawRoundedRectangle (r, 10.0f, 1.0f);
    auto header = getLocalBounds().reduced (12, 8).removeFromTop (16);
    g.setColour (accent);
    g.fillEllipse (header.removeFromLeft (7).withSizeKeepingCentre (7, 7).toFloat());
    header.removeFromLeft (7);
    g.setColour (col::text.withAlpha (0.9f));
    g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
    g.drawText (title, header, juce::Justification::centredLeft);
}


inline void Card::resized()
{
    // Dropdowns get a wider slot than knobs and toggles.
    const auto weight = [] (juce::Component* c) { return dynamic_cast<Choice*> (c) != nullptr ? 1.6f : 1.0f; };
    auto r = content();
    float total = 0.0f;
    for (auto* c : items) total += weight (c);
    if (total <= 0.0f) return;
    const float unit = (float) r.getWidth() / total;
    for (auto* c : items)
        c->setBounds (r.removeFromLeft (juce::roundToInt (unit * weight (c))).reduced (2, 0));
}


// Input / reduction / output peak meters with an optional footer line.
class IOMeters : public juce::Component
{
public:
    struct Source { std::atomic<float> inL { 0 }, inR { 0 }, outL { 0 }, outR { 0 }, gr { 0 }; };
    void update (Source& s, const juce::String& footerText)
    {
        const auto take = [] (std::atomic<float>& a) { return a.exchange (0.0f); };
        const auto fall = [] (float now, float prev) { return juce::jmax (now, prev * 0.88f); };
        inL = fall (take (s.inL), inL); inR = fall (take (s.inR), inR);
        outL = fall (take (s.outL), outL); outR = fall (take (s.outR), outR);
        gr = juce::jmax (take (s.gr), gr * 0.85f);
        if (++holdTicks > 45) { holdTicks = 0; inHold = outHold = 0.0f; }
        inHold = juce::jmax (inHold, inL, inR);
        outHold = juce::jmax (outHold, outL, outR);
        footer = footerText;
        repaint();
    }
    void paint (juce::Graphics& g) override
    {
        const auto bounds = getLocalBounds().toFloat();
        g.setColour (col::card);
        g.fillRoundedRectangle (bounds, 10.0f);
        g.setColour (col::cardEdge);
        g.drawRoundedRectangle (bounds.reduced (0.5f), 10.0f, 1.0f);
        auto r = bounds.reduced (10.0f);
        auto foot = r.removeFromBottom (40.0f);
        auto labels = r.removeFromTop (14.0f);
        constexpr float range = 48.0f;
        const auto bar = [&] (juce::Rectangle<float> a, float level, juce::Colour c)
        {
            g.setColour (col::well);
            g.fillRoundedRectangle (a, 3.0f);
            const float db = juce::Decibels::gainToDecibels (level, -range);
            auto fill = a.withTop (a.getBottom() - a.getHeight() * (db + range) / range);
            g.setGradientFill (juce::ColourGradient (c, 0.0f, a.getBottom(), level > 0.97f ? col::band[4] : c.brighter (0.4f), 0.0f, a.getY(), false));
            g.fillRoundedRectangle (fill, 3.0f);
        };
        const float colW = r.getWidth() / 3.0f;
        auto inA = r.removeFromLeft (colW).reduced (4.0f, 4.0f);
        auto grA = r.removeFromLeft (colW).reduced (8.0f, 4.0f);
        auto outA = r.reduced (4.0f, 4.0f);
        bar (inA.removeFromLeft (inA.getWidth() * 0.5f).reduced (1.0f, 0.0f), inL, col::dim);
        bar (inA.reduced (1.0f, 0.0f), inR, col::dim);
        bar (outA.removeFromLeft (outA.getWidth() * 0.5f).reduced (1.0f, 0.0f), outL, col::accent);
        bar (outA.reduced (1.0f, 0.0f), outR, col::accent);
        if (showGr)
        {
            g.setColour (col::well);
            g.fillRoundedRectangle (grA, 3.0f);
            g.setColour (col::band[4]);
            g.fillRoundedRectangle (grA.withHeight (grA.getHeight() * juce::jmin (gr, 24.0f) / 24.0f), 3.0f);
        }
        g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
        g.setColour (col::dim);
        const float lw = labels.getWidth() / 3.0f;
        g.drawText ("IN", labels.removeFromLeft (lw), juce::Justification::centred);
        g.drawText (grLabel, labels.removeFromLeft (lw), juce::Justification::centred);
        g.drawText ("OUT", labels, juce::Justification::centred);
        const auto dbStr = [] (float lin) { return lin < 0.001f ? juce::String ("-inf") : juce::String (juce::Decibels::gainToDecibels (lin), 1); };
        auto vals = foot.removeFromTop (18.0f);
        g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
        g.setColour (col::text);
        g.drawText (dbStr (inHold), vals.removeFromLeft (lw), juce::Justification::centred);
        g.setColour (col::band[4]);
        if (showGr) g.drawText (gr < 0.05f ? juce::String ("0.0") : juce::String (gr, 1), vals.removeFromLeft (lw), juce::Justification::centred);
        g.setColour (col::text);
        g.drawText (dbStr (outHold), vals, juce::Justification::centred);
        g.setFont (juce::FontOptions (10.5f));
        g.setColour (col::accent);
        g.drawText (footer, foot, juce::Justification::centred);
    }
    juce::String grLabel { "GR" };
    bool showGr = true;
private:
    float inL = 0, inR = 0, outL = 0, outR = 0, gr = 0, inHold = 0, outHold = 0;
    int holdTicks = 0;
    juce::String footer;
};
} // namespace ui
