#include "PluginEditor.h"
#include "Presets.h"

using namespace eq;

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
    const std::array<juce::Colour, kNumBands> band {
        juce::Colour (0xff35d0c0), juce::Colour (0xff4cc3ff), juce::Colour (0xff8a7dff), juce::Colour (0xffff6bd0),
        juce::Colour (0xffff6b7a), juce::Colour (0xffffb547), juce::Colour (0xffb5e655), juce::Colour (0xff3fd08a) };
}

constexpr float kMinHz = 20.0f, kMaxHz = 20000.0f, kDbRange = 24.0f;
constexpr float kSpecTop = 0.0f, kSpecBottom = -90.0f;

juce::Label& styleCaption (juce::Label& l, const juce::String& text)
{
    l.setText (text, juce::dontSendNotification);
    l.setJustificationType (juce::Justification::centred);
    l.setColour (juce::Label::textColourId, col::dim);
    l.setFont (juce::FontOptions (10.5f));
    l.setInterceptsMouseClicks (false, false);
    return l;
}

juce::String hzText (float f) { return f >= 1000.0f ? juce::String (f / 1000.0f, f >= 10000.0f ? 1 : 2) + " kHz" : juce::String (juce::roundToInt (f)) + " Hz"; }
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

// ---- Spectrum / EQ display --------------------------------------------------
SpectrumView::SpectrumView (EEzyQProcessor& p) : proc (p)
{
    preRing.assign ((size_t) kFftSize, 0.0f);
    postRing.assign ((size_t) kFftSize, 0.0f);
    fftData.assign ((size_t) kFftSize * 2, 0.0f);
    pullBuf.assign ((size_t) EEzyQProcessor::kFifoSize, 0.0f);
    preDb.fill (kSpecBottom); postDb.fill (kSpecBottom); avgDb.fill (kSpecBottom);
    for (int i = 0; i < kPoints; ++i)
        pointFreq[(size_t) i] = kMinHz * std::pow (kMaxHz / kMinHz, (float) i / (float) (kPoints - 1));
    setWantsKeyboardFocus (false);
}

void SpectrumView::resized() { plot = getLocalBounds().toFloat().reduced (34.0f, 14.0f).withTrimmedLeft (-10.0f); }

float SpectrumView::xForFreq (float f) const { return plot.getX() + plot.getWidth() * std::log (f / kMinHz) / std::log (kMaxHz / kMinHz); }
float SpectrumView::freqForX (float x) const { return kMinHz * std::pow (kMaxHz / kMinHz, juce::jlimit (0.0f, 1.0f, (x - plot.getX()) / plot.getWidth())); }
float SpectrumView::yForDb (float db) const { return plot.getCentreY() - db / kDbRange * plot.getHeight() * 0.5f; }
float SpectrumView::dbForY (float y) const { return juce::jlimit (-kDbRange, kDbRange, (plot.getCentreY() - y) / (plot.getHeight() * 0.5f) * kDbRange); }
float SpectrumView::yForSpectrum (float db) const
{
    return plot.getY() + plot.getHeight() * juce::jlimit (0.0f, 1.0f, (kSpecTop - db) / (kSpecTop - kSpecBottom));
}

float SpectrumView::param (int band, const char* name) const { return proc.apvts.getRawParameterValue (bandId (band + 1, name))->load(); }

void SpectrumView::setParam (int band, const char* name, float value)
{
    if (auto* p = proc.apvts.getParameter (bandId (band + 1, name)))
        p->setValueNotifyingHost (p->convertTo0to1 (value));
}

juce::Point<float> SpectrumView::nodePos (int band) const
{
    const auto t = (Type) (int) param (band, "type");
    const float gain = hasGain (t) ? param (band, "gain") : 0.0f;
    return { xForFreq (juce::jlimit (kMinHz, kMaxHz, param (band, "freq"))), yForDb (gain) };
}

int SpectrumView::bandAt (juce::Point<float> p) const
{
    int best = -1;
    float bestDist = 12.0f;
    for (int b = 0; b < kNumBands; ++b)
        if (param (b, "on") > 0.5f)
            if (const float d = nodePos (b).getDistanceFrom (p); d < bestDist) { bestDist = d; best = b; }
    return best;
}

