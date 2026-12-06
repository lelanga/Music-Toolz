package com.eezyplugins.monitor.ui

import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.CheckCircle
import androidx.compose.material.icons.filled.Info
import androidx.compose.material.icons.filled.Warning
import androidx.compose.material3.Icon
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.remember
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.TextUnit
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.eezyplugins.monitor.dsp.Compliance
import com.eezyplugins.monitor.dsp.Issue
import com.eezyplugins.monitor.dsp.LoudnessTarget
import com.eezyplugins.monitor.dsp.MeterSnapshot
import com.eezyplugins.monitor.dsp.Normalization
import com.eezyplugins.monitor.dsp.Severity
import com.eezyplugins.monitor.dsp.Verdict
import kotlin.math.abs
import kotlin.math.min

/** Font size that fills a box: [fraction] of the smaller of height and width/[chars]. */
private fun fit(h: Dp, w: Dp, chars: Int, fraction: Float = 0.5f): TextUnit {
    val byH = h.value * fraction
    val byW = w.value / (chars * 0.62f)
    return min(byH, byW).coerceIn(10f, 400f).sp
}

@Composable
fun Readout(label: String, value: String, unit: String, color: Color, modifier: Modifier = Modifier, emphasis: Boolean = false) {
    val spec = LocalSpec.current
    BoxWithConstraints(modifier) {
        val h = maxHeight
        val w = maxWidth
        Column(Modifier.fillMaxSize(), verticalArrangement = Arrangement.Center, horizontalAlignment = Alignment.CenterHorizontally) {
            Text(label.uppercase(), color = spec.dim, fontSize = fit(h, w, 12, 0.11f), fontWeight = FontWeight.Bold, maxLines = 1)
            Text(
                value, color = color, fontFamily = spec.numberFont, fontWeight = if (emphasis) FontWeight.Black else FontWeight.Bold,
                fontSize = fit(h, w, maxOf(4, value.length), if (emphasis) 0.5f else 0.42f), maxLines = 1,
            )
            Text(unit, color = spec.dim, fontSize = fit(h, w, 10, 0.1f), maxLines = 1)
        }
    }
}

@Composable
fun LoudnessTile(s: MeterSnapshot, target: LoudnessTarget, relative: Boolean, modifier: Modifier = Modifier) {
    val spec = LocalSpec.current
    val t = target.integrated
    BoxWithConstraints(modifier.fillMaxSize()) {
        val wide = maxWidth > maxHeight * 1.4f
        val iColor = if (s.integrated.isFinite()) spec.levelColor(s.integrated - t) else spec.text
        if (wide) Row(Modifier.fillMaxSize()) {
            Readout("Momentary", loud(s.momentary, t, relative), loudUnit(relative), spec.levelColor(s.momentary - t), Modifier.weight(1f).fillMaxSize())
            Readout("Short-term", loud(s.shortTerm, t, relative), loudUnit(relative), spec.levelColor(s.shortTerm - t), Modifier.weight(1f).fillMaxSize())
            Readout("Integrated", loud(s.integrated, t, relative), loudUnit(relative), iColor, Modifier.weight(1.4f).fillMaxSize(), emphasis = true)
        } else Column(Modifier.fillMaxSize()) {
            Row(Modifier.weight(1f).fillMaxWidth()) {
                Readout("Momentary", loud(s.momentary, t, relative), loudUnit(relative), spec.levelColor(s.momentary - t), Modifier.weight(1f).fillMaxSize())
                Readout("Short-term", loud(s.shortTerm, t, relative), loudUnit(relative), spec.levelColor(s.shortTerm - t), Modifier.weight(1f).fillMaxSize())
            }
            Readout("Integrated", loud(s.integrated, t, relative), loudUnit(relative), iColor, Modifier.weight(1.3f).fillMaxWidth(), emphasis = true)
        }
    }
}

