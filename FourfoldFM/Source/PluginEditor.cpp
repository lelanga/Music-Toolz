#include "PluginEditor.h"
#include "FactoryPresets.h"

namespace
{
namespace col
{
    const juce::Colour bg       { 0xff15171c };
    const juce::Colour panel    { 0xff1f232b };
    const juce::Colour outline  { 0xff2f3540 };
    const juce::Colour text     { 0xffd9dee7 };
    const juce::Colour dimText  { 0xff8a93a3 };
    const juce::Colour accent   { 0xff3fd0c9 }; // teal
    const juce::Colour accent2  { 0xffffb347 }; // amber
}
const juce::StringArray kCategories { "Bass", "Lead", "Pad", "Keys", "Percussion" };
}

namespace ui
{
// ---- LookAndFeel ------------------------------------------------------------
LookAndFeel::LookAndFeel()
{
    setColour (juce::Slider::textBoxTextColourId, col::text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Label::textColourId, col::text);
    setColour (juce::ComboBox::backgroundColourId, col::panel);
    setColour (juce::ComboBox::outlineColourId, col::outline);
    setColour (juce::ComboBox::textColourId, col::text);
    setColour (juce::ComboBox::arrowColourId, col::accent);
    setColour (juce::PopupMenu::backgroundColourId, col::panel);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, col::accent.withAlpha (0.3f));
    setColour (juce::PopupMenu::headerTextColourId, col::accent2);
    setColour (juce::TextButton::buttonColourId, col::panel);
    setColour (juce::TextButton::textColourOffId, col::text);
}

void LookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&)
{
    const auto bounds = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (3.0f);
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto c = bounds.getCentre();
    const float angle = start + pos * (end - start);
    const float stroke = juce::jmax (2.0f, radius * 0.16f);

    juce::Path track, value;
    track.addCentredArc (c.x, c.y, radius - stroke * 0.5f, radius - stroke * 0.5f, 0.0f, start, end, true);
    value.addCentredArc (c.x, c.y, radius - stroke * 0.5f, radius - stroke * 0.5f, 0.0f, start, angle, true);
    g.setColour (col::outline);
    g.strokePath (track, juce::PathStrokeType (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (col::accent);
    g.strokePath (value, juce::PathStrokeType (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const float inner = radius - stroke * 1.6f;
    g.setColour (col::panel.brighter (0.15f));
    g.fillEllipse (c.x - inner, c.y - inner, inner * 2.0f, inner * 2.0f);
    g.setColour (col::text);
    const auto tip = c.getPointOnCircumference (inner * 0.85f, angle);
    g.drawLine ({ c.getPointOnCircumference (inner * 0.25f, angle), tip }, juce::jmax (1.5f, stroke * 0.6f));
}

// ---- Knob / Choice ----------------------------------------------------------
Knob::Knob (APVTS& s, const juce::String& paramId, const juce::String& text)
    : slider (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow),
      attachment (s, paramId, slider)
{
    label.setText (text, juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centred);
    label.setFont (juce::FontOptions (11.0f));
    label.setColour (juce::Label::textColourId, col::dimText);
    addAndMakeVisible (slider);
    addAndMakeVisible (label);
}

void Knob::resized()
{
    auto r = getLocalBounds();
    label.setBounds (r.removeFromTop (14));
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, r.getWidth(), 14);
    slider.setBounds (r);
}

Choice::Choice (APVTS& s, const juce::String& paramId, const juce::String& text)
    // Items must exist before the attachment syncs the selection, hence the comma expression.
    : attachment ((box.addItemList (s.getParameter (paramId)->getAllValueStrings(), 1), s), paramId, box)
{
    label.setText (text, juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centred);
    label.setFont (juce::FontOptions (11.0f));
    label.setColour (juce::Label::textColourId, col::dimText);
    addAndMakeVisible (box);
    addAndMakeVisible (label);
}

void Choice::resized()
{
    auto r = getLocalBounds();
    label.setBounds (r.removeFromTop (14));
    box.setBounds (r.withSizeKeepingCentre (r.getWidth(), juce::jmin (24, r.getHeight())));
}

// ---- Algorithm diagram ------------------------------------------------------
void AlgorithmView::paint (juce::Graphics& g)
{
    shown = (int) state.getRawParameterValue (ff::id::algorithm)->load();
    const auto& a = ff::algorithms()[(size_t) juce::jlimit (0, 7, shown)];
    auto area = getLocalBounds().toFloat().reduced (8.0f);

    g.setColour (col::panel);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 6.0f);

    // Row 0 = carriers (bottom); a modulator sits one row above its highest target.
    std::array<int, ff::kNumOps> row {};
    int maxRow = 0;
    for (int i = 0; i < ff::kNumOps; ++i)
    {
        if (a.carrierMask & (1u << i)) { row[(size_t) i] = 0; continue; }
        int r = 0;
        for (int t = 0; t < i; ++t)
            if (a.modMask[(size_t) t] & (1u << i)) r = juce::jmax (r, row[(size_t) t] + 1);
        row[(size_t) i] = r;
        maxRow = juce::jmax (maxRow, r);
    }

    const float outBarH = 10.0f;
    const float rowH = (area.getHeight() - outBarH - 10.0f) / (float) (maxRow + 1);
    const float box = juce::jmin (34.0f, rowH * 0.6f);
    std::array<juce::Rectangle<float>, ff::kNumOps> rects;
    for (int r = 0; r <= maxRow; ++r)
    {
        juce::Array<int> inRow;
        for (int i = ff::kNumOps - 1; i >= 0; --i) if (row[(size_t) i] == r) inRow.add (i);
        for (int k = 0; k < inRow.size(); ++k)
        {
            const float cx = area.getX() + area.getWidth() * (float) (k + 1) / (float) (inRow.size() + 1);
            const float cy = area.getBottom() - outBarH - 10.0f - rowH * ((float) r + 0.5f);
            rects[(size_t) inRow[k]] = juce::Rectangle<float> (box, box).withCentre ({ cx, cy });
        }
    }

    const float outY = area.getBottom() - outBarH;
    g.setColour (col::dimText);
    for (int i = 0; i < ff::kNumOps; ++i)
    {
        for (int j = i + 1; j < ff::kNumOps; ++j)
            if (a.modMask[(size_t) i] & (1u << j))
                g.drawLine ({ rects[(size_t) j].getCentreX(), rects[(size_t) j].getBottom(), rects[(size_t) i].getCentreX(), rects[(size_t) i].getY() }, 1.5f);
        if (a.carrierMask & (1u << i))
            g.drawLine (rects[(size_t) i].getCentreX(), rects[(size_t) i].getBottom(), rects[(size_t) i].getCentreX(), outY, 1.5f);
    }
    g.setColour (col::accent2);
    g.fillRoundedRectangle (area.getX() + 10.0f, outY, area.getWidth() - 20.0f, 3.0f, 1.5f);

    // Feedback loop on op 4.
    const auto& top = rects[(size_t) ff::kNumOps - 1];
    juce::Path fb;
    fb.startNewSubPath (top.getRight(), top.getCentreY());
    fb.lineTo (top.getRight() + 8.0f, top.getCentreY());
    fb.lineTo (top.getRight() + 8.0f, top.getY() - 6.0f);
    fb.lineTo (top.getCentreX(), top.getY() - 6.0f);
    fb.lineTo (top.getCentreX(), top.getY());
    g.setColour (col::accent2.withAlpha (0.8f));
    g.strokePath (fb, juce::PathStrokeType (1.5f));

    for (int i = 0; i < ff::kNumOps; ++i)
    {
        const bool carrier = a.carrierMask & (1u << i);
        g.setColour (carrier ? col::accent : col::outline.brighter (0.4f));
        g.fillRoundedRectangle (rects[(size_t) i], 4.0f);
        g.setColour (carrier ? col::bg : col::text);
        g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
        g.drawText (juce::String (i + 1), rects[(size_t) i], juce::Justification::centred);
    }
}

// ---- Envelope display -------------------------------------------------------
EnvelopeView::EnvelopeView (APVTS& s, int op)
{
    const char* names[] = { "attack", "decay", "sustain", "release", "level" };
    for (size_t i = 0; i < params.size(); ++i) params[i] = s.getRawParameterValue (ff::opId (op, names[i]));
    cached.fill (-1.0f);
}

bool EnvelopeView::refresh()
{
    bool changed = false;
    for (size_t i = 0; i < params.size(); ++i)
        if (! juce::exactlyEqual (params[i]->load(), cached[i])) changed = true;
    return changed;
}

void EnvelopeView::paint (juce::Graphics& g)
{
    for (size_t i = 0; i < params.size(); ++i) cached[i] = params[i]->load();
    const float a = cached[0], d = cached[1], s = cached[2], r = cached[3], level = cached[4];

    auto area = getLocalBounds().toFloat();
    g.setColour (col::bg);
    g.fillRoundedRectangle (area, 4.0f);
    area = area.reduced (6.0f);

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
    const float decayEnd = x + wd * scale;
    p.quadraticTo (x + wd * scale * 0.15f, sustainY, decayEnd, sustainY);
    x = decayEnd + wh * scale; p.lineTo (x, sustainY);
    const float relEnd = x + wr * scale;
    p.quadraticTo (x + wr * scale * 0.15f, bottom, relEnd, bottom);

    juce::Path fill (p);
    fill.lineTo (area.getX(), bottom);
    fill.closeSubPath();
    const auto c = level > 0.0f ? col::accent : col::dimText;
    g.setColour (c.withAlpha (0.15f));
    g.fillPath (fill);
    g.setColour (c);
    g.strokePath (p, juce::PathStrokeType (1.8f));
}

// ---- Operator panel ---------------------------------------------------------
OperatorPanel::OperatorPanel (APVTS& s, int op) : envelope (s, op), opNumber (op)
{
    const std::pair<const char*, const char*> spec[] = {
        { "ratio", "Ratio" }, { "fine", "Fine" }, { "level", "Level" }, { "vel", "Vel" },
        { "attack", "Attack" }, { "decay", "Decay" }, { "sustain", "Sustain" }, { "release", "Release" } };
    for (const auto& [paramName, text] : spec)
        addAndMakeVisible (knobs.add (new Knob (s, ff::opId (op, paramName), text)));
    addAndMakeVisible (envelope);
}

void OperatorPanel::paint (juce::Graphics& g)
{
    g.setColour (col::panel);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 6.0f);
    g.setColour (opNumber == ff::kNumOps ? col::accent2 : col::accent);
    g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
    g.drawText ("OP " + juce::String (opNumber) + (opNumber == ff::kNumOps ? "  (feedback)" : ""),
                getLocalBounds().removeFromTop (26).reduced (10, 0), juce::Justification::centredLeft);
}

void OperatorPanel::resized()
{
    auto r = getLocalBounds().reduced (6);
    r.removeFromTop (20);
    envelope.setBounds (r.removeFromTop (100));
    r.removeFromTop (6);
    const int rowH = r.getHeight() / 2;
    for (int row = 0; row < 2; ++row)
    {
        auto rr = r.removeFromTop (rowH);
        const int w = rr.getWidth() / 4;
        for (int k = 0; k < 4; ++k) knobs[row * 4 + k]->setBounds (rr.removeFromLeft (w));
    }
}

// ---- Group ------------------------------------------------------------------
void Group::paint (juce::Graphics& g)
{
    g.setColour (col::panel);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 6.0f);
    g.setColour (col::accent2);
    g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    g.drawText (title, getLocalBounds().removeFromTop (22).reduced (10, 0), juce::Justification::centredLeft);
}

