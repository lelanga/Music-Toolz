package com.eezyplugins.monitor.dsp

import kotlin.math.abs
import kotlin.math.exp
import kotlin.math.max
import kotlin.math.roundToInt
import kotlin.math.sqrt

/** Immutable reading published every 100 ms. Levels are LUFS / dBFS / dBTP; -inf means "no signal". */
class MeterSnapshot(
    val sampleRate: Int,
    val channels: Int,
    val segments: Long,
    val momentary: Double,
    val shortTerm: Double,
    val integrated: Double,
    val lra: Double,
    val lraLow: Double,
    val lraHigh: Double,
    val maxMomentary: Double,
    val maxShortTerm: Double,
    val truePeakMax: Double,
    val samplePeakMax: Double,
    /** Max true peak of the last 3 s, used for PSR. */
    val truePeakRecent: Double,
    val channelPeak: DoubleArray,
    val channelTruePeak: DoubleArray,
    val channelTruePeakMax: DoubleArray,
    val channelRms: DoubleArray,
    val correlation: Double,
    val balanceDb: Double,
    val dcOffset: DoubleArray,
    val clipEvents: Int,
) {
    val seconds: Double get() = segments / 10.0
    /** Peak-to-loudness ratio (true peak max minus integrated). */
    val plr: Double get() = truePeakMax - integrated
    /** Peak-to-short-term-loudness ratio, a live "how squashed is it" reading. */
    val psr: Double get() = truePeakRecent - shortTerm
    /** EBU Tech 3342 flags LRA as unreliable for the first minute. */
    val lraStable: Boolean get() = segments >= 600

    companion object {
        fun empty(sampleRate: Int, channels: Int): MeterSnapshot {
            val ninf = Double.NEGATIVE_INFINITY
            fun arr() = DoubleArray(channels) { ninf }
            return MeterSnapshot(
                sampleRate, channels, 0, ninf, ninf, ninf, 0.0, ninf, ninf, ninf, ninf, ninf, ninf, ninf,
                arr(), arr(), arr(), arr(), 0.0, 0.0, DoubleArray(channels), 0,
            )
        }
    }
}

/**
 * BS.1770-5 / EBU R128 loudness meter for 1..16 channels of interleaved float audio.
 *
 * Threading: [process] runs on one audio/worker thread and never allocates per sample.
 * Readers on other threads use [snapshot] (volatile, swapped every 100 ms), [copyHistory],
 * [copyScope] and [copySpectrumInput]; the ring buffers may tear by a sample or two, which is
 * harmless for drawing. [requestReset] is safe from any thread.
 */
