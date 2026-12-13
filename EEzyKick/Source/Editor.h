#pragma once
#include "Plugin.h"

namespace kui
{
// Preview of the current kick (synth + sample layers) rendered with the same DSP core, only when a control changed.
class WaveDisplay : public juce::Component
{
public:
    explicit WaveDisplay (KickProcessor& p) : proc (p) {}
    void tick()
    {
        double h = 0;
        int i = 1;
        for (const auto& d : kp::defs()) h += (double) proc.apvts.getRawParameterValue (d.id)->load() * (i++ * 1.37);
        const auto al = proc.alignment();
        h += al.first * 3.1 + al.second * 7.7 + (double) ((uintptr_t) proc.currentSample() & 0xFFFFFF) * 1.0e-6;
        if (std::abs (h - hash) < 1.0e-12) return;
        hash = h;
        auto cp = kp::read (proc.apvts);
        cp.subPol = al.first; cp.subDelayMs = juce::jmax (0.0f, al.second); cp.smpDelayMs = juce::jmax (0.0f, -al.second);
        const float seconds = juce::jlimit (0.25f, 1.6f, cp.decay * 0.0016f + 0.1f);
        span = seconds;
        kick::Core::renderPreview (cp, proc.currentSample(), peaks.data(), kPoints, seconds);
        repaint();
    }
    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        g.setColour (col::well); g.fillRoundedRectangle (b, 10.0f);
        g.setColour (col::cardEdge); g.drawRoundedRectangle (b.reduced (0.5f), 10.0f, 1.0f);
        auto r = b.reduced (12.0f, 10.0f);
        auto top = r.removeFromTop (16.0f);
        const float mid = r.getCentreY(), hh = r.getHeight() * 0.5f;
        g.setColour (col::track.withAlpha (0.6f));
        g.drawHorizontalLine ((int) mid, r.getX(), r.getRight());
        for (int ms = 100; (float) ms < span * 1000.0f; ms += 100)
        {
            const float x = r.getX() + r.getWidth() * (float) ms / (span * 1000.0f);
            g.setColour (col::track.withAlpha (ms % 500 == 0 ? 0.7f : 0.3f));
            g.drawVerticalLine ((int) x, r.getY(), r.getBottom());
        }
        juce::Path pth;
        pth.startNewSubPath (r.getX(), mid);
        for (int i = 0; i < kPoints; ++i) pth.lineTo (r.getX() + r.getWidth() * (float) i / (kPoints - 1), mid - hh * juce::jmin (1.0f, peaks[(size_t) i]));
        for (int i = kPoints - 1; i >= 0; --i) pth.lineTo (r.getX() + r.getWidth() * (float) i / (kPoints - 1), mid + hh * juce::jmin (1.0f, peaks[(size_t) i]));
        pth.closeSubPath();
        g.setGradientFill (juce::ColourGradient (col::accent, 0.0f, r.getY(), col::band[1].withAlpha (0.55f), 0.0f, mid, false));
        g.fillPath (pth);
        g.setColour (col::accent.withAlpha (0.9f));
        g.strokePath (pth, juce::PathStrokeType (1.0f));
        g.setFont (juce::FontOptions (11.0f));
        g.setColour (col::dim);
        const auto* s = proc.currentSample();
        const auto al = proc.alignment();
        g.drawText ("KICK PREVIEW   " + juce::String (juce::roundToInt (span * 1000.0f)) + " ms", top, juce::Justification::centredLeft);
        g.setColour (col::accent);
        g.drawText ((s != nullptr ? "Sample: " + s->name + (s->f0 > 0 ? "  (" + juce::String (s->f0, 0) + " Hz " + kp::noteName (s->f0) + ")" : juce::String()) : juce::String ("Synth only"))
                        + "     Phase " + (al.first < 0 ? "inverted" : "aligned") + " " + juce::String (al.second, 2) + " ms",
                    top, juce::Justification::centredRight);
        if (s == nullptr || s->l.empty())
        {
            g.setColour (col::dim.withAlpha (0.8f));
            g.drawText ("Drop a kick .wav here to layer, tune and enhance it", r.reduced (0, 6), juce::Justification::bottomRight);
        }
    }
private:
    static constexpr int kPoints = 520;
    KickProcessor& proc;
    std::array<float, kPoints> peaks {};
    double hash = -1.0;
    float span = 0.5f;
};
} // namespace kui

