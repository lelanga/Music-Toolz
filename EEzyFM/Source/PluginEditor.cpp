#include "PluginEditor.h"
#include "FactoryPresets.h"

namespace
{
namespace col
{
    const juce::Colour bgTop    { 0xff12151c };
    const juce::Colour bgBottom { 0xff0b0d11 };
    const juce::Colour card     { 0xff171a21 };
    const juce::Colour cardEdge { 0xff262b35 };
    const juce::Colour well     { 0xff0f1116 };
    const juce::Colour text     { 0xffe6e9ef };
    const juce::Colour dim      { 0xff7d8596 };
    const juce::Colour track    { 0xff2a2f3a };

    const std::array<juce::Colour, 4> op { juce::Colour (0xff35d0c0), juce::Colour (0xff8a7dff),
                                           juce::Colour (0xffffb547), juce::Colour (0xffff6b7a) };
    const juce::Colour voice   { 0xff35d0c0 };
    const juce::Colour mpe     { 0xffff6bd0 };
    const juce::Colour master  { 0xffe6e9ef };
    const juce::Colour sat     { 0xffff8a4c };
    const juce::Colour filter  { 0xff4cc3ff };
    const juce::Colour chorus  { 0xffb07dff };
    const juce::Colour delay   { 0xff3fd08a };
    const juce::Colour reverb  { 0xff6c9cff };
}
const juce::StringArray kCategories { "Bass", "Lead", "Pad", "Keys", "Percussion" };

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
// ---- LookAndFeel ------------------------------------------------------------
LookAndFeel::LookAndFeel()
{
    setColour (juce::Slider::textBoxTextColourId, col::text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxHighlightColourId, col::op[0].withAlpha (0.4f));
    setColour (juce::Label::textColourId, col::text);
    setColour (juce::ComboBox::backgroundColourId, col::well);
    setColour (juce::ComboBox::outlineColourId, col::cardEdge);
    setColour (juce::ComboBox::textColourId, col::text);
    setColour (juce::ComboBox::arrowColourId, col::dim);
    setColour (juce::PopupMenu::backgroundColourId, col::card);
    setColour (juce::PopupMenu::textColourId, col::text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, col::op[0].withAlpha (0.25f));
    setColour (juce::PopupMenu::highlightedTextColourId, col::text);
    setColour (juce::PopupMenu::headerTextColourId, col::op[2]);
    setColour (juce::TextButton::buttonColourId, col::well);
    setColour (juce::TextButton::textColourOffId, col::text);
    setColour (juce::TextButton::textColourOnId, col::text);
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

    juce::Path track, value;
    track.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, start, end, true);
    value.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, start, angle, true);
    const juce::PathStrokeType arcStroke (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    g.setColour (col::track);
    g.strokePath (track, arcStroke);
    g.setColour (accent.withAlpha (0.18f)); // soft glow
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
    const float kx = on ? r.getRight() - d - 3.0f : r.getX() + 3.0f;
    g.setColour (on ? accent : col::dim);
    g.fillEllipse (kx, r.getY() + 3.0f, d, d);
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

void LookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool highlighted, bool down)
{
    const auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (down ? col::track.brighter (0.2f) : highlighted ? col::track : col::well);
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (col::cardEdge);
    g.drawRoundedRectangle (r, 6.0f, 1.0f);
}

juce::Font LookAndFeel::getComboBoxFont (juce::ComboBox& b) { return juce::FontOptions (juce::jmin (14.0f, (float) b.getHeight() * 0.55f)); }
juce::Font LookAndFeel::getLabelFont (juce::Label& l) { return l.getFont(); }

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
    : slider (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow),
      attachment (s, paramId, slider)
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

// ---- Card -------------------------------------------------------------------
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
    if (items.isEmpty()) return;
    auto r = content();
    // Drop-downs and switches get more room than knobs.
    const auto weight = [] (juce::Component* c) { return dynamic_cast<Knob*> (c) != nullptr ? 1.0f : 1.5f; };
    float total = 0.0f;
    for (auto* c : items) total += weight (c);
    const float unit = (float) r.getWidth() / total;
    for (auto* c : items) c->setBounds (r.removeFromLeft (juce::roundToInt (unit * weight (c))).reduced (3, 0));
}

