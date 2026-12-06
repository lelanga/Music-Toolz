package com.eezyplugins.monitor.ui

import androidx.compose.foundation.Canvas
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.remember
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.CornerRadius
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.graphics.PathEffect
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.graphics.drawscope.DrawScope
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.graphics.drawscope.rotate
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.drawText
import androidx.compose.ui.text.rememberTextMeasurer
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.eezyplugins.monitor.dsp.ChannelLayout
import com.eezyplugins.monitor.dsp.LoudnessMeter
import com.eezyplugins.monitor.dsp.LoudnessTarget
import com.eezyplugins.monitor.dsp.MeterSnapshot
import com.eezyplugins.monitor.dsp.SpectrumAnalyzer
import kotlin.math.PI
import kotlin.math.cos
import kotlin.math.log10
import kotlin.math.max
import kotlin.math.min
import kotlin.math.sin
import kotlin.math.sqrt

/** Per-channel peak hold with 1.5 s hold and 20 dB/s fall, updated once per drawn frame. */
class PeakHold(n: Int) {
    val value = DoubleArray(n) { -120.0 }
    private val heldAt = LongArray(n)
    fun update(levels: DoubleArray, nowMs: Long, dtMs: Long) {
        for (i in value.indices) {
            val l = if (i < levels.size && levels[i].isFinite()) levels[i] else -120.0
            if (l >= value[i]) { value[i] = l; heldAt[i] = nowMs }
            else if (nowMs - heldAt[i] > 1500) value[i] = max(l, value[i] - 20.0 * dtMs / 1000.0)
        }
    }
}

private fun norm(v: Double, lo: Double, hi: Double): Float =
    if (!v.isFinite()) 0f else ((v - lo) / (hi - lo)).toFloat().coerceIn(0f, 1f)

/** Draws one vertical bar in the theme's meter style. [level] and [hold] are 0..1. */
private fun DrawScope.bar(spec: ThemeSpec, x: Float, w: Float, top: Float, h: Float, level: Float, hold: Float, colorAt: (Float) -> Color) {
    val r = CornerRadius(if (spec.style == MeterStyle.LED) 1f else w / 4, if (spec.style == MeterStyle.LED) 1f else w / 4)
    drawRoundRect(spec.well, Offset(x, top), Size(w, h), r)
    when (spec.style) {
        MeterStyle.LED -> {
            val segs = 40
            val gap = 2f
            val sh = (h - gap * (segs - 1)) / segs
            for (k in 0 until segs) {
                val f = (k + 0.5f) / segs
                val lit = f <= level
                val y = top + h - (k + 1) * sh - k * gap
                val c = colorAt(f)
                drawRect(if (lit) c else c.copy(alpha = 0.10f), Offset(x, y), Size(w, sh))
            }
        }
        else -> {
            val lh = h * level
            if (lh > 0f) {
                val brush = Brush.verticalGradient(
                    listOf(colorAt(1f), colorAt(0.8f), colorAt(0.5f), colorAt(0.1f)),
                    startY = top, endY = top + h,
                )
                if (spec.glow) drawRoundRect(colorAt(level).copy(alpha = 0.22f), Offset(x - 3, top + h - lh - 3), Size(w + 6, lh + 6), r)
                drawRoundRect(brush, Offset(x, top + h - lh), Size(w, lh), r)
            }
        }
    }
    if (hold > 0.001f) drawRect(colorAt(hold), Offset(x, top + h - h * hold - 1.5f), Size(w, 3f))
}

/**
 * Loudness bars (M, S, I on a target-relative scale, like an EBU +9 scale centred on the target)
 * next to per-channel true-peak bars in dBFS. NEEDLE style shows analogue M/S needles instead.
 */