@Composable
fun ComplianceTile(s: MeterSnapshot, target: LoudnessTarget, modifier: Modifier = Modifier) {
    val spec = LocalSpec.current
    val v = Compliance.verdict(s, target)
    val color = when (v) { Verdict.PASS -> spec.ok; Verdict.CLOSE -> spec.warn; Verdict.FAIL -> spec.over; Verdict.PENDING -> spec.dim }
    BoxWithConstraints(modifier.fillMaxSize()) {
        val big = fit(maxHeight, maxWidth, 8, 0.28f)
        Column(Modifier.fillMaxSize(), verticalArrangement = Arrangement.SpaceEvenly) {
            Row(verticalAlignment = Alignment.CenterVertically) {
                Box(Modifier.clip(RoundedCornerShape(50)).background(color.copy(alpha = 0.18f)).padding(horizontal = 14.dp, vertical = 4.dp)) {
                    Text(v.label.uppercase(), color = color, fontWeight = FontWeight.Black, fontSize = big, maxLines = 1)
                }
                Spacer(Modifier.width(10.dp))
                Text(target.name, color = spec.text, fontWeight = FontWeight.Bold, maxLines = 1, overflow = TextOverflow.Ellipsis)
            }
            val di = s.integrated - target.integrated
            Text(
                "Integrated ${fmt(s.integrated)} LUFS  (target ${fmt(target.integrated, 0)} ±${fmt(target.tolerance)})",
                color = spec.text, maxLines = 2,
            )
            Text("True peak ${fmt(s.truePeakMax)} dBTP  (max ${fmt(target.truePeakMax)})", color = if (s.truePeakMax > target.truePeakMax) spec.over else spec.text, maxLines = 2)
            val advice = when {
                v == Verdict.PENDING -> "Keep playing: a verdict appears after 10 s."
                s.truePeakMax > target.truePeakMax -> "Lower the ceiling by ${fmt(s.truePeakMax - target.truePeakMax)} dB."
                abs(di) <= target.tolerance -> "On target."
                di > 0 -> "Turn down ${fmt(di)} dB."
                else -> "Turn up ${fmt(-di)} dB (watch the peaks)."
            }
            Text(advice, color = color, fontWeight = FontWeight.SemiBold, maxLines = 2)
        }
    }
}

@Composable
fun StatsTile(s: MeterSnapshot, modifier: Modifier = Modifier) {
    val spec = LocalSpec.current
    val items = listOf(
        "LRA" to "${fmt(s.lra)} LU${if (!s.lraStable && s.segments > 0) "*" else ""}",
        "True peak" to "${fmt(s.truePeakMax)} dBTP",
        "Sample peak" to "${fmt(s.samplePeakMax)} dBFS",
        "PLR" to "${fmt(s.plr)} LU",
        "PSR" to "${fmt(s.psr)} LU",
        "Max M" to "${fmt(s.maxMomentary)} LUFS",
        "Max S" to "${fmt(s.maxShortTerm)} LUFS",
        "Time" to clock(s.seconds),
        "Clips" to s.clipEvents.toString(),
    )
    BoxWithConstraints(modifier.fillMaxSize()) {
        val cols = if (maxWidth > 420.dp) 3 else 2
        val rows = (items.size + cols - 1) / cols
        val fs = fit(maxHeight / rows, maxWidth / cols, 12, 0.3f)
        Column(Modifier.fillMaxSize(), verticalArrangement = Arrangement.SpaceEvenly) {
            items.chunked(cols).forEach { row ->
                Row(Modifier.fillMaxWidth()) {
                    row.forEach { (k, v) ->
                        Column(Modifier.weight(1f)) {
                            Text(k.uppercase(), color = spec.dim, fontSize = fs * 0.6f, fontWeight = FontWeight.Bold, maxLines = 1)
                            Text(v, color = spec.text, fontSize = fs, fontFamily = spec.numberFont, fontWeight = FontWeight.Bold, maxLines = 1)
                        }
                    }
                    repeat(cols - row.size) { Spacer(Modifier.weight(1f)) }
                }
            }
        }
    }
}