class KickEditor : public juce::AudioProcessorEditor, private juce::Timer, public juce::FileDragAndDropTarget
{
public:
    explicit KickEditor (KickProcessor& p)
        : AudioProcessorEditor (p), proc (p), display (p),
          eSound ("SOUND", col::band[4]), eSample ("SAMPLE & SHAPE", col::band[1]), eOut ("OUTPUT", col::accent),
          xPitch ("PITCH & LENGTH", col::band[4]), xLayers ("LAYERS", col::band[5]), xSample ("SAMPLE", col::band[1]),
          xTone ("TONE & PUNCH", col::band[3]), xEq ("EQ", col::band[2]), xSmart ("SMART", col::band[7]),
          xOut ("OUTPUT", col::accent), xAudio ("AUDIO IN (ENHANCER)", col::band[6])
    {
        auto& s = p.apvts;
        using namespace ui;
        const auto red = col::band[4], amber = col::band[5], pink = col::band[3], violet = col::band[2], blue = col::band[1], teal = col::accent, green = col::band[7];

        eSound.add<Knob> (s, "sEnd", "Pitch", red); eSound.add<Knob> (s, "drop", "Drop", red); eSound.add<Knob> (s, "decay", "Decay", amber);
        eSound.add<Knob> (s, "subLvl", "Sub", red); eSound.add<Knob> (s, "clickLvl", "Click", amber); eSound.add<Knob> (s, "bodyLvl", "Body", pink);
        eSample.add<Choice> (s, "smpSel", "Sample"); eSample.add<Knob> (s, "smpLvl", "Sample Level", blue);
        eSample.add<Knob> (s, "drive", "Drive", pink); eSample.add<Knob> (s, "clip", "Clip", amber); eSample.add<Knob> (s, "tAtk", "Punch", violet);
        eOut.add<Knob> (s, "width", "Width", violet); eOut.add<Toggle> (s, "autoGain", "Auto Gain", teal); eOut.add<Knob> (s, "outDb", "Output", teal);

        xPitch.add<Knob> (s, "sEnd", "Sub Pitch", red); xPitch.add<Knob> (s, "sStart", "Punch Pitch", red); xPitch.add<Knob> (s, "drop", "Drop", red);
        xPitch.add<Knob> (s, "decay", "Decay", amber); xPitch.add<Knob> (s, "curve", "Curve", amber);
        xLayers.add<Knob> (s, "subLvl", "Sub", red); xLayers.add<Knob> (s, "subHarm", "Warmth", red); xLayers.add<Knob> (s, "clickLvl", "Click", amber);
        xLayers.add<Knob> (s, "clickHz", "Click Tone", amber); xLayers.add<Knob> (s, "clickDec", "Click Decay", amber);
        xLayers.add<Knob> (s, "bodyLvl", "Body", pink); xLayers.add<Knob> (s, "bodyNoise", "Noise", pink);
        xSample.add<Choice> (s, "smpSel", "Sample"); xSample.add<Knob> (s, "smpLvl", "Level", blue); xSample.add<Knob> (s, "smpTune", "Tune", blue);
        xSample.add<Knob> (s, "smpStart", "Start", blue); xSample.add<Knob> (s, "smpSplit", "Sub Swap", blue);
        xSample.add<Toggle> (s, "smpFollow", "Auto-Tune", teal); xSample.add<Toggle> (s, "align", "Phase Align", teal);
        xTone.add<Choice> (s, "satType", "Saturation"); xTone.add<Knob> (s, "drive", "Drive", pink); xTone.add<Knob> (s, "clip", "Clip", amber);
        xTone.add<Knob> (s, "tAtk", "Attack", violet); xTone.add<Knob> (s, "tSus", "Sustain", violet);
        xEq.add<Knob> (s, "hpf", "Low Cut", violet); xEq.add<Knob> (s, "subDb", "Sub", red); xEq.add<Knob> (s, "mudHz", "Mud Freq", amber);
        xEq.add<Knob> (s, "mudDb", "Mud", amber); xEq.add<Knob> (s, "airDb", "Air", blue);
        xSmart.add<Choice> (s, "keyMode", "Key Mode"); xSmart.add<Choice> (s, "keyRoot", "Root"); xSmart.add<Choice> (s, "keyScale", "Scale");
        xSmart.add<Choice> (s, "fit", "Tempo Fit"); xSmart.add<Knob> (s, "velSens", "Velocity", green); xSmart.add<Knob> (s, "human", "Humanize", green);
        xOut.add<Knob> (s, "width", "Width", violet); xOut.add<Toggle> (s, "monoBass", "Mono Bass", teal);
        xOut.add<Toggle> (s, "autoGain", "Auto Gain", teal); xOut.add<Knob> (s, "outDb", "Output", teal);
        xAudio.add<Choice> (s, "trig", "Trigger"); xAudio.add<Knob> (s, "audThr", "Threshold", green); xAudio.add<Knob> (s, "audIn", "Input", green);

        addAndMakeVisible (content);
        juce::String lastCat;
        for (int i = 0; i < p.getNumPrograms(); ++i)
        {
            if (lastCat != kickpresets::kList[i].genre) { presetBox.addSectionHeading (kickpresets::kList[i].genre); lastCat = kickpresets::kList[i].genre; }
            presetBox.addItem (kickpresets::kList[i].name, i + 1);
        }
        presetBox.setSelectedId (p.getCurrentProgram() + 1, juce::dontSendNotification);
        presetBox.onChange = [this]
        {
            const int idx = presetBox.getSelectedId() - 1;
            if (idx >= 0 && idx != proc.getCurrentProgram())
            {
                proc.setCurrentProgram (idx);
                proc.updateHostDisplay (juce::AudioProcessor::ChangeDetails().withProgramChanged (true));
            }
        };
        prevButton.onClick = [this] { step (-1); };
        nextButton.onClick = [this] { step (1); };
        for (auto* b : { &easyButton, &expertButton }) { b->setColour (juce::TextButton::buttonOnColourId, col::accent); b->setClickingTogglesState (false); }
        easyButton.setTooltip ("Essential controls");
        expertButton.setTooltip ("Every control: pitch envelope, layers, sample, EQ, smart features, audio-in enhancer");
        easyButton.onClick = [this] { setEasy (true); };
        expertButton.onClick = [this] { setEasy (false); };

        playButton.setTooltip ("Audition the kick (also plays from MIDI notes)");
        playButton.onClick = [this] { ++proc.audition; };
        loadButton.setTooltip ("Load your own kick (.wav/.aif/.flac). You can also drop a file on the window");
        loadButton.onClick = [this]
        {
            chooser = std::make_unique<juce::FileChooser> ("Load a kick sample", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.mp3");
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                  [this] (const juce::FileChooser& fc) { if (fc.getResult().existsAsFile()) loadFile (fc.getResult()); });
        };
        tuneButton.setTooltip ("Snap Sub Pitch to the nearest note of the chosen key and scale");
        tuneButton.onClick = [this]
        {
            auto& st = proc.apvts;
            const float hz = st.getRawParameterValue ("sEnd")->load();
            const double sn = kick::snapToKey (hz, (int) st.getRawParameterValue ("keyRoot")->load(), (int) st.getRawParameterValue ("keyScale")->load());
            if (auto* q = st.getParameter ("sEnd")) q->setValueNotifyingHost (q->convertTo0to1 ((float) sn));
            showStatus ("Sub tuned to " + kp::noteName ((float) sn) + " (" + juce::String (sn, 1) + " Hz)");
        };
        alignButton.setTooltip ("Re-measure polarity/timing so the synth sub and the sample add instead of cancel");
        alignButton.onClick = [this] { proc.forceAlign(); showStatus ("Phase aligned"); };
        status.setJustificationType (juce::Justification::centredRight);
        status.setInterceptsMouseClicks (false, false);
        status.setFont (juce::FontOptions (11.5f));
        status.setColour (juce::Label::textColourId, col::band[5]);
        meters.showGr = false;

        for (auto* c : std::initializer_list<juce::Component*> { &presetBox, &prevButton, &nextButton, &easyButton, &expertButton, &playButton, &loadButton, &tuneButton,
                                                                  &alignButton, &status, &display, &meters, &eSound, &eSample, &eOut, &xPitch, &xLayers, &xSample, &xTone, &xEq,
                                                                  &xSmart, &xOut, &xAudio })
            content.addAndMakeVisible (c);

        setLookAndFeel (&lnf);
        setResizable (true, true);
        setResizeLimits (kW * 6 / 10, kH * 6 / 10, kW * 2, kH * 2);
        getConstrainer()->setFixedAspectRatio ((double) kW / kH);
        setSize (kW, kH);
        setEasy (proc.easyMode.load());
        ++proc.editorsOpen;
        startTimerHz (30);
    }
    ~KickEditor() override { --proc.editorsOpen; stopTimer(); setLookAndFeel (nullptr); }