@Composable
fun BarsTile(s: MeterSnapshot, target: LoudnessTarget, relative: Boolean, hold: PeakHold, modifier: Modifier = Modifier) {
    val spec = LocalSpec.current
    val tm = rememberTextMeasurer()
    val labels = remember(s.channels) { ChannelLayout.labels(s.channels) }
    Canvas(modifier.fillMaxSize()) {
        val t = target.integrated
        val lo = t - 30.0
        val hi = t + 9.0
        val labelH = 16.dp.toPx()
        val top = 6.dp.toPx()
        val h = size.height - labelH - top
        val style = TextStyle(color = spec.dim, fontSize = 10.sp)
        val scaleW = 30.dp.toPx()
        val loudColor: (Float) -> Color = { f -> spec.levelColor(lo + f * (hi - lo) - t) }
        val dbColor: (Float) -> Color = { f ->
            val db = -60.0 + f * 60.0
            when { db > target.truePeakMax -> spec.over; db > -9 -> spec.warn; else -> spec.ok }
        }

        // Loudness scale ticks every 3 LU.
        var mark = -30
        while (mark <= 9) {
            val y = top + h - h * norm(t + mark, lo, hi)
            drawLine(spec.cardEdge, Offset(scaleW - 6, y), Offset(scaleW - 2, y), 1f)
            if (mark % 6 == 0) {
                val txt = if (relative) (if (mark > 0) "+$mark" else "$mark") else fmt(t + mark, 0)
                drawText(tm, txt, Offset(0f, y - 7.sp.toPx()), style)
            }
            mark += 3
        }

        val loudSection = if (spec.style == MeterStyle.NEEDLE) 0f else (size.width - scaleW) * 0.5f
        if (spec.style != MeterStyle.NEEDLE) {
            val vals = listOf("M" to s.momentary, "S" to s.shortTerm, "I" to s.integrated)
            val bw = loudSection / 3 * 0.62f
            vals.forEachIndexed { i, (lab, v) ->
                val x = scaleW + loudSection / 3 * i + (loudSection / 3 - bw) / 2
                bar(spec, x, bw, top, h, norm(v, lo, hi), 0f, loudColor)
                drawText(tm, lab, Offset(x + bw / 2 - 4.sp.toPx(), top + h + 2.dp.toPx()), style)
            }
            // Target line.
            val ty = top + h - h * norm(t, lo, hi)
            drawLine(spec.accent, Offset(scaleW, ty), Offset(scaleW + loudSection, ty), 2f, pathEffect = PathEffect.dashPathEffect(floatArrayOf(8f, 6f)))
        }

        // Channel true-peak bars.
        val chX = scaleW + loudSection + 8.dp.toPx()
        val chW = size.width - chX
        if (spec.style == MeterStyle.NEEDLE) {
            val needleW = chW * 0.62f
            needle(spec, Offset(chX, top), Size(needleW, h / 2 - 4), s.momentary - t, "M")
            needle(spec, Offset(chX, top + h / 2 + 4), Size(needleW, h / 2 - 4), s.shortTerm - t, "S")
            drawPeakBars(spec, tm, s, hold, labels, chX + needleW + 6.dp.toPx(), chW - needleW - 6.dp.toPx(), top, h, dbColor, style)
        } else drawPeakBars(spec, tm, s, hold, labels, chX, chW, top, h, dbColor, style)
    }
}

private fun DrawScope.drawPeakBars(
    spec: ThemeSpec, tm: androidx.compose.ui.text.TextMeasurer, s: MeterSnapshot, hold: PeakHold, labels: List<String>,
    x0: Float, w: Float, top: Float, h: Float, color: (Float) -> Color, style: TextStyle,
) {
    val n = s.channels
    val slot = w / n
    val bw = min(slot * 0.7f, 40.dp.toPx())
    for (c in 0 until n) {
        val x = x0 + slot * c + (slot - bw) / 2
        bar(spec, x, bw, top, h, norm(s.channelTruePeak[c], -60.0, 0.0), norm(hold.value[c], -60.0, 0.0), color)
        if (slot > 14.dp.toPx()) drawText(tm, labels[c], Offset(x + bw / 2 - 4.sp.toPx(), top + h + 2.dp.toPx()), style)
    }
}