@Composable
fun PlatformsTile(s: MeterSnapshot, modifier: Modifier = Modifier) {
    val spec = LocalSpec.current
    val previews = remember(s.segments / 10) {
        Normalization.streamingTargets().mapNotNull { Normalization.preview(it, s.integrated, s.truePeakMax) }
    }
    if (previews.isEmpty()) {
        Box(modifier.fillMaxSize(), contentAlignment = Alignment.Center) {
            Text("Play something: each service's volume change appears here.", color = spec.dim)
        }
        return
    }
    Column(modifier.fillMaxSize(), verticalArrangement = Arrangement.SpaceEvenly) {
        previews.forEach { p ->
            val g = p.gainDb
            val txt = when {
                abs(g) < 0.05 -> if (s.integrated < p.target.integrated && !p.target.turnsUp) "plays as is (quieter)" else "no change"
                g < 0 -> "${fmtSigned(g)} dB quieter"
                else -> "${fmtSigned(g)} dB louder" + if (p.limitedByPeak) " (peak-limited)" else ""
            }
            Row(Modifier.fillMaxWidth(), verticalAlignment = Alignment.CenterVertically) {
                Text(p.target.name, color = spec.text, modifier = Modifier.weight(1f), maxLines = 1, overflow = TextOverflow.Ellipsis, fontSize = 13.sp)
                GainBar(g, Modifier.width(60.dp).height(8.dp))
                Spacer(Modifier.width(8.dp))
                Text(txt, color = if (g < -0.05) spec.warn else spec.dim, fontSize = 12.sp, modifier = Modifier.weight(1.3f), maxLines = 1)
            }
        }
    }
}

@Composable
private fun GainBar(gain: Double, modifier: Modifier) {
    val spec = LocalSpec.current
    Canvas(modifier) {
        drawRect(spec.well, size = size)
        val mid = size.width / 2
        val w = (gain.coerceIn(-12.0, 12.0) / 12.0 * mid).toFloat()
        drawRect(if (w < 0) spec.warn else spec.ok, topLeft = Offset(if (w < 0) mid + w else mid, 0f), size = Size(abs(w), size.height))
        drawLine(spec.dim, Offset(mid, 0f), Offset(mid, size.height), 1f)
    }
}

@Composable
fun IssuesTile(issues: List<Issue>, modifier: Modifier = Modifier) {
    val spec = LocalSpec.current
    Column(modifier.fillMaxSize(), verticalArrangement = Arrangement.spacedBy(6.dp)) {
        if (issues.isEmpty()) {
            Row(verticalAlignment = Alignment.CenterVertically) {
                Icon(Icons.Filled.CheckCircle, null, tint = spec.ok, modifier = Modifier.size(22.dp))
                Spacer(Modifier.width(8.dp))
                Text("All clear. Clipping, peaks, phase, balance and target are watched live.", color = spec.dim)
            }
        }
        issues.take(6).forEach { i ->
            val (icon, c) = when (i.severity) {
                Severity.PROBLEM -> Icons.Filled.Warning to spec.over
                Severity.WARNING -> Icons.Filled.Warning to spec.warn
                Severity.INFO -> Icons.Filled.Info to spec.accent2
            }
            Row {
                Icon(icon, null, tint = c, modifier = Modifier.size(20.dp))
                Spacer(Modifier.width(8.dp))
                Column {
                    Text(i.title, color = spec.text, fontWeight = FontWeight.Bold, fontSize = 14.sp)
                    Text(i.advice, color = spec.dim, fontSize = 12.sp)
                }
            }
        }
    }
}

@Composable
fun Dot(color: Color, modifier: Modifier = Modifier) {
    Box(modifier.size(8.dp).clip(CircleShape).background(color))
}
