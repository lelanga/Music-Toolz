package com.eezyplugins.monitor.dsp

import kotlin.math.PI
import kotlin.math.abs
import kotlin.math.pow
import kotlin.math.sin
import kotlin.test.Test
import kotlin.test.assertEquals
import kotlin.test.assertTrue

/** Reference cases from EBU Tech 3341 (loudness) and Tech 3342 (LRA), synthesized in code. */
class LoudnessMeterTest {

    /** Sine segments: list of (seconds, dBFS per channel). */
    private fun run(
        fs: Int,
        segments: List<Pair<Double, DoubleArray>>,
        freq: Double = 1000.0,
        meter: LoudnessMeter = LoudnessMeter(fs, segments.first().second.size),
    ): LoudnessMeter {
        val ch = meter.channels
        val block = 1024
        val buf = FloatArray(block * ch)
        var n = 0L
        for ((sec, levels) in segments) {
            val amps = levels.map { if (it.isFinite()) 10.0.pow(it / 20.0) else 0.0 }
            var left = (sec * fs).toLong()
            while (left > 0) {
                val frames = minOf(block.toLong(), left).toInt()
                for (i in 0 until frames) {
                    val s = sin(2 * PI * freq * (n + i) / fs)
                    for (c in 0 until ch) buf[i * ch + c] = (amps[c] * s).toFloat()
                }
                meter.process(buf, frames)
                n += frames; left -= frames
            }
        }
        return meter
    }

    private fun st(db: Double) = doubleArrayOf(db, db)

    @Test fun tech3341_case1_minus23() {
        for (fs in listOf(44100, 48000, 96000)) {
            val s = run(fs, listOf(20.0 to st(-23.0))).snapshot
            assertEquals(-23.0, s.momentary, 0.1, "M @$fs")
            assertEquals(-23.0, s.shortTerm, 0.1, "S @$fs")
            assertEquals(-23.0, s.integrated, 0.1, "I @$fs")
        }
    }

    @Test fun tech3341_case2_minus33() {
        val s = run(48000, listOf(20.0 to st(-33.0))).snapshot
        assertEquals(-33.0, s.integrated, 0.1)
        assertEquals(-33.0, s.shortTerm, 0.1)
    }

    @Test fun tech3341_case3_relativeGate() {
        val s = run(48000, listOf(10.0 to st(-36.0), 60.0 to st(-23.0), 10.0 to st(-36.0))).snapshot
        assertEquals(-23.0, s.integrated, 0.1)
    }

    @Test fun tech3341_case4_absoluteGate() {
        val s = run(48000, listOf(10.0 to st(-72.0), 10.0 to st(-36.0), 60.0 to st(-23.0), 10.0 to st(-36.0), 10.0 to st(-72.0))).snapshot
        assertEquals(-23.0, s.integrated, 0.1)
    }

    @Test fun tech3341_case5_levelSteps() {
        val s = run(48000, listOf(20.0 to st(-26.0), 20.1 to st(-20.0), 20.0 to st(-26.0))).snapshot
        assertEquals(-23.0, s.integrated, 0.1)
    }

    @Test fun tech3341_case6_fivePointOne() {
        val levels = doubleArrayOf(-28.0, -28.0, -24.0, Double.NEGATIVE_INFINITY, -30.0, -30.0)
        val s = run(48000, listOf(20.0 to levels)).snapshot
        assertEquals(-23.0, s.integrated, 0.1)
    }

    @Test fun tech3342_lraCases() {
        val cases = listOf(
            listOf(20.0 to st(-20.0), 20.0 to st(-30.0)) to 10.0,
            listOf(20.0 to st(-20.0), 20.0 to st(-15.0)) to 5.0,
            listOf(20.0 to st(-40.0), 20.0 to st(-20.0)) to 20.0,
            listOf(20.0 to st(-50.0), 20.0 to st(-35.0), 20.0 to st(-20.0), 20.0 to st(-35.0), 20.0 to st(-50.0)) to 15.0,
        )
        for ((segs, expected) in cases) {
            val s = run(48000, segs).snapshot
            assertEquals(expected, s.lra, 1.0, "LRA case expecting $expected")
        }
    }

    @Test fun monoAndDualMono() {
        val mono = run(48000, listOf(10.0 to doubleArrayOf(-20.0))).snapshot
        assertEquals(-23.0, mono.integrated, 0.1) // mono: 3 LU below stereo
        val dual = run(48000, listOf(10.0 to doubleArrayOf(-20.0)), meter = LoudnessMeter(48000, 1, monoAsDualMono = true)).snapshot
        assertEquals(-20.0, dual.integrated, 0.1)
    }

    @Test fun truePeak_interSamplePeak() {
        // fs/4 sine with 45 degree phase: samples hit 0.707 of the real peak.
        val fs = 48000
        val m = LoudnessMeter(fs, 2)
        val amp = 0.5
        val n = fs * 2
        val buf = FloatArray(n * 2)
        for (i in 0 until n) {
            val v = (amp * sin(2 * PI * i / 4 + PI / 4)).toFloat()
            buf[2 * i] = v; buf[2 * i + 1] = v
        }
        m.process(buf, n)
        val s = m.snapshot
        val expected = 20 * kotlin.math.log10(amp)
        assertEquals(expected - 3.01, s.samplePeakMax, 0.05)
        assertTrue(s.truePeakMax in (expected - 0.4)..(expected + 0.2), "TP ${s.truePeakMax} vs $expected")
    }