/** Analogue-style needle for a level relative to target (-20..+6 LU). */
private fun DrawScope.needle(spec: ThemeSpec, at: Offset, sz: Size, rel: Double, label: String) {
    drawRoundRect(spec.well, at, sz, CornerRadius(12f, 12f))
    val cx = at.x + sz.width / 2
    val cy = at.y + sz.height * 0.95f
    val r = min(sz.width / 2, sz.height) * 0.85f
    val a0 = -150.0
    val a1 = -30.0
    fun ang(v: Double) = a0 + (v.coerceIn(-20.0, 6.0) + 20.0) / 26.0 * (a1 - a0)
    val ink = Color(0xff2b2118)
    for (v in -20..6 step 2) {
        val a = ang(v.toDouble()) * PI / 180
        val r0 = if (v % 4 == 0) r * 0.82f else r * 0.88f
        drawLine(if (v > 0) spec.over else ink, Offset(cx + (cos(a) * r0).toFloat(), cy + (sin(a) * r0).toFloat()), Offset(cx + (cos(a) * r).toFloat(), cy + (sin(a) * r).toFloat()), 2f)
    }
    drawArc(spec.over, (ang(0.0)).toFloat(), (ang(6.0) - ang(0.0)).toFloat(), false, Offset(cx - r, cy - r), Size(2 * r, 2 * r), style = Stroke(4f))
    val a = (if (rel.isFinite()) ang(rel) else a0) * PI / 180
    drawLine(ink, Offset(cx, cy), Offset(cx + (cos(a) * r * 0.95f).toFloat(), cy + (sin(a) * r * 0.95f).toFloat()), 3f, StrokeCap.Round)
    drawCircle(ink, 6f, Offset(cx, cy))
}

/** Momentary and short-term loudness over time with the target tolerance band. */
@Composable
fun HistoryTile(meter: LoudnessMeter?, s: MeterSnapshot, target: LoudnessTarget, minutes: Int, modifier: Modifier = Modifier) {
    val spec = LocalSpec.current
    val tm = rememberTextMeasurer()
    val points = minutes * 600
    val m = remember(points) { FloatArray(points) }
    val st = remember(points) { FloatArray(points) }
    Canvas(modifier.fillMaxSize()) {
        if (s.segments < 0) return@Canvas
        val n = meter?.copyHistory(points, m, st) ?: 0
        val t = target.integrated
        val lo = t - 30.0
        val hi = t + 9.0
        fun y(v: Float) = size.height - size.height * norm(v.toDouble(), lo, hi)
        drawRect(spec.well, size = size)
        val bandTop = y((t + target.tolerance).toFloat())
        val bandBot = y((t - target.tolerance).toFloat())
        drawRect(spec.ok.copy(alpha = 0.12f), Offset(0f, bandTop), Size(size.width, bandBot - bandTop))
        drawLine(spec.accent, Offset(0f, y(t.toFloat())), Offset(size.width, y(t.toFloat())), 1.5f, pathEffect = PathEffect.dashPathEffect(floatArrayOf(10f, 8f)))
        val style = TextStyle(color = spec.dim, fontSize = 10.sp)
        for (k in listOf(-24, -18, -12, -6, 0, 6)) {
            val yy = y((t + k).toFloat())
            drawLine(spec.cardEdge, Offset(0f, yy), Offset(size.width, yy), 0.8f)
            drawText(tm, fmt(t + k, 0), Offset(4f, yy - 13.sp.toPx()), style)
        }
        if (n > 1) {
            val dx = size.width / (points - 1)
            val x0 = size.width - (n - 1) * dx
            fun path(arr: FloatArray): Path {
                val p = Path()
                var pen = false
                for (i in 0 until n) {
                    val v = arr[i]
                    if (!v.isFinite() || v < lo) { pen = false; continue }
                    val x = x0 + i * dx
                    if (pen) p.lineTo(x, y(v)) else p.moveTo(x, y(v))
                    pen = true
                }
                return p
            }
            drawPath(path(m), spec.dim.copy(alpha = 0.7f), style = Stroke(1.2f))
            drawPath(path(st), spec.accent, style = Stroke(2.5f, cap = StrokeCap.Round))
        }
        drawText(tm, "${minutes} min", Offset(size.width - 44.dp.toPx(), 4f), style)
    }
}

