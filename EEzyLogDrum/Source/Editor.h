#pragma once
#include "Plugin.h"

namespace lui
{
// Preview of the current sound (amplitude + pitch curve), rendered with the same DSP core only when a control changed.
class Display : public juce::Component
{
public:
    explicit Display (LogDrumProcessor& p) : proc (p) {}
    void tick()
    {
        double h = 0; int i = 1;
        for (const auto& d : lp::defs()) h += (double) proc.apvts.getRawParameterValue (d.id)->load() * (i++ * 1.37);
        h += (double) ((uintptr_t) proc.currentSample() & 0xFFFFFF) * 1.0e-6;
        livePitch = proc.lastPitch.load();
        if (std::abs (h - hash) < 1.0e-12) { repaint(); return; }
        hash = h;
        const auto cp = lp::read (proc.apvts);
        span = juce::jlimit (0.3f, 1.6f, (cp.aD + cp.aA) * 0.0012f + 0.15f);
        ld::Core::renderPreview (cp, proc.currentSample(), peaks.data(), pitch.data(), kPoints, span);
        repaint();
    }
    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        g.setColour (col::well); g.fillRoundedRectangle (b, 10.0f);
        g.setColour (col::cardEdge); g.drawRoundedRectangle (b.reduced (0.5f), 10.0f, 1.0f);
        auto r = b.reduced (12.0f, 10.0f);
        auto top = r.removeFromTop (16.0f);
        auto bottom = r.removeFromBottom (16.0f);
        const float mid = r.getCentreY(), hh = r.getHeight() * 0.48f;
        g.setColour (col::track.withAlpha (0.6f));
        g.drawHorizontalLine ((int) mid, r.getX(), r.getRight());
        for (int ms = 100; (float) ms < span * 1000.0f; ms += 100)
        {
            const float x = r.getX() + r.getWidth() * (float) ms / (span * 1000.0f);
            g.setColour (col::track.withAlpha (ms % 500 == 0 ? 0.7f : 0.3f));
            g.drawVerticalLine ((int) x, r.getY(), r.getBottom());
        }
        juce::Path amp;
        amp.startNewSubPath (r.getX(), mid);
        for (int i = 0; i < kPoints; ++i) amp.lineTo (r.getX() + r.getWidth() * (float) i / (kPoints - 1), mid - hh * juce::jmin (1.0f, peaks[(size_t) i]));
        for (int i = kPoints - 1; i >= 0; --i) amp.lineTo (r.getX() + r.getWidth() * (float) i / (kPoints - 1), mid + hh * juce::jmin (1.0f, peaks[(size_t) i]));
        amp.closeSubPath();
        g.setGradientFill (juce::ColourGradient (col::band[5], 0.0f, r.getY(), col::band[4].withAlpha (0.5f), 0.0f, mid, false));
        g.fillPath (amp);
        // pitch curve (semitones relative to the played note, +-range)
        float lo = 1e9f, hi = -1e9f;
        for (float v : pitch) { lo = juce::jmin (lo, v); hi = juce::jmax (hi, v); }
        const float rng = juce::jmax (6.0f, hi - lo + 2.0f), base = lo - 1.0f;
        juce::Path pc;
        for (int i = 0; i < kPoints; ++i)
        {
            const float x = r.getX() + r.getWidth() * (float) i / (kPoints - 1), y = r.getBottom() - r.getHeight() * (pitch[(size_t) i] - base) / rng;
            if (i == 0) pc.startNewSubPath (x, y); else pc.lineTo (x, y);
        }
        g.setColour (col::accent);
        g.strokePath (pc, juce::PathStrokeType (1.8f));
        g.setFont (juce::FontOptions (11.0f));
        g.setColour (col::dim);
        g.drawText ("LOG DRUM PREVIEW   " + juce::String (juce::roundToInt (span * 1000.0f)) + " ms", top, juce::Justification::centredLeft);
        g.setColour (col::accent);
        g.drawText ("pitch curve (" + juce::String (hi - lo, 1) + " st)", top, juce::Justification::centred);
        g.setColour (col::band[5]);
        g.drawText ("Sound: " + proc.patchName(), top, juce::Justification::centredRight);
        const auto* s = proc.currentSample();
        g.setColour (col::dim);
        g.drawText (s != nullptr ? "Sample layer: " + s->name + (s->rootHz > 0 ? "  (root " + lp::noteName (69 + 12 * std::log2 (s->rootHz / 440.0)) + ")" : juce::String())
                                 : juce::String ("Drop a log drum .wav or a Vital / Ableton / Serum / Surge preset here to import it"),
                    bottom, juce::Justification::centredLeft);
        g.setColour (col::text);
        g.drawText ("Playing " + lp::noteName (livePitch) + "  " + juce::String (ld::noteHz (livePitch), 1) + " Hz", bottom, juce::Justification::centredRight);
    }
private:
    static constexpr int kPoints = 480;
    LogDrumProcessor& proc;
    std::array<float, kPoints> peaks {}, pitch {};
    double hash = -1.0;
    float span = 0.6f, livePitch = 45.0f;
};
} // namespace lui

