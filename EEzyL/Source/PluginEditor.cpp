#include "PluginEditor.h"
#include "Presets.h"

using namespace lm;

namespace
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


juce::Label& styleCaption (juce::Label& l, const juce::String& text)
{
    l.setText (text, juce::dontSendNotification);
    l.setJustificationType (juce::Justification::centred);
    l.setColour (juce::Label::textColourId, col::dim);
    l.setFont (juce::FontOptions (10.5f));
    l.setInterceptsMouseClicks (false, false);
    return l;
}

} // namespace

namespace ui
{
// ---- LookAndFeel (shared EEzy design language) -------------------------------
LookAndFeel::LookAndFeel()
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

void LookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider& s)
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

void LookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool)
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

void LookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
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

void LookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& bg, bool highlighted, bool down)
{
    const auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const bool on = b.getToggleState();
    auto fill = on ? bg : (down ? col::track.brighter (0.2f) : highlighted ? col::track : col::well);
    g.setColour (fill);
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (on ? bg.brighter (0.3f) : col::cardEdge);
    g.drawRoundedRectangle (r, 6.0f, 1.0f);
}

juce::Font LookAndFeel::getComboBoxFont (juce::ComboBox& b) { return juce::FontOptions (juce::jmin (14.0f, (float) b.getHeight() * 0.55f)); }
juce::Font LookAndFeel::getTextButtonFont (juce::TextButton&, int h) { return juce::FontOptions (juce::jmin (13.0f, (float) h * 0.55f), juce::Font::bold); }

juce::Label* LookAndFeel::createSliderTextBox (juce::Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    l->setFont (juce::FontOptions (12.5f));
    l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
    l->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    return l;
}

// ---- Controls ---------------------------------------------------------------
Knob::Knob (APVTS& s, const juce::String& paramId, const juce::String& text, juce::Colour accent)
    : slider (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow), attachment (s, paramId, slider)
{
    slider.setColour (juce::Slider::rotarySliderFillColourId, accent);
    slider.setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
    if (auto* p = s.getParameter (paramId))
        slider.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
    addAndMakeVisible (slider);
    addAndMakeVisible (styleCaption (label, text));
}

void Knob::resized()
{
    auto r = getLocalBounds();
    label.setBounds (r.removeFromTop (13));
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, r.getWidth(), 14);
    slider.setBounds (r);
}

// Items must exist before the attachment syncs the selection, hence the comma expression.
Choice::Choice (APVTS& s, const juce::String& paramId, const juce::String& text)
    : attachment ((box.addItemList (s.getParameter (paramId)->getAllValueStrings(), 1), s), paramId, box)
{
    box.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (box);
    addAndMakeVisible (styleCaption (label, text));
}

void Choice::resized()
{
    auto r = getLocalBounds();
    label.setBounds (r.removeFromTop (13));
    box.setBounds (r.withSizeKeepingCentre (r.getWidth(), juce::jmin (26, r.getHeight())));
}

Toggle::Toggle (APVTS& s, const juce::String& paramId, const juce::String& text, juce::Colour accent)
    : attachment (s, paramId, button)
{
    button.setColour (juce::ToggleButton::tickColourId, accent);
    addAndMakeVisible (button);
    addAndMakeVisible (styleCaption (label, text));
}

void Toggle::resized()
{
    auto r = getLocalBounds();
    label.setBounds (r.removeFromTop (13));
    button.setBounds (r.withSizeKeepingCentre (r.getWidth(), 28));
}

void Card::paint (juce::Graphics& g)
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


void Card::resized()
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

// ---- Style pills ------------------------------------------------------------
StyleBar::StyleBar (APVTS& s)
    : attachment (*s.getParameter (id::style), [this] (float v)
      {
          for (int i = 0; i < pills.size(); ++i) pills[i]->setToggleState (i == juce::roundToInt (v), juce::dontSendNotification);
      })
{
    const juce::StringArray tips { "Transparent, low distortion: the all-rounder", "Shorter attack keeps the snap of drums",
                                   "Fast and dense for maximum loudness", "Longest attack and hold: near-zero distortion",
                                   "Even release that glues a bus together", "Loud yet clean, for modern masters" };
    for (int i = 0; i < styleNames().size(); ++i)
    {
        auto* b = pills.add (new juce::TextButton (styleNames()[i]));
        b->setClickingTogglesState (false);
        b->setColour (juce::TextButton::buttonOnColourId, col::band[(size_t) (i + 1) % 8].withAlpha (0.85f));
        b->setTooltip (tips[i]);
        b->onClick = [this, i] { attachment.setValueAsCompleteGesture ((float) i); };
        addAndMakeVisible (b);
    }
    attachment.sendInitialUpdate();
}

