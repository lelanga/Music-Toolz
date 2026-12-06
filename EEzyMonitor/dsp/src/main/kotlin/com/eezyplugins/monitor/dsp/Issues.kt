package com.eezyplugins.monitor.dsp

import kotlin.math.abs
import kotlin.math.min

enum class Severity { INFO, WARNING, PROBLEM }

enum class IssueKind {
    TRUE_PEAK_OVER, CLIPPING, TOO_LOUD, TOO_QUIET, PHASE, MONO, DC_OFFSET, IMBALANCE,
    OVER_COMPRESSED, LRA_WIDE, NO_SIGNAL, ROOM_NOISE,
}

data class Issue(val kind: IssueKind, val severity: Severity, val title: String, val advice: String)

data class IssueEvent(val atSeconds: Double, val issue: Issue)

enum class Verdict(val label: String) { PENDING("Measuring"), PASS("Pass"), CLOSE("Close"), FAIL("Fail") }

object Compliance {
    /** Pass/fail against [target]; needs [minSeconds] of measurement first. */
    fun verdict(s: MeterSnapshot, target: LoudnessTarget, minSeconds: Double = 10.0): Verdict {
        if (s.seconds < minSeconds || !s.integrated.isFinite()) return Verdict.PENDING
        if (s.truePeakMax > target.truePeakMax + 0.05) return Verdict.FAIL
        val off = abs(s.integrated - target.integrated)
        return when {
            off <= target.tolerance + 0.05 -> Verdict.PASS
            off <= target.tolerance * 2 + 0.05 -> Verdict.CLOSE
            else -> Verdict.FAIL
        }
    }
}

/**
 * Watches successive snapshots and reports problems a mix engineer would want to know about.
 * Conditions must persist for a while before they are flagged, so a single transient does not nag.
 * Not thread-safe: feed it from one thread.
 */
class IssueDetector(var target: LoudnessTarget, var microphoneInput: Boolean = false) {
    private var phaseRun = 0
    private var monoRun = 0
    private var imbalanceRun = 0
    private var silenceRun = 0
    private var lastSegments = -1L
    private var noiseFloor = Double.POSITIVE_INFINITY
    private val activeKinds = LinkedHashMap<IssueKind, Issue>()
    private val _log = ArrayList<IssueEvent>()

    val active: List<Issue> get() = activeKinds.values.sortedByDescending { it.severity }
    val log: List<IssueEvent> get() = _log

    fun reset() {
        phaseRun = 0; monoRun = 0; imbalanceRun = 0; silenceRun = 0; lastSegments = -1
        noiseFloor = Double.POSITIVE_INFINITY
        activeKinds.clear(); _log.clear()
    }