    bool isInterestedInFileDrag (const juce::StringArray& f) override
    {
        for (auto& n : f) if (juce::File (n).hasFileExtension ("wav;aif;aiff;flac;mp3")) return true;
        return false;
    }
    void filesDropped (const juce::StringArray& f, int, int) override { for (auto& n : f) if (juce::File (n).existsAsFile()) { loadFile (juce::File (n)); break; } }

    void paint (juce::Graphics& g) override
    {
        g.setGradientFill (juce::ColourGradient (col::bgTop, 0.0f, 0.0f, col::bgBottom, 0.0f, (float) getHeight(), false));
        g.fillAll();
        g.addTransform (juce::AffineTransform::scale ((float) getWidth() / (float) kW));
        g.setFont (juce::FontOptions (26.0f, juce::Font::bold));
        g.setColour (col::text);
        g.drawText ("EEzy", 18, 12, 70, 32, juce::Justification::centredLeft);
        g.setGradientFill (juce::ColourGradient (col::band[4], 84.0f, 0.0f, col::band[5], 140.0f, 0.0f, false));
        g.drawText ("KICK", 82, 12, 70, 32, juce::Justification::centredLeft);
        g.setColour (col::dim);
        g.setFont (juce::FontOptions (11.0f));
        g.drawText ("by lelanga", 148, 22, 90, 20, juce::Justification::centredLeft);
    }

