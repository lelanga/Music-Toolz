package com.eezyplugins.monitor.dsp

import kotlin.math.log10
import kotlin.math.pow

object Loudness {
    /** BS.1770 loudness of a channel-weighted mean-square energy. */
    fun lufs(energy: Double): Double =
        if (energy <= 0.0) Double.NEGATIVE_INFINITY else -0.691 + 10.0 * log10(energy)

    fun dbfs(linear: Double): Double =
        if (linear <= 0.0) Double.NEGATIVE_INFINITY else 20.0 * log10(linear)

    fun gain(db: Double): Double = 10.0.pow(db / 20.0)
}

/** BS.1770 channel weights for common layouts (Android / SMPTE channel order). */
object ChannelLayout {
    /**
     * 1 = mono, 2 = L R, 6 = L R C LFE Ls Rs (5.1), 8 = L R C LFE Ls Rs Lb Rb (7.1).
     * LFE is excluded, surrounds weigh 1.41. Other counts weigh every channel 1.
     * [monoAsDualMono] counts a mono signal as if played on two speakers (+3 LU).
     */
    fun weights(channels: Int, monoAsDualMono: Boolean = false): DoubleArray {
        require(channels in 1..MAX_CHANNELS) { "unsupported channel count $channels" }
        val w = DoubleArray(channels) { 1.0 }
        if (channels == 1 && monoAsDualMono) w[0] = 2.0
        if (channels == 6 || channels == 8) {
            w[3] = 0.0
            for (i in 4 until channels) w[i] = 1.41
        }
        return w
    }

    fun labels(channels: Int): List<String> = when (channels) {
        1 -> listOf("M")
        2 -> listOf("L", "R")
        6 -> listOf("L", "R", "C", "LFE", "Ls", "Rs")
        8 -> listOf("L", "R", "C", "LFE", "Ls", "Rs", "Lb", "Rb")
        else -> List(channels) { "${it + 1}" }
    }

    const val MAX_CHANNELS = 16
}