class LogDrumEditor : public juce::AudioProcessorEditor, private juce::Timer, public juce::FileDragAndDropTarget
{
public:
    explicit LogDrumEditor (LogDrumProcessor& p)
        : AudioProcessorEditor (p), proc (p), display (p), keys (p.keyboard, juce::MidiKeyboardComponent::horizontalKeyboard),
          eSound ("SOUND", col::band[5]), eChar ("CHARACTER", col::band[3]), eGroove ("GROOVE & KEY", col::band[7]), eOut ("OUTPUT", col::accent),
          xOsc ("BODY", col::band[5]), xPitch ("PITCH", col::band[4]), xAmp ("AMP", col::band[1]), xGlide ("GLIDE & VOICE", col::band[4]),
          xKnock ("KNOCK & SAMPLE", col::band[3]), xFilt ("TONE & TALK", col::band[2]), xDrive ("DRIVE & EQ", col::band[3]),
          xSmart ("SMART", col::band[7]), xPat ("PATTERN", col::band[6]), xEcho ("ECHO & SPACE", col::band[1]), xOut ("OUTPUT", col::accent)
    {
        auto& s = p.apvts;
        using namespace ui;
        const auto red = col::band[4], amber = col::band[5], pink = col::band[3], violet = col::band[2], blue = col::band[1], teal = col::accent, green = col::band[7], lime = col::band[6];

        eSound.add<Knob> (s, "pDrop", "Drop", red); eSound.add<Knob> (s, "aD", "Decay", amber); eSound.add<Knob> (s, "glide", "Glide", red);
        eSound.add<Knob> (s, "fmAmt", "Body", amber); eSound.add<Knob> (s, "knock", "Knock", pink); eSound.add<Knob> (s, "talk", "Talk", violet);
        eSound.add<Knob> (s, "wood", "Wood", amber); eSound.add<Knob> (s, "sub", "Sub", red);
        eChar.add<Knob> (s, "shape", "Shape", amber); eChar.add<Knob> (s, "cutoff", "Tone", violet); eChar.add<Knob> (s, "drive", "Drive", pink);
        eGroove.add<Choice> (s, "pattern", "Pattern"); eGroove.add<Choice> (s, "keyMode", "Key Lock"); eGroove.add<Choice> (s, "keyRoot", "Root");
        eOut.add<Knob> (s, "width", "Width", violet); eOut.add<Knob> (s, "dlyMix", "Echo", blue); eOut.add<Toggle> (s, "autoGain", "Auto Gain", teal); eOut.add<Knob> (s, "outDb", "Output", teal);

        xOsc.add<Knob> (s, "shape", "Shape", amber); xOsc.add<Knob> (s, "sub", "Sub", red); xOsc.add<Knob> (s, "fmAmt", "Body FM", amber);
        xOsc.add<Knob> (s, "fmRatio", "FM Ratio", amber); xOsc.add<Knob> (s, "fmDec", "FM Decay", amber); xOsc.add<Knob> (s, "wood", "Wood", amber); xOsc.add<Knob> (s, "woodDec", "Wood Decay", amber);
        xPitch.add<Knob> (s, "pDrop", "Drop", red); xPitch.add<Knob> (s, "pTime", "Drop Time", red); xPitch.add<Knob> (s, "bend", "Tail Bend", red); xPitch.add<Knob> (s, "bendTime", "Bend Time", red);
        xAmp.add<Knob> (s, "aA", "Attack", blue); xAmp.add<Knob> (s, "aD", "Decay", blue); xAmp.add<Knob> (s, "aS", "Sustain", blue); xAmp.add<Knob> (s, "aR", "Release", blue); xAmp.add<Knob> (s, "velSens", "Velocity", blue);
        xGlide.add<Choice> (s, "glideMode", "Glide Mode"); xGlide.add<Knob> (s, "glide", "Glide", red); xGlide.add<Toggle> (s, "smartGlide", "Smart Glide", teal);
        xGlide.add<Choice> (s, "voiceMode", "Voice"); xGlide.add<Knob> (s, "bendRange", "Bend Range", red);
        xKnock.add<Knob> (s, "knock", "Knock", pink); xKnock.add<Knob> (s, "knockHz", "Knock Tone", pink); xKnock.add<Knob> (s, "knockDec", "Knock Decay", pink);
        xKnock.add<Knob> (s, "smpLvl", "Sample", blue); xKnock.add<Knob> (s, "smpTune", "Sample Tune", blue);
        xFilt.add<Knob> (s, "cutoff", "Tone", violet); xFilt.add<Knob> (s, "res", "Resonance", violet); xFilt.add<Knob> (s, "fEnv", "Filter Env", violet);
        xFilt.add<Knob> (s, "fDec", "Filter Decay", violet); xFilt.add<Knob> (s, "talk", "Talk", violet); xFilt.add<Knob> (s, "talkTime", "Talk Speed", violet);
        xDrive.add<Choice> (s, "drvType", "Drive Type"); xDrive.add<Knob> (s, "drive", "Drive", pink); xDrive.add<Knob> (s, "hpf", "Low Cut", pink);
        xDrive.add<Knob> (s, "subDb", "Sub EQ", pink); xDrive.add<Knob> (s, "airDb", "Air", pink);
        xSmart.add<Choice> (s, "keyMode", "Key Lock"); xSmart.add<Choice> (s, "keyRoot", "Root"); xSmart.add<Choice> (s, "keyScale", "Scale");
        xSmart.add<Choice> (s, "range", "Bass Range"); xSmart.add<Knob> (s, "human", "Humanize", green);
        xPat.add<Choice> (s, "pattern", "Pattern"); xPat.add<Choice> (s, "patRate", "Rate"); xPat.add<Knob> (s, "swing", "Swing", lime);
        xEcho.add<Knob> (s, "dlyMix", "Echo", blue); xEcho.add<Choice> (s, "dlyTime", "Echo Time"); xEcho.add<Knob> (s, "dlyFb", "Feedback", blue); xEcho.add<Knob> (s, "spread", "Spread", blue);
        xOut.add<Knob> (s, "width", "Width", violet); xOut.add<Toggle> (s, "monoBass", "Mono Bass", teal); xOut.add<Toggle> (s, "autoGain", "Auto Gain", teal); xOut.add<Knob> (s, "outDb", "Output", teal);

        addAndMakeVisible (content);
        juce::String lastCat;
        const auto& ps = lp::presets();
        for (int i = 0; i < (int) ps.size(); ++i)
        {
            if (lastCat != ps[(size_t) i].cat) { presetBox.addSectionHeading (ps[(size_t) i].cat); lastCat = ps[(size_t) i].cat; }
            presetBox.addItem (ps[(size_t) i].name, i + 1);
        }
        presetBox.setSelectedId (p.getCurrentProgram() + 1, juce::dontSendNotification);
        presetBox.onChange = [this]
        {
            const int idx = presetBox.getSelectedId() - 1;
            if (idx >= 0)
            {
                proc.setCurrentProgram (idx);
                proc.updateHostDisplay (juce::AudioProcessor::ChangeDetails().withProgramChanged (true));
            }
        };
        prevButton.onClick = [this] { step (-1); };
        nextButton.onClick = [this] { step (1); };
        for (auto* b : { &easyButton, &expertButton }) { b->setColour (juce::TextButton::buttonOnColourId, col::accent); b->setClickingTogglesState (false); }
        easyButton.setTooltip ("Essential controls");
        expertButton.setTooltip ("Every control: body, pitch, glide, knock, sample, talk, drive, smart key, pattern, echo");
        easyButton.onClick = [this] { setEasy (true); };
        expertButton.onClick = [this] { setEasy (false); };

        playButton.setTooltip ("Audition (or play the keyboard below / MIDI)");
        playButton.onClick = [this] { ++proc.audition; };
        importButton.setTooltip ("Import a log drum: .wav/.aif/.flac one-shot (Match Sound), Vital, Ableton .adg, .fxp (Surge/Serum/Sylenth), Serum 2, .h2p or .eezylog");
        importButton.onClick = [this]
        {
            chooser = std::make_unique<juce::FileChooser> ("Import a log drum sound or preset", juce::File(), limp::filePatterns());
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                  [this] (const juce::FileChooser& fc) { if (fc.getResult().existsAsFile()) doImport (fc.getResult()); });
        };
        saveButton.setTooltip ("Save the current sound as an .eezylog preset file");
        saveButton.onClick = [this]
        {
            chooser = std::make_unique<juce::FileChooser> ("Save preset", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile (proc.patchName() + ".eezylog"), "*.eezylog");
            chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                                  [this] (const juce::FileChooser& fc)
                                  {
                                      auto f = fc.getResult(); if (f == juce::File()) return;
                                      f = f.withFileExtension ("eezylog");
                                      showStatus (proc.savePreset (f, f.getFileNameWithoutExtension()) ? "Saved " + f.getFileName() : "Could not save " + f.getFileName());
                                  });
        };
        randomButton.setTooltip ("New log drum: musical random settings for the sound (keeps groove, key and output)");
        randomButton.onClick = [this] { proc.randomize (rng); ++proc.audition; showStatus ("New sound: " + proc.patchName()); };
        reportButton.setTooltip ("Show what the last import kept, approximated and lost");
        reportButton.onClick = [this]
        {
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, "Import report", lastReport.isEmpty() ? juce::String ("Nothing imported yet.") : lastReport);
        };
        clearButton.setTooltip ("Remove the sample layer");
        clearButton.onClick = [this] { proc.clearSample(); showStatus ("Sample layer removed"); };
        status.setJustificationType (juce::Justification::centredRight);
        status.setInterceptsMouseClicks (false, false);
        status.setFont (juce::FontOptions (11.5f));
        status.setColour (juce::Label::textColourId, col::band[5]);
        meters.showGr = false;
        meters.grLabel = {};

        keys.setAvailableRange (24, 83);
        keys.setOctaveForMiddleC (4);
        keys.setScrollButtonsVisible (false);
        keys.setLowestVisibleKey (24);
        keys.setColour (juce::MidiKeyboardComponent::whiteNoteColourId, juce::Colour (0xffd8dce4));
        keys.setColour (juce::MidiKeyboardComponent::blackNoteColourId, juce::Colour (0xff1b1f27));
        keys.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, col::accent.withAlpha (0.75f));
        keys.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, col::accent.withAlpha (0.25f));
        keys.setColour (juce::MidiKeyboardComponent::keySeparatorLineColourId, col::bgBottom);
        keys.setColour (juce::MidiKeyboardComponent::shadowColourId, juce::Colours::transparentBlack);
        keys.setWantsKeyboardFocus (false);

        for (auto* c : std::initializer_list<juce::Component*> { &presetBox, &prevButton, &nextButton, &easyButton, &expertButton, &playButton, &importButton, &saveButton,
                                                                  &randomButton, &reportButton, &clearButton, &status, &display, &meters, &keys, &eSound, &eChar, &eGroove, &eOut,
                                                                  &xOsc, &xPitch, &xAmp, &xGlide, &xKnock, &xFilt, &xDrive, &xSmart, &xPat, &xEcho, &xOut })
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
    ~LogDrumEditor() override { --proc.editorsOpen; stopTimer(); setLookAndFeel (nullptr); }

    bool isInterestedInFileDrag (const juce::StringArray& f) override { for (auto& n : f) if (limp::canImport (juce::File (n))) return true; return false; }
    void filesDropped (const juce::StringArray& f, int, int) override { for (auto& n : f) if (juce::File (n).existsAsFile()) { doImport (juce::File (n)); break; } }

    void paint (juce::Graphics& g) override
    {
        g.setGradientFill (juce::ColourGradient (col::bgTop, 0.0f, 0.0f, col::bgBottom, 0.0f, (float) getHeight(), false));
        g.fillAll();
        g.addTransform (juce::AffineTransform::scale ((float) getWidth() / (float) kW));
        g.setFont (juce::FontOptions (26.0f, juce::Font::bold));
        g.setColour (col::text);
        g.drawText ("EEzy", 18, 12, 70, 32, juce::Justification::centredLeft);
        g.setGradientFill (juce::ColourGradient (col::band[5], 84.0f, 0.0f, col::band[4], 220.0f, 0.0f, false));
        g.drawText ("LOG DRUM", 82, 12, 150, 32, juce::Justification::centredLeft);
        g.setColour (col::dim);
        g.setFont (juce::FontOptions (11.0f));
        g.drawText ("by lelanga", 228, 22, 90, 20, juce::Justification::centredLeft);
    }

    void resized() override
    {
        content.setBounds (0, 0, kW, kH);
        content.setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) kW));
        auto r = juce::Rectangle<int> (0, 0, kW, kH).reduced (12, 10);
        auto header = r.removeFromTop (40);
        auto pa = header.withSizeKeepingCentre (360, 30);
        prevButton.setBounds (pa.removeFromLeft (30)); nextButton.setBounds (pa.removeFromRight (30)); presetBox.setBounds (pa.reduced (6, 0));
        expertButton.setBounds (header.removeFromRight (64).withSizeKeepingCentre (64, 30));
        easyButton.setBounds (header.removeFromRight (56).withSizeKeepingCentre (56, 30));
        r.removeFromTop (6);
        auto tools = r.removeFromTop (28);
        for (auto* b : { &playButton, &importButton, &saveButton, &randomButton, &reportButton, &clearButton })
        {
            b->setBounds (tools.removeFromLeft (b == &playButton ? 70 : b == &importButton ? 110 : 104));
            tools.removeFromLeft (6);
        }
        status.setBounds (tools.reduced (4, 0));
        r.removeFromTop (8);

        keys.setBounds (r.removeFromBottom (84));
        keys.setKeyWidth ((float) keys.getWidth() / 35.0f);   // 35 white keys: C1..B5
        r.removeFromBottom (8);
        const bool easy = proc.easyMode.load();
        auto bottom = r.removeFromBottom (easy ? 308 : 4 * 118 + 24);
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
            row (bottom.removeFromTop (150), { &eSound });
            bottom.removeFromTop (8);
            row (bottom, { &eChar, &eGroove, &eOut });
        }
        else
        {
            row (bottom.removeFromTop (118), { &xOsc, &xPitch, &xAmp }); bottom.removeFromTop (8);
            row (bottom.removeFromTop (118), { &xGlide, &xKnock, &xFilt }); bottom.removeFromTop (8);
            row (bottom.removeFromTop (118), { &xDrive, &xSmart }); bottom.removeFromTop (8);
            row (bottom, { &xPat, &xEcho, &xOut });
        }
    }

    juce::Component& getContent() { return content; }
    static constexpr int kW = 1300, kH = 900;
    void setEasy (bool easy)
    {
        proc.easyMode = easy;
        easyButton.setToggleState (easy, juce::dontSendNotification);
        expertButton.setToggleState (! easy, juce::dontSendNotification);
        for (auto* c : { &eSound, &eChar, &eGroove, &eOut }) c->setVisible (easy);
        for (auto* c : { &xOsc, &xPitch, &xAmp, &xGlide, &xKnock, &xFilt, &xDrive, &xSmart, &xPat, &xEcho, &xOut }) c->setVisible (! easy);
        resized();
    }
    void doImport (const juce::File& f)
    {
        const auto r = proc.importFile (f);
        lastReport = r.report;
        presetBox.setText (proc.patchName(), juce::dontSendNotification);
        showStatus (r.ok ? "Imported " + r.name + "  (fidelity " + limp::fidelityName (r.fidelity) + ", see Report)" : "Could not import " + f.getFileName() + ": " + r.report.upToFirstOccurrenceOf ("\n", false, false), 240);
        if (r.ok) ++proc.audition;
    }
    void tickForTest() { timerCallback(); }