void StyleBar::resized()
{
    auto r = getLocalBounds();
    const int w = r.getWidth() / pills.size();
    for (auto* b : pills) b->setBounds (r.removeFromLeft (w).reduced (3, 0));
}

// ---- Display ----------------------------------------------------------------
Display::Display (EEzyLProcessor& p) : proc (p)
{
    for (auto& h : ring) h = { -120.0f, -120.0f, 0.0f, -120.0f };
}

void Display::resized() { graph = getLocalBounds().toFloat().reduced (10.0f).withTrimmedLeft (24.0f); }

float Display::yFor (float db) const
{
    return juce::jmap (juce::jlimit (kBottom, kTop, db), kTop, kBottom, graph.getY(), graph.getBottom());
}

void Display::tick()
{
    int got;
    while ((got = proc.pullHistory (pullBuf.data(), (int) pullBuf.size())) > 0)
        for (int i = 0; i < got; ++i)
        {
            ring[(size_t) write] = pullBuf[(size_t) i];
            write = (write + 1) % kPoints;
        }
    repaint();
}

void Display::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    g.setColour (col::well);
    g.fillRoundedRectangle (bounds, 10.0f);
    g.setColour (col::cardEdge);
    g.drawRoundedRectangle (bounds.reduced (0.5f), 10.0f, 1.0f);

    g.setFont (juce::FontOptions (10.0f));
    for (float db = kTop; db >= kBottom; db -= 6.0f)
    {
        const float y = yFor (db);
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        g.drawHorizontalLine ((int) y, graph.getX(), graph.getRight());
        g.setColour (col::dim.withAlpha (0.8f));
        g.drawText (juce::String ((int) db), juce::Rectangle<float> (graph.getX() - 30.0f, y - 7.0f, 26.0f, 14.0f), juce::Justification::centredRight);
    }

    const float dx = graph.getWidth() / (float) (kPoints - 1);
    juce::Path in, out, gr, lufs;
    out.startNewSubPath (graph.getX(), graph.getBottom());
    bool lufsStarted = false;
    for (int i = 0; i < kPoints; ++i)
    {
        const auto& h = ring[(size_t) ((write + i) % kPoints)];
        const float x = graph.getX() + (float) i * dx;
        if (i == 0) in.startNewSubPath (x, yFor (h.inDb)); else in.lineTo (x, yFor (h.inDb));
        out.lineTo (x, yFor (h.outDb));
        const float gy = graph.getY() + juce::jmin (-h.grDb, 24.0f) / (kTop - kBottom) * graph.getHeight();
        if (i == 0) gr.startNewSubPath (x, gy); else gr.lineTo (x, gy);
        if (h.shortLufs > kBottom)
        {
            if (! lufsStarted) { lufs.startNewSubPath (x, yFor (h.shortLufs)); lufsStarted = true; }
            else lufs.lineTo (x, yFor (h.shortLufs));
        }
    }
    out.lineTo (graph.getRight(), graph.getBottom());
    out.closeSubPath();

    g.setGradientFill (juce::ColourGradient (col::accent.withAlpha (0.45f), 0.0f, graph.getY(), col::accent.withAlpha (0.05f), 0.0f, graph.getBottom(), false));
    g.fillPath (out);
    g.setColour (col::accent.withAlpha (0.8f));
    g.strokePath (out, juce::PathStrokeType (1.2f));
    g.setColour (juce::Colours::white.withAlpha (0.35f));
    g.strokePath (in, juce::PathStrokeType (1.0f));

    juce::Path grFill (gr);
    grFill.lineTo (graph.getRight(), graph.getY());
    grFill.lineTo (graph.getX(), graph.getY());
    grFill.closeSubPath();
    g.setColour (col::band[4].withAlpha (0.18f));
    g.fillPath (grFill);
    g.setColour (col::band[4]);
    g.strokePath (gr, juce::PathStrokeType (1.8f));

    if (lufsStarted)
    {
        g.setColour (col::band[5]);
        g.strokePath (lufs, juce::PathStrokeType (2.0f));
    }

    const float dash[] { 6.0f, 4.0f };
    const float ceil = proc.apvts.getRawParameterValue (id::ceiling)->load();
    g.setColour (col::band[4].withAlpha (0.8f));
    g.drawDashedLine (juce::Line<float> (graph.getX(), yFor (ceil), graph.getRight(), yFor (ceil)), dash, 2, 1.2f);
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.drawText ("Ceiling " + juce::String (ceil, 1) + (proc.apvts.getRawParameterValue (id::truePeak)->load() > 0.5f ? " dBTP" : " dB"),
                juce::Rectangle<float> (graph.getRight() - 160.0f, yFor (ceil) + 2.0f, 156.0f, 15.0f), juce::Justification::centredRight);

    const float tgt = proc.targetLufs();
    if (tgt < 0.0f)
    {
        g.setColour (col::band[7]);
        g.drawDashedLine (juce::Line<float> (graph.getX(), yFor (tgt), graph.getRight(), yFor (tgt)), dash, 2, 1.2f);
        g.drawText ("Target " + juce::String (tgt, 1) + " LUFS", juce::Rectangle<float> (graph.getRight() - 160.0f, yFor (tgt) - 17.0f, 156.0f, 15.0f),
                    juce::Justification::centredRight);
    }

    g.setFont (juce::FontOptions (10.5f));
    auto legend = graph.withTrimmedTop (graph.getHeight() - 18.0f).withHeight (14.0f).translated (4.0f, 0.0f);
    g.setColour (col::text.withAlpha (0.6f)); g.drawText ("Input", legend.removeFromLeft (40.0f), juce::Justification::centredLeft);
    g.setColour (col::accent);                g.drawText ("Output", legend.removeFromLeft (46.0f), juce::Justification::centredLeft);
    g.setColour (col::band[4]);               g.drawText ("Gain reduction", legend.removeFromLeft (90.0f), juce::Justification::centredLeft);
    g.setColour (col::band[5]);               g.drawText ("Short-term LUFS", legend.removeFromLeft (100.0f), juce::Justification::centredLeft);
}