void Group::resized()
{
    auto r = getLocalBounds().reduced (6);
    r.removeFromTop (18);
    // Drop-downs get more room than knobs.
    const auto weight = [] (juce::Component* c) { return dynamic_cast<Choice*> (c) != nullptr ? 1.8f : 1.0f; };
    float total = 0.0f;
    for (auto* c : items) total += weight (c);
    const float unit = (float) r.getWidth() / juce::jmax (1.0f, total);
    for (auto* c : items) c->setBounds (r.removeFromLeft (juce::roundToInt (unit * weight (c))).reduced (2, 0));
}
} // namespace ui

// ---- Editor -----------------------------------------------------------------
FourfoldEditor::FourfoldEditor (FourfoldProcessor& p)
    : AudioProcessorEditor (p), proc (p),
      algoView (p.apvts), algoChoice (p.apvts, ff::id::algorithm, "Algorithm"),
      feedbackKnob (p.apvts, ff::id::feedback, "Feedback")
{
    addAndMakeVisible (content);

    title.setText ("FOURFOLD FM", juce::dontSendNotification);
    title.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    title.setColour (juce::Label::textColourId, col::accent);
    content.addAndMakeVisible (title);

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
    for (auto* c : std::initializer_list<juce::Component*> { &presetBox, &prevButton, &nextButton, &algoView, &algoChoice, &feedbackKnob })
        content.addAndMakeVisible (c);

    for (int op = 1; op <= ff::kNumOps; ++op)
        content.addAndMakeVisible (opPanels.add (new ui::OperatorPanel (p.apvts, op)));

    auto& s = p.apvts;
    const auto makeGroup = [&] (const juce::String& name, std::initializer_list<juce::Component*> items)
    {
        auto* g = groups.add (new ui::Group (name));
        for (auto* c : items) { g->items.add (c); g->addAndMakeVisible (c); }
        content.addAndMakeVisible (g);
    };
    using ui::Knob; using ui::Choice;
    makeGroup ("VOICE",  { new Choice (s, ff::id::mode, "Mode"), new Knob (s, ff::id::voices, "Voices"),
                           new Knob (s, ff::id::glide, "Glide"), new Knob (s, ff::id::bendRange, "Bend") });
    makeGroup ("FILTER", { new Choice (s, ff::id::fltType, "Type"), new Knob (s, ff::id::cutoff, "Cutoff"),
                           new Knob (s, ff::id::resonance, "Reso") });
    makeGroup ("DELAY",  { new Knob (s, ff::id::dlyTime, "Time"), new Knob (s, ff::id::dlyFb, "Feedback"),
                           new Knob (s, ff::id::dlyMix, "Mix") });
    makeGroup ("REVERB", { new Knob (s, ff::id::revSize, "Size"), new Knob (s, ff::id::revDamp, "Damp"),
                           new Knob (s, ff::id::revMix, "Mix") });
    makeGroup ("MASTER", { new Knob (s, ff::id::gain, "Gain"), new Knob (s, ff::id::ceiling, "Ceiling") });

    setLookAndFeel (&lnf); // after children exist so every text box picks up the colours
    setResizable (true, true);
    setResizeLimits (kBaseW * 6 / 10, kBaseH * 6 / 10, kBaseW * 2, kBaseH * 2);
    getConstrainer()->setFixedAspectRatio ((double) kBaseW / kBaseH);
    setSize (kBaseW, kBaseH);
    startTimerHz (30);
}

