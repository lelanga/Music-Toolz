#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Presets.h"

using namespace cp;

EEzyCompProcessor::EEzyCompProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                                       .withInput ("Sidechain", juce::AudioChannelSet::stereo(), false)),
      apvts (*this, nullptr, "EEzyComp", createLayout())
{
    const auto get = [this] (const char* s)
    {
        auto* p = apvts.getRawParameterValue (s);
        jassert (p != nullptr);
        return p;
    };
    pStyle = get (id::style);     pThr = get (id::threshold);   pRatio = get (id::ratio);       pKnee = get (id::knee);
    pAttack = get (id::attack);   pRelease = get (id::release); pSmart = get (id::smartRel);    pRange = get (id::range);
    pLook = get (id::lookahead);  pPunch = get (id::punch);     pDrive = get (id::drive);       pMode = get (id::chMode);
    pLink = get (id::link);       pSideOff = get (id::sideOffset); pScHpf = get (id::scHpf);    pScExt = get (id::scExt);
    pScListen = get (id::scListen); pWidth = get (id::width);   pMonoBass = get (id::monoBass); pIn = get (id::inGain);
    pMix = get (id::mix);         pOut = get (id::outGain);     pAuto = get (id::autoGain);     pSafe = get (id::safeClip);
    pDelta = get (id::delta);
}

bool EEzyCompProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (! (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo()) || layouts.getMainInputChannelSet() != out)
        return false;
    if (layouts.inputBuses.size() > 1)
    {
        const auto sc = layouts.getChannelSet (true, 1);
        return sc.isDisabled() || sc == juce::AudioChannelSet::mono() || sc == juce::AudioChannelSet::stereo();
    }
    return true;
}

void EEzyCompProcessor::prepareToPlay (double sr, int)
{
    sampleRate = sr;
    for (auto& d : det) d.reset();
    for (auto& f : scFilter) f.reset();
    sideFilter.reset();
    scHz = monoHz = 0.0f;
    dcX = dcY = {};

    const int maxLa = (int) std::ceil (lookaheadMs (4) * 0.001 * sr);
    const int size = juce::nextPowerOfTwo (maxLa + 2);
    delay.assign ((size_t) size * 2, 0.0f);
    delayMask = size - 1;
    delayWrite = 0;
    laIndex = -1;
    updateLookahead ((int) pLook->load());

    const auto init = [sr] (juce::SmoothedValue<float>& v, double secs, float value) { v.reset (sr, secs); v.setCurrentAndTargetValue (value); };
    init (inGain, 0.03, juce::Decibels::decibelsToGain (pIn->load()));
    init (outGain, 0.03, juce::Decibels::decibelsToGain (pOut->load()));
    init (mixAmt, 0.03, pMix->load() * 0.01f);
    init (widthAmt, 0.03, pWidth->load() * 0.01f);
    init (autoGain, 0.3, 1.0f);
    inPower = outPower = 0.0;
    stride = juce::jmax (1, (int) (sr / 100.0));
    strideCount = 0;
    hIn = hOut = hGr = 0.0f;
}

void EEzyCompProcessor::updateLookahead (int index)
{
    index = juce::jlimit (0, 4, index);
    if (index == laIndex) return;
    laIndex = index;
    laSamples = (int) std::round (lookaheadMs (index) * 0.001 * sampleRate);
    std::fill (delay.begin(), delay.end(), 0.0f);
    setLatencySamples (laSamples);
}

void EEzyCompProcessor::startLearning() noexcept
{
    if (learning.load()) return;
    learnHist.fill (0);
    learnCount = 0;
    learning = true;
}

std::optional<float> EEzyCompProcessor::takeLearnedThreshold()
{
    if (learning.load() || learnCount.load() < kLearnPoints) return std::nullopt;
    learnCount = 0;
    int total = 0;
    for (auto c : learnHist) total += c;
    if (total == 0) return std::nullopt;
    // Loud-part level: 85th percentile of the detector level over the listening window.
    int acc = 0, bin = 0;
    for (; bin < (int) learnHist.size(); ++bin)
        if ((acc += learnHist[(size_t) bin]) >= total * 85 / 100) break;
    const float loud = (float) bin - 90.0f + 0.5f;
    const auto& r = recipe ((Style) (int) pStyle->load());
    const float ratio = juce::jmax (1.1f, pRatio->load());
    return juce::jlimit (-60.0f, 0.0f, loud - r.targetGr / (1.0f - 1.0f / ratio));
}

int EEzyCompProcessor::pullHistory (HistoryPoint* dest, int max) noexcept
{
    int s1, n1, s2, n2;
    historyFifo.prepareToRead (max, s1, n1, s2, n2);
    std::copy_n (history.begin() + s1, n1, dest);
    std::copy_n (history.begin() + s2, n2, dest + n1);
    historyFifo.finishedRead (n1 + n2);
    return n1 + n2;
}

void EEzyCompProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int mainCh = getMainBusNumInputChannels();
    const int numCh = juce::jmin (buffer.getNumChannels(), mainCh, 2);
    if (n == 0 || numCh == 0) return;
    const bool stereo = numCh == 2;

    float* l = buffer.getWritePointer (0);
    float* r = stereo ? buffer.getWritePointer (1) : nullptr;

    // External sidechain: channels that follow the main bus in the buffer.
    const float* scL = nullptr;
    const float* scR = nullptr;
    if (pScExt->load() > 0.5f && getBusCount (true) > 1 && getBus (true, 1)->isEnabled())
    {
        const int scCh = juce::jmin (getChannelCountOfBus (true, 1), buffer.getNumChannels() - mainCh);
        if (scCh > 0)
        {
            scL = buffer.getReadPointer (mainCh);
            scR = scCh > 1 ? buffer.getReadPointer (mainCh + 1) : scL;
        }
    }

    // ---- per-block settings ----
    updateLookahead ((int) pLook->load());
    const auto style = (Style) (int) pStyle->load();
    const auto& rc = recipe (style);
    const auto mode = stereo ? (ChannelMode) (int) pMode->load() : ChannelMode::stereo;
    const bool ms = mode == ChannelMode::midSide || mode == ChannelMode::midOnly || mode == ChannelMode::sideOnly;

    DetectorSettings s;
    s.thr = pThr->load();
    s.ratio = pRatio->load();
    s.knee = pKnee->load() + rc.kneeAdd;
    s.range = pRange->load() >= 40.0f ? 200.0f : pRange->load();
    s.rms = rc.rms;
    s.feedback = rc.feedback;
    s.punch = pPunch->load() * 0.01f;
    s.twoStage = rc.twoStage;
    s.smart = pSmart->load() > 0.5f;
    const float attMs = juce::jmax (0.02f, pAttack->load() * rc.attackScale);
    const float relMs = pRelease->load() * rc.releaseScale;
    s.aAtt = coef (attMs, sampleRate);
    s.aRel = coef (relMs, sampleRate);
    s.aRelSlow = coef (relMs * rc.slowRelease, sampleRate);
    s.aRms = coef (12.0f, sampleRate);
    s.aTrFast = coef (0.3f, sampleRate);
    s.aTrFastRel = coef (25.0f, sampleRate);
    s.aTrSlow = coef (60.0f, sampleRate);
    s.aCrest = coef (400.0f, sampleRate);
    const float link = pLink->load() * 0.01f;
    const float sideOff = pSideOff->load();

    const float hpHz = pScHpf->load();
    const bool scFilterOn = hpHz > 20.5f;
    if (scFilterOn && ! juce::exactlyEqual (hpHz, scHz))
    {
        scHz = hpHz;
        for (auto& f : scFilter) f.design (hpHz, sampleRate);
    }
    const float mbHz = pMonoBass->load();
    const bool monoBassOn = stereo && mbHz >= 20.0f;
    if (monoBassOn && ! juce::exactlyEqual (mbHz, monoHz))
    {
        monoHz = mbHz;
        sideFilter.design (mbHz, sampleRate);
    }

    const float drive = pDrive->load() * 0.01f;
    const float odd = drive * rc.odd, even = drive * rc.even;
    const bool listen = pScListen->load() > 0.5f;
    const bool deltaOn = pDelta->load() > 0.5f;
    const bool useAuto = pAuto->load() > 0.5f && ! listen && ! deltaOn;
    const bool safe = pSafe->load() > 0.5f;
    const bool feedUi = editorsOpen.load (std::memory_order_relaxed) > 0;
    const bool learn = learning.load (std::memory_order_relaxed);

    inGain.setTargetValue (juce::Decibels::decibelsToGain (pIn->load()));
    outGain.setTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    mixAmt.setTargetValue (pMix->load() * 0.01f);
    widthAmt.setTargetValue (pWidth->load() * 0.01f);

    // Auto gain compares the untouched input with the processed output (before Output gain).
    const double avg = 1.0 - std::exp (-(double) n / (1.5 * sampleRate));
    if (useAuto)
    {
        double sum = 0.0;
        for (int c = 0; c < numCh; ++c)
            for (int i = 0; i < n; ++i) sum += (double) buffer.getReadPointer (c)[i] * buffer.getReadPointer (c)[i];
        inPower += avg * (sum / (double) (n * numCh) - inPower);
    }

    float inPkL = 0, inPkR = 0, outPkL = 0, outPkR = 0, grMin = 0, blockLv = 0;
    double outSum = 0.0;

    for (int i = 0; i < n; ++i)
    {
        const float gi = inGain.getNextValue();
        float xl = l[i] * gi;
        float xr = stereo ? r[i] * gi : xl;
        inPkL = juce::jmax (inPkL, std::abs (xl));
        inPkR = juce::jmax (inPkR, std::abs (xr));

        // Sidechain source, filter and channel routing.
        float sl = scL != nullptr ? scL[i] : xl;
        float sr = scR != nullptr ? scR[i] : xr;
        if (scFilterOn)
        {
            sl = scFilter[0].process (sl);
            sr = stereo || scR != nullptr ? scFilter[1].process (sr) : sl;
        }
        float d0 = sl, d1 = sr;
        if (ms) { d0 = 0.5f * (sl + sr); d1 = 0.5f * (sl - sr); }

        // Lookahead: the audio is delayed, the detector is not.
        float yl = xl, yr = xr;
        if (laSamples > 0)
        {
            const int w = delayWrite * 2, rd = ((delayWrite - laSamples) & delayMask) * 2;
            delay[(size_t) w] = xl;
            delay[(size_t) w + 1] = xr;
            yl = delay[(size_t) rd];
            yr = delay[(size_t) rd + 1];
            delayWrite = (delayWrite + 1) & delayMask;
        }
        const float dryL = yl, dryR = yr;

        // Detection.
        float lv0 = det[0].level (d0, s);
        float lv1 = stereo ? det[1].level (d1, s) : lv0;
        if (mode == ChannelMode::stereo && stereo)
        {
            const float m = juce::jmax (lv0, lv1);
            lv0 += link * (m - lv0);
            lv1 += link * (m - lv1);
        }
        blockLv = juce::jmax (blockLv, lv0, lv1);
        float gr0 = 0.0f, gr1 = 0.0f;
        if (mode != ChannelMode::sideOnly) gr0 = det[0].process (lv0, 0.0f, s);
        if (stereo && mode != ChannelMode::midOnly)
            gr1 = (mode == ChannelMode::stereo && link >= 0.999f) ? gr0 : det[1].process (lv1, ms ? sideOff : 0.0f, s);
        const float g0 = gr0 < -1.0e-4f ? fromDb (gr0) : 1.0f;
        const float g1 = gr1 < -1.0e-4f ? fromDb (gr1) : 1.0f;
        grMin = juce::jmin (grMin, gr0, gr1);

        // Gain.
        float wl, wr;
        if (ms)
        {
            const float m = 0.5f * (yl + yr) * g0, sd = 0.5f * (yl - yr) * g1;
            wl = m + sd;
            wr = m - sd;
        }
        else
        {
            wl = yl * g0;
            wr = yr * (stereo ? g1 : g0);
        }

        // Colour.
        if (drive > 0.0f)
        {
            wl = saturate (wl, odd, even);
            wr = saturate (wr, odd, even);
            if (even > 0.0f) // DC blocker for the even-harmonic term
            {
                dcY[0] = wl - dcX[0] + 0.9995f * dcY[0]; dcX[0] = wl; wl = dcY[0];
                dcY[1] = wr - dcX[1] + 0.9995f * dcY[1]; dcX[1] = wr; wr = dcY[1];
            }
        }

        // Mix / delta / sidechain listen.
        const float mx = mixAmt.getNextValue();
        float ol, orr;
        if (listen)       { ol = sl; orr = sr; }
        else if (deltaOn) { ol = dryL - wl; orr = dryR - wr; }
        else              { ol = dryL + mx * (wl - dryL); orr = dryR + mx * (wr - dryR); }

        // Stereo width + mono bass (M/S).
        const float wd = widthAmt.getNextValue();
        if (stereo && (monoBassOn || ! juce::exactlyEqual (wd, 1.0f) || widthAmt.isSmoothing()))
        {
            const float m = 0.5f * (ol + orr);
            float sd = 0.5f * (ol - orr) * wd;
            if (monoBassOn) sd = sideFilter.process (sd);
            ol = m + sd;
            orr = m - sd;
        }

        if (useAuto) outSum += (double) ol * ol + (stereo ? (double) orr * orr : 0.0);

        const float g = outGain.getNextValue() * autoGain.getNextValue();
        ol *= g;
        orr *= g;
        if (safe) { ol = safeClip (ol); orr = safeClip (orr); }

        l[i] = ol;
        if (stereo) r[i] = orr;
        const float ao = std::abs (ol), ar = std::abs (orr);
        outPkL = juce::jmax (outPkL, ao);
        outPkR = juce::jmax (outPkR, ar);

        // UI history + Smart Set statistics at 100 points per second.
        if (feedUi || learn)
        {
            hIn = juce::jmax (hIn, std::abs (xl), std::abs (xr));
            hOut = juce::jmax (hOut, ao, ar);
            hGr = juce::jmin (hGr, gr0, gr1);
            hLevel = juce::jmax (hLevel, toDb (juce::jmax (lv0, lv1)));
            if (++strideCount >= stride)
            {
                strideCount = 0;
                if (feedUi)
                {
                    int s1, n1, s2, n2;
                    historyFifo.prepareToWrite (1, s1, n1, s2, n2);
                    if (n1 > 0)
                    {
                        history[(size_t) s1] = { toDb (hIn), toDb (hOut), hGr };
                        historyFifo.finishedWrite (1);
                    }
                }
                if (learn && hLevel > -70.0f)
                {
                    learnHist[(size_t) juce::jlimit (0, 119, (int) (hLevel + 90.0f))]++;
                    if (learnCount.fetch_add (1) + 1 >= kLearnPoints) learning = false;
                }
                hIn = hOut = hGr = 0.0f;
                hLevel = -120.0f;
            }
        }
    }

    if (useAuto)
    {
        outPower += avg * (outSum / (double) (n * numCh) - outPower);
        // outPower was measured before the auto gain stage, so this converges directly.
        if (inPower > 1.0e-9 && outPower > 1.0e-9)
            autoGain.setTargetValue ((float) juce::jlimit (0.125, 8.0, std::sqrt (inPower / outPower))); // +/-18 dB
    }
    else
    {
        autoGain.setTargetValue (1.0f);
    }
    autoGainDb = juce::Decibels::gainToDecibels (autoGain.getTargetValue());

    for (int c = numCh; c < getTotalNumOutputChannels() && c < buffer.getNumChannels(); ++c)
        buffer.clear (c, 0, n);

    const auto peakStore = [] (std::atomic<float>& a, float v) { if (v > a.load (std::memory_order_relaxed)) a.store (v, std::memory_order_relaxed); };
    peakStore (meters.inL, inPkL);
    peakStore (meters.inR, stereo ? inPkR : inPkL);
    peakStore (meters.outL, outPkL);
    peakStore (meters.outR, stereo ? outPkR : outPkL);
    peakStore (meters.gr, -grMin);
    meters.level.store (toDb (blockLv), std::memory_order_relaxed);
}

