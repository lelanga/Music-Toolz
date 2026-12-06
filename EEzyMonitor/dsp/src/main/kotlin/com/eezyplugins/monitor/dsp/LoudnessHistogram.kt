package com.eezyplugins.monitor.dsp

import kotlin.math.floor

/**
 * Fixed-size histogram of block loudness (0.01 LU bins from -70 to +10 LUFS) that keeps the
 * exact energy sum per bin. Memory stays constant however long a session runs, and gating
 * costs O(bins) instead of O(blocks).
 */
class LoudnessHistogram {
    private val counts = LongArray(BINS)
    private val energies = DoubleArray(BINS)
    var total: Long = 0
        private set
    private var totalEnergy = 0.0

    /** Adds a block whose mean-square energy is [energy] (already channel-weighted). */
    fun add(energy: Double) {
        val l = Loudness.lufs(energy)
        if (l <= ABS_GATE) return
        val i = binOf(l)
        counts[i]++
        energies[i] += energy
        total++
        totalEnergy += energy
    }

    fun clear() { counts.fill(0); energies.fill(0.0); total = 0; totalEnergy = 0.0 }

    /** BS.1770 integrated loudness: absolute -70 gate, then relative gate [relGate] LU below. */
    fun gatedLoudness(relGate: Double = -10.0): Double {
        if (total == 0L) return Double.NEGATIVE_INFINITY
        val rel = Loudness.lufs(totalEnergy / total) + relGate
        var n = 0L
        var e = 0.0
        for (i in firstBinAbove(rel) until BINS) { n += counts[i]; e += energies[i] }
        return if (n == 0L) Double.NEGATIVE_INFINITY else Loudness.lufs(e / n)
    }

    /** EBU Tech 3342 loudness range: -20 LU relative gate, 10th to 95th percentile. */
    fun loudnessRange(): Triple<Double, Double, Double> {
        if (total == 0L) return Triple(0.0, Double.NEGATIVE_INFINITY, Double.NEGATIVE_INFINITY)
        val rel = Loudness.lufs(totalEnergy / total) - 20.0
        val start = firstBinAbove(rel)
        var n = 0L
        for (i in start until BINS) n += counts[i]
        if (n == 0L) return Triple(0.0, Double.NEGATIVE_INFINITY, Double.NEGATIVE_INFINITY)
        val low = percentile(start, n, 0.10)
        val high = percentile(start, n, 0.95)
        return Triple(high - low, low, high)
    }

    private fun percentile(start: Int, n: Long, p: Double): Double {
        val target = p * (n - 1)
        var cum = 0L
        for (i in start until BINS) {
            cum += counts[i]
            if (cum > target) return centre(i)
        }
        return centre(BINS - 1)
    }

    private fun firstBinAbove(level: Double): Int {
        // A bin counts when its centre lies above the gate (error at most half a bin, 0.005 LU).
        val i = floor((level - ABS_GATE) / STEP - 0.5).toInt() + 1
        return i.coerceIn(0, BINS)
    }

    companion object {
        const val ABS_GATE = -70.0
        const val STEP = 0.01
        const val BINS = 8000
        private fun binOf(l: Double): Int = floor((l - ABS_GATE) / STEP).toInt().coerceIn(0, BINS - 1)
        private fun centre(i: Int): Double = ABS_GATE + (i + 0.5) * STEP
    }
}
