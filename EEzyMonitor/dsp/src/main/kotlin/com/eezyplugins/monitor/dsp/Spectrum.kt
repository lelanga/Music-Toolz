package com.eezyplugins.monitor.dsp

import kotlin.math.PI
import kotlin.math.cos
import kotlin.math.ln
import kotlin.math.log10
import kotlin.math.max
import kotlin.math.min
import kotlin.math.pow
import kotlin.math.sin

/** In-place iterative radix-2 FFT. [size] must be a power of two. */
class Fft(val size: Int) {
    init { require(size >= 2 && size and (size - 1) == 0) { "FFT size must be a power of two" } }

    private val cosT = DoubleArray(size / 2) { cos(2 * PI * it / size) }
    private val sinT = DoubleArray(size / 2) { -sin(2 * PI * it / size) }
    private val rev = IntArray(size).also { r ->
        val bits = Integer.numberOfTrailingZeros(size)
        for (i in 0 until size) r[i] = Integer.reverse(i) ushr (32 - bits)
    }

    fun transform(re: DoubleArray, im: DoubleArray) {
        require(re.size == size && im.size == size)
        for (i in 0 until size) {
            val j = rev[i]
            if (j > i) {
                var t = re[i]; re[i] = re[j]; re[j] = t
                t = im[i]; im[i] = im[j]; im[j] = t
            }
        }
        var len = 2
        while (len <= size) {
            val half = len / 2
            val step = size / len
            var i = 0
            while (i < size) {
                for (k in 0 until half) {
                    val wr = cosT[k * step]
                    val wi = sinT[k * step]
                    val a = i + k
                    val b = a + half
                    val xr = re[b] * wr - im[b] * wi
                    val xi = re[b] * wi + im[b] * wr
                    re[b] = re[a] - xr; im[b] = im[a] - xi
                    re[a] += xr; im[a] += xi
                }
                i += len
            }
            len *= 2
        }
    }
}

/**
 * Log-frequency spectrum for display: Hann-windowed FFT folded into [bands] log-spaced bands
 * between [minHz] and [maxHz]. Output in dBFS (a full-scale sine reads about 0 dB).
 * Not thread-safe; use one instance per drawing thread.
 */
class SpectrumAnalyzer(val fftSize: Int = 4096, val bands: Int = 96, val minHz: Double = 20.0, val maxHz: Double = 20000.0) {
    private val fft = Fft(fftSize)
    private val window = DoubleArray(fftSize) { 0.5 - 0.5 * cos(2 * PI * it / (fftSize - 1)) }
    private val windowGain = window.sum() / 2.0
    private val re = DoubleArray(fftSize)
    private val im = DoubleArray(fftSize)
    private val power = DoubleArray(fftSize / 2)

    /** Centre frequency of each band. */
    fun bandCentres(): DoubleArray = DoubleArray(bands) { minHz * (maxHz / minHz).pow((it + 0.5) / bands) }

    /** Analyzes the first [fftSize] samples of [input] into [out] (size >= [bands]). */
    fun analyze(input: FloatArray, sampleRate: Int, out: FloatArray) {
        require(input.size >= fftSize && out.size >= bands)
        for (i in 0 until fftSize) { re[i] = input[i] * window[i]; im[i] = 0.0 }
        fft.transform(re, im)
        for (k in power.indices) power[k] = (re[k] * re[k] + im[k] * im[k]) / (windowGain * windowGain)
        val binHz = sampleRate.toDouble() / fftSize
        val top = min(maxHz, sampleRate / 2.0)
        val ratio = ln(maxHz / minHz)
        for (b in 0 until bands) {
            val f0 = minHz * kotlin.math.exp(ratio * b / bands)
            val f1 = minHz * kotlin.math.exp(ratio * (b + 1) / bands)
            if (f0 >= top) { out[b] = -120f; continue }
            val k0 = max(1, (f0 / binHz).toInt())
            val k1 = min(power.size - 1, max(k0, (f1 / binHz).toInt()))
            var p = 0.0
            for (k in k0..k1) if (power[k] > p) p = power[k]
            out[b] = if (p > 1e-14) (10 * log10(p)).toFloat() else -120f
        }
    }
}