// ---- Programs ---------------------------------------------------------------
int EEzyCompProcessor::getNumPrograms() { return (int) presets().size(); }

const juce::String EEzyCompProcessor::getProgramName (int index)
{
    return juce::isPositiveAndBelow (index, getNumPrograms()) ? juce::String (presets()[(size_t) index].name) : juce::String();
}

void EEzyCompProcessor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, getNumPrograms())) return;
    const auto set = [this] (const char* pid, float value)
    {
        if (auto* p = apvts.getParameter (pid)) p->setValueNotifyingHost (p->convertTo0to1 (value));
    };
    const auto& p = presets()[(size_t) index];
    set (id::style, (float) p.style);   set (id::threshold, p.thr);     set (id::ratio, p.ratio);       set (id::knee, p.knee);
    set (id::attack, p.attack);         set (id::release, p.release);   set (id::smartRel, p.smart ? 1.0f : 0.0f);
    set (id::range, p.range);           set (id::lookahead, (float) p.lookahead); set (id::punch, p.punch);
    set (id::drive, p.drive);           set (id::chMode, (float) p.mode); set (id::link, p.link);       set (id::sideOffset, p.sideOffset);
    set (id::scHpf, p.scHpf);           set (id::scExt, p.scExt ? 1.0f : 0.0f); set (id::scListen, 0.0f);
    set (id::width, p.width);           set (id::monoBass, p.monoBass); set (id::inGain, 0.0f);         set (id::mix, p.mix);
    set (id::outGain, 0.0f);            set (id::autoGain, 1.0f);       set (id::safeClip, 1.0f);       set (id::delta, 0.0f);
    currentProgram = index;
}

// ---- State ------------------------------------------------------------------
void EEzyCompProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram.load(), nullptr);
    state.setProperty ("easy", easyMode.load(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void EEzyCompProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;
    auto tree = juce::ValueTree::fromXml (*xml);
    currentProgram = juce::jlimit (0, getNumPrograms() - 1, (int) tree.getProperty ("program", 0));
    easyMode = (bool) tree.getProperty ("easy", true);
    apvts.replaceState (tree);
}

juce::AudioProcessorEditor* EEzyCompProcessor::createEditor() { return new EEzyCompEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new EEzyCompProcessor(); }