// ---- Loudness panel ---------------------------------------------------------
LoudnessPanel::LoudnessPanel (EEzyLProcessor& p) : proc (p)
{
    resetButton.setTooltip ("Reset the integrated loudness, LRA and true-peak maximum");
    resetButton.onClick = [this] { proc.resetMeters(); };
    addAndMakeVisible (resetButton);
}

void LoudnessPanel::resized() { resetButton.setBounds (getWidth() - 62, 8, 52, 20); }

void LoudnessPanel::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    g.setColour (col::card);
    g.fillRoundedRectangle (bounds, 10.0f);
    g.setColour (col::cardEdge);
    g.drawRoundedRectangle (bounds.reduced (0.5f), 10.0f, 1.0f);

    auto& m = proc.meters;
    const auto lufsText = [] (float v) { return v <= -69.9f ? juce::String ("--") : juce::String (v, 1); };
    auto r = getLocalBounds().reduced (12, 8);
    auto head = r.removeFromTop (20);
    g.setColour (col::band[5]);
    g.fillEllipse (head.removeFromLeft (7).withSizeKeepingCentre (7, 7).toFloat());
    head.removeFromLeft (7);
    g.setColour (col::text.withAlpha (0.9f));
    g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
    g.drawText ("LOUDNESS", head, juce::Justification::centredLeft);

    // Integrated vs target
    const float integ = m.integrated.load(), tgt = proc.targetLufs();
    juce::Colour state = col::text;
    juce::String delta;
    if (tgt < 0.0f && integ > -69.9f)
    {
        const float d = integ - tgt;
        state = std::abs (d) <= 1.0f ? col::band[7] : std::abs (d) <= 3.0f ? col::band[5] : col::band[4];
        delta = (d >= 0.0f ? "+" : "") + juce::String (d, 1) + " LU vs target";
    }
    r.removeFromTop (6);
    g.setColour (state);
    g.setFont (juce::FontOptions (34.0f, juce::Font::bold));
    g.drawText (lufsText (integ), r.removeFromTop (38), juce::Justification::centred);
    g.setColour (col::dim);
    g.setFont (juce::FontOptions (11.0f));
    g.drawText ("LUFS integrated", r.removeFromTop (14), juce::Justification::centred);
    const int t = (int) proc.apvts.getRawParameterValue (id::target)->load();
    g.setColour (tgt < 0.0f ? state : col::dim);
    g.drawText (tgt < 0.0f ? juce::String (targets()[(size_t) t].name) + (delta.isNotEmpty() ? "  |  " + delta : juce::String())
                           : juce::String ("No loudness target"), r.removeFromTop (16), juce::Justification::centred);
    r.removeFromTop (8);

    const float tpMax = m.tpMax.load(), sTerm = m.shortTerm.load();
    const std::array<std::pair<juce::String, juce::String>, 8> rows { {
        { "Momentary", lufsText (m.momentary.load()) + " LUFS" },
        { "Short-term", lufsText (sTerm) + " LUFS" },
        { "Loudness range", juce::String (m.lra.load(), 1) + " LU" },
        { "True peak max", tpMax <= -100.0f ? juce::String ("--") : juce::String (tpMax, 1) + " dBTP" },
        { "PLR", integ > -69.9f && tpMax > -100.0f ? juce::String (tpMax - integ, 1) + " LU" : juce::String ("--") },
        { "PSR", sTerm > -69.9f ? juce::String (m.tpRecent.load() - sTerm, 1) + " LU" : juce::String ("--") },
        { "RMS (AES17)", m.rms.load() <= -100.0f ? juce::String ("--") : juce::String (m.rms.load(), 1) + " dB" },
        { "Input short-term", lufsText (m.inShort.load()) + " LUFS" } } };
    const int rowH = juce::jmax (14, (r.getHeight() - 44) / (int) rows.size());
    for (const auto& row : rows)
    {
        auto line = r.removeFromTop (rowH);
        g.setFont (juce::FontOptions (11.0f));
        g.setColour (col::dim);
        g.drawText (row.first, line, juce::Justification::centredLeft);
        g.setColour (row.first == "True peak max" && tpMax > proc.apvts.getRawParameterValue (id::ceiling)->load() + 0.05f ? col::band[4] : col::text);
        g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
        g.drawText (row.second, line, juce::Justification::centredRight);
    }

    // Correlation bar (-1 .. +1)
    r.removeFromTop (4);
    auto corrArea = r.removeFromTop (14);
    g.setColour (col::dim);
    g.setFont (juce::FontOptions (10.5f));
    g.drawText ("Correlation", corrArea.removeFromLeft (70), juce::Justification::centredLeft);
    auto bar = corrArea.toFloat().reduced (2.0f, 3.0f);
    g.setColour (col::well);
    g.fillRoundedRectangle (bar, 3.0f);
    const float c = m.correlation.load();
    const float cx = bar.getX() + (c + 1.0f) * 0.5f * bar.getWidth();
    g.setColour (c < 0.0f ? col::band[4] : col::band[7]);
    g.fillRoundedRectangle (juce::Rectangle<float> (juce::jmin (cx, bar.getCentreX()), bar.getY(), std::abs (cx - bar.getCentreX()) + 1.0f, bar.getHeight()), 2.0f);

    r.removeFromTop (6);
    g.setColour (col::accent);
    g.setFont (juce::FontOptions (10.5f));
    juce::String smart;
    if (std::abs (m.ride.load()) > 0.05f) smart << "Auto loudness " << (m.ride.load() > 0 ? "+" : "") << juce::String (m.ride.load(), 1) << " dB  ";
    if (m.airDb.load() > 0.05f) smart << "Air +" << juce::String (m.airDb.load(), 1) << "  ";
    if (m.lowDb.load() > 0.05f) smart << "Low +" << juce::String (m.lowDb.load(), 1);
    g.drawText (smart, r.removeFromTop (14), juce::Justification::centred);
}