// ---- Algorithm diagram ------------------------------------------------------
AlgorithmView::AlgorithmView (APVTS& s) : state (s), param (s.getParameter (ez::id::algorithm))
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void AlgorithmView::step (int delta)
{
    const int current = (int) state.getRawParameterValue (ez::id::algorithm)->load();
    const int next = (current + delta + 8) % 8;
    param->beginChangeGesture();
    param->setValueNotifyingHost (param->convertTo0to1 ((float) next));
    param->endChangeGesture();
}

void AlgorithmView::mouseDown (const juce::MouseEvent& e) { step (e.mods.isPopupMenu() ? -1 : 1); }

void AlgorithmView::paint (juce::Graphics& g)
{
    shown = (int) state.getRawParameterValue (ez::id::algorithm)->load();
    const auto& a = ez::algorithms()[(size_t) juce::jlimit (0, 7, shown)];
    auto area = getLocalBounds().toFloat();

    g.setColour (col::well);
    g.fillRoundedRectangle (area, 8.0f);
    area = area.reduced (10.0f);

    // Row 0 = carriers (bottom); a modulator sits one row above its highest target.
    std::array<int, ez::kNumOps> row {};
    int maxRow = 0;
    for (int i = 0; i < ez::kNumOps; ++i)
    {
        if (a.carrierMask & (1u << i)) continue;
        int r = 0;
        for (int t = 0; t < i; ++t)
            if (a.modMask[(size_t) t] & (1u << i)) r = juce::jmax (r, row[(size_t) t] + 1);
        row[(size_t) i] = r;
        maxRow = juce::jmax (maxRow, r);
    }

    const float outY = area.getBottom() - 4.0f;
    const float rowH = (outY - 12.0f - area.getY()) / (float) (maxRow + 1);
    const float box = juce::jmin (30.0f, rowH * 0.62f);
    std::array<juce::Rectangle<float>, ez::kNumOps> rects;
    for (int r = 0; r <= maxRow; ++r)
    {
        juce::Array<int> inRow;
        for (int i = ez::kNumOps - 1; i >= 0; --i) if (row[(size_t) i] == r) inRow.add (i);
        for (int k = 0; k < inRow.size(); ++k)
        {
            const float cx = area.getX() + area.getWidth() * (float) (k + 1) / (float) (inRow.size() + 1);
            const float cy = outY - 12.0f - rowH * ((float) r + 0.5f);
            rects[(size_t) inRow[k]] = juce::Rectangle<float> (box, box).withCentre ({ cx, cy });
        }
    }

    g.setColour (col::dim.withAlpha (0.7f));
    for (int i = 0; i < ez::kNumOps; ++i)
    {
        for (int j = i + 1; j < ez::kNumOps; ++j)
            if (a.modMask[(size_t) i] & (1u << j))
                g.drawLine ({ rects[(size_t) j].getCentreX(), rects[(size_t) j].getBottom(), rects[(size_t) i].getCentreX(), rects[(size_t) i].getY() }, 1.5f);
        if (a.carrierMask & (1u << i))
            g.drawLine (rects[(size_t) i].getCentreX(), rects[(size_t) i].getBottom(), rects[(size_t) i].getCentreX(), outY, 1.5f);
    }
    g.setGradientFill (juce::ColourGradient (col::op[0], area.getX(), outY, col::op[3], area.getRight(), outY, false));
    g.fillRoundedRectangle (area.getX() + 8.0f, outY - 1.5f, area.getWidth() - 16.0f, 3.0f, 1.5f);

    // Feedback loop on op 4.
    const auto& top = rects[(size_t) ez::kNumOps - 1];
    juce::Path fb;
    fb.startNewSubPath (top.getRight(), top.getCentreY());
    fb.lineTo (top.getRight() + 9.0f, top.getCentreY());
    fb.lineTo (top.getRight() + 9.0f, top.getY() - 7.0f);
    fb.lineTo (top.getCentreX(), top.getY() - 7.0f);
    fb.lineTo (top.getCentreX(), top.getY());
    g.setColour (col::op[3].withAlpha (0.8f));
    g.strokePath (fb, juce::PathStrokeType (1.5f));

    for (int i = 0; i < ez::kNumOps; ++i)
    {
        const auto c = col::op[(size_t) i];
        const auto& r = rects[(size_t) i];
        g.setColour (c.withAlpha (0.2f));
        g.fillRoundedRectangle (r.expanded (3.0f), 8.0f);
        g.setColour (c);
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (col::bgBottom);
        g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
        g.drawText (juce::String (i + 1), r, juce::Justification::centred);
    }

    g.setColour (col::text);
    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.drawText (juce::String (shown + 1), getLocalBounds().reduced (10, 6), juce::Justification::topLeft);
}