void SpectrumView::computeSpectrum (std::vector<float>& ring, int& writePos, int& fresh, std::array<float, kPoints>& out, bool& has)
{
    if (fresh < kFftSize / 4) return; // 75% overlap
    fresh = 0;
    for (int i = 0; i < kFftSize; ++i) fftData[(size_t) i] = ring[(size_t) ((writePos + i) % kFftSize)];
    std::fill (fftData.begin() + kFftSize, fftData.end(), 0.0f);
    window.multiplyWithWindowingTable (fftData.data(), (size_t) kFftSize);
    fft.performFrequencyOnlyForwardTransform (fftData.data(), true);

    const float sr = (float) proc.getCurrentSampleRate();
    const float binHz = sr / (float) kFftSize;
    const float norm = 4.0f / (float) kFftSize; // Hann coherent gain compensation
    std::array<float, kPoints> raw {};
    float prevF = pointFreq[0] / 1.02f;
    for (int i = 0; i < kPoints; ++i)
    {
        const float f = pointFreq[(size_t) i];
        const int lo = juce::jlimit (1, kFftSize / 2 - 2, (int) (prevF / binHz));
        const int hi = juce::jlimit (lo, kFftSize / 2 - 2, (int) (f / binHz));
        float m = 0.0f, mx = 0.0f;
        for (int k = lo; k <= hi; ++k) mx = juce::jmax (mx, fftData[(size_t) k]);
        if (hi - lo < 2) // fewer bins than points (low end): interpolate between neighbouring bins
        {
            const float pos = f / binHz;
            const int k = juce::jlimit (1, kFftSize / 2 - 2, (int) pos);
            const float frac = juce::jlimit (0.0f, 1.0f, pos - (float) k);
            m = fftData[(size_t) k] + frac * (fftData[(size_t) k + 1] - fftData[(size_t) k]);
        }
        else
        {
            for (int k = lo; k <= hi; ++k) m += fftData[(size_t) k] * fftData[(size_t) k];
            m = std::sqrt (m / (float) (hi - lo + 1)) * 1.4f; // RMS across the bins, ~peak-equivalent
        }
        prevF = f;
        // +4.5 dB/oct tilt around 1 kHz so a balanced mix reads roughly flat.
        const float db = juce::Decibels::gainToDecibels (m * norm, -120.0f) + 4.5f * std::log2 (f / 1000.0f);
        raw[(size_t) i] = db;
        detect[(size_t) i] = juce::Decibels::gainToDecibels (juce::jmax (mx, m) * norm, -120.0f); // untilted, unsmoothed: for Smart Clean
    }
    for (int i = 0; i < kPoints; ++i) // light 5-point smoothing across frequency, then ballistics over time
    {
        float sum = 0.0f; int cnt = 0;
        for (int k = juce::jmax (0, i - 2); k <= juce::jmin (kPoints - 1, i + 2); ++k) { sum += raw[(size_t) k]; ++cnt; }
        const float db = sum / (float) cnt;
        auto& o = out[(size_t) i];
        o = db > o ? 0.5f * db + 0.5f * o : juce::jmax (db, o - 1.0f); // fast rise, slow fall
    }
    has = true;
    detectFresh = true;
}

void SpectrumView::tick()
{
    const int mode = (int) proc.apvts.getRawParameterValue (id::analyzer)->load();
    const auto drain = [this] (EEzyQProcessor::AnalyzerFifo& f, std::vector<float>& ring, int& w, int& fresh)
    {
        const int got = f.pull (pullBuf.data(), (int) pullBuf.size());
        for (int i = 0; i < got; ++i) { ring[(size_t) w] = pullBuf[(size_t) i]; w = (w + 1) % kFftSize; }
        fresh += got;
    };
    drain (proc.preFifo, preRing, preWrite, preFresh);
    drain (proc.postFifo, postRing, postWrite, postFresh);
    if (mode >= 2) computeSpectrum (postRing, postWrite, postFresh, postDb, hasPost);
    if (mode == 1 || mode == 3) computeSpectrum (preRing, preWrite, preFresh, preDb, hasPre); // last, so detect holds the input
    if (mode == 0) { hasPre = hasPost = false; }

    // Long-term average of the most recent analysed spectrum (input when shown) drives Smart Clean.
    if (detectFresh)
    {
        detectFresh = false;
        const float a = avgFrames < 30 ? 1.0f / (float) (avgFrames + 1) : 0.05f;
        for (int i = 0; i < kPoints; ++i) avgDb[(size_t) i] += a * (detect[(size_t) i] - avgDb[(size_t) i]);
        ++avgFrames;
    }

    updateCurve();
    repaint();
}