// ---- Meters -----------------------------------------------------------------
void Meters::update (EEzyLProcessor::Meters& mm)
{
    const auto take = [] (std::atomic<float>& a) { return a.exchange (0.0f); };
    const auto fall = [] (float now, float prev) { return juce::jmax (now, prev * 0.88f); };
    inL = fall (take (mm.inL), inL);
    inR = fall (take (mm.inR), inR);
    outL = fall (take (mm.outL), outL);
    outR = fall (take (mm.outR), outR);
    gr = juce::jmax (take (mm.gr), gr * 0.85f);
    clip = juce::jmax (take (mm.clip), clip * 0.85f);
    if (++holdTicks > 45) { holdTicks = 0; inHold = outHold = grHold = clipHold = 0.0f; }
    inHold = juce::jmax (inHold, inL, inR);
    outHold = juce::jmax (outHold, outL, outR);
    grHold = juce::jmax (grHold, gr);
    clipHold = juce::jmax (clipHold, clip);
    repaint();
}

void Meters::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    g.setColour (col::card);
    g.fillRoundedRectangle (bounds, 10.0f);
    g.setColour (col::cardEdge);
    g.drawRoundedRectangle (bounds.reduced (0.5f), 10.0f, 1.0f);

    auto r = bounds.reduced (10.0f, 10.0f);
    auto footer = r.removeFromBottom (40.0f);
    auto labels = r.removeFromTop (14.0f);
    constexpr float range = 48.0f;
    const auto bar = [&] (juce::Rectangle<float> area, float level, juce::Colour c)
    {
        g.setColour (col::well);
        g.fillRoundedRectangle (area, 3.0f);
        const float db = juce::Decibels::gainToDecibels (level, -range);
        auto fill = area.withTop (area.getBottom() - area.getHeight() * (db + range) / range);
        g.setGradientFill (juce::ColourGradient (c, 0.0f, area.getBottom(), level > 0.97f ? col::band[4] : c.brighter (0.4f), 0.0f, area.getY(), false));
        g.fillRoundedRectangle (fill, 3.0f);
    };
    const float colW = r.getWidth() / 3.0f;
    auto inArea = r.removeFromLeft (colW).reduced (4.0f, 4.0f);
    auto grArea = r.removeFromLeft (colW).reduced (8.0f, 4.0f);
    auto outArea = r.reduced (4.0f, 4.0f);
    bar (inArea.removeFromLeft (inArea.getWidth() * 0.5f).reduced (1.0f, 0.0f), inL, col::dim);
    bar (inArea.reduced (1.0f, 0.0f), inR, col::dim);
    bar (outArea.removeFromLeft (outArea.getWidth() * 0.5f).reduced (1.0f, 0.0f), outL, col::accent);
    bar (outArea.reduced (1.0f, 0.0f), outR, col::accent);
    g.setColour (col::well);
    g.fillRoundedRectangle (grArea, 3.0f);
    g.setColour (col::band[4]);
    g.fillRoundedRectangle (grArea.withHeight (grArea.getHeight() * juce::jmin (gr, 24.0f) / 24.0f), 3.0f);

    g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
    g.setColour (col::dim);
    const float lw = labels.getWidth() / 3.0f;
    g.drawText ("IN", labels.removeFromLeft (lw), juce::Justification::centred);
    g.drawText ("GR", labels.removeFromLeft (lw), juce::Justification::centred);
    g.drawText ("OUT", labels, juce::Justification::centred);

    const auto dbStr = [] (float lin) { return lin < 0.001f ? juce::String ("-inf") : juce::String (juce::Decibels::gainToDecibels (lin), 1); };
    auto vals = footer.removeFromTop (18.0f);
    g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
    g.setColour (col::text);
    g.drawText (dbStr (inHold), vals.removeFromLeft (lw), juce::Justification::centred);
    g.setColour (col::band[4]);
    g.drawText (grHold < 0.05f ? juce::String ("0.0") : "-" + juce::String (grHold, 1), vals.removeFromLeft (lw), juce::Justification::centred);
    g.setColour (col::text);
    g.drawText (dbStr (outHold), vals, juce::Justification::centred);
    g.setFont (juce::FontOptions (10.5f));
    g.setColour (clipHold > 0.05f ? col::band[5] : col::dim);
    g.drawText (clipHold > 0.05f ? "Clipper -" + juce::String (clipHold, 1) + " dB" : juce::String ("Clipper idle"), footer, juce::Justification::centred);
}
} // namespace ui

