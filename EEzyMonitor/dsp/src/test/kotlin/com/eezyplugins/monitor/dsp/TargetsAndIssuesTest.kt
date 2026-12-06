package com.eezyplugins.monitor.dsp

import kotlin.test.Test
import kotlin.test.assertEquals
import kotlin.test.assertFalse
import kotlin.test.assertNotNull
import kotlin.test.assertTrue

class TargetsAndIssuesTest {
    private fun snap(
        seconds: Double, i: Double, tp: Double, corr: Double = 0.5, m: Double = i, clip: Int = 0, lra: Double = 5.0,
    ) = MeterSnapshot(
        48000, 2, (seconds * 10).toLong(), m, m, i, lra, i - 3, i + 2, m, m, tp, tp, tp,
        doubleArrayOf(-10.0, -10.0), doubleArrayOf(tp, tp), doubleArrayOf(tp, tp), doubleArrayOf(-20.0, -20.0),
        corr, 0.0, doubleArrayOf(0.0, 0.0), clip,
    )

    @Test fun targetIdsUnique() {
        assertEquals(LoudnessTarget.ALL.size, LoudnessTarget.ALL.map { it.id }.toSet().size)
        assertNotNull(LoudnessTarget.byId("ebu_r128"))
    }

    @Test fun normalizationPreview() {
        val yt = LoudnessTarget.byId("youtube")!!
        assertEquals(-4.0, Normalization.preview(yt, -10.0, -0.5)!!.gainDb, 1e-9)
        assertEquals(0.0, Normalization.preview(yt, -20.0, -6.0)!!.gainDb, 1e-9) // never turned up
        val sp = LoudnessTarget.byId("spotify")!!
        val p = Normalization.preview(sp, -20.0, -3.0)!!
        assertEquals(2.0, p.gainDb, 1e-9) // limited by -1 dBTP headroom
        assertTrue(p.limitedByPeak)
        assertEquals(6.0, Normalization.preview(sp, -20.0, -10.0)!!.gainDb, 1e-9)
    }

    @Test fun verdicts() {
        val ebu = LoudnessTarget.byId("ebu_r128")!!
        assertEquals(Verdict.PENDING, Compliance.verdict(snap(5.0, -23.0, -3.0), ebu))
        assertEquals(Verdict.PASS, Compliance.verdict(snap(60.0, -23.2, -3.0), ebu))
        assertEquals(Verdict.CLOSE, Compliance.verdict(snap(60.0, -23.8, -3.0), ebu))
        assertEquals(Verdict.FAIL, Compliance.verdict(snap(60.0, -20.0, -3.0), ebu))
        assertEquals(Verdict.FAIL, Compliance.verdict(snap(60.0, -23.0, -0.5), ebu))
    }

    @Test fun issueDetection() {
        val d = IssueDetector(LoudnessTarget.byId("spotify")!!)
        d.update(snap(30.0, -6.0, 0.3, clip = 2))
        val kinds = d.active.map { it.kind }.toSet()
        assertTrue(IssueKind.TRUE_PEAK_OVER in kinds)
        assertTrue(IssueKind.CLIPPING in kinds)
        assertTrue(IssueKind.TOO_LOUD in kinds)
        assertTrue(IssueKind.OVER_COMPRESSED in kinds)
        assertEquals(Severity.PROBLEM, d.active.first().severity)

        // Phase needs to persist for 1 s.
        val p = IssueDetector(LoudnessTarget.DEFAULT)
        for (k in 1..9) p.update(snap(k / 10.0, -14.0, -2.0, corr = -0.8))
        assertFalse(p.active.any { it.kind == IssueKind.PHASE })
        p.update(snap(1.0, -14.0, -2.0, corr = -0.8))
        assertTrue(p.active.any { it.kind == IssueKind.PHASE })
        assertTrue(p.log.isNotEmpty())
    }

    @Test fun reportFormats() {
        val s = SessionSummary.of(snap(65.0, -14.2, -1.3), 0L, "Mic, \"desk\"", LoudnessTarget.DEFAULT, emptyList())
        val text = Report.text(s)
        assertTrue("Integrated: -14.2 LUFS" in text)
        val csv = Report.csv(listOf(s)).lines()
        assertEquals(Report.CSV_HEADER, csv[0])
        assertTrue(csv[1].contains("\"Mic, \"\"desk\"\"\""))
        assertEquals("1:05", Report.clock(65.0))
    }
}