void SpectrumView::updateCurve()
{
    juce::String key;
    for (int b = 0; b < kNumBands; ++b)
        for (const char* n : { "on", "type", "freq", "gain", "q", "slope" })
            key << param (b, n) << ',';
    for (int b = 0; b < kNumBands; ++b) key << juce::roundToInt (proc.getDynOffsetDb (b) * 10.0f) << ',';
    key << proc.getCurrentSampleRate();
    if (key == curveKey) return;
    curveKey = key;

    const double sr = proc.getCurrentSampleRate();
    curveDb.fill (0.0f);
    for (int b = 0; b < kNumBands; ++b)
    {
        auto& bd = bandDb[(size_t) b];
        if (param (b, "on") < 0.5f) { bd.fill (0.0f); continue; }
        BandSettings s { (Type) (int) param (b, "type"), param (b, "freq"), param (b, "gain"), param (b, "q"), (int) param (b, "slope") };
        if (hasGain (s.type)) s.gainDb += proc.getDynOffsetDb (b);
        const auto d = design (s, sr);
        for (int i = 0; i < kPoints; ++i)
        {
            bd[(size_t) i] = (float) juce::Decibels::gainToDecibels (magnitudeAt (d, pointFreq[(size_t) i], sr), -120.0);
            curveDb[(size_t) i] += bd[(size_t) i];
        }
    }
}

