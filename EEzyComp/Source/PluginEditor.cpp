#include "PluginEditor.h"
#include "Presets.h"

using namespace cp;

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
    const juce::StringArray tips { "Transparent, precise peak control", "Lets the front of each hit through: drums, bass, groove",
                                   "Smooth bus glue that holds a mix together", "Fast and aggressive with bite: vocals, drums, rooms",
                                   "Slow, musical, program-dependent levelling: vocals, bass",
                                   "Very soft knee with warm even harmonics: pianos, pads, mix bus",
                                   "Clean, smooth and safe for the final mix" };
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
Display::Display (EEzyCompProcessor& p) : proc (p)
{
    for (auto& h : ring) h = { -120.0f, -120.0f, 0.0f };
    setTooltip ("Drag the threshold line up or down");
}

void Display::resized()
{
    auto r = getLocalBounds().toFloat().reduced (10.0f);
    transfer = r.removeFromRight (juce::jmin (r.getHeight(), r.getWidth() * 0.38f)).reduced (6.0f);
    r.removeFromRight (8.0f);
    graph = r.withTrimmedLeft (24.0f);
}

float Display::yFor (float db, juce::Rectangle<float> area) const
{
    return juce::jmap (juce::jlimit (kBottom, kTop, db), kTop, kBottom, area.getY(), area.getBottom());
}

float Display::dbFor (float y) const { return juce::jmap (y, graph.getY(), graph.getBottom(), kTop, kBottom); }

bool Display::nearThreshold (float y) const
{
    return std::abs (y - yFor (proc.apvts.getRawParameterValue (id::threshold)->load(), graph)) < 6.0f;
}

void Display::mouseMove (const juce::MouseEvent& e)
{
    const bool h = graph.contains (e.position) && nearThreshold (e.position.y);
    if (h != hoverThr) { hoverThr = h; repaint(); }
    setMouseCursor (h ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::NormalCursor);
}

void Display::mouseDown (const juce::MouseEvent& e)
{
    if (! graph.expanded (0, 8).contains (e.position)) return;
    dragging = true;
    if (auto* p = proc.apvts.getParameter (id::threshold)) p->beginChangeGesture();
    mouseDrag (e);
}

void Display::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging) return;
    if (auto* p = proc.apvts.getParameter (id::threshold))
        p->setValueNotifyingHost (p->convertTo0to1 (juce::jlimit (-60.0f, 0.0f, dbFor (e.position.y))));
    repaint();
}

void Display::mouseUp (const juce::MouseEvent&)
{
    if (! dragging) return;
    dragging = false;
    if (auto* p = proc.apvts.getParameter (id::threshold)) p->endChangeGesture();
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
    levelDb = proc.meters.level.load();
    repaint();
}

void Display::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    g.setColour (col::well);
    g.fillRoundedRectangle (bounds, 10.0f);
    g.setColour (col::cardEdge);
    g.drawRoundedRectangle (bounds.reduced (0.5f), 10.0f, 1.0f);
    paintHistory (g);
    paintTransfer (g);
}