// ---- Editor -------------------------------------------------------------------
EEzyLEditor::EEzyLEditor (EEzyLProcessor& p)
    : AudioProcessorEditor (p), proc (p), styleBar (p.apvts), display (p), loudness (p),
      easyLimit ("LIMIT", col::band[4]), easyLoud ("LOUDNESS", col::band[5]), easyColour ("COLOUR & TONE", col::band[2]),
      exLimit ("LIMITER", col::band[4]), exClip ("CLIPPER", col::band[5]), exSat ("SATURATION", col::band[3]),
      exTone ("TONE & STEREO", col::band[2]), exLoud ("LOUDNESS", col::band[7]), exOut ("OUTPUT", col::accent)
{
    auto& s = p.apvts;
    using namespace ui;
    const auto red = col::band[4], amber = col::band[5], pink = col::band[3], violet = col::band[2], blue = col::band[1], teal = col::accent;

    easyLimit.add<Knob> (s, id::gain, "Gain", red);
    easyLimit.add<Knob> (s, id::ceiling, "Ceiling", red);
    easyLimit.add<Knob> (s, id::release, "Release", amber);
    easyLimit.add<Toggle> (s, id::autoRelease, "Auto Release", teal);
    easyLoud.add<Choice> (s, id::target, "Target");
    easyLoud.add<Toggle> (s, id::ride, "Auto Loudness", teal);
    easyColour.add<Knob> (s, id::clipAmt, "Clip", amber);
    easyColour.add<Choice> (s, id::satType, "Saturation");
    easyColour.add<Knob> (s, id::satAmt, "Drive", pink);
    easyColour.add<Knob> (s, id::air, "Air", blue);
    easyColour.add<Knob> (s, id::low, "Low", violet);
    easyColour.add<Knob> (s, id::width, "Width", violet);

    exLimit.add<Knob> (s, id::gain, "Gain", red);
    exLimit.add<Knob> (s, id::ceiling, "Ceiling", red);
    exLimit.add<Knob> (s, id::attack, "Attack", amber);
    exLimit.add<Toggle> (s, id::autoAttack, "Auto Attack", teal);
    exLimit.add<Knob> (s, id::release, "Release", amber);
    exLimit.add<Toggle> (s, id::autoRelease, "Auto Release", teal);
    exLimit.add<Knob> (s, id::link, "Link", violet);
    exLimit.add<Toggle> (s, id::truePeak, "True Peak", teal);
    exClip.add<Knob> (s, id::clipAmt, "Clip", amber);
    exClip.add<Choice> (s, id::clipType, "Type");
    exClip.add<Choice> (s, id::oversample, "Oversampling");
    exSat.add<Choice> (s, id::satType, "Type");
    exSat.add<Knob> (s, id::satAmt, "Drive", pink);
    exTone.add<Knob> (s, id::air, "Air", blue);
    exTone.add<Knob> (s, id::low, "Low", violet);
    exTone.add<Knob> (s, id::width, "Width", violet);
    exTone.add<Knob> (s, id::monoBass, "Mono Bass", violet);
    exTone.add<Choice> (s, id::mode, "Mode");
    exTone.add<Knob> (s, id::side, "Side Limit", violet);
    exLoud.add<Choice> (s, id::target, "Target");
    exLoud.add<Knob> (s, id::custom, "Custom", col::band[7]);
    exLoud.add<Toggle> (s, id::ride, "Auto", teal);
    exOut.add<Choice> (s, id::dither, "Dither");
    exOut.add<Toggle> (s, id::dcFilter, "DC Filter", teal);
    exOut.add<Toggle> (s, id::match, "Level Match", amber);
    exOut.add<Toggle> (s, id::delta, "Delta", amber);

    addAndMakeVisible (content);

    juce::String lastCat;
    for (size_t i = 0; i < presets().size(); ++i)
    {
        const auto& pr = presets()[i];
        if (lastCat != pr.category) { presetBox.addSectionHeading (pr.category); lastCat = pr.category; }
        presetBox.addItem (pr.name, (int) i + 1);
    }
    presetBox.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification);
    presetBox.onChange = [this]
    {
        const int idx = presetBox.getSelectedId() - 1;
        if (idx >= 0 && idx != proc.getCurrentProgram())
        {
            proc.setCurrentProgram (idx);
            proc.updateHostDisplay (juce::AudioProcessor::ChangeDetails().withProgramChanged (true));
        }
    };
    prevButton.onClick = [this] { stepPreset (-1); };
    nextButton.onClick = [this] { stepPreset (1); };

    for (auto* b : { &easyButton, &expertButton })
    {
        b->setColour (juce::TextButton::buttonOnColourId, col::accent);
        b->setClickingTogglesState (false);
    }
    easyButton.setTooltip ("Essential controls for a fast workflow");
    expertButton.setTooltip ("Every control: attack, link, true peak, clipper, oversampling, M/S, dither");
    easyButton.onClick = [this] { setEasy (true); };
    expertButton.onClick = [this] { setEasy (false); };

    learnButton.setColour (juce::TextButton::buttonOnColourId, col::band[5]);
    learnButton.setTooltip ("Play the loudest part of your track: measures 8 seconds and sets Gain to hit the loudness target");
    learnButton.onClick = [this]
    {
        if (proc.isLearning()) { proc.cancelLearning(); showStatus ("Learn cancelled"); }
        else if (proc.targetLufs() >= 0.0f) showStatus ("Choose a loudness target first");
        else { proc.startLearning(); showStatus ("Listening... play your track", 0); }
    };

    status.setJustificationType (juce::Justification::centredRight);
    status.setInterceptsMouseClicks (false, false);
    status.setFont (juce::FontOptions (11.5f));
    status.setColour (juce::Label::textColourId, col::band[5]);

    for (auto* c : std::initializer_list<juce::Component*> { &presetBox, &prevButton, &nextButton, &easyButton, &expertButton, &learnButton,
                                                              &styleBar, &display, &loudness, &meters, &status, &easyLimit, &easyLoud, &easyColour,
                                                              &exLimit, &exClip, &exSat, &exTone, &exLoud, &exOut })
        content.addAndMakeVisible (c);

    setLookAndFeel (&lnf);
    setResizable (true, true);
    setResizeLimits (kBaseW * 6 / 10, kBaseH * 6 / 10, kBaseW * 2, kBaseH * 2);
    getConstrainer()->setFixedAspectRatio ((double) kBaseW / kBaseH);
    setSize (kBaseW, kBaseH);
    setEasy (proc.easyMode.load());
    ++proc.editorsOpen;
    startTimerHz (30);
}