void SpectrumView::paint (juce::Graphics& g)
{
    g.setColour (col::well);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 10.0f);

    // Grid
    g.setFont (juce::FontOptions (10.0f));
    for (float f : { 20.f, 50.f, 100.f, 200.f, 500.f, 1000.f, 2000.f, 5000.f, 10000.f, 20000.f })
    {
        const float x = xForFreq (f);
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        g.drawVerticalLine (juce::roundToInt (x), plot.getY(), plot.getBottom());
        g.setColour (col::dim.withAlpha (0.7f));
        g.drawText (f >= 1000.0f ? juce::String ((int) (f / 1000.0f)) + "k" : juce::String ((int) f), juce::Rectangle<float> (x - 20.0f, plot.getBottom() - 14.0f, 40.0f, 12.0f), juce::Justification::centred);
    }
    for (float db = -kDbRange + 6.0f; db < kDbRange; db += 6.0f)
    {
        const float y = yForDb (db);
        g.setColour (juce::Colours::white.withAlpha (juce::exactlyEqual (db, 0.0f) ? 0.12f : 0.05f));
        g.drawHorizontalLine (juce::roundToInt (y), plot.getX(), plot.getRight());
        g.setColour (col::dim.withAlpha (0.7f));
        g.drawText ((db > 0 ? "+" : "") + juce::String ((int) db), juce::Rectangle<float> (4.0f, y - 6.0f, 26.0f, 12.0f), juce::Justification::centredRight);
    }

    const auto spectrumPath = [this] (const std::array<float, kPoints>& data, bool closed)
    {
        juce::Path p;
        for (int i = 0; i < kPoints; ++i)
        {
            const float x = xForFreq (pointFreq[(size_t) i]), y = yForSpectrum (data[(size_t) i]);
            if (i == 0) p.startNewSubPath (x, closed ? plot.getBottom() : y);
            if (i == 0 && closed) p.lineTo (x, y); else if (i > 0) p.lineTo (x, y);
        }
        if (closed) { p.lineTo (plot.getRight(), plot.getBottom()); p.closeSubPath(); }
        return p;
    };

    g.saveState();
    g.reduceClipRegion (plot.toNearestInt());
    if (hasPost)
    {
        g.setGradientFill (juce::ColourGradient (col::accent.withAlpha (0.28f), 0.0f, plot.getY(), col::accent.withAlpha (0.02f), 0.0f, plot.getBottom(), false));
        g.fillPath (spectrumPath (postDb, true));
    }
    if (hasPre)
    {
        g.setColour (juce::Colours::white.withAlpha (0.22f));
        g.strokePath (spectrumPath (preDb, false), juce::PathStrokeType (1.0f));
    }

    // Per-band fills, selected band highlighted.
    for (int b = 0; b < kNumBands; ++b)
    {
        if (param (b, "on") < 0.5f) continue;
        juce::Path p;
        p.startNewSubPath (plot.getX(), yForDb (0.0f));
        for (int i = 0; i < kPoints; ++i)
            p.lineTo (xForFreq (pointFreq[(size_t) i]), yForDb (juce::jlimit (-kDbRange - 6.0f, kDbRange + 6.0f, bandDb[(size_t) b][(size_t) i])));
        p.lineTo (plot.getRight(), yForDb (0.0f));
        p.closeSubPath();
        g.setColour (col::band[(size_t) b].withAlpha (b == selected ? 0.22f : 0.08f));
        g.fillPath (p);
    }

    juce::Path curve;
    for (int i = 0; i < kPoints; ++i)
    {
        const float x = xForFreq (pointFreq[(size_t) i]), y = yForDb (juce::jlimit (-kDbRange - 6.0f, kDbRange + 6.0f, curveDb[(size_t) i]));
        if (i == 0) curve.startNewSubPath (x, y); else curve.lineTo (x, y);
    }
    g.setColour (juce::Colours::white.withAlpha (0.15f));
    g.strokePath (curve, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (col::text);
    g.strokePath (curve, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.restoreState();

    // Nodes
    for (int b = 0; b < kNumBands; ++b)
    {
        if (param (b, "on") < 0.5f) continue;
        const auto c = col::band[(size_t) b];
        const auto p = nodePos (b);
        const float r = b == selected ? 10.0f : 8.0f;
        if (b == selected || b == hover)
        {
            g.setColour (c.withAlpha (0.25f));
            g.fillEllipse (p.x - r - 5.0f, p.y - r - 5.0f, (r + 5.0f) * 2.0f, (r + 5.0f) * 2.0f);
        }
        if (std::abs (proc.getDynOffsetDb (b)) > 0.05f) // dynamic activity ring
        {
            g.setColour (c.withAlpha (0.8f));
            g.drawEllipse (p.x - r - 3.0f, p.y - r - 3.0f, (r + 3.0f) * 2.0f, (r + 3.0f) * 2.0f, 1.5f);
        }
        g.setColour (param (b, "solo") > 0.5f ? juce::Colours::white : c);
        g.fillEllipse (p.x - r, p.y - r, r * 2.0f, r * 2.0f);
        g.setColour (col::bgBottom);
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.drawText (juce::String (b + 1), juce::Rectangle<float> (p.x - r, p.y - r, r * 2.0f, r * 2.0f), juce::Justification::centred);

        if (b == dragging || b == hover)
        {
            const auto t = (Type) (int) param (b, "type");
            juce::String txt = hzText (param (b, "freq"));
            if (hasGain (t)) txt << "  " << (param (b, "gain") > 0 ? "+" : "") << juce::String (param (b, "gain"), 1) << " dB";
            txt << "  Q " << juce::String (param (b, "q"), 2);
            g.setFont (juce::FontOptions (11.0f));
            const float w = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), txt) + 14.0f;
            auto box = juce::Rectangle<float> (w, 20.0f).withCentre ({ p.x, p.y - 24.0f });
            box = box.withX (juce::jlimit (plot.getX(), plot.getRight() - w, box.getX())).withY (juce::jmax (plot.getY(), box.getY()));
            g.setColour (col::card.withAlpha (0.92f));
            g.fillRoundedRectangle (box, 5.0f);
            g.setColour (c);
            g.drawRoundedRectangle (box, 5.0f, 1.0f);
            g.setColour (col::text);
            g.drawText (txt, box, juce::Justification::centred);
        }
    }

    if (! hasPre && ! hasPost)
    {
        g.setColour (col::dim.withAlpha (0.5f));
        g.setFont (juce::FontOptions (11.0f));
        g.drawText ("Double-click to add a band  -  drag to move  -  scroll for Q  -  right-click for options",
                    plot.withTrimmedTop (plot.getHeight() - 36.0f), juce::Justification::centredTop);
    }
}

void SpectrumView::mouseMove (const juce::MouseEvent& e)
{
    const int h = bandAt (e.position);
    if (h != hover) { hover = h; repaint(); }
    setMouseCursor (h >= 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
}

void SpectrumView::mouseDown (const juce::MouseEvent& e)
{
    const int b = bandAt (e.position);
    if (b < 0) return;
    selected = b;
    if (onSelect) onSelect (b);
    if (e.mods.isPopupMenu()) { showBandMenu (b); return; }
    dragging = b;
    for (const char* n : { "freq", "gain" })
        if (auto* p = proc.apvts.getParameter (bandId (b + 1, n))) p->beginChangeGesture();
}

void SpectrumView::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging < 0) return;
    setParam (dragging, "freq", freqForX (e.position.x));
    if (hasGain ((Type) (int) param (dragging, "type")) && ! e.mods.isShiftDown())
        setParam (dragging, "gain", dbForY (e.position.y));
}