/** Circular history: one turn = [minutes], radius = short-term loudness, colour = distance to target. */
@Composable
fun OrbitTile(meter: LoudnessMeter?, s: MeterSnapshot, target: LoudnessTarget, minutes: Int, relative: Boolean, modifier: Modifier = Modifier) {
    val spec = LocalSpec.current
    val points = minutes * 600
    val m = remember(points) { FloatArray(points) }
    val st = remember(points) { FloatArray(points) }
    Box(modifier.fillMaxSize(), contentAlignment = Alignment.Center) {
        Canvas(Modifier.fillMaxSize()) {
            if (s.segments < 0) return@Canvas
            val n = meter?.copyHistory(points, m, st) ?: 0
            val t = target.integrated
            val lo = t - 30.0
            val hi = t + 9.0
            val c = center
            val rOuter = min(size.width, size.height) / 2 * 0.96f
            val rInner = rOuter * 0.38f
            fun rad(v: Double) = rInner + (rOuter - rInner) * norm(v, lo, hi)
            drawCircle(spec.well, rOuter, c)
            for (k in listOf(-24, -18, -12, -6, 0, 6)) drawCircle(spec.cardEdge, rad(t + k), c, style = Stroke(1f))
            drawCircle(spec.accent, rad(t), c, style = Stroke(2f, pathEffect = PathEffect.dashPathEffect(floatArrayOf(10f, 8f))))
            val seg = 360f / points
            val start = (s.segments - n).toInt()
            for (i in 0 until n step max(1, n / 720)) {
                val v = st[i]
                if (!v.isFinite() || v < lo) continue
                val angle = ((start + i) % points) * seg - 90f
                val r = rad(v.toDouble())
                val a = angle * PI.toFloat() / 180f
                drawLine(
                    spec.levelColor(v - t), Offset(c.x + cos(a) * rInner, c.y + sin(a) * rInner), Offset(c.x + cos(a) * r, c.y + sin(a) * r),
                    strokeWidth = max(1.5f, 2 * PI.toFloat() * rOuter / min(points, 720)),
                )
            }
            // Sweep hand.
            val a = ((s.segments % points) * seg - 90f) * PI.toFloat() / 180f
            drawLine(spec.text.copy(alpha = 0.6f), Offset(c.x + cos(a) * rInner, c.y + sin(a) * rInner), Offset(c.x + cos(a) * rOuter, c.y + sin(a) * rOuter), 2f)
            drawCircle(spec.card, rInner * 0.96f, c)
        }
        Column(horizontalAlignment = Alignment.CenterHorizontally) {
            Text("I", color = spec.dim, fontSize = 11.sp)
            Text(loud(s.integrated, target.integrated, relative), color = spec.text, fontFamily = spec.numberFont, fontSize = 26.sp)
            Text(loud(s.momentary, target.integrated, relative), color = spec.levelColor(s.momentary - target.integrated), fontSize = 13.sp)
        }
    }
}

/** Log-frequency spectrum with peak hold. Analysis runs on the UI thread at frame rate. */
@Composable
fun SpectrumTile(meter: LoudnessMeter?, frame: () -> Long, modifier: Modifier = Modifier) {
    val spec = LocalSpec.current
    val tm = rememberTextMeasurer()
    val analyzer = remember { SpectrumAnalyzer(4096, 120) }
    val input = remember { FloatArray(4096) }
    val bands = remember { FloatArray(120) }
    val smooth = remember { FloatArray(120) { -120f } }
    val peak = remember { FloatArray(120) { -120f } }
    Canvas(modifier.fillMaxSize()) {
        if (frame() < 0) return@Canvas
        drawRect(spec.well, size = size)
        val lo = -96f
        fun y(db: Float) = size.height * (1f - ((db - lo) / -lo).coerceIn(0f, 1f))
        fun x(hz: Double) = (size.width * log10(hz / 20.0) / log10(1000.0)).toFloat()
        val style = TextStyle(color = spec.dim, fontSize = 10.sp)
        for ((hz, lab) in listOf(50.0 to "50", 100.0 to "100", 500.0 to "500", 1000.0 to "1k", 5000.0 to "5k", 10000.0 to "10k")) {
            drawLine(spec.cardEdge, Offset(x(hz), 0f), Offset(x(hz), size.height), 0.8f)
            drawText(tm, lab, Offset(x(hz) + 3, size.height - 14.sp.toPx()), style)
        }
        for (db in listOf(-24f, -48f, -72f)) drawLine(spec.cardEdge, Offset(0f, y(db)), Offset(size.width, y(db)), 0.8f)
        val mtr = meter ?: return@Canvas
        if (mtr.copySpectrumInput(input) < input.size) return@Canvas
        analyzer.analyze(input, mtr.sampleRate, bands)
        for (i in bands.indices) {
            smooth[i] = if (bands[i] > smooth[i]) bands[i] else max(bands[i], smooth[i] - 1.2f)
            peak[i] = if (smooth[i] > peak[i]) smooth[i] else peak[i] - 0.25f
        }
        val bw = size.width / bands.size
        val p = Path().apply { moveTo(0f, size.height) }
        for (i in bands.indices) p.lineTo(i * bw + bw / 2, y(smooth[i]))
        p.lineTo(size.width, size.height); p.close()
        drawPath(p, Brush.verticalGradient(listOf(spec.series[0].copy(alpha = 0.85f), spec.series[1 % spec.series.size].copy(alpha = 0.15f))))
        for (i in bands.indices) drawRect(spec.text.copy(alpha = 0.55f), Offset(i * bw, y(peak[i]) - 1), Size(bw * 0.9f, 2f))
    }
}