void Display::paintHistory (juce::Graphics& g)
{
    // dB grid
    g.setFont (juce::FontOptions (10.0f));
    for (float db = kTop; db >= kBottom; db -= 12.0f)
    {
        const float y = yFor (db, graph);
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        g.drawHorizontalLine ((int) y, graph.getX(), graph.getRight());
        g.setColour (col::dim.withAlpha (0.8f));
        g.drawText (juce::String ((int) db), juce::Rectangle<float> (graph.getX() - 30.0f, y - 7.0f, 26.0f, 14.0f), juce::Justification::centredRight);
    }

    const float dx = graph.getWidth() / (float) (kPoints - 1);
    juce::Path in, out, gr;
    out.startNewSubPath (graph.getX(), graph.getBottom());
    for (int i = 0; i < kPoints; ++i)
    {
        const auto& h = ring[(size_t) ((write + i) % kPoints)];
        const float x = graph.getX() + (float) i * dx;
        if (i == 0) in.startNewSubPath (x, yFor (h.inDb, graph)); else in.lineTo (x, yFor (h.inDb, graph));
        out.lineTo (x, yFor (h.outDb, graph));
        const float gy = graph.getY() + juce::jmin (-h.grDb, 30.0f) / (kTop - kBottom) * graph.getHeight();
        if (i == 0) gr.startNewSubPath (x, gy); else gr.lineTo (x, gy);
    }
    out.lineTo (graph.getRight(), graph.getBottom());
    out.closeSubPath();

    g.setGradientFill (juce::ColourGradient (col::accent.withAlpha (0.45f), 0.0f, graph.getY(), col::accent.withAlpha (0.05f), 0.0f, graph.getBottom(), false));
    g.fillPath (out);
    g.setColour (col::accent.withAlpha (0.8f));
    g.strokePath (out, juce::PathStrokeType (1.2f));
    g.setColour (juce::Colours::white.withAlpha (0.4f)); // input outline on top, so the squeeze is visible
    g.strokePath (in, juce::PathStrokeType (1.0f));

    // Gain reduction hangs from the top.
    g.setColour (col::band[4].withAlpha (0.18f));
    juce::Path grFill (gr);
    grFill.lineTo (graph.getRight(), graph.getY());
    grFill.lineTo (graph.getX(), graph.getY());
    grFill.closeSubPath();
    g.fillPath (grFill);
    g.setColour (col::band[4]);
    g.strokePath (gr, juce::PathStrokeType (1.8f));

    // Threshold line.
    const float thr = proc.apvts.getRawParameterValue (id::threshold)->load();
    const float ty = yFor (thr, graph);
    const auto thrCol = col::band[5].withAlpha (hoverThr || dragging ? 1.0f : 0.75f);
    g.setColour (thrCol);
    const float dash[] { 6.0f, 4.0f };
    g.drawDashedLine (juce::Line<float> (graph.getX(), ty, graph.getRight(), ty), dash, 2, hoverThr || dragging ? 2.0f : 1.2f);
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.drawText ("Threshold " + juce::String (thr, 1) + " dB", juce::Rectangle<float> (graph.getRight() - 150.0f, ty - 17.0f, 146.0f, 15.0f),
                juce::Justification::centredRight);

    g.setColour (col::dim);
    g.setFont (juce::FontOptions (10.5f));
    auto legend = graph.withTrimmedTop (graph.getHeight() - 18.0f).withHeight (14.0f).translated (4.0f, 0.0f);
    g.setColour (col::text.withAlpha (0.6f)); g.drawText ("Input", legend.removeFromLeft (40.0f), juce::Justification::centredLeft);
    g.setColour (col::accent);      g.drawText ("Output", legend.removeFromLeft (46.0f), juce::Justification::centredLeft);
    g.setColour (col::band[4]);     g.drawText ("Gain reduction", legend.removeFromLeft (90.0f), juce::Justification::centredLeft);
}

void Display::paintTransfer (juce::Graphics& g)
{
    const auto& ap = proc.apvts;
    const auto style = (Style) (int) ap.getRawParameterValue (id::style)->load();
    const float thr = ap.getRawParameterValue (id::threshold)->load();
    const float ratio = ap.getRawParameterValue (id::ratio)->load();
    const float knee = ap.getRawParameterValue (id::knee)->load() + recipe (style).kneeAdd;
    const float rangeP = ap.getRawParameterValue (id::range)->load();
    const float range = rangeP >= 40.0f ? 200.0f : rangeP;

    g.setColour (col::card);
    g.fillRoundedRectangle (transfer, 6.0f);
    const auto xFor = [this] (float db) { return juce::jmap (db, kBottom, kTop, transfer.getX(), transfer.getRight()); };
    g.setColour (juce::Colours::white.withAlpha (0.05f));
    for (float db = kBottom; db <= kTop; db += 12.0f)
    {
        g.drawVerticalLine ((int) xFor (db), transfer.getY(), transfer.getBottom());
        g.drawHorizontalLine ((int) yFor (db, transfer), transfer.getX(), transfer.getRight());
    }
    g.setColour (col::dim.withAlpha (0.4f));
    g.drawLine (transfer.getX(), transfer.getBottom(), transfer.getRight(), transfer.getY(), 1.0f);

    juce::Path curve;
    for (int i = 0; i <= 120; ++i)
    {
        const float x = kBottom + (kTop - kBottom) * (float) i / 120.0f;
        const float y = x + juce::jmax (-range, staticGr (x, thr, ratio, knee));
        if (i == 0) curve.startNewSubPath (xFor (x), yFor (y, transfer));
        else curve.lineTo (xFor (x), yFor (y, transfer));
    }
    g.setColour (col::accent.withAlpha (0.2f));
    g.strokePath (curve, juce::PathStrokeType (5.0f));
    g.setColour (col::accent);
    g.strokePath (curve, juce::PathStrokeType (2.0f));

    if (levelDb > kBottom)
    {
        const float outDb = levelDb + juce::jmax (-range, staticGr (levelDb, thr, ratio, knee));
        const juce::Point<float> dot (xFor (juce::jmin (levelDb, kTop)), yFor (outDb, transfer));
        g.setColour (col::band[5]);
        g.fillEllipse (juce::Rectangle<float> (8.0f, 8.0f).withCentre (dot));
    }
    g.setColour (col::dim);
    g.setFont (juce::FontOptions (10.0f));
    g.drawText ("IN > OUT", transfer.reduced (6.0f).removeFromTop (12.0f), juce::Justification::centredLeft);
}