void SpectrumView::mouseUp (const juce::MouseEvent&)
{
    if (dragging >= 0)
        for (const char* n : { "freq", "gain" })
            if (auto* p = proc.apvts.getParameter (bandId (dragging + 1, n))) p->endChangeGesture();
    dragging = -1;
}

void SpectrumView::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (const int b = bandAt (e.position); b >= 0) { setParam (b, "on", 0.0f); return; }

    for (int b = 0; b < kNumBands; ++b)
    {
        if (param (b, "on") > 0.5f) continue;
        const float f = freqForX (e.position.x);
        const Type t = f < 40.0f ? Type::lowCut : f > 16000.0f ? Type::highCut : Type::bell;
        setParam (b, "type", (float) t);
        setParam (b, "freq", f);
        setParam (b, "gain", hasGain (t) ? dbForY (e.position.y) : 0.0f);
        setParam (b, "q", 0.71f);
        setParam (b, "on", 1.0f);
        selected = b;
        if (onSelect) onSelect (b);
        return;
    }
}

void SpectrumView::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const int b = bandAt (e.position) >= 0 ? bandAt (e.position) : selected;
    if (param (b, "on") < 0.5f) return;
    setParam (b, "q", juce::jlimit (0.1f, 18.0f, param (b, "q") * std::pow (1.25f, w.deltaY * 4.0f)));
}

void SpectrumView::showBandMenu (int b)
{
    juce::PopupMenu m, types, slopes, places;
    const int t = (int) param (b, "type"), sl = (int) param (b, "slope"), pl = (int) param (b, "place");
    for (int i = 0; i < typeNames().size(); ++i)  types.addItem (100 + i, typeNames()[i], true, i == t);
    for (int i = 0; i < slopeNames().size(); ++i) slopes.addItem (200 + i, slopeNames()[i], hasSlope ((Type) t), i == sl);
    for (int i = 0; i < placeNames().size(); ++i) places.addItem (300 + i, placeNames()[i], true, i == pl);
    m.addSectionHeader ("Band " + juce::String (b + 1));
    m.addSubMenu ("Shape", types);
    m.addSubMenu ("Slope", slopes, hasSlope ((Type) t));
    m.addSubMenu ("Stereo placement", places);
    m.addItem (2, "Solo (listen to this band)", true, param (b, "solo") > 0.5f);
    m.addSeparator();
    m.addItem (1, "Remove band");
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), [this, b] (int r)
    {
        if (r == 1) setParam (b, "on", 0.0f);
        else if (r == 2) setParam (b, "solo", param (b, "solo") > 0.5f ? 0.0f : 1.0f);
        else if (r >= 300) setParam (b, "place", (float) (r - 300));
        else if (r >= 200) setParam (b, "slope", (float) (r - 200));
        else if (r >= 100) setParam (b, "type", (float) (r - 100));
    });
}

