package com.eezyplugins.monitor.dsp

import kotlin.math.PI
import kotlin.math.pow
import kotlin.math.tan

/** Direct-form-II-transposed biquad. a0 is normalised to 1. */
class Biquad(
    private val b0: Double, private val b1: Double, private val b2: Double,
    private val a1: Double, private val a2: Double,
) {
    private var z1 = 0.0
    private var z2 = 0.0

    fun process(x: Double): Double {
        val y = b0 * x + z1
        z1 = b1 * x - a1 * y + z2
        z2 = b2 * x - a2 * y
        return y
    }

    fun reset() { z1 = 0.0; z2 = 0.0 }
}

/**
 * ITU-R BS.1770 K-weighting: high-shelf "pre-filter" followed by the RLB high-pass.
 * Coefficients are derived for any sample rate from the analogue prototypes, so 44.1, 48, 96 kHz
 * (and the odd rates some phones and USB interfaces report) all match the 48 kHz reference.
 */
class KWeighting(sampleRate: Int) {
    private val shelf: Biquad
    private val highPass: Biquad

    init {
        require(sampleRate > 0) { "sampleRate must be > 0" }
        val fs = sampleRate.toDouble()

        var f0 = 1681.974450955533
        val gainDb = 3.999843853973347
        var q = 0.7071752369554196
        var k = tan(PI * f0 / fs)
        val vh = 10.0.pow(gainDb / 20.0)
        val vb = vh.pow(0.4996667741545416)
        var a0 = 1.0 + k / q + k * k
        shelf = Biquad(
            (vh + vb * k / q + k * k) / a0,
            2.0 * (k * k - vh) / a0,
            (vh - vb * k / q + k * k) / a0,
            2.0 * (k * k - 1.0) / a0,
            (1.0 - k / q + k * k) / a0,
        )

        f0 = 38.13547087602444
        q = 0.5003270373238773
        k = tan(PI * f0 / fs)
        a0 = 1.0 + k / q + k * k
        highPass = Biquad(1.0, -2.0, 1.0, 2.0 * (k * k - 1.0) / a0, (1.0 - k / q + k * k) / a0)
    }

    fun process(x: Double): Double = highPass.process(shelf.process(x))

    fun reset() { shelf.reset(); highPass.reset() }
}