// ---- Meters -----------------------------------------------------------------
void Meters::update (EEzyCompProcessor::Meters& mm, float autoGainDb, bool isAutoOn)
{
    const auto take = [] (std::atomic<float>& a) { return a.exchange (0.0f); };
    const auto fall = [] (float now, float prev) { return juce::jmax (now, prev * 0.88f); };
    inL = fall (take (mm.inL), inL);
    inR = fall (take (mm.inR), inR);
    outL = fall (take (mm.outL), outL);
    outR = fall (take (mm.outR), outR);
    gr = juce::jmax (take (mm.gr), gr * 0.85f);
    if (++holdTicks > 45) { holdTicks = 0; inHold = outHold = grHold = 0.0f; }
    inHold = juce::jmax (inHold, inL, inR);
    outHold = juce::jmax (outHold, outL, outR);
    grHold = juce::jmax (grHold, gr);
    autoDb = autoGainDb;
    autoOn = isAutoOn;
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
    auto footer = r.removeFromBottom (54.0f);
    auto labels = r.removeFromTop (14.0f);
    constexpr float range = 60.0f;
    const auto bar = [&] (juce::Rectangle<float> area, float level, juce::Colour c)
    {
        g.setColour (col::well);
        g.fillRoundedRectangle (area, 3.0f);
        const float db = juce::Decibels::gainToDecibels (level, -range);
        const float h = area.getHeight() * (db + range) / range;
        auto fill = area.withTop (area.getBottom() - h);
        g.setGradientFill (juce::ColourGradient (c, 0.0f, area.getBottom(), level > 0.89f ? col::band[4] : c.brighter (0.4f), 0.0f, area.getY(), false));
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
    g.fillRoundedRectangle (grArea.withHeight (grArea.getHeight() * juce::jmin (gr, 30.0f) / 30.0f), 3.0f);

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
    g.setColour (outHold > 0.89f ? col::band[5] : col::text);
    g.drawText (dbStr (outHold), vals, juce::Justification::centred);

    g.setFont (juce::FontOptions (10.5f));
    g.setColour (autoOn ? col::accent : col::dim);
    g.drawText (autoOn ? "Auto gain " + juce::String (autoDb >= 0.0f ? "+" : "") + juce::String (autoDb, 1) + " dB" : "Auto gain off",
                footer.removeFromTop (18.0f), juce::Justification::centred);
    g.setColour (col::dim);
    g.drawText ("dBFS peak", footer, juce::Justification::centred);
}
} // namespace ui