int SpectrumView::smartClean()
{
    if (avgFrames < 20) return -1;

    // Peaks that stick out of a 1/3-octave smoothed average are likely resonances.
    std::array<float, kPoints> smooth {};
    const float pointsPerOct = (float) (kPoints - 1) / std::log2 (kMaxHz / kMinHz);
    const int halfWin = juce::jmax (2, juce::roundToInt (pointsPerOct / 6.0f));
    for (int i = 0; i < kPoints; ++i)
    {
        float sum = 0.0f; int cnt = 0;
        for (int k = juce::jmax (0, i - halfWin); k <= juce::jmin (kPoints - 1, i + halfWin); ++k) { sum += avgDb[(size_t) k]; ++cnt; }
        smooth[(size_t) i] = sum / (float) cnt;
    }

    struct Peak { int i; float prominence; };
    std::vector<Peak> peaks;
    for (int i = 2; i < kPoints - 2; ++i)
    {
        const float f = pointFreq[(size_t) i], v = avgDb[(size_t) i];
        if (f < 150.0f || f > 12000.0f || v < -100.0f) continue;
        if (v < avgDb[(size_t) i - 1] || v < avgDb[(size_t) i + 1] || v < avgDb[(size_t) i - 2] || v < avgDb[(size_t) i + 2]) continue;
        if (const float prom = v - smooth[(size_t) i]; prom > 3.0f) peaks.push_back ({ i, prom });
    }
    std::sort (peaks.begin(), peaks.end(), [] (auto& a, auto& b) { return a.prominence > b.prominence; });

    int placed = 0;
    for (const auto& pk : peaks)
    {
        if (placed == 4) break;
        // Skip peaks within half an octave of one already placed or of an active band.
        bool near = false;
        for (int b = 0; b < kNumBands; ++b)
            if (param (b, "on") > 0.5f && std::abs (std::log2 (param (b, "freq") / pointFreq[(size_t) pk.i])) < 0.5f) near = true;
        if (near) continue;

        int free = -1;
        for (int b = kNumBands - 1; b >= 0 && free < 0; --b) if (param (b, "on") < 0.5f) free = b;
        if (free < 0) break;

        // A dynamic cut: it only reduces the resonance when it actually rings out.
        const float cut = -juce::jlimit (2.0f, 9.0f, pk.prominence * 0.8f);
        setParam (free, "type", (float) Type::bell);
        setParam (free, "freq", pointFreq[(size_t) pk.i]);
        setParam (free, "q", 5.0f);
        setParam (free, "gain", cut * 0.5f);
        setParam (free, "dynRange", cut * 0.5f);
        setParam (free, "dynThr", juce::jlimit (-60.0f, 0.0f, avgDb[(size_t) pk.i] - 12.0f));
        setParam (free, "place", (float) Place::stereo);
        setParam (free, "on", 1.0f);
        selected = free;
        ++placed;
    }
    if (placed > 0 && onSelect) onSelect (selected);
    return placed;
}

// ---- Band strip -------------------------------------------------------------
BandStrip::BandStrip (APVTS& s) : Card ("BAND", col::band[0]), state (s)
{
    for (int b = 0; b < kNumBands; ++b)
    {
        auto* p = pills.add (new juce::TextButton (juce::String (b + 1)));
        p->setClickingTogglesState (false);
        p->onClick = [this, b] { select (b); if (onSelect) onSelect (b); };
        addAndMakeVisible (p);
    }
    select (0);
}

void BandStrip::refreshPills()
{
    for (int b = 0; b < kNumBands; ++b)
    {
        const bool on = state.getRawParameterValue (bandId (b + 1, "on"))->load() > 0.5f;
        auto* p = pills[b];
        p->setToggleState (b == band, juce::dontSendNotification);
        p->setColour (juce::TextButton::buttonColourId, col::well);
        p->setColour (juce::TextButton::buttonOnColourId, col::band[(size_t) b]);
        p->setColour (juce::TextButton::textColourOffId, on ? col::band[(size_t) b] : col::dim);
    }
}

void BandStrip::select (int b)
{
    band = b;
    title = "BAND " + juce::String (b + 1);
    accent = col::band[(size_t) b];
    controls.clear();
    const int n = b + 1;
    const auto c = accent;
    for (auto* comp : std::initializer_list<juce::Component*> {
             new Toggle (state, bandId (n, "on"), "On", c),        new Choice (state, bandId (n, "type"), "Shape"),
             new Knob (state, bandId (n, "freq"), "Freq", c),      new Knob (state, bandId (n, "gain"), "Gain", c),
             new Knob (state, bandId (n, "q"), "Q", c),            new Choice (state, bandId (n, "slope"), "Slope"),
             new Choice (state, bandId (n, "place"), "Stereo"),    new Knob (state, bandId (n, "dynThr"), "Dyn Thresh", c),
             new Knob (state, bandId (n, "dynRange"), "Dyn Range", c), new Toggle (state, bandId (n, "solo"), "Solo", c) })
    {
        controls.add (comp);
        addAndMakeVisible (comp);
    }
    for (int i = 5; i < controls.size(); ++i) controls[i]->setVisible (! easy);
    refreshPills();
    resized();
    repaint();
}

void BandStrip::setEasy (bool e)
{
    easy = e;
    for (int i = 5; i < controls.size(); ++i) controls[i]->setVisible (! easy);
    resized();
}

void BandStrip::resized()
{
    auto pillRow = getLocalBounds().reduced (12, 6).removeFromTop (22);
    pillRow.removeFromLeft (90);
    for (auto* p : pills) p->setBounds (pillRow.removeFromLeft (30).reduced (2, 0));
    auto r = content().withTrimmedTop (6);
    if (controls.isEmpty()) return;
    const auto weight = [] (juce::Component* c) { return dynamic_cast<Knob*> (c) != nullptr ? 1.0f : dynamic_cast<Choice*> (c) != nullptr ? 1.6f : 0.9f; };
    float total = 0.0f;
    for (auto* c : controls) if (c->isVisible()) total += weight (c);
    const float unit = (float) r.getWidth() / total;
    for (auto* c : controls) if (c->isVisible()) c->setBounds (r.removeFromLeft (juce::roundToInt (unit * weight (c))).reduced (3, 0));
}
} // namespace ui

