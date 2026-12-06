#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Presets.h"

using namespace lm;

EEzyLProcessor::EEzyLProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "EEzyL", createLayout())
{
    const auto get = [this] (const char* s)
    {
        auto* p = apvts.getRawParameterValue (s);
        jassert (p != nullptr);
        return p;
    };
    pStyle = get (id::style);     pGain = get (id::gain);           pCeiling = get (id::ceiling);   pTp = get (id::truePeak);
    pAttack = get (id::attack);   pAutoAtt = get (id::autoAttack);  pRelease = get (id::release);   pAutoRel = get (id::autoRelease);
    pLink = get (id::link);       pMode = get (id::mode);           pSide = get (id::side);         pClip = get (id::clipAmt);
    pClipType = get (id::clipType); pOs = get (id::oversample);     pSatType = get (id::satType);   pSat = get (id::satAmt);
    pAir = get (id::air);         pLow = get (id::low);             pWidth = get (id::width);       pMonoBass = get (id::monoBass);
    pTarget = get (id::target);   pCustom = get (id::custom);       pRide = get (id::ride);         pDither = get (id::dither);
    pDc = get (id::dcFilter);     pMatch = get (id::match);         pDelta = get (id::delta);
}

bool EEzyLProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo()) && layouts.getMainInputChannelSet() == out;
}

float EEzyLProcessor::targetLufs() const noexcept
{
    const int t = (int) pTarget->load();
    if (t <= 0) return 0.0f;
    return t == 1 ? pCustom->load() : targets()[(size_t) juce::jmin (t, (int) targets().size() - 1)].lufs;
}

void EEzyLProcessor::prepareToPlay (double sr, int block)
{
    sampleRate = sr;
    maxBlock = juce::jmax (1, block);
    for (auto& f : dc) { f.highPass (5.0, sr, 0.5); f.reset(); }
    for (auto& f : airShelf) { f.shelf (true, 10000.0, 0.0, sr); f.reset(); }
    lowShelf.shelf (false, 90.0, 0.0, sr); lowShelf.reset();
    sideHp.reset(); monoHz = 0;
    detHf.highPass (6000.0, sr); detHf.reset();
    detLf.lowPass (120.0, sr); detLf.reset();
    envFull = envHf = envLf = 0; airGainDb = lowGainDb = 0; toneCounter = 0;
    aEnv = coef (300.0f, sr);

    for (int i = 0; i < 3; ++i)
    {
        oversamplers[(size_t) i] = std::make_unique<juce::dsp::Oversampling<float>> (2, (size_t) i + 1,
            juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple, false, true); // linear phase, exact latency
        oversamplers[(size_t) i]->initProcessing ((size_t) maxBlock);
    }
    osIndex = -1;
    for (auto& s : sat) { s.rate = 0; s.reset(); }
    bypassDelay.assign (2 * 256, 0.0f);
    bypassPos = 0;

    limiter.prepare (sr, kMaxAttackMs);
    autoW = 0; crestPk = crestRms = 0;
    deltaL.assign ((size_t) maxBlock, 0.0f);
    deltaR.assign ((size_t) maxBlock, 0.0f);

    inMeter.prepare (sr);
    outMeter.prepare (sr);
    gainSm.reset (sr, 0.05);
    gainSm.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pGain->load()));
    matchSm.reset (sr, 0.3);
    matchSm.setCurrentAndTargetValue (1.0f);
    rideDb = 0;
    ditherErr = {};
    stride = juce::jmax (1, (int) (sr / 100.0));
    strideCount = 0;
    hIn = hOut = 0; hGr = 1;
    updateLatency();
}

void EEzyLProcessor::updateLatency()
{
    const int idx = juce::jlimit (0, 3, (int) pOs->load());
    if (idx == osIndex) return;
    osIndex = idx;
    bypassLen = idx == 0 ? 0 : juce::jlimit (0, 255, (int) std::round (oversamplers[(size_t) idx - 1]->getLatencyInSamples()));
    std::fill (bypassDelay.begin(), bypassDelay.end(), 0.0f);
    for (auto& s : sat) s.rate = 0; // force a redesign at the new rate
    setLatencySamples (limiter.latency() + bypassLen);
}

void EEzyLProcessor::startLearning() noexcept
{
    learnGainAtStart = pGain->load();
    learnBlocks = 0;
    learnedOffset = 0.0f;
    clearLearnRide = true;
    learning = true;
}