// ---- Editor -------------------------------------------------------------------
EEzyCompEditor::EEzyCompEditor (EEzyCompProcessor& p)
    : AudioProcessorEditor (p), proc (p), styleBar (p.apvts), display (p),
      easyComp ("COMPRESS", col::band[4]), easyOut ("OUTPUT & WIDTH", col::accent),
      exComp ("COMPRESS", col::band[4]), exChar ("CHARACTER", col::band[5]), exStereo ("STEREO / MID-SIDE", col::band[2]),
      exSide ("SIDECHAIN", col::band[1]), exOut ("OUTPUT", col::accent)
{
    auto& s = p.apvts;
    using namespace ui;
    const auto red = col::band[4], amber = col::band[5], violet = col::band[2], blue = col::band[1], teal = col::accent;

    easyComp.add<Knob> (s, id::threshold, "Threshold", red);
    easyComp.add<Knob> (s, id::ratio, "Ratio", red);
    easyComp.add<Knob> (s, id::attack, "Attack", amber);
    easyComp.add<Knob> (s, id::release, "Release", amber);
    easyComp.add<Toggle> (s, id::smartRel, "Smart Release", teal);
    easyOut.add<Knob> (s, id::mix, "Mix", teal);
    easyOut.add<Knob> (s, id::width, "Width", violet);
    easyOut.add<Knob> (s, id::outGain, "Output", col::text);
    easyOut.add<Toggle> (s, id::autoGain, "Auto Gain", teal);

    exComp.add<Knob> (s, id::threshold, "Threshold", red);
    exComp.add<Knob> (s, id::ratio, "Ratio", red);
    exComp.add<Knob> (s, id::knee, "Knee", red);
    exComp.add<Knob> (s, id::attack, "Attack", amber);
    exComp.add<Knob> (s, id::release, "Release", amber);
    exComp.add<Knob> (s, id::range, "Range", red);
    exComp.add<Toggle> (s, id::smartRel, "Smart Release", teal);
    exChar.add<Knob> (s, id::punch, "Transient Guard", amber);
    exChar.add<Knob> (s, id::drive, "Drive", amber);
    exChar.add<Choice> (s, id::lookahead, "Lookahead");
    exStereo.add<Choice> (s, id::chMode, "Mode");
    exStereo.add<Knob> (s, id::link, "Link", violet);
    exStereo.add<Knob> (s, id::sideOffset, "Side Thresh", violet);
    exStereo.add<Knob> (s, id::width, "Width", violet);
    exStereo.add<Knob> (s, id::monoBass, "Mono Bass", violet);
    exSide.add<Knob> (s, id::scHpf, "SC HPF", blue);
    exSide.add<Toggle> (s, id::scExt, "External", blue);
    exSide.add<Toggle> (s, id::scListen, "Listen", blue);
    exOut.add<Knob> (s, id::inGain, "Input", col::text);
    exOut.add<Knob> (s, id::mix, "Mix", teal);
    exOut.add<Knob> (s, id::outGain, "Output", col::text);
    exOut.add<Toggle> (s, id::autoGain, "Auto Gain", teal);
    exOut.add<Toggle> (s, id::safeClip, "Safe Clip", teal);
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
    expertButton.setTooltip ("Every control: knee, range, M/S, sidechain, character, lookahead");
    easyButton.onClick = [this] { setEasy (true); };
    expertButton.onClick = [this] { setEasy (false); };

    smartSetButton.setColour (juce::TextButton::buttonOnColourId, col::band[5]);
    smartSetButton.setTooltip ("Play your track: listens for 3 seconds and sets the threshold for the right amount of compression for the style");
    smartSetButton.onClick = [this]
    {
        if (proc.isLearning())
        {
            proc.cancelLearning();
            showStatus ("Smart Set cancelled");
        }
        else
        {
            proc.startLearning();
            showStatus ("Listening... play your track", 0);
        }
    };

    status.setJustificationType (juce::Justification::centredRight);
    status.setInterceptsMouseClicks (false, false);
    status.setFont (juce::FontOptions (11.5f));
    status.setColour (juce::Label::textColourId, col::band[5]);

    for (auto* c : std::initializer_list<juce::Component*> { &presetBox, &prevButton, &nextButton, &easyButton, &expertButton, &smartSetButton,
                                                              &styleBar, &display, &meters, &status, &easyComp, &easyOut,
                                                              &exComp, &exChar, &exStereo, &exSide, &exOut })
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

EEzyCompEditor::~EEzyCompEditor()
{
    --proc.editorsOpen;
    proc.cancelLearning();
    stopTimer();
    setLookAndFeel (nullptr);
}

void EEzyCompEditor::stepPreset (int delta)
{
    const int n = proc.getNumPrograms();
    presetBox.setSelectedId ((proc.getCurrentProgram() + delta + n) % n + 1, juce::sendNotificationSync);
}

void EEzyCompEditor::setEasy (bool easy)
{
    proc.easyMode = easy;
    easyButton.setToggleState (easy, juce::dontSendNotification);
    expertButton.setToggleState (! easy, juce::dontSendNotification);
    for (auto* c : { &easyComp, &easyOut }) c->setVisible (easy);
    for (auto* c : { &exComp, &exChar, &exStereo, &exSide, &exOut }) c->setVisible (! easy);
    resized();
}

void EEzyCompEditor::showStatus (const juce::String& text, int ticks)
{
    status.setText (text, juce::dontSendNotification);
    statusTicks = ticks;
}

void EEzyCompEditor::timerCallback()
{
    display.tick();
    meters.update (proc.meters, proc.getAutoGainDb(), proc.apvts.getRawParameterValue (id::autoGain)->load() > 0.5f);
    if (presetBox.getSelectedId() != proc.getCurrentProgram() + 1)
        presetBox.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification);

    smartSetButton.setToggleState (proc.isLearning(), juce::dontSendNotification);
    if (proc.isLearning())
        showStatus ("Listening... " + juce::String (juce::roundToInt (proc.learnProgress() * 100.0f)) + " %", 0);
    else if (auto thr = proc.takeLearnedThreshold())
    {
        if (auto* p = proc.apvts.getParameter (id::threshold)) p->setValueNotifyingHost (p->convertTo0to1 (*thr));
        showStatus ("Threshold set to " + juce::String (*thr, 1) + " dB");
    }
    if (statusTicks > 0 && --statusTicks == 0) status.setText ({}, juce::dontSendNotification);
}