// ---- Editor -----------------------------------------------------------------
EEzyQEditor::EEzyQEditor (EEzyQProcessor& p)
    : AudioProcessorEditor (p), proc (p),
      analyzerChoice (p.apvts, id::analyzer, "Analyzer"), spectrum (p), strip (p.apvts),
      autoGainToggle (p.apvts, id::autoGain, "Auto Gain", col::accent), outKnob (p.apvts, id::outGain, "Output", col::text),
      widthKnob (p.apvts, id::width, "Width", col::band[2])
{
    addAndMakeVisible (content);

    for (size_t i = 0; i < presets().size(); ++i) presetBox.addItem (presets()[i].name, (int) i + 1);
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
    cleanButton.setTooltip ("Finds resonances in the playing audio and places dynamic cuts on free bands");
    cleanButton.onClick = [this]
    {
        const int n = spectrum.smartClean();
        status.setText (n < 0 ? "Play some audio first" : n == 0 ? "No resonances found" : "Placed " + juce::String (n) + " resonance cut" + (n > 1 ? "s" : ""),
                        juce::dontSendNotification);
        statusTicks = 90;
    };
    status.setJustificationType (juce::Justification::centredRight);
    status.setInterceptsMouseClicks (false, false);
    status.setFont (juce::FontOptions (11.0f));
    status.setColour (juce::Label::textColourId, col::accent);
    autoGainLabel.setJustificationType (juce::Justification::centred);
    autoGainLabel.setFont (juce::FontOptions (11.0f));
    autoGainLabel.setColour (juce::Label::textColourId, col::dim);

    spectrum.onSelect = [this] (int b) { strip.select (b); };
    strip.onSelect = [this] (int b) { spectrum.selected = b; spectrum.repaint(); };

    for (auto* c : std::initializer_list<juce::Component*> { &presetBox, &prevButton, &nextButton, &cleanButton, &analyzerChoice, &spectrum, &status, &strip, &outCard, &easyButton, &expertButton })
        content.addAndMakeVisible (c);
    for (auto* c : std::initializer_list<juce::Component*> { &autoGainToggle, &outKnob, &widthKnob, &bars, &autoGainLabel })
        outCard.addAndMakeVisible (c);

    for (auto* b : { &easyButton, &expertButton }) { b->setColour (juce::TextButton::buttonOnColourId, col::accent); b->setClickingTogglesState (false); }
    easyButton.onClick = [this] { setEasy (true); };
    expertButton.onClick = [this] { setEasy (false); };

    setLookAndFeel (&lnf);
    setResizable (true, true);
    setResizeLimits (kBaseW * 6 / 10, kBaseH * 6 / 10, kBaseW * 2, kBaseH * 2);
    getConstrainer()->setFixedAspectRatio ((double) kBaseW / kBaseH);
    setSize (kBaseW, kBaseH);
    setEasy (proc.easyMode.load());
    proc.editorOpen = true;
    startTimerHz (30);
}

EEzyQEditor::~EEzyQEditor()
{
    proc.editorOpen = false;
    stopTimer();
    setLookAndFeel (nullptr);
}

    void IoBars::paint (juce::Graphics& g)
    {
        auto r = getLocalBounds().toFloat();
        auto txt = r.removeFromBottom (14.0f);
        const float w = r.getWidth() / 4.0f;
        for (int i = 0; i < 4; ++i)
        {
            auto a = juce::Rectangle<float> (r.getX() + w * (float) i + (i >= 2 ? 6.0f : 0.0f), r.getY(), w - 4.0f, r.getHeight());
            g.setColour (col::well); g.fillRoundedRectangle (a, 2.0f);
            const float db = juce::Decibels::gainToDecibels (lvl[(size_t) i], -48.0f);
            g.setColour (lvl[(size_t) i] > 0.97f ? col::band[4] : (i < 2 ? col::dim : col::accent));
            g.fillRoundedRectangle (a.withTop (a.getBottom() - a.getHeight() * (db + 48.0f) / 48.0f), 2.0f);
        }
        g.setFont (juce::FontOptions (10.0f)); g.setColour (col::text);
        const auto s = [] (float v) { return v < 0.001f ? juce::String ("-inf") : juce::String (juce::Decibels::gainToDecibels (v), 1); };
        g.drawText ("IN " + s (hold[0]) + "   OUT " + s (hold[1]), txt, juce::Justification::centred);
    }