    void resized() override
    {
        content.setBounds (0, 0, kW, kH);
        content.setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) kW));
        auto r = juce::Rectangle<int> (0, 0, kW, kH).reduced (12, 10);
        auto header = r.removeFromTop (40);
        auto pa = header.withSizeKeepingCentre (340, 30);
        prevButton.setBounds (pa.removeFromLeft (30)); nextButton.setBounds (pa.removeFromRight (30)); presetBox.setBounds (pa.reduced (6, 0));
        expertButton.setBounds (header.removeFromRight (64).withSizeKeepingCentre (64, 30));
        easyButton.setBounds (header.removeFromRight (56).withSizeKeepingCentre (56, 30));
        r.removeFromTop (6);
        auto tools = r.removeFromTop (28);
        for (auto* b : { &playButton, &loadButton, &tuneButton, &alignButton })
        {
            b->setBounds (tools.removeFromLeft (b == &loadButton ? 120 : b == &playButton ? 70 : 110).reduced (0, 0));
            tools.removeFromLeft (6);
        }
        status.setBounds (tools.reduced (4, 0));
        r.removeFromTop (8);

        const bool easy = proc.easyMode.load();
        auto bottom = r.removeFromBottom (easy ? 300 : 536);
        r.removeFromBottom (8);
        meters.setBounds (r.removeFromRight (150));
        r.removeFromRight (8);
        display.setBounds (r);

        const auto weight = [] (ui::Card* c) { float w = 0; for (auto* i : c->items) w += dynamic_cast<ui::Choice*> (i) != nullptr ? 1.6f : 1.0f; return w; };
        const auto row = [&weight] (juce::Rectangle<int> a, std::initializer_list<ui::Card*> cs)
        {
            float t = 0; for (auto* c : cs) t += weight (c);
            const float u = (float) (a.getWidth() - 8 * ((int) cs.size() - 1)) / juce::jmax (1.0f, t);
            for (auto* c : cs) { c->setBounds (c == *std::prev (cs.end()) ? a : a.removeFromLeft (juce::roundToInt (u * weight (c)))); a.removeFromLeft (8); }
        };
        if (easy)
        {
            row (bottom.removeFromTop (146), { &eSound });
            bottom.removeFromTop (8);
            row (bottom, { &eSample, &eOut });
        }
        else
        {
            const int h = (bottom.getHeight() - 24) / 4;
            row (bottom.removeFromTop (h), { &xPitch, &xLayers }); bottom.removeFromTop (8);
            row (bottom.removeFromTop (h), { &xSample, &xTone }); bottom.removeFromTop (8);
            row (bottom.removeFromTop (h), { &xEq, &xSmart }); bottom.removeFromTop (8);
            row (bottom, { &xOut, &xAudio });
        }
    }