private:
    void timerCallback() override
    {
        display.tick();
        const float hz = (float) ld::noteHz (proc.lastPitch.load());
        meters.update (proc.meters, juce::String (hz, 1) + " Hz  " + lp::noteName (proc.lastPitch.load()));
        if (proc.patchName() == proc.getProgramName (proc.getCurrentProgram()))
        {
            if (presetBox.getSelectedId() != proc.getCurrentProgram() + 1) presetBox.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification);
        }
        else if (presetBox.getText() != proc.patchName()) presetBox.setText (proc.patchName(), juce::dontSendNotification);
        if (statusTicks > 0 && --statusTicks == 0) status.setText ({}, juce::dontSendNotification);
    }
    void step (int d) { const int n = proc.getNumPrograms(); presetBox.setSelectedId ((proc.getCurrentProgram() + d + n) % n + 1, juce::sendNotificationSync); }
    void showStatus (const juce::String& t, int ticks = 120) { status.setText (t, juce::dontSendNotification); statusTicks = ticks; }

    LogDrumProcessor& proc;
    ui::LookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 700 };
    juce::Component content;
    juce::ComboBox presetBox;
    juce::TextButton prevButton { "<" }, nextButton { ">" }, easyButton { "Easy" }, expertButton { "Expert" }, playButton { "Play" }, importButton { "Import..." },
        saveButton { "Save..." }, randomButton { "Randomize" }, reportButton { "Report" }, clearButton { "Clear Sample" };
    juce::Label status;
    lui::Display display;
    ui::IOMeters meters;
    juce::MidiKeyboardComponent keys;
    ui::Card eSound, eChar, eGroove, eOut, xOsc, xPitch, xAmp, xGlide, xKnock, xFilt, xDrive, xSmart, xPat, xEcho, xOut;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Random rng;
    juce::String lastReport;
    int statusTicks = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LogDrumEditor)
};