    /** Returns true when the active set changed. */
    fun update(s: MeterSnapshot): Boolean {
        if (s.segments == lastSegments) return false
        if (s.segments < lastSegments) reset()
        lastSegments = s.segments
        val found = LinkedHashMap<IssueKind, Issue>()
        val t = target
        val hasSignal = s.momentary.isFinite() && s.momentary > -60.0

        if (s.truePeakMax.isFinite() && s.truePeakMax > t.truePeakMax + 0.05) {
            found[IssueKind.TRUE_PEAK_OVER] = Issue(
                IssueKind.TRUE_PEAK_OVER, Severity.PROBLEM,
                "True peak %.1f dBTP is over the %.1f dBTP limit".format(s.truePeakMax, t.truePeakMax),
                "Set the limiter ceiling to %.1f dBTP or lower, with true-peak mode on.".format(t.truePeakMax),
            )
        }
        if (s.clipEvents > 0) {
            found[IssueKind.CLIPPING] = Issue(
                IssueKind.CLIPPING, Severity.PROBLEM, "Clipping detected (${s.clipEvents}x)",
                if (microphoneInput) "Lower the input level or move the phone away from the speaker." else "Lower the master level; the signal hits full scale.",
            )
        }
        if (s.seconds >= 10 && s.integrated.isFinite()) {
            val diff = s.integrated - t.integrated
            if (diff > t.tolerance) found[IssueKind.TOO_LOUD] = Issue(
                IssueKind.TOO_LOUD, Severity.WARNING, "%.1f LU louder than %s".format(diff, t.name),
                "Turn the program down by about %.1f dB.".format(diff),
            ) else if (diff < -t.tolerance) found[IssueKind.TOO_QUIET] = Issue(
                IssueKind.TOO_QUIET, Severity.WARNING, "%.1f LU quieter than %s".format(-diff, t.name),
                "Raise by about %.1f dB, keeping true peak under %.1f dBTP.".format(-diff, t.truePeakMax),
            )
        }
        if (s.channels >= 2 && hasSignal) {
            phaseRun = if (s.correlation < -0.3) phaseRun + 1 else 0
            monoRun = if (s.correlation > 0.995) monoRun + 1 else 0
            imbalanceRun = if (abs(s.balanceDb) > 3.0) imbalanceRun + 1 else 0
        } else { phaseRun = 0; monoRun = 0; imbalanceRun = 0 }
        if (phaseRun >= 10) found[IssueKind.PHASE] = Issue(
            IssueKind.PHASE, Severity.WARNING, "Out-of-phase stereo (correlation %.2f)".format(s.correlation),
            "Check polarity of one channel or wide stereo effects; it will cancel in mono.",
        )
        if (monoRun >= 50) found[IssueKind.MONO] = Issue(
            IssueKind.MONO, Severity.INFO, "Signal is mono", "Both channels carry the same audio.",
        )
        if (imbalanceRun >= 30) found[IssueKind.IMBALANCE] = Issue(
            IssueKind.IMBALANCE, Severity.WARNING,
            "Stereo balance leans %s by %.1f dB".format(if (s.balanceDb > 0) "left" else "right", abs(s.balanceDb)),
            "Check panning, or the phone position relative to the speakers.",
        )
        if (s.dcOffset.any { abs(it) > 0.01 }) found[IssueKind.DC_OFFSET] = Issue(
            IssueKind.DC_OFFSET, Severity.WARNING, "DC offset", "Apply a high-pass filter or DC removal.",
        )
        if (s.seconds >= 20 && s.integrated.isFinite() && s.plr < 7.0) found[IssueKind.OVER_COMPRESSED] = Issue(
            IssueKind.OVER_COMPRESSED, Severity.INFO, "Very dense master (PLR %.1f LU)".format(s.plr),
            "Streaming services turn loud masters down; easing the limiter can restore punch.",
        )
        val maxLra = t.maxLra
        if (maxLra != null && s.lraStable && s.lra > maxLra) found[IssueKind.LRA_WIDE] = Issue(
            IssueKind.LRA_WIDE, Severity.INFO, "Loudness range %.1f LU is wide for %s".format(s.lra, t.name),
            "Gentle compression or riding levels will keep it under %.0f LU.".format(maxLra),
        )
        silenceRun = if (!hasSignal) silenceRun + 1 else 0
        if (silenceRun >= 50) found[IssueKind.NO_SIGNAL] = Issue(
            IssueKind.NO_SIGNAL, Severity.WARNING, "No signal",
            if (microphoneInput) "Check the input selection and microphone permission." else "Check the source is playing.",
        )
        if (microphoneInput && s.shortTerm.isFinite()) {
            noiseFloor = min(noiseFloor, s.shortTerm)
            if (s.seconds >= 30 && s.integrated.isFinite() && s.integrated - noiseFloor < 15.0) found[IssueKind.ROOM_NOISE] = Issue(
                IssueKind.ROOM_NOISE, Severity.INFO, "Room noise is close to the program level",
                "Readings include background noise. Play louder or move the phone closer to the speaker.",
            )
        }

        val changed = found.keys != activeKinds.keys
        for ((k, v) in found) if (k !in activeKinds) _log.add(IssueEvent(s.seconds, v))
        activeKinds.clear()
        activeKinds.putAll(found)
        return changed
    }
}