EEzyLEditor::~EEzyLEditor()
{
    --proc.editorsOpen;
    proc.cancelLearning();
    stopTimer();
    setLookAndFeel (nullptr);
}

void EEzyLEditor::stepPreset (int delta)
{
    const int n = proc.getNumPrograms();
    presetBox.setSelectedId ((proc.getCurrentProgram() + delta + n) % n + 1, juce::sendNotificationSync);
}

void EEzyLEditor::setEasy (bool easy)
{
    proc.easyMode = easy;
    easyButton.setToggleState (easy, juce::dontSendNotification);
    expertButton.setToggleState (! easy, juce::dontSendNotification);
    for (auto* c : { &easyLimit, &easyLoud, &easyColour }) c->setVisible (easy);
    for (auto* c : { &exLimit, &exClip, &exSat, &exTone, &exLoud, &exOut }) c->setVisible (! easy);
    resized();
}

void EEzyLEditor::showStatus (const juce::String& text, int ticks)
{
    status.setText (text, juce::dontSendNotification);
    statusTicks = ticks;
}

void EEzyLEditor::timerCallback()
{
    display.tick();
    loudness.tick();
    meters.update (proc.meters);
    if (presetBox.getSelectedId() != proc.getCurrentProgram() + 1)
        presetBox.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification);

    learnButton.setToggleState (proc.isLearning(), juce::dontSendNotification);
    if (proc.isLearning())
        showStatus ("Learning loudness... " + juce::String (juce::roundToInt (proc.learnProgress() * 100.0f)) + " %", 0);
    else if (auto gain = proc.takeLearnedGain())
    {
        if (auto* p = proc.apvts.getParameter (id::gain)) p->setValueNotifyingHost (p->convertTo0to1 (*gain));
        showStatus ("Gain set to +" + juce::String (*gain, 1) + " dB for " + juce::String (proc.targetLufs(), 1) + " LUFS (press again to refine)", 150);
    }
    if (statusTicks > 0 && --statusTicks == 0) status.setText ({}, juce::dontSendNotification);
}

