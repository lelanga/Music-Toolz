package com.eezyplugins.monitor.dsp

import kotlin.math.PI
import kotlin.math.exp
import kotlin.math.sin
import kotlin.math.tanh

/**
 * Deterministic music-like stereo test program (kick, bass, chords, hats, a quiet bridge) so the
 * meters can be explored without a microphone. Original synthesis, roughly -14 LUFS.
 */
class DemoSignal(private val sampleRate: Int) {
    private var n = 0L
    private var seed = 0x2545F491
    private var hpState = 0.0
    private val chord = doubleArrayOf(220.0, 277.18, 329.63, 415.30)

    /** Fills [frames] stereo frames (interleaved) into [out]. */
    fun render(out: FloatArray, frames: Int) {
        val fs = sampleRate.toDouble()
        val beat = 60.0 / 120.0
        for (i in 0 until frames) {
            val t = n / fs
            val bar = (t / (beat * 4)).toInt()
            val section = if (bar % 16 in 12..15) 0.35 else 1.0
            val tb = t % beat
            val kick = sin(2 * PI * (45.0 * tb + 60.0 * (1 - exp(-tb * 30)) / 30.0)) * exp(-tb * 9) * 0.9
            val bassF = if (bar % 2 == 0) 55.0 else 61.74
            val bass = tanh(sin(2 * PI * bassF * t) * 2.0) * 0.28
            var pad = 0.0
            for ((k, f) in chord.withIndex()) pad += sin(2 * PI * f * t + k) * 0.06
            val panL = 0.5 + 0.4 * sin(2 * PI * 0.1 * t)
            seed = seed xor (seed shl 13); seed = seed xor (seed ushr 17); seed = seed xor (seed shl 5)
            val noise = (seed / 2147483648.0)
            val hp = noise - hpState; hpState = noise
            val th = (t + beat / 2) % (beat / 2)
            val hat = hp * exp(-th * 60) * 0.25
            val centre = (kick + bass) * section
            val l = (centre + pad * panL * 2 * section + hat * 0.8) * 0.85
            val r = (centre + pad * (1 - panL) * 2 * section + hat * 1.2) * 0.85
            out[2 * i] = (tanh(l) * 0.8).toFloat()
            out[2 * i + 1] = (tanh(r) * 0.8).toFloat()
            n++
        }
    }
}