    @Test fun truePeak_sweepWithinTolerance() {
        // Tech 3341 tolerance +0.2/-0.4 dB. A 50 ms fade-in avoids the onset overshoot any
        // band-limited interpolator (and any real converter) shows on a hard-switched tone.
        val fs = 48000
        val amp = 10.0.pow(-6.0 / 20)
        for (f in listOf(100.0, 997.0, 5000.0, 10000.0, 15000.0, 19000.0)) {
            val m = LoudnessMeter(fs, 1)
            val n = fs
            val fade = fs / 20
            val buf = FloatArray(n) { i -> (amp * minOf(1.0, i.toDouble() / fade) * sin(2 * PI * f * i / fs + 0.3)).toFloat() }
            m.process(buf, n)
            val tp = m.snapshot.truePeakMax
            assertTrue(tp in -6.4..-5.8, "TP at $f Hz = $tp")
        }
    }

    @Test fun kWeightingIsFlatNear1kAndCutsLows() {
        val k = run(48000, listOf(5.0 to st(-20.0)), freq = 997.0).snapshot.shortTerm
        val low = run(48000, listOf(5.0 to st(-20.0)), freq = 20.0).snapshot.shortTerm
        val high = run(48000, listOf(5.0 to st(-20.0)), freq = 10000.0).snapshot.shortTerm
        assertEquals(-20.0, k, 0.15) // -0.691 offset compensates the ~+0.69 dB gain at 1 kHz
        assertTrue(k - low > 10, "20 Hz should be strongly attenuated, got ${k - low}")
        assertTrue(high - k in 3.0..4.5, "10 kHz shelf ~ +4 dB, got ${high - k}")
    }

    @Test fun correlationPhaseAndBalance() {
        val m = LoudnessMeter(48000, 2)
        val n = 48000
        val buf = FloatArray(n * 2)
        for (i in 0 until n) { val v = (0.3 * sin(2 * PI * 440 * i / 48000)).toFloat(); buf[2 * i] = v; buf[2 * i + 1] = -v }
        m.process(buf, n)
        assertTrue(m.snapshot.correlation < -0.95, "inverted -> -1, got ${m.snapshot.correlation}")
        for (i in 0 until n) { val v = (0.3 * sin(2 * PI * 440 * i / 48000)).toFloat(); buf[2 * i] = v; buf[2 * i + 1] = v * 0.5f }
        m.requestReset()
        m.process(buf, n)
        assertTrue(m.snapshot.correlation > 0.95)
        assertEquals(6.02, m.snapshot.balanceDb, 0.2)
    }

    @Test fun resetClearsEverything() {
        val m = run(48000, listOf(5.0 to st(-10.0)))
        m.requestReset()
        m.process(FloatArray(2 * 10), 10)
        val s = m.snapshot
        assertEquals(0L, s.segments)
        assertTrue(!s.integrated.isFinite())
    }

    @Test fun silenceIsMinusInfinity() {
        val s = run(48000, listOf(5.0 to st(Double.NEGATIVE_INFINITY))).snapshot
        assertTrue(s.integrated == Double.NEGATIVE_INFINITY && s.momentary == Double.NEGATIVE_INFINITY)
    }

    @Test fun historyAndRings() {
        val m = run(48000, listOf(5.0 to st(-23.0)))
        val a = FloatArray(100); val b = FloatArray(100)
        assertEquals(50, m.copyHistory(100, a, b))
        assertEquals(-23.0, a[49].toDouble(), 0.1)
        val scope = FloatArray(LoudnessMeter.SCOPE_PAIRS * 2)
        assertEquals(LoudnessMeter.SCOPE_PAIRS, m.copyScope(scope))
        val spec = FloatArray(4096)
        assertEquals(4096, m.copySpectrumInput(spec))
        assertTrue(spec.maxOrNull()!! > 0.05f)
    }

    @Test fun clipDetection() {
        val m = LoudnessMeter(48000, 2)
        val buf = FloatArray(2 * 4800) { if ((it / 2) % 100 < 5) 1f else 0f }
        m.process(buf, 4800)
        assertTrue(m.snapshot.clipEvents > 0)
    }

    @Test fun cpuBudget() {
        val fs = 48000
        val m = LoudnessMeter(fs, 2)
        val buf = FloatArray(1024 * 2) { (sin(it * 0.01) * 0.3).toFloat() }
        repeat(500) { m.process(buf, 1024) } // warm-up
        val seconds = 60
        val blocks = fs * seconds / 1024
        val t0 = System.nanoTime()
        repeat(blocks) { m.process(buf, 1024) }
        val ms = (System.nanoTime() - t0) / 1e6
        val pct = ms / (seconds * 1000.0) * 100
        println("CPU: %.2f%% of one core for 48 kHz stereo (%.0f ms for %d s audio)".format(pct, ms, seconds))
        assertTrue(pct < 10.0, "meter too slow: $pct%")
    }

    @Test fun fftFindsTone() {
        val an = SpectrumAnalyzer(4096, 96)
        val x = FloatArray(4096) { sin(2 * PI * 1000 * it / 48000).toFloat() }
        val out = FloatArray(96)
        an.analyze(x, 48000, out)
        val centres = an.bandCentres()
        val peak = out.indices.maxBy { out[it] }
        assertTrue(abs(centres[peak] - 1000) / 1000 < 0.1, "peak at ${centres[peak]}")
        assertEquals(0.0, out[peak].toDouble(), 1.5)
    }

    @Test fun demoSignalIsMusicalLoudness() {
        val fs = 48000
        val m = LoudnessMeter(fs, 2)
        val d = DemoSignal(fs)
        val buf = FloatArray(2 * 1024)
        repeat(fs * 30 / 1024) { d.render(buf, 1024); m.process(buf, 1024) }
        val s = m.snapshot
        println("Demo: I=%.1f LRA=%.1f TP=%.1f".format(s.integrated, s.lra, s.truePeakMax))
        assertTrue(s.integrated in -20.0..-8.0)
    }
}