/** Goniometer (mid up, side across) plus correlation and balance. */
@Composable
fun StereoTile(meter: LoudnessMeter?, s: MeterSnapshot, frame: () -> Long, modifier: Modifier = Modifier) {
    val spec = LocalSpec.current
    val pairs = remember { FloatArray(LoudnessMeter.SCOPE_PAIRS * 2) }
    if (s.channels < 2) {
        Box(modifier.fillMaxSize(), contentAlignment = Alignment.Center) { Text("Mono input: stereo view needs 2 channels.", color = spec.dim) }
        return
    }
    Column(modifier.fillMaxSize()) {
        Canvas(Modifier.weight(1f).fillMaxWidth()) {
            if (frame() < 0) return@Canvas
            val c = center
            val r = min(size.width, size.height) / 2 * 0.95f
            drawCircle(spec.well, r, c)
            drawLine(spec.cardEdge, Offset(c.x, c.y - r), Offset(c.x, c.y + r), 1f)
            drawLine(spec.cardEdge, Offset(c.x - r, c.y), Offset(c.x + r, c.y), 1f)
            rotate(45f, c) {
                drawLine(spec.cardEdge.copy(alpha = 0.5f), Offset(c.x, c.y - r), Offset(c.x, c.y + r), 1f)
                drawLine(spec.cardEdge.copy(alpha = 0.5f), Offset(c.x - r, c.y), Offset(c.x + r, c.y), 1f)
            }
            val n = meter?.copyScope(pairs) ?: 0
            if (n > 0) {
                var peak = 1e-4f
                for (i in 0 until n * 2) peak = max(peak, kotlin.math.abs(pairs[i]))
                val gain = r / max(peak * 1.15f, 0.05f) / sqrt(2f)
                val col = spec.series[0]
                for (i in 0 until n step 2) {
                    val l = pairs[2 * i]
                    val rr = pairs[2 * i + 1]
                    val side = (l - rr) * gain
                    val mid = (l + rr) * gain
                    drawCircle(col.copy(alpha = 0.15f + 0.6f * i / n), 1.6f, Offset(c.x + side, c.y - mid))
                }
            }
        }
        CorrelationBar(s.correlation, s.balanceDb, Modifier.fillMaxWidth().height(34.dp))
    }
}

@Composable
private fun CorrelationBar(corr: Double, balance: Double, modifier: Modifier) {
    val spec = LocalSpec.current
    Column(modifier) {
        Canvas(Modifier.fillMaxWidth().height(10.dp)) {
            drawRoundRect(spec.well, size = size, cornerRadius = CornerRadius(5f, 5f))
            val mid = size.width / 2
            val x = (mid + corr.toFloat() * mid)
            val col = when { corr < -0.2 -> spec.over; corr < 0.2 -> spec.warn; else -> spec.ok }
            drawRoundRect(col, Offset(min(mid, x), 0f), Size(kotlin.math.abs(x - mid), size.height), CornerRadius(5f, 5f))
            drawLine(spec.dim, Offset(mid, 0f), Offset(mid, size.height), 1f)
        }
        Row(Modifier.fillMaxWidth()) {
            Text("-1", color = spec.dim, fontSize = 10.sp)
            Text("Correlation ${fmtSigned(corr, 2)}  ·  Balance ${if (balance >= 0) "L" else "R"} ${fmt(kotlin.math.abs(balance))} dB", color = spec.text, fontSize = 11.sp, modifier = Modifier.weight(1f), textAlign = androidx.compose.ui.text.style.TextAlign.Center)
            Text("+1", color = spec.dim, fontSize = 10.sp)
        }
    }
}