private:
    static constexpr int kW = 1100, kH = 820;
    void timerCallback() override
    {
        display.tick();
        const float hz = proc.apvts.getRawParameterValue ("sEnd")->load();
        meters.update (proc.meters, "Sub " + juce::String (hz, 1) + " Hz  " + kp::noteName (hz));
        if (presetBox.getSelectedId() != proc.getCurrentProgram() + 1) presetBox.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification);
        if (statusTicks > 0 && --statusTicks == 0) status.setText ({}, juce::dontSendNotification);
    }
    void step (int d) { const int n = proc.getNumPrograms(); presetBox.setSelectedId ((proc.getCurrentProgram() + d + n) % n + 1, juce::sendNotificationSync); }
    void setEasy (bool easy)
    {
        proc.easyMode = easy;
        easyButton.setToggleState (easy, juce::dontSendNotification);
        expertButton.setToggleState (! easy, juce::dontSendNotification);
        for (auto* c : { &eSound, &eSample, &eOut }) c->setVisible (easy);
        for (auto* c : { &xPitch, &xLayers, &xSample, &xTone, &xEq, &xSmart, &xOut, &xAudio }) c->setVisible (! easy);
        resized();
    }
    void showStatus (const juce::String& t, int ticks = 90) { status.setText (t, juce::dontSendNotification); statusTicks = ticks; }
    void loadFile (const juce::File& f)
    {
        if (! proc.loadUserFile (f)) { showStatus ("Could not read " + f.getFileName()); return; }
        if (auto* q = proc.apvts.getParameter ("smpSel")) q->setValueNotifyingHost (q->convertTo0to1 (1.0f));
        if (proc.apvts.getRawParameterValue ("smpLvl")->load() < 0.05f)
            if (auto* q = proc.apvts.getParameter ("smpLvl")) q->setValueNotifyingHost (q->convertTo0to1 (0.7f));
        const auto* s = proc.currentSample();
        showStatus ("Loaded " + f.getFileName() + (s != nullptr && s->f0 > 0 ? "  (" + kp::noteName (s->f0) + ")" : ""), 150);
    }

    KickProcessor& proc;
    ui::LookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 700 };
    juce::Component content;
    juce::ComboBox presetBox;
    juce::TextButton prevButton { "<" }, nextButton { ">" }, easyButton { "Easy" }, expertButton { "Expert" },
        playButton { "Play" }, loadButton { "Load Kick..." }, tuneButton { "Tune to Key" }, alignButton { "Align Phase" };
    juce::Label status;
    kui::WaveDisplay display;
    ui::IOMeters meters;
    ui::Card eSound, eSample, eOut, xPitch, xLayers, xSample, xTone, xEq, xSmart, xOut, xAudio;
    std::unique_ptr<juce::FileChooser> chooser;
    int statusTicks = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KickEditor)
};