// ---- Envelope display -------------------------------------------------------
EnvelopeView::EnvelopeView (APVTS& s, int op, juce::Colour c) : accent (c)
{
    const char* names[] = { "attack", "decay", "sustain", "release", "level" };
    for (size_t i = 0; i < params.size(); ++i) params[i] = s.getRawParameterValue (ez::opId (op, names[i]));
    cached.fill (-1.0f);
}

bool EnvelopeView::needsRepaint() const
{
    for (size_t i = 0; i < params.size(); ++i)
        if (! juce::exactlyEqual (params[i]->load(), cached[i])) return true;
    return false;
}

void EnvelopeView::paint (juce::Graphics& g)
{
    for (size_t i = 0; i < params.size(); ++i) cached[i] = params[i]->load();
    const float a = cached[0], d = cached[1], s = cached[2], r = cached[3], level = cached[4];

    auto area = getLocalBounds().toFloat();
    g.setColour (col::well);
    g.fillRoundedRectangle (area, 8.0f);

    g.setColour (juce::Colours::white.withAlpha (0.04f)); // grid
    for (int i = 1; i < 4; ++i)
        g.drawHorizontalLine (juce::roundToInt (area.getY() + area.getHeight() * (float) i / 4.0f), area.getX() + 4.0f, area.getRight() - 4.0f);
    area = area.reduced (8.0f, 10.0f);

    // sqrt time axis keeps short percussive segments visible next to long ones.
    const float wa = std::sqrt (a), wd = std::sqrt (d), wh = 0.6f, wr = std::sqrt (r);
    const float scale = area.getWidth() / (wa + wd + wh + wr);
    const float top = area.getY() + area.getHeight() * (1.0f - juce::jmax (0.08f, level));
    const float bottom = area.getBottom();
    const float sustainY = bottom - (bottom - top) * s;

    juce::Path p;
    float x = area.getX();
    p.startNewSubPath (x, bottom);
    x += wa * scale; p.lineTo (x, top);
    const juce::Point<float> peakPt { x, top };
    const float decayEnd = x + wd * scale;
    p.quadraticTo (x + wd * scale * 0.15f, sustainY, decayEnd, sustainY);
    x = decayEnd + wh * scale; p.lineTo (x, sustainY);
    const juce::Point<float> relPt { x, sustainY };
    p.quadraticTo (x + wr * scale * 0.15f, bottom, x + wr * scale, bottom);

    const auto c = level > 0.0f ? accent : col::dim;
    juce::Path fill (p);
    fill.lineTo (area.getX(), bottom);
    fill.closeSubPath();
    g.setGradientFill (juce::ColourGradient (c.withAlpha (0.35f), 0.0f, top, c.withAlpha (0.0f), 0.0f, bottom, false));
    g.fillPath (fill);
    g.setColour (c.withAlpha (0.25f));
    g.strokePath (p, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (c);
    g.strokePath (p, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    for (auto pt : { peakPt, relPt })
        g.fillEllipse (pt.x - 3.0f, pt.y - 3.0f, 6.0f, 6.0f);
}

// ---- Scope + meter ----------------------------------------------------------
void Scope::update()
{
    proc.copyScope (data);
    meter = juce::jmax (proc.getAndResetPeak(), meter * 0.85f);
    repaint();
}

void Scope::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    g.setColour (col::well);
    g.fillRoundedRectangle (area, 8.0f);

    auto meterArea = area.removeFromRight (14.0f).reduced (4.0f, 6.0f);
    area = area.reduced (6.0f, 4.0f);
    g.setColour (juce::Colours::white.withAlpha (0.05f));
    g.drawHorizontalLine (juce::roundToInt (area.getCentreY()), area.getX(), area.getRight());

    // Trigger on a rising zero crossing so periodic sounds stand still.
    const int span = EEzyProcessor::kScopeSize / 2;
    int startIdx = 0;
    for (int i = 1; i < span; ++i)
        if (data[(size_t) i - 1] <= 0.0f && data[(size_t) i] > 0.0f) { startIdx = i; break; }

    juce::Path p;
    for (int i = 0; i < span; ++i)
    {
        const float x = area.getX() + area.getWidth() * (float) i / (float) (span - 1);
        const float y = area.getCentreY() - juce::jlimit (-1.0f, 1.0f, data[(size_t) (startIdx + i)]) * area.getHeight() * 0.48f;
        if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
    }
    g.setColour (col::op[0].withAlpha (0.2f));
    g.strokePath (p, juce::PathStrokeType (4.0f));
    g.setColour (col::op[0]);
    g.strokePath (p, juce::PathStrokeType (1.4f));

    g.setColour (col::track);
    g.fillRoundedRectangle (meterArea, 2.0f);
    const float db = juce::Decibels::gainToDecibels (meter, -60.0f);
    const float frac = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
    const auto lit = meterArea.withTop (meterArea.getBottom() - meterArea.getHeight() * frac);
    g.setGradientFill (juce::ColourGradient (col::op[2], 0.0f, meterArea.getY(), col::op[0], 0.0f, meterArea.getBottom(), false));
    g.fillRoundedRectangle (lit, 2.0f);
}

// ---- Operator card ----------------------------------------------------------
OperatorCard::OperatorCard (APVTS& s, int op)
    : envelope (s, op, col::op[(size_t) op - 1]), state (s), opNumber (op), accent (col::op[(size_t) op - 1])
{
    const std::pair<const char*, const char*> spec[] = {
        { "ratio", "Ratio" }, { "fine", "Fine" }, { "level", "Level" }, { "vel", "Velocity" },
        { "attack", "Attack" }, { "decay", "Decay" }, { "sustain", "Sustain" }, { "release", "Release" } };
    for (const auto& [paramName, text] : spec)
        addAndMakeVisible (knobs.add (new Knob (s, ez::opId (op, paramName), text, accent)));
    addAndMakeVisible (envelope);
}

void OperatorCard::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (col::card);
    g.fillRoundedRectangle (r, 10.0f);
    g.setColour (col::cardEdge);
    g.drawRoundedRectangle (r, 10.0f, 1.0f);
    g.setColour (accent);
    g.fillRoundedRectangle (r.withHeight (3.0f).reduced (14.0f, 0.0f), 1.5f);

    auto header = getLocalBounds().reduced (12, 9).removeFromTop (18);
    g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    g.setColour (accent);
    g.drawText ("OP " + juce::String (opNumber), header, juce::Justification::centredLeft);

    const auto& a = ez::algorithms()[(size_t) juce::jlimit (0, 7, (int) state.getRawParameterValue (ez::id::algorithm)->load())];
    role = (a.carrierMask >> (opNumber - 1)) & 1u ? 1 : 0;
    juce::String tag = role == 1 ? "CARRIER" : "MOD";
    if (opNumber == ez::kNumOps) tag << " + FB";
    const auto tagFont = juce::FontOptions (9.5f, juce::Font::bold);
    const float tagW = juce::GlyphArrangement::getStringWidth (juce::Font (tagFont), tag) + 12.0f;
    const auto tagR = header.removeFromRight ((int) tagW).toFloat().withSizeKeepingCentre (tagW, 16.0f);
    g.setColour (accent.withAlpha (role == 1 ? 0.22f : 0.1f));
    g.fillRoundedRectangle (tagR, 8.0f);
    g.setColour (role == 1 ? accent : col::dim);
    g.setFont (tagFont);
    g.drawText (tag, tagR, juce::Justification::centred);
}