void EEzyQEditor::setEasy (bool e)
{
    proc.easyMode = e;
    easyButton.setToggleState (e, juce::dontSendNotification);
    expertButton.setToggleState (! e, juce::dontSendNotification);
    analyzerChoice.setVisible (! e);
    strip.setEasy (e);
}

void EEzyQEditor::stepPreset (int delta)
{
    const int n = proc.getNumPrograms();
    presetBox.setSelectedId ((proc.getCurrentProgram() + delta + n) % n + 1, juce::sendNotificationSync);
}

void EEzyQEditor::timerCallback()
{
    spectrum.tick();
    strip.refreshPills();
    if (presetBox.getSelectedId() != proc.getCurrentProgram() + 1)
        presetBox.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification);
    if (statusTicks > 0 && --statusTicks == 0) status.setText ({}, juce::dontSendNotification);

    meter = juce::jmax (proc.getAndResetPeak(), meter * 0.85f);
    bars.update (proc);
    const bool autoOn = proc.apvts.getRawParameterValue (id::autoGain)->load() > 0.5f;
    autoGainLabel.setText (autoOn ? "Auto " + juce::String (proc.getAutoGainDb(), 1) + " dB" : "Peak " + juce::String (juce::Decibels::gainToDecibels (meter, -60.0f), 1) + " dB",
                           juce::dontSendNotification);
}

void EEzyQEditor::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (col::bgTop, 0.0f, 0.0f, col::bgBottom, 0.0f, (float) getHeight(), false));
    g.fillAll();
    g.addTransform (juce::AffineTransform::scale ((float) getWidth() / (float) kBaseW));
    g.setFont (juce::FontOptions (26.0f, juce::Font::bold));
    g.setColour (col::text);
    g.drawText ("EEzy", 18, 12, 70, 32, juce::Justification::centredLeft);
    g.setGradientFill (juce::ColourGradient (col::band[0], 84.0f, 0.0f, col::band[2], 104.0f, 0.0f, false));
    g.drawText ("Q", 82, 12, 30, 32, juce::Justification::centredLeft);
    g.setColour (col::dim);
    g.setFont (juce::FontOptions (11.0f));
    g.drawText ("by lelanga", 108, 22, 90, 20, juce::Justification::centredLeft);
}

void EEzyQEditor::resized()
{
    content.setBounds (0, 0, kBaseW, kBaseH);
    content.setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) kBaseW));

    auto r = juce::Rectangle<int> (0, 0, kBaseW, kBaseH).reduced (12, 10);
    auto header = r.removeFromTop (40);
    auto presetArea = header.withSizeKeepingCentre (320, 30);
    prevButton.setBounds (presetArea.removeFromLeft (30));
    nextButton.setBounds (presetArea.removeFromRight (30));
    presetBox.setBounds (presetArea.reduced (6, 0));
    expertButton.setBounds (header.removeFromRight (64).withSizeKeepingCentre (64, 30));
    easyButton.setBounds (header.removeFromRight (56).withSizeKeepingCentre (56, 30));
    header.removeFromRight (8);
    cleanButton.setBounds (header.removeFromRight (110).withSizeKeepingCentre (110, 30));
    header.removeFromRight (8);
    analyzerChoice.setBounds (header.removeFromRight (110).withTrimmedTop (-4));
    r.removeFromTop (8);

    auto bottom = r.removeFromBottom (150);
    r.removeFromBottom (8);
    spectrum.setBounds (r);
    status.setBounds (r.getRight() - 280, r.getY() + 6, 266, 18); // overlay, top-right of the display

    outCard.setBounds (bottom.removeFromRight (300));
    bottom.removeFromRight (8);
    strip.setBounds (bottom);
    auto oc = outCard.content();
    autoGainLabel.setBounds (oc.removeFromBottom (16));
    bars.setBounds (oc.removeFromLeft (80).reduced (0, 2));
    autoGainToggle.setBounds (oc.removeFromRight (70));
    widthKnob.setBounds (oc.removeFromLeft (oc.getWidth() / 2));
    outKnob.setBounds (oc);
}
