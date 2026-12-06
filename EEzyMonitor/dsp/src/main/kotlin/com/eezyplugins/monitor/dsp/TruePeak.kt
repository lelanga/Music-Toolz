package com.eezyplugins.monitor.dsp

import kotlin.math.PI
import kotlin.math.abs
import kotlin.math.sin
import kotlin.math.sqrt

/**
 * 4x oversampling true-peak detector (ITU-R BS.1770 Annex 2). Polyphase Kaiser-windowed sinc
 * interpolator, [TAPS] taps per phase. Allocation-free after construction.
 */
class TruePeakDetector {
    private val history = DoubleArray(TAPS)
    private var pos = 0

    /** Feeds one sample, returns the largest absolute value among the 4 interpolated points. */
    fun process(x: Double): Double {
        pos = if (pos == 0) TAPS - 1 else pos - 1
        history[pos] = x
        var peak = 0.0
        for (p in 0 until PHASES) {
            val h = COEFFS[p]
            var acc = 0.0
            var idx = pos
            for (j in 0 until TAPS) {
                acc += history[idx] * h[j]
                idx++
                if (idx == TAPS) idx = 0
            }
            val a = abs(acc)
            if (a > peak) peak = a
        }
        return peak
    }

    fun reset() { history.fill(0.0); pos = 0 }

    companion object {
        const val PHASES = 4
        const val TAPS = 24
        private const val BETA = 7.0

        /** COEFFS[p][j] multiplies x[n-j] to estimate x at time n - TAPS/2 + p/4. */
        private val COEFFS: Array<DoubleArray> = Array(PHASES) { p ->
            val half = TAPS / 2.0
            val c = DoubleArray(TAPS) { j ->
                val t = j - half + p.toDouble() / PHASES
                sinc(t) * kaiser(t, half)
            }
            val sum = c.sum()
            for (j in c.indices) c[j] /= sum
            c
        }

        private fun sinc(t: Double): Double = if (abs(t) < 1e-12) 1.0 else sin(PI * t) / (PI * t)

        private fun kaiser(t: Double, half: Double): Double {
            val r = t / half
            if (abs(r) >= 1.0) return 0.0
            return besselI0(BETA * sqrt(1.0 - r * r)) / besselI0(BETA)
        }

        private fun besselI0(x: Double): Double {
            var sum = 1.0
            var term = 1.0
            val q = x * x / 4.0
            var k = 1
            while (term > 1e-12 * sum) {
                term *= q / (k.toDouble() * k)
                sum += term
                k++
            }
            return sum
        }
    }
}