void OperatorCard::resized()
{
    auto r = getLocalBounds().reduced (8);
    r.removeFromTop (26);
    envelope.setBounds (r.removeFromTop (104));
    r.removeFromTop (8);
    const int rowH = r.getHeight() / 2;
    for (int row = 0; row < 2; ++row)
    {
        auto rr = r.removeFromTop (rowH).withTrimmedTop (row == 1 ? 8 : 0);
        const int w = rr.getWidth() / 4;
        for (int k = 0; k < 4; ++k) knobs[row * 4 + k]->setBounds (rr.removeFromLeft (w));
    }
}
} // namespace ui

// ---- Editor -----------------------------------------------------------------
EEzyEditor::EEzyEditor (EEzyProcessor& p)
    : AudioProcessorEditor (p), proc (p), algoView (p.apvts),
      feedbackKnob (p.apvts, ez::id::feedback, "Feedback", col::op[3]), scope (p)
{
    addAndMakeVisible (content);

    buildPresetMenu();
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
    algoPrev.onClick = [this] { algoView.step (-1); };
    algoNext.onClick = [this] { algoView.step (1); };
    voiceCount.setJustificationType (juce::Justification::centredRight);
    voiceCount.setFont (juce::FontOptions (11.0f));
    voiceCount.setColour (juce::Label::textColourId, col::dim);

    for (auto* c : std::initializer_list<juce::Component*> { &presetBox, &prevButton, &nextButton, &voiceCount, &algoCard, &scopeCard, &easyButton, &expertButton })
        content.addAndMakeVisible (c);
    for (auto* c : std::initializer_list<juce::Component*> { &algoView, &feedbackKnob, &algoPrev, &algoNext })
        algoCard.addAndMakeVisible (c);
    scopeCard.addAndMakeVisible (scope);

    for (int op = 1; op <= ez::kNumOps; ++op)
        content.addAndMakeVisible (opCards.add (new ui::OperatorCard (p.apvts, op)));

    auto& s = p.apvts;
    using ui::Knob; using ui::Choice; using ui::Toggle;
    voiceCard = addCard ("VOICE", col::voice, { new Choice (s, ez::id::mode, "Mode"), new Knob (s, ez::id::voices, "Voices", col::voice),
                                                new Knob (s, ez::id::glide, "Glide", col::voice), new Knob (s, ez::id::bendRange, "Bend", col::voice) });
    mpeCard = addCard ("MPE", col::mpe, { new Toggle (s, ez::id::mpeOn, "Enabled", col::mpe), new Knob (s, ez::id::mpeBend, "Note Bend", col::mpe),
                                          new Knob (s, ez::id::mpePress, "Pressure", col::mpe), new Knob (s, ez::id::mpeTimbre, "Timbre", col::mpe) });
    masterCard = addCard ("MASTER", col::master, { new Knob (s, ez::id::gain, "Gain", col::master), new Knob (s, ez::id::ceiling, "Ceiling", col::master),
                                                 new Knob (s, ez::id::width, "Width", col::master), new Toggle (s, ez::id::autoLevel, "Auto Level", col::master) });
    fxCards[0] = addCard ("SATURATE", col::sat, { new Knob (s, ez::id::satDrive, "Drive", col::sat), new Knob (s, ez::id::satMix, "Mix", col::sat) });
    fxCards[1] = addCard ("FILTER", col::filter, { new Choice (s, ez::id::fltType, "Type"), new Knob (s, ez::id::cutoff, "Cutoff", col::filter),
                                                   new Knob (s, ez::id::resonance, "Reso", col::filter) });
    fxCards[2] = addCard ("CHORUS", col::chorus, { new Knob (s, ez::id::chRate, "Rate", col::chorus), new Knob (s, ez::id::chDepth, "Depth", col::chorus),
                                                   new Knob (s, ez::id::chMix, "Mix", col::chorus) });
    fxCards[3] = addCard ("DELAY", col::delay, { new Knob (s, ez::id::dlyTime, "Time", col::delay), new Knob (s, ez::id::dlyFb, "Feedback", col::delay),
                                                 new Knob (s, ez::id::dlyMix, "Mix", col::delay) });
    fxCards[4] = addCard ("REVERB", col::reverb, { new Knob (s, ez::id::revSize, "Size", col::reverb), new Knob (s, ez::id::revDamp, "Damp", col::reverb),
                                                   new Knob (s, ez::id::revMix, "Mix", col::reverb) });

    for (auto* b : { &easyButton, &expertButton }) { b->setColour (juce::TextButton::buttonOnColourId, col::op[0]); b->setClickingTogglesState (false); }
    easyButton.onClick = [this] { setEasy (true); };
    expertButton.onClick = [this] { setEasy (false); };

    setLookAndFeel (&lnf); // after children exist so every text box picks up the colours
    setResizable (true, true);
    setResizeLimits (kBaseW * 6 / 10, kBaseH * 6 / 10, kBaseW * 2, kBaseH * 2);
    getConstrainer()->setFixedAspectRatio ((double) kBaseW / kBaseH);
    setSize (kBaseW, kBaseH);
    setEasy (proc.easyMode.load());
    startTimerHz (30);
}