std::optional<float> EEzyLProcessor::takeLearnedGain()
{
    if (learning.load() || learnBlocks.load() < kLearnBlocks) return std::nullopt;
    learnBlocks = 0;
    clearLearnRide = true; // the learned offset moves into the Gain parameter
    if (targetLufs() >= 0.0f) return std::nullopt;
    return juce::jlimit (0.0f, 24.0f, learnGainAtStart + learnedOffset.load());
}

int EEzyLProcessor::pullHistory (HistoryPoint* dest, int max) noexcept
{
    int s1, n1, s2, n2;
    historyFifo.prepareToRead (max, s1, n1, s2, n2);
    std::copy_n (history.begin() + s1, n1, dest);
    std::copy_n (history.begin() + s2, n2, dest + n1);
    historyFifo.finishedRead (n1 + n2);
    return n1 + n2;
}

void EEzyLProcessor::processColour (juce::dsp::AudioBlock<float>& block, int numCh, bool satOn, bool clipOn, float satAmt, ClipType ct,
                                    float clipThr, float& clipPeakIn, float& clipPeakOut) noexcept
{
    const auto len = (int) block.getNumSamples();
    const float inv = 1.0f / clipThr;
    for (int c = 0; c < numCh; ++c)
    {
        float* x = block.getChannelPointer ((size_t) c);
        for (int i = 0; i < len; ++i)
        {
            float v = x[i];
            if (satOn) v = sat[(size_t) c].process (v, satAmt);
            if (clipOn)
            {
                clipPeakIn = juce::jmax (clipPeakIn, std::abs (v));
                v = clipThr * clipShape (ct, v * inv);
                clipPeakOut = juce::jmax (clipPeakOut, std::abs (v));
            }
            x[i] = v;
        }
    }
}

void EEzyLProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int total = buffer.getNumSamples();
    const int numCh = juce::jmin (buffer.getNumChannels(), getMainBusNumInputChannels(), 2);
    if (total == 0 || numCh == 0) return;

    // Hosts may exceed the prepared block size: process in chunks.
    for (int start = 0; start < total; start += maxBlock)
    {
        const int n = juce::jmin (maxBlock, total - start);
        float* l = buffer.getWritePointer (0, start);
        float* r = numCh > 1 ? buffer.getWritePointer (1, start) : nullptr;
        const bool stereo = r != nullptr;

        if (resetRequested.exchange (false)) { inMeter.reset(); outMeter.reset(); }
        if (clearLearnRide.exchange (false)) { learnRide = 0.0f; learnSum = 0.0f; learnSumCount = 0; }
        updateLatency();

        // ---- input metering ----
        float inPk[2] = { 0, 0 };
        for (int i = 0; i < n; ++i) { inPk[0] = juce::jmax (inPk[0], std::abs (l[i])); if (stereo) inPk[1] = juce::jmax (inPk[1], std::abs (r[i])); }
        inMeter.process (l, r, n, false);

        // ---- gain (+ auto loudness ride) ----
        gainSm.setTargetValue (juce::Decibels::decibelsToGain (pGain->load() + rideDb + learnRide));
        const bool useDc = pDc->load() > 0.5f;
        for (int i = 0; i < n; ++i)
        {
            const float g = gainSm.getNextValue();
            l[i] *= g;
            if (stereo) r[i] *= g;
            if (useDc) { l[i] = dc[0].process (l[i]); if (stereo) r[i] = dc[1].process (r[i]); }
        }

        // ---- Air + Low: dynamic shelves that only add what the mix lacks ----
        const float air = pAir->load() * 0.01f, low = pLow->load() * 0.01f;
        if (air > 0.0f || low > 0.0f || ! juce::exactlyEqual (airGainDb, 0.0f) || ! juce::exactlyEqual (lowGainDb, 0.0f))
        {
            for (int i = 0; i < n; ++i)
            {
                const float m = stereo ? 0.5f * (l[i] + r[i]) : l[i];
                const float hf = detHf.process (m), lf = detLf.process (m);
                envFull += aEnv * (m * m - envFull);
                envHf += aEnv * (hf * hf - envHf);
                envLf += aEnv * (lf * lf - envLf);
                if (++toneCounter >= 32)
                {
                    toneCounter = 0;
                    const float full = envFull + 1.0e-12f;
                    const float rHf = 10.0f * std::log10 (envHf / full + 1.0e-12f), rLf = 10.0f * std::log10 (envLf / full + 1.0e-12f);
                    const float wantAir = air * 6.0f * juce::jlimit (0.0f, 1.0f, (-8.0f - rHf) / 8.0f);
                    const float wantLow = low * 4.5f * juce::jlimit (0.0f, 1.0f, (-3.0f - rLf) / 6.0f);
                    const float newAir = airGainDb + 0.05f * (wantAir - airGainDb);
                    const float newLow = lowGainDb + 0.05f * (wantLow - lowGainDb);
                    if (std::abs (newAir - airGainDb) > 0.005f || (air <= 0.0f && airGainDb > 0.0f))
                    {
                        airGainDb = air <= 0.0f && newAir < 0.01f ? 0.0f : newAir;
                        for (auto& f : airShelf) f.shelf (true, 10000.0, airGainDb, sampleRate);
                    }
                    if (std::abs (newLow - lowGainDb) > 0.005f || (low <= 0.0f && lowGainDb > 0.0f))
                    {
                        lowGainDb = low <= 0.0f && newLow < 0.01f ? 0.0f : newLow;
                        lowShelf.shelf (false, 90.0, lowGainDb, sampleRate);
                    }
                }
                float xl = l[i], xr = stereo ? r[i] : 0.0f;
                if (airGainDb > 0.0f) { xl = airShelf[0].process (xl); if (stereo) xr = airShelf[1].process (xr); }
                if (lowGainDb > 0.0f) // bass on the mid channel only: stays mono-safe
                {
                    if (stereo)
                    {
                        const float mid = 0.5f * (xl + xr), side = 0.5f * (xl - xr);
                        const float lowMid = lowShelf.process (mid);
                        xl = lowMid + side; xr = lowMid - side;
                    }
                    else xl = lowShelf.process (xl);
                }
                l[i] = xl;
                if (stereo) r[i] = xr;
            }
        }

        // ---- Width + Mono Bass ----
        const float width = pWidth->load() * 0.01f, mbHz = pMonoBass->load();
        if (stereo && (mbHz >= 20.0f || ! juce::exactlyEqual (width, 1.0f)))
        {
            if (mbHz >= 20.0f && ! juce::exactlyEqual (mbHz, monoHz)) { monoHz = mbHz; sideHp.highPass (mbHz, sampleRate); }
            for (int i = 0; i < n; ++i)
            {
                const float m = 0.5f * (l[i] + r[i]);
                float s = 0.5f * (l[i] - r[i]) * width;
                if (mbHz >= 20.0f) s = sideHp.process (s);
                l[i] = m + s; r[i] = m - s;
            }
        }

        // ---- Colour: saturation -> clipper, oversampled ----
        const float ceiling = juce::Decibels::decibelsToGain (pCeiling->load());
        const float satAmt = pSat->load() * 0.01f, clipAmt = pClip->load() * 0.01f;
        const bool satOn = satAmt > 0.0f, clipOn = clipAmt > 0.0f;
        const auto clipType = (ClipType) (int) pClipType->load();
        const float clipThr = ceiling * juce::Decibels::decibelsToGain (9.0f * (1.0f - clipAmt));
        float clipIn = 0, clipOut = 0;
        float* chans[2] = { l, stereo ? r : l };
        juce::dsp::AudioBlock<float> block (chans, (size_t) numCh, (size_t) n);
        if (satOn || clipOn)
        {
            const auto type = (SatType) (int) pSatType->load();
            const double rate = sampleRate * (1 << osIndex);
            for (auto& s : sat) s.prepare (type, rate);
            if (osIndex > 0)
            {
                auto& os = *oversamplers[(size_t) osIndex - 1];
                auto up = os.processSamplesUp (block);
                processColour (up, numCh, satOn, clipOn, satAmt, clipType, clipThr, clipIn, clipOut);
                os.processSamplesDown (block);
            }
            else processColour (block, numCh, satOn, clipOn, satAmt, clipType, clipThr, clipIn, clipOut);
        }
        else if (bypassLen > 0) // keep latency identical while the colour stage is idle
        {
            for (int c = 0; c < numCh; ++c)
            {
                float* x = chans[c];
                for (int i = 0; i < n; ++i)
                {
                    const int w = (bypassPos + i) & 255;
                    const float v = x[i];
                    x[i] = bypassDelay[(size_t) (c * 256 + ((w - bypassLen) & 255))];
                    bypassDelay[(size_t) (c * 256 + w)] = v;
                }
            }
            bypassPos = (bypassPos + n) & 255;
        }

        // ---- Limiter ----
        const auto style = (Style) (int) pStyle->load();
        const auto& rc = recipe (style);
        Limiter::Settings ls;
        ls.ceiling = ceiling;
        ls.truePeak = pTp->load() > 0.5f;
        ls.releaseMs = pRelease->load() * rc.releaseScale;
        ls.autoRelease = pAutoRel->load() > 0.5f;
        ls.holdMs = rc.holdMs;
        ls.fast = rc.fast;
        ls.slow = rc.slow;
        ls.link = pLink->load() * 0.01f;
        ls.midSide = stereo && (int) pMode->load() == (int) Mode::midSide;
        ls.sideExp = std::pow (2.0f, pSide->load() * 0.01f);
        float attackMs = pAttack->load();
        if (pAutoAtt->load() > 0.5f) // Auto attack: punchy material gets a shorter window, dense material a longer one
        {
            float pk = 0, sq = 0;
            for (int i = 0; i < n; ++i) { const float a = juce::jmax (std::abs (l[i]), stereo ? std::abs (r[i]) : 0.0f); pk = juce::jmax (pk, a); sq += a * a; }
            const float blockRms = std::sqrt (sq / (float) n);
            const float a = coef (300.0f, sampleRate / n);
            crestPk += a * (pk - crestPk);
            crestRms += a * (blockRms - crestRms);
            const float crest = toDb (crestPk) - toDb (crestRms);
            const float want = juce::jmap (juce::jlimit (0.0f, 1.0f, (crest - 6.0f) / 10.0f), 5.0f, 1.0f);
            autoW = autoW <= 0.0f ? want : autoW + 0.2f * (want - autoW);
            attackMs = autoW;
        }
        limiter.setWindow ((int) std::round (attackMs * rc.attackScale * 0.001f * (float) sampleRate));
        const bool deltaOn = pDelta->load() > 0.5f;
        const float minGain = limiter.process (l, r, n, ls, deltaOn ? deltaL.data() : nullptr, deltaOn ? deltaR.data() : nullptr);
        if (deltaOn)
        {
            std::copy_n (deltaL.data(), n, l);
            if (stereo) std::copy_n (deltaR.data(), n, r);
        }

        // ---- Dither ----
        const int dither = (int) pDither->load();
        if (dither > 0 && ! deltaOn)
        {
            const float q = dither == 1 ? 1.0f / 8388608.0f : 1.0f / 32768.0f;
            const bool shaped = dither == 3;
            for (int c = 0; c < numCh; ++c)
            {
                float* x = chans[c];
                for (int i = 0; i < n; ++i)
                {
                    rng = rng * 1664525u + 1013904223u; const float r1 = (float) (rng >> 8) * (1.0f / 16777216.0f);
                    rng = rng * 1664525u + 1013904223u; const float r2 = (float) (rng >> 8) * (1.0f / 16777216.0f);
                    const float w = x[i] - (shaped ? ditherErr[(size_t) c] : 0.0f);
                    const float y = juce::jlimit (-ceiling, ceiling, std::round ((w + (r1 - r2) * q) / q) * q);
                    ditherErr[(size_t) c] = y - w;
                    x[i] = y;
                }
            }
        }

        // ---- Output metering, auto loudness, level match ----
        const bool newBlock = outMeter.process (l, r, n, true);
        const float tgt = targetLufs();
        if (newBlock)
        {
            if (pRide->load() > 0.5f && tgt < 0.0f && outMeter.shortTerm > -45.0f && ! learning.load (std::memory_order_relaxed))
            {
                const float err = tgt - outMeter.shortTerm;
                if (std::abs (err) > 0.3f) rideDb = juce::jlimit (-12.0f, 24.0f, rideDb + juce::jlimit (-0.15f, 0.05f, err * 0.1f));
            }
            else if (pRide->load() <= 0.5f) rideDb = 0.0f;
            // Learn: a fast loop on momentary loudness, through the real limiter; the settled offset becomes the new Gain.
            if (learning.load (std::memory_order_relaxed) && tgt < 0.0f && outMeter.momentary > -60.0f)
            {
                learnRide = juce::jlimit (-24.0f, 24.0f, learnRide + juce::jlimit (-1.5f, 1.5f, (tgt - outMeter.momentary) * 0.25f));
                const int b = learnBlocks.fetch_add (1) + 1;
                if (b > kLearnBlocks - 40) { learnSum += learnRide; ++learnSumCount; }
                if (b >= kLearnBlocks)
                {
                    learnedOffset = learnSum / (float) juce::jmax (1, learnSumCount);
                    learning = false;
                }
            }
            const double ip = inMeter.shortTermPower(), op = outMeter.shortTermPower();
            matchSm.setTargetValue (pMatch->load() > 0.5f && ip > 1.0e-9 && op > 1.0e-9 ? (float) juce::jlimit (0.06, 16.0, std::sqrt (ip / op)) : 1.0f);
            meters.momentary = outMeter.momentary;   meters.shortTerm = outMeter.shortTerm; meters.integrated = outMeter.integrated;
            meters.lra = outMeter.lra;               meters.tpMax = toDb (outMeter.tpMax);  meters.tpRecent = outMeter.truePeakRecentDb();
            meters.rms = outMeter.rmsDb;             meters.correlation = outMeter.correlation; meters.inShort = inMeter.shortTerm;
            meters.ride = rideDb;                    meters.matchDb = toDb (matchSm.getTargetValue());
            meters.airDb = airGainDb;                meters.lowDb = lowGainDb;
        }
        if (pMatch->load() > 0.5f || matchSm.isSmoothing())
            for (int i = 0; i < n; ++i) { const float g = matchSm.getNextValue(); l[i] *= g; if (stereo) r[i] *= g; }

        float outPk[2] = { 0, 0 };
        for (int i = 0; i < n; ++i) { outPk[0] = juce::jmax (outPk[0], std::abs (l[i])); if (stereo) outPk[1] = juce::jmax (outPk[1], std::abs (r[i])); }

        const auto peakStore = [] (std::atomic<float>& a, float v) { if (v > a.load (std::memory_order_relaxed)) a.store (v, std::memory_order_relaxed); };
        peakStore (meters.inL, inPk[0]);  peakStore (meters.inR, stereo ? inPk[1] : inPk[0]);
        peakStore (meters.outL, outPk[0]); peakStore (meters.outR, stereo ? outPk[1] : outPk[0]);
        peakStore (meters.gr, -toDb (minGain));
        peakStore (meters.clip, clipIn > clipOut && clipOut > 0.0f ? toDb (clipIn) - toDb (clipOut) : 0.0f);

        if (editorsOpen.load (std::memory_order_relaxed) > 0)
        {
            hIn = juce::jmax (hIn, inPk[0], inPk[1]);
            hOut = juce::jmax (hOut, outPk[0], outPk[1]);
            hGr = juce::jmin (hGr, minGain);
            strideCount += n;
            if (strideCount >= stride)
            {
                strideCount = 0;
                int s1, n1, s2, n2;
                historyFifo.prepareToWrite (1, s1, n1, s2, n2);
                if (n1 > 0) { history[(size_t) s1] = { toDb (hIn), toDb (hOut), toDb (hGr), outMeter.shortTerm }; historyFifo.finishedWrite (1); }
                hIn = hOut = 0; hGr = 1;
            }
        }
    }

    for (int c = numCh; c < getTotalNumOutputChannels() && c < buffer.getNumChannels(); ++c)
        buffer.clear (c, 0, total);
}