void EEzyLEditor::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (col::bgTop, 0.0f, 0.0f, col::bgBottom, 0.0f, (float) getHeight(), false));
    g.fillAll();
    g.addTransform (juce::AffineTransform::scale ((float) getWidth() / (float) kBaseW));
    g.setFont (juce::FontOptions (26.0f, juce::Font::bold));
    g.setColour (col::text);
    g.drawText ("EEzy", 18, 12, 70, 32, juce::Justification::centredLeft);
    g.setGradientFill (juce::ColourGradient (col::band[5], 84.0f, 0.0f, col::band[7], 110.0f, 0.0f, false));
    g.drawText ("L", 82, 12, 30, 32, juce::Justification::centredLeft);
    g.setColour (col::dim);
    g.setFont (juce::FontOptions (11.0f));
    g.drawText ("by lelanga", 104, 22, 90, 20, juce::Justification::centredLeft);
}

void EEzyLEditor::resized()
{
    content.setBounds (0, 0, kBaseW, kBaseH);
    content.setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) kBaseW));

    auto r = juce::Rectangle<int> (0, 0, kBaseW, kBaseH).reduced (12, 10);
    auto header = r.removeFromTop (40);
    auto presetArea = header.withSizeKeepingCentre (340, 30);
    prevButton.setBounds (presetArea.removeFromLeft (30));
    nextButton.setBounds (presetArea.removeFromRight (30));
    presetBox.setBounds (presetArea.reduced (6, 0));
    learnButton.setBounds (header.removeFromRight (90).withSizeKeepingCentre (90, 30));
    header.removeFromRight (12);
    expertButton.setBounds (header.removeFromRight (64).withSizeKeepingCentre (64, 30));
    easyButton.setBounds (header.removeFromRight (56).withSizeKeepingCentre (56, 30));
    r.removeFromTop (8);

    auto styleRow = r.removeFromTop (28);
    styleBar.setBounds (styleRow.removeFromLeft (560));
    status.setBounds (styleRow.reduced (4, 0));
    r.removeFromTop (8);

    const bool easy = proc.easyMode.load();
    auto bottom = r.removeFromBottom (easy ? 170 : 270);
    r.removeFromBottom (8);
    meters.setBounds (r.removeFromRight (140));
    r.removeFromRight (8);
    loudness.setBounds (r.removeFromRight (240));
    r.removeFromRight (8);
    display.setBounds (r);

    const auto weight = [] (ui::Card* c)
    {
        float w = 0.0f;
        for (auto* item : c->items) w += dynamic_cast<ui::Choice*> (item) != nullptr ? 1.6f : 1.0f;
        return w;
    };
    const auto row = [&weight] (juce::Rectangle<int> area, std::initializer_list<ui::Card*> cards)
    {
        float total = 0.0f;
        for (auto* c : cards) total += weight (c);
        const float unit = (float) (area.getWidth() - 8 * ((int) cards.size() - 1)) / juce::jmax (1.0f, total);
        for (auto* c : cards)
        {
            c->setBounds (c == *std::prev (cards.end()) ? area : area.removeFromLeft (juce::roundToInt (unit * weight (c))));
            area.removeFromLeft (8);
        }
    };
    if (easy)
        row (bottom, { &easyLimit, &easyLoud, &easyColour });
    else
    {
        row (bottom.removeFromTop (131), { &exLimit, &exClip, &exSat });
        bottom.removeFromTop (8);
        row (bottom, { &exTone, &exLoud, &exOut });
    }
}