EEzyEditor::~EEzyEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

ui::Card* EEzyEditor::addCard (const juce::String& title, juce::Colour accent, std::initializer_list<juce::Component*> items)
{
    auto* c = cards.add (new ui::Card (title, accent));
    for (auto* item : items) { c->items.add (item); c->addAndMakeVisible (item); }
    content.addAndMakeVisible (c);
    return c;
}

void EEzyEditor::buildPresetMenu()
{
    const auto& presets = ez::factoryPresets();
    for (const auto& cat : kCategories)
    {
        presetBox.addSectionHeading (cat);
        for (size_t i = 0; i < presets.size(); ++i)
            if (cat == presets[i].category) presetBox.addItem (presets[i].name, (int) i + 1);
    }
    presetBox.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification);
}

void EEzyEditor::setEasy (bool e)
{
    proc.easyMode = e;
    easyButton.setToggleState (e, juce::dontSendNotification);
    expertButton.setToggleState (! e, juce::dontSendNotification);
    for (auto* c : { voiceCard, mpeCard, fxCards[0], fxCards[2] }) c->setVisible (! e);
    resized();
}

void EEzyEditor::stepPreset (int delta)
{
    const int n = proc.getNumPrograms();
    if (n <= 0) return;
    presetBox.setSelectedId ((proc.getCurrentProgram() + delta + n) % n + 1, juce::sendNotificationSync);
}

