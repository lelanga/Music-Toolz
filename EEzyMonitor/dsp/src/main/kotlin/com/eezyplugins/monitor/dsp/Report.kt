package com.eezyplugins.monitor.dsp

import java.text.SimpleDateFormat
import java.util.Date
import java.util.Locale
import java.util.TimeZone

/** One finished (or in-progress) measurement, for history and export. */
data class SessionSummary(
    val startedAtMs: Long,
    val source: String,
    val targetName: String,
    val seconds: Double,
    val sampleRate: Int,
    val channels: Int,
    val integrated: Double,
    val lra: Double,
    val truePeakMax: Double,
    val samplePeakMax: Double,
    val maxMomentary: Double,
    val maxShortTerm: Double,
    val verdict: Verdict,
    val issues: List<String>,
) {
    val plr: Double get() = truePeakMax - integrated

    companion object {
        fun of(s: MeterSnapshot, startedAtMs: Long, source: String, target: LoudnessTarget, issues: List<IssueEvent>) = SessionSummary(
            startedAtMs, source, target.name, s.seconds, s.sampleRate, s.channels, s.integrated, s.lra,
            s.truePeakMax, s.samplePeakMax, s.maxMomentary, s.maxShortTerm, Compliance.verdict(s, target),
            issues.map { "%s %s".format(Report.clock(it.atSeconds), it.issue.title) },
        )
    }
}

object Report {
    fun fmt(v: Double, decimals: Int = 1): String =
        if (v.isFinite()) "%.${decimals}f".format(Locale.US, v) else "-inf"

    fun clock(seconds: Double): String {
        val t = seconds.toLong()
        return if (t >= 3600) "%d:%02d:%02d".format(t / 3600, t / 60 % 60, t % 60) else "%d:%02d".format(t / 60, t % 60)
    }

    private fun stamp(ms: Long): String =
        SimpleDateFormat("yyyy-MM-dd HH:mm", Locale.US).apply { timeZone = TimeZone.getDefault() }.format(Date(ms))

    fun text(s: SessionSummary): String = buildString {
        appendLine("EEzy Monitor loudness report")
        appendLine("Date: ${stamp(s.startedAtMs)}")
        appendLine("Source: ${s.source} (${s.sampleRate} Hz, ${s.channels} ch)")
        appendLine("Duration: ${clock(s.seconds)}")
        appendLine("Target: ${s.targetName}  Verdict: ${s.verdict.label}")
        appendLine("Integrated: ${fmt(s.integrated)} LUFS")
        appendLine("Loudness range: ${fmt(s.lra)} LU")
        appendLine("True peak max: ${fmt(s.truePeakMax)} dBTP")
        appendLine("Sample peak max: ${fmt(s.samplePeakMax)} dBFS")
        appendLine("Max momentary: ${fmt(s.maxMomentary)} LUFS")
        appendLine("Max short-term: ${fmt(s.maxShortTerm)} LUFS")
        appendLine("PLR: ${fmt(s.plr)} LU")
        if (s.issues.isNotEmpty()) {
            appendLine("Issues:")
            s.issues.forEach { appendLine("  $it") }
        }
        appendLine("Measured per ITU-R BS.1770-5 / EBU R128.")
    }

    const val CSV_HEADER = "date,source,target,duration_s,sample_rate,channels,integrated_lufs,lra_lu,true_peak_dbtp,sample_peak_dbfs,max_momentary_lufs,max_short_term_lufs,plr_lu,verdict"

    fun csvRow(s: SessionSummary): String = listOf(
        stamp(s.startedAtMs), s.source, s.targetName, fmt(s.seconds, 1), s.sampleRate.toString(), s.channels.toString(),
        fmt(s.integrated), fmt(s.lra), fmt(s.truePeakMax), fmt(s.samplePeakMax), fmt(s.maxMomentary), fmt(s.maxShortTerm),
        fmt(s.plr), s.verdict.label,
    ).joinToString(",") { if (it.contains(',') || it.contains('"')) "\"" + it.replace("\"", "\"\"") + "\"" else it }

    fun csv(sessions: List<SessionSummary>): String = buildString {
        appendLine(CSV_HEADER)
        sessions.forEach { appendLine(csvRow(it)) }
    }
}