// ---- Programs ---------------------------------------------------------------
int EEzyLProcessor::getNumPrograms() { return (int) presets().size(); }

const juce::String EEzyLProcessor::getProgramName (int index)
{
    return juce::isPositiveAndBelow (index, getNumPrograms()) ? juce::String (presets()[(size_t) index].name) : juce::String();
}

void EEzyLProcessor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, getNumPrograms())) return;
    const auto set = [this] (const char* pid, float value)
    {
        if (auto* p = apvts.getParameter (pid)) p->setValueNotifyingHost (p->convertTo0to1 (value));
    };
    const auto& p = presets()[(size_t) index];
    set (id::style, (float) p.style);    set (id::gain, p.gain);           set (id::ceiling, p.ceiling);   set (id::truePeak, 1.0f);
    set (id::attack, p.attack);          set (id::autoAttack, p.autoAttack ? 1.0f : 0.0f);
    set (id::release, p.release);        set (id::autoRelease, p.autoRelease ? 1.0f : 0.0f);
    set (id::link, p.link);              set (id::mode, (float) p.mode);   set (id::side, p.side);
    set (id::clipAmt, p.clip);           set (id::clipType, (float) p.clipType);
    set (id::satType, (float) p.satType); set (id::satAmt, p.sat);
    set (id::air, p.air);                set (id::low, p.low);             set (id::width, p.width);       set (id::monoBass, p.monoBass);
    set (id::target, (float) p.target);  set (id::ride, 0.0f);             set (id::delta, 0.0f);          set (id::match, 0.0f);
    currentProgram = index;
}

// ---- State ------------------------------------------------------------------
void EEzyLProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram.load(), nullptr);
    state.setProperty ("easy", easyMode.load(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void EEzyLProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;
    auto tree = juce::ValueTree::fromXml (*xml);
    currentProgram = juce::jlimit (0, getNumPrograms() - 1, (int) tree.getProperty ("program", 0));
    easyMode = (bool) tree.getProperty ("easy", true);
    apvts.replaceState (tree);
}

juce::AudioProcessorEditor* EEzyLProcessor::createEditor() { return new EEzyLEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new EEzyLProcessor(); }