void EEzyEditor::timerCallback()
{
    if ((int) proc.apvts.getRawParameterValue (ez::id::algorithm)->load() != algoView.shown)
    {
        algoView.repaint();
        for (auto* c : opCards) c->repaint(); // carrier/modulator tags
    }
    for (auto* c : opCards) if (c->envelope.needsRepaint()) c->envelope.repaint();
    if (presetBox.getSelectedId() != proc.getCurrentProgram() + 1)
        presetBox.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification);
    voiceCount.setText (juce::String (proc.getActiveVoiceCount()) + " voices", juce::dontSendNotification);
    scope.update();
}

void EEzyEditor::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (col::bgTop, 0.0f, 0.0f, col::bgBottom, 0.0f, (float) getHeight(), false));
    g.fillAll();

    // Header wordmark (drawn in base coordinates, scaled with the content).
    const float k = (float) getWidth() / (float) kBaseW;
    g.addTransform (juce::AffineTransform::scale (k));
    g.setFont (juce::FontOptions (26.0f, juce::Font::bold));
    g.setColour (col::text);
    g.drawText ("EEzy", 18, 14, 70, 32, juce::Justification::centredLeft);
    g.setGradientFill (juce::ColourGradient (col::op[0], 84.0f, 0.0f, col::op[1], 124.0f, 0.0f, false));
    g.drawText ("FM", 82, 14, 50, 32, juce::Justification::centredLeft);
    g.setColour (col::dim);
    g.setFont (juce::FontOptions (11.0f));
    g.drawText ("by lelanga", 128, 24, 90, 20, juce::Justification::centredLeft);
}