class LoudnessMeter(
    val sampleRate: Int,
    val channels: Int,
    monoAsDualMono: Boolean = false,
    historySeconds: Int = 3600,
) {
    init {
        require(sampleRate in 8000..768000) { "unsupported sample rate $sampleRate" }
    }

    private val weights = ChannelLayout.weights(channels, monoAsDualMono)
    private val kFilters = Array(channels) { KWeighting(sampleRate) }
    private val truePeaks = Array(channels) { TruePeakDetector() }
    private val segLen = max(1, (sampleRate / 10.0).roundToInt())

    // Current 100 ms segment accumulators.
    private var segPos = 0
    private val segSquares = DoubleArray(channels)
    private val segRawSquares = DoubleArray(channels)
    private val segPeak = DoubleArray(channels)
    private val segTp = DoubleArray(channels)
    private val segSum = DoubleArray(channels)
    private var segLR = 0.0

    // Last 30 segments (3 s) of weighted energy and true peak.
    private val energyRing = DoubleArray(30)
    private val tpRing = DoubleArray(30)
    private var segments = 0L

    private val integratedHist = LoudnessHistogram()
    private val shortTermHist = LoudnessHistogram()
    private var maxM = Double.NEGATIVE_INFINITY
    private var maxS = Double.NEGATIVE_INFINITY
    private var tpMax = 0.0
    private var spMax = 0.0
    private val chTpMax = DoubleArray(channels)
    private var clipRun = IntArray(channels)
    private var clipEvents = 0

    // Smoothed stereo correlation (~300 ms) and DC (~1 s).
    private var sLL = 0.0
    private var sRR = 0.0
    private var sLR = 0.0
    private val corrAlpha = 1.0 - exp(-0.1 / 0.3)
    private val dc = DoubleArray(channels)
    private val dcAlpha = 1.0 - exp(-0.1 / 1.0)

    // History at 10 Hz for graphs.
    private val historyCap = max(600, historySeconds * 10)
    private val histM = FloatArray(historyCap)
    private val histS = FloatArray(historyCap)

    // Scope (L/R pairs) and spectrum input (mono mix) rings.
    private val scope = FloatArray(SCOPE_PAIRS * 2)
    @Volatile private var scopePos = 0
    private val spec = FloatArray(SPECTRUM_RING)
    @Volatile private var specPos = 0

    @Volatile private var resetRequested = false
    @Volatile var snapshot: MeterSnapshot = MeterSnapshot.empty(sampleRate, channels)
        private set

    /** Linear gain applied before measuring (calibration / input trim). */
    @Volatile var inputGain: Double = 1.0

    fun requestReset() { resetRequested = true }

    /** Processes [frames] frames of interleaved audio starting at [offset]. */
    fun process(buffer: FloatArray, frames: Int, offset: Int = 0) {
        require(frames >= 0 && offset >= 0 && offset + frames * channels <= buffer.size) { "buffer too small" }
        if (resetRequested) doReset()
        val g = inputGain
        var i = offset
        repeat(frames) {
            var mono = 0.0
            for (c in 0 until channels) {
                val x = buffer[i + c] * g
                val a = abs(x)
                if (a > segPeak[c]) segPeak[c] = a
                if (a >= CLIP_LEVEL) {
                    clipRun[c]++
                    if (clipRun[c] == CLIP_RUN) clipEvents++
                } else clipRun[c] = 0
                segSum[c] += x
                segRawSquares[c] += x * x
                val y = kFilters[c].process(x)
                segSquares[c] += y * y
                val tp = truePeaks[c].process(x)
                if (tp > segTp[c]) segTp[c] = tp
                mono += x
            }
            if (channels >= 2) {
                val l = buffer[i] * g
                val r = buffer[i + 1] * g
                segLR += l * r
                val sp = scopePos
                scope[sp] = l.toFloat()
                scope[sp + 1] = r.toFloat()
                scopePos = if (sp + 2 >= scope.size) 0 else sp + 2
            }
            val p = specPos
            spec[p] = (mono / channels).toFloat()
            specPos = if (p + 1 >= spec.size) 0 else p + 1
            i += channels
            if (++segPos == segLen) endSegment()
        }
    }

    private fun endSegment() {
        var energy = 0.0
        val chPeak = DoubleArray(channels)
        val chTp = DoubleArray(channels)
        val chRms = DoubleArray(channels)
        var segTpMax = 0.0
        for (c in 0 until channels) {
            energy += weights[c] * segSquares[c] / segLen
            chPeak[c] = Loudness.dbfs(segPeak[c])
            chTp[c] = Loudness.dbfs(segTp[c])
            chRms[c] = Loudness.dbfs(sqrt(segRawSquares[c] / segLen))
            if (segTp[c] > chTpMax[c]) chTpMax[c] = segTp[c]
            if (segTp[c] > segTpMax) segTpMax = segTp[c]
            if (segPeak[c] > spMax) spMax = segPeak[c]
            dc[c] += dcAlpha * (segSum[c] / segLen - dc[c])
        }
        if (segTpMax > tpMax) tpMax = segTpMax

        val slot = (segments % 30).toInt()
        energyRing[slot] = energy
        tpRing[slot] = segTpMax
        segments++

        var momentary = Double.NEGATIVE_INFINITY
        var shortTerm = Double.NEGATIVE_INFINITY
        if (segments >= 4) {
            var e = 0.0
            for (k in 0 until 4) e += energyRing[((segments - 1 - k) % 30).toInt()]
            e /= 4
            momentary = Loudness.lufs(e)
            integratedHist.add(e)
            if (momentary > maxM) maxM = momentary
        }
        if (segments >= 30) {
            val e = energyRing.average()
            shortTerm = Loudness.lufs(e)
            shortTermHist.add(e)
            if (shortTerm > maxS) maxS = shortTerm
        }
        var tpRecent = 0.0
        for (v in tpRing) if (v > tpRecent) tpRecent = v

        var correlation = 0.0
        var balance = 0.0
        if (channels >= 2) {
            sLL += corrAlpha * (segRawSquares[0] - sLL)
            sRR += corrAlpha * (segRawSquares[1] - sRR)
            sLR += corrAlpha * (segLR - sLR)
            val den = sqrt(sLL * sRR)
            correlation = if (den > 1e-12) (sLR / den).coerceIn(-1.0, 1.0) else 0.0
            balance = if (sLL > 1e-12 && sRR > 1e-12) 10.0 * kotlin.math.log10(sLL / sRR) else 0.0
        }

        val h = ((segments - 1) % historyCap).toInt()
        histM[h] = momentary.toFloat()
        histS[h] = shortTerm.toFloat()

        val (lra, lraLow, lraHigh) = shortTermHist.loudnessRange()
        snapshot = MeterSnapshot(
            sampleRate, channels, segments, momentary, shortTerm, integratedHist.gatedLoudness(),
            lra, lraLow, lraHigh, maxM, maxS, Loudness.dbfs(tpMax), Loudness.dbfs(spMax),
            Loudness.dbfs(tpRecent), chPeak, chTp, DoubleArray(channels) { Loudness.dbfs(chTpMax[it]) },
            chRms, correlation, balance, dc.copyOf(), clipEvents,
        )

        segPos = 0
        segSquares.fill(0.0)
        segRawSquares.fill(0.0)
        segPeak.fill(0.0)
        segTp.fill(0.0)
        segSum.fill(0.0)
        segLR = 0.0
    }

    private fun doReset() {
        resetRequested = false
        kFilters.forEach { it.reset() }
        truePeaks.forEach { it.reset() }
        segPos = 0
        segSquares.fill(0.0); segRawSquares.fill(0.0); segPeak.fill(0.0); segTp.fill(0.0); segSum.fill(0.0)
        segLR = 0.0
        energyRing.fill(0.0); tpRing.fill(0.0)
        segments = 0
        integratedHist.clear(); shortTermHist.clear()
        maxM = Double.NEGATIVE_INFINITY; maxS = Double.NEGATIVE_INFINITY
        tpMax = 0.0; spMax = 0.0; chTpMax.fill(0.0); clipRun.fill(0); clipEvents = 0
        sLL = 0.0; sRR = 0.0; sLR = 0.0; dc.fill(0.0)
        snapshot = MeterSnapshot.empty(sampleRate, channels)
    }

    /**
     * Copies up to [count] most recent history points (oldest first) into [m] and [s]
     * (momentary / short-term LUFS, -inf when not yet valid). Returns the number copied.
     */
    fun copyHistory(count: Int, m: FloatArray, s: FloatArray): Int {
        val total = snapshot.segments
        val n = minOf(count.toLong(), total, historyCap.toLong(), m.size.toLong(), s.size.toLong()).toInt()
        for (k in 0 until n) {
            val idx = ((total - n + k) % historyCap).toInt()
            m[k] = histM[idx]
            s[k] = histS[idx]
        }
        return n
    }

    /** Copies the latest [SCOPE_PAIRS] L/R pairs (interleaved, oldest first) into [out]. */
    fun copyScope(out: FloatArray): Int {
        if (channels < 2) return 0
        val n = minOf(out.size, scope.size)
        val start = scopePos
        for (k in 0 until n) out[k] = scope[(start + k) % scope.size]
        return n / 2
    }

    /** Copies the latest mono-mix samples (oldest first) into [out]. */
    fun copySpectrumInput(out: FloatArray): Int {
        val n = minOf(out.size, spec.size)
        val start = (specPos - n + spec.size) % spec.size
        for (k in 0 until n) out[k] = spec[(start + k) % spec.size]
        return n
    }

    companion object {
        const val SCOPE_PAIRS = 2048
        const val SPECTRUM_RING = 8192
        private const val CLIP_LEVEL = 0.9999
        private const val CLIP_RUN = 3
    }
}