FourfoldEditor::~FourfoldEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void FourfoldEditor::buildPresetMenu()
{
    const auto& presets = ff::factoryPresets();
    for (const auto& cat : kCategories)
    {
        presetBox.addSectionHeading (cat);
        for (size_t i = 0; i < presets.size(); ++i)
            if (cat == presets[i].category) presetBox.addItem (presets[i].name, (int) i + 1);
    }
    presetBox.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification);
}

void FourfoldEditor::stepPreset (int delta)
{
    const int n = proc.getNumPrograms();
    if (n <= 0) return;
    presetBox.setSelectedId ((proc.getCurrentProgram() + delta + n) % n + 1, juce::sendNotificationSync);
}

void FourfoldEditor::timerCallback()
{
    if ((int) proc.apvts.getRawParameterValue (ff::id::algorithm)->load() != algoView.shown) algoView.repaint();
    for (auto* p : opPanels) if (p->envelope.refresh()) p->envelope.repaint();
    if (presetBox.getSelectedId() != proc.getCurrentProgram() + 1)
        presetBox.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification);
}

void FourfoldEditor::paint (juce::Graphics& g) { g.fillAll (col::bg); }

void FourfoldEditor::resized()
{
    content.setBounds (0, 0, kBaseW, kBaseH);
    content.setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) kBaseW));

    auto r = juce::Rectangle<int> (0, 0, kBaseW, kBaseH).reduced (8);
    auto top = r.removeFromTop (40);
    title.setBounds (top.removeFromLeft (220));
    nextButton.setBounds (top.removeFromRight (32).reduced (0, 6));
    presetBox.setBounds (top.removeFromRight (260).reduced (4, 6));
    prevButton.setBounds (top.removeFromRight (32).reduced (0, 6));
    r.removeFromTop (4);

    auto middle = r.removeFromTop (400);
    auto left = middle.removeFromLeft (180);
    algoView.setBounds (left.removeFromTop (240));
    left.removeFromTop (6);
    algoChoice.setBounds (left.removeFromTop (44).reduced (20, 0));
    left.removeFromTop (6);
    feedbackKnob.setBounds (left.withSizeKeepingCentre (90, juce::jmin (100, left.getHeight())));

    middle.removeFromLeft (8);
    const int opW = (middle.getWidth() - 3 * 8) / ff::kNumOps;
    for (auto* p : opPanels) { p->setBounds (middle.removeFromLeft (opW)); middle.removeFromLeft (8); }

    r.removeFromTop (8);
    const int units[] = { 4, 3, 3, 3, 2 };
    const int unitW = (r.getWidth() - 4 * 8) / 15;
    for (int i = 0; i < groups.size(); ++i)
    {
        groups[i]->setBounds (r.removeFromLeft (unitW * units[i]));
        r.removeFromLeft (8);
    }
}