void EEzyCompEditor::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (col::bgTop, 0.0f, 0.0f, col::bgBottom, 0.0f, (float) getHeight(), false));
    g.fillAll();
    g.addTransform (juce::AffineTransform::scale ((float) getWidth() / (float) kBaseW));
    g.setFont (juce::FontOptions (26.0f, juce::Font::bold));
    g.setColour (col::text);
    g.drawText ("EEzy", 18, 12, 70, 32, juce::Justification::centredLeft);
    g.setGradientFill (juce::ColourGradient (col::band[4], 84.0f, 0.0f, col::band[5], 150.0f, 0.0f, false));
    g.drawText ("Comp", 82, 12, 80, 32, juce::Justification::centredLeft);
    g.setColour (col::dim);
    g.setFont (juce::FontOptions (11.0f));
    g.drawText ("by lelanga", 154, 22, 90, 20, juce::Justification::centredLeft);
}

void EEzyCompEditor::resized()
{
    content.setBounds (0, 0, kBaseW, kBaseH);
    content.setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) kBaseW));

    auto r = juce::Rectangle<int> (0, 0, kBaseW, kBaseH).reduced (12, 10);
    auto header = r.removeFromTop (40);
    auto presetArea = header.withSizeKeepingCentre (320, 30);
    prevButton.setBounds (presetArea.removeFromLeft (30));
    nextButton.setBounds (presetArea.removeFromRight (30));
    presetBox.setBounds (presetArea.reduced (6, 0));
    smartSetButton.setBounds (header.removeFromRight (100).withSizeKeepingCentre (100, 30));
    header.removeFromRight (12);
    expertButton.setBounds (header.removeFromRight (64).withSizeKeepingCentre (64, 30));
    easyButton.setBounds (header.removeFromRight (56).withSizeKeepingCentre (56, 30));
    r.removeFromTop (8);

    auto styleRow = r.removeFromTop (28);
    styleBar.setBounds (styleRow.removeFromLeft (620));
    status.setBounds (styleRow.reduced (4, 0));
    r.removeFromTop (8);

    const bool easy = proc.easyMode.load();
    auto bottom = r.removeFromBottom (easy ? 170 : 270);
    r.removeFromBottom (8);
    meters.setBounds (r.removeFromRight (150));
    r.removeFromRight (8);
    display.setBounds (r);

    // Cards share a row in proportion to how many controls they hold.
    const auto row = [] (juce::Rectangle<int> area, std::initializer_list<ui::Card*> cards)
    {
        int total = 0;
        for (auto* c : cards) total += c->items.size();
        const int gaps = 8 * ((int) cards.size() - 1);
        const int unit = (area.getWidth() - gaps) / juce::jmax (1, total);
        for (auto* c : cards)
        {
            c->setBounds (c == *std::prev (cards.end()) ? area : area.removeFromLeft (unit * c->items.size()));
            area.removeFromLeft (8);
        }
    };
    if (easy)
        row (bottom, { &easyComp, &easyOut });
    else
    {
        row (bottom.removeFromTop (131), { &exComp, &exChar });
        bottom.removeFromTop (8);
        row (bottom, { &exStereo, &exSide, &exOut });
    }
}