void EEzyEditor::resized()
{
    content.setBounds (0, 0, kBaseW, kBaseH);
    content.setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) kBaseW));

    auto r = juce::Rectangle<int> (0, 0, kBaseW, kBaseH).reduced (12, 10);
    auto header = r.removeFromTop (44);
    auto presetArea = header.withSizeKeepingCentre (380, 32);
    prevButton.setBounds (presetArea.removeFromLeft (32));
    nextButton.setBounds (presetArea.removeFromRight (32));
    presetBox.setBounds (presetArea.reduced (6, 0));
    expertButton.setBounds (header.removeFromRight (64).withSizeKeepingCentre (64, 30));
    easyButton.setBounds (header.removeFromRight (56).withSizeKeepingCentre (56, 30));
    voiceCount.setBounds (header.removeFromRight (120).withSizeKeepingCentre (120, 20));
    r.removeFromTop (8);

    auto main = r.removeFromTop (380);
    auto left = main.removeFromLeft (230);
    algoCard.setBounds (left.removeFromTop (228));
    {
        auto c = algoCard.content();
        auto row = c.removeFromBottom (74);
        algoView.setBounds (c.withTrimmedBottom (6));
        algoPrev.setBounds (row.removeFromLeft (28).withSizeKeepingCentre (28, 26));
        algoNext.setBounds (row.removeFromRight (28).withSizeKeepingCentre (28, 26));
        feedbackKnob.setBounds (row.withSizeKeepingCentre (80, 74));
    }
    left.removeFromTop (8);
    scopeCard.setBounds (left);
    scope.setBounds (scopeCard.content());

    main.removeFromLeft (8);
    const int opW = (main.getWidth() - 3 * 8) / ez::kNumOps;
    for (auto* c : opCards) { c->setBounds (main.removeFromLeft (opW)); main.removeFromLeft (8); }

    r.removeFromTop (8);
    const int gap = 8;
    const auto layoutRow = [gap] (juce::Rectangle<int> row, std::initializer_list<std::pair<ui::Card*, int>> items)
    {
        int units = 0;
        for (auto& [c, u] : items) units += u;
        const float unitW = (float) (row.getWidth() - gap * ((int) items.size() - 1)) / (float) units;
        for (auto& [c, u] : items) { c->setBounds (row.removeFromLeft (juce::roundToInt (unitW * (float) u))); row.removeFromLeft (gap); }
    };
    if (proc.easyMode.load())
    {
        layoutRow (r, { { fxCards[1], 3 }, { fxCards[3], 3 }, { fxCards[4], 3 }, { masterCard, 4 } });
        return;
    }
    const int rowH = (r.getHeight() - gap) / 2;
    layoutRow (r.removeFromTop (rowH), { { voiceCard, 4 }, { mpeCard, 4 }, { masterCard, 4 } });
    r.removeFromTop (gap);
    layoutRow (r, { { fxCards[0], 2 }, { fxCards[1], 3 }, { fxCards[2], 3 }, { fxCards[3], 3 }, { fxCards[4], 3 } });
}
