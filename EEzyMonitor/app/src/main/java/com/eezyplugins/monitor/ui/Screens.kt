package com.eezyplugins.monitor.ui

import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ExperimentalLayoutApi
import androidx.compose.foundation.layout.FlowRow
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.text.KeyboardOptions
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.filled.ArrowBack
import androidx.compose.material.icons.filled.Delete
import androidx.compose.material.icons.filled.Share
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.Slider
import androidx.compose.material3.Switch
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.input.KeyboardType
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.eezyplugins.monitor.BuildConfig
import com.eezyplugins.monitor.audio.InputDevice
import com.eezyplugins.monitor.data.AppSettings
import com.eezyplugins.monitor.dsp.LoudnessTarget
import com.eezyplugins.monitor.dsp.MeterSnapshot
import com.eezyplugins.monitor.dsp.Report
import com.eezyplugins.monitor.dsp.SessionSummary
import com.eezyplugins.monitor.dsp.Verdict
import java.text.DateFormat
import java.util.Date

@Composable
private fun ScreenHeader(title: String, onBack: () -> Unit, actions: @Composable () -> Unit = {}) {
    val spec = LocalSpec.current
    Row(verticalAlignment = Alignment.CenterVertically, modifier = Modifier.fillMaxWidth().padding(4.dp)) {
        IconButton(onClick = onBack) { Icon(Icons.AutoMirrored.Filled.ArrowBack, "Back", tint = spec.text) }
        Text(title, color = spec.text, fontWeight = FontWeight.Black, fontSize = 20.sp, modifier = Modifier.weight(1f))
        actions()
    }
}

@Composable
private fun Section(title: String, content: @Composable () -> Unit) {
    val spec = LocalSpec.current
    Column(
        Modifier.fillMaxWidth().padding(horizontal = 16.dp, vertical = 8.dp)
            .clip(RoundedCornerShape(spec.corner)).background(spec.card)
            .border(1.dp, spec.cardEdge, RoundedCornerShape(spec.corner)).padding(14.dp),
        verticalArrangement = Arrangement.spacedBy(10.dp),
    ) {
        Text(title.uppercase(), color = spec.accent, fontWeight = FontWeight.Black, fontSize = 12.sp, letterSpacing = 1.sp)
        content()
    }
}

@Composable
private fun Toggle(label: String, detail: String?, value: Boolean, onChange: (Boolean) -> Unit) {
    val spec = LocalSpec.current
    Row(verticalAlignment = Alignment.CenterVertically, modifier = Modifier.fillMaxWidth().clickable { onChange(!value) }) {
        Column(Modifier.weight(1f)) {
            Text(label, color = spec.text)
            if (detail != null) Text(detail, color = spec.dim, fontSize = 12.sp)
        }
        Switch(checked = value, onCheckedChange = onChange)
    }
}

@OptIn(ExperimentalLayoutApi::class)
@Composable
fun SettingsScreen(
    settings: AppSettings,
    inputs: List<InputDevice>,
    snap: MeterSnapshot,
    onChange: (AppSettings) -> Unit,
    onBack: () -> Unit,
    onPrivacy: () -> Unit,
) {
    val spec = LocalSpec.current
    Column(Modifier.fillMaxSize().verticalScroll(rememberScrollState())) {
        ScreenHeader("Settings", onBack)

        Section("Design") {
            FlowRow(horizontalArrangement = Arrangement.spacedBy(8.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
                Themes.choices().forEach { (id, name) ->
                    Chip(name, spec.accent, settings.themeId == id) { onChange(settings.copy(themeId = id)) }
                }
            }
            Text("Meter size ${(settings.scale * 100).toInt()}%", color = spec.text)
            Slider(value = settings.scale, onValueChange = { onChange(settings.copy(scale = it)) }, valueRange = 0.6f..2f)
            Toggle("Relative LU display", "Show loudness as LU above or below the target (EBU mode).", settings.relativeLu) { onChange(settings.copy(relativeLu = it)) }
            Toggle("Flash on peak overs", "Red frame when the true peak passes the target limit.", settings.peakFlash) { onChange(settings.copy(peakFlash = it)) }
            Toggle("Keep screen on while measuring", null, settings.keepScreenOn) { onChange(settings.copy(keepScreenOn = it)) }
        }

        Section("Target") {
            LoudnessTarget.Group.entries.filter { it != LoudnessTarget.Group.CUSTOM }.forEach { g ->
                Text(g.label, color = spec.dim, fontSize = 12.sp)
                FlowRow(horizontalArrangement = Arrangement.spacedBy(8.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
                    LoudnessTarget.ALL.filter { it.group == g }.forEach { t ->
                        Chip("${t.name} ${fmt(t.integrated, 0)}", spec.accent, settings.targetId == t.id) { onChange(settings.copy(targetId = t.id)) }
                    }
                }
            }
            Chip("Custom", spec.accent, settings.targetId == "custom") { onChange(settings.copy(targetId = "custom")) }
            if (settings.targetId == "custom") {
                Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                    NumberField("Integrated LUFS", settings.customIntegrated, -40.0..0.0, Modifier.weight(1f)) { onChange(settings.copy(customIntegrated = it)) }
                    NumberField("Max true peak dBTP", settings.customTruePeak, -12.0..0.0, Modifier.weight(1f)) { onChange(settings.copy(customTruePeak = it)) }
                }
            }
            val t = settings.target
            Text(
                "${t.name}: ${fmt(t.integrated)} LUFS ±${fmt(t.tolerance)}, true peak ≤ ${fmt(t.truePeakMax)} dBTP" +
                    (t.maxLra?.let { ", LRA ≤ ${fmt(it, 0)} LU" } ?: "") + if (t.note.isNotEmpty()) ". ${t.note}" else "",
                color = spec.dim, fontSize = 12.sp,
            )
        }

        Section("Input") {
            Text("Source", color = spec.text)
            FlowRow(horizontalArrangement = Arrangement.spacedBy(8.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
                inputs.forEach { d -> Chip(d.label, spec.accent, settings.inputDeviceId == d.id) { onChange(settings.copy(inputDeviceId = d.id)) } }
            }
            Text(
                "Headphone jack: a TRRS headset or aux adapter appears as \"Headphone jack\". Phone jacks expect mic level, so lower the source volume or use an attenuator. USB-C audio interfaces give the most accurate readings.",
                color = spec.dim, fontSize = 12.sp,
            )
            Text("Channels", color = spec.text)
            FlowRow(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                listOf(0 to "Auto", 1 to "Mono", 2 to "Stereo", 6 to "5.1", 8 to "7.1").forEach { (n, l) ->
                    Chip(l, spec.accent, settings.inputChannels == n) { onChange(settings.copy(inputChannels = n)) }
                }
            }
            Toggle("Count mono as dual-mono", "Adds 3 LU, as if one mic feeds two speakers.", settings.monoAsDualMono) { onChange(settings.copy(monoAsDualMono = it)) }
            Text("Calibration ${fmtSigned(settings.calibrationDb)} dB", color = spec.text)
            Slider(
                value = settings.calibrationDb.toFloat(), onValueChange = { onChange(settings.copy(calibrationDb = Math.round(it * 2) / 2.0)) },
                valueRange = -20f..40f,
            )
            var ref by remember { mutableStateOf("-23") }
            Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                OutlinedTextField(ref, { ref = it }, label = { Text("Reference LUFS") }, singleLine = true, modifier = Modifier.weight(1f), keyboardOptions = KeyboardOptions(keyboardType = KeyboardType.Text))
                Chip("Match now", spec.accent) {
                    val r = ref.replace(',', '.').toDoubleOrNull()
                    if (r != null && snap.shortTerm.isFinite()) {
                        val newCal = (settings.calibrationDb + (r - snap.shortTerm)).coerceIn(-20.0, 40.0)
                        onChange(settings.copy(calibrationDb = Math.round(newCal * 10) / 10.0))
                    }
                }
            }
            Text("Play a reference of known loudness (for example a -23 LUFS pink-noise file through your speakers), then tap Match now. Changes apply on the next start.", color = spec.dim, fontSize = 12.sp)
        }

        Section("About") {
            Text("EEzy Monitor ${BuildConfig.VERSION_NAME} by lelanga · EEzy Plugins", color = spec.text, fontWeight = FontWeight.Bold)
            Text("Measures to ITU-R BS.1770-5 and EBU R128 / Tech 3341 / 3342. Phone microphones are not calibrated instruments: use line or USB input or file analysis for delivery checks.", color = spec.dim, fontSize = 12.sp)
            Text("Audio is analysed on the device and never recorded or sent anywhere.", color = spec.dim, fontSize = 12.sp)
            Chip("Privacy policy", spec.accent, onClick = onPrivacy)
            Text("Open source (AGPLv3): github.com/lelanga/Music-Toolz", color = spec.dim, fontSize = 12.sp)
        }
        Spacer(Modifier.height(32.dp))
    }
}

@Composable
private fun NumberField(label: String, value: Double, range: ClosedFloatingPointRange<Double>, modifier: Modifier, onValue: (Double) -> Unit) {
    var text by remember(value) { mutableStateOf(fmt(value)) }
    OutlinedTextField(
        text,
        { t -> text = t; t.replace(',', '.').toDoubleOrNull()?.takeIf { it in range }?.let(onValue) },
        label = { Text(label) }, singleLine = true, modifier = modifier,
    )
}

@Composable
fun HistoryScreen(
    sessions: List<SessionSummary>,
    onBack: () -> Unit,
    onShare: (String, String) -> Unit,
    onDelete: (SessionSummary) -> Unit,
    onClear: () -> Unit,
) {
    val spec = LocalSpec.current
    var open by remember { mutableStateOf<Long?>(null) }
    Column(Modifier.fillMaxSize()) {
        ScreenHeader("History", onBack) {
            if (sessions.isNotEmpty()) {
                Chip("Export CSV", spec.accent) { onShare("EEzy Monitor sessions.csv", Report.csv(sessions)) }
                Spacer(Modifier.width(8.dp))
                Chip("Clear", spec.dim, onClick = onClear)
                Spacer(Modifier.width(8.dp))
            }
        }
        if (sessions.isEmpty()) {
            Box(Modifier.fillMaxSize().padding(32.dp), contentAlignment = Alignment.Center) {
                Text("Measurements of 5 seconds or more are saved here when you stop, and every analysed file.", color = spec.dim)
            }
            return
        }
        LazyColumn(Modifier.fillMaxSize()) {
            items(sessions, key = { it.startedAtMs }) { s ->
                val color = when (s.verdict) { Verdict.PASS -> spec.ok; Verdict.CLOSE -> spec.warn; Verdict.FAIL -> spec.over; Verdict.PENDING -> spec.dim }
                Column(
                    Modifier.fillMaxWidth().padding(horizontal = 16.dp, vertical = 6.dp)
                        .clip(RoundedCornerShape(spec.corner)).background(spec.card)
                        .clickable { open = if (open == s.startedAtMs) null else s.startedAtMs }.padding(14.dp),
                ) {
                    Row(verticalAlignment = Alignment.CenterVertically) {
                        Column(Modifier.weight(1f)) {
                            Text(s.source, color = spec.text, fontWeight = FontWeight.Bold, maxLines = 1)
                            Text(
                                DateFormat.getDateTimeInstance(DateFormat.MEDIUM, DateFormat.SHORT).format(Date(s.startedAtMs)) + "  ·  " + clock(s.seconds),
                                color = spec.dim, fontSize = 12.sp,
                            )
                        }
                        Column(horizontalAlignment = Alignment.End) {
                            Text("${fmt(s.integrated)} LUFS", color = spec.text, fontFamily = spec.numberFont, fontWeight = FontWeight.Bold)
                            Text("${s.verdict.label} · ${s.targetName}", color = color, fontSize = 12.sp)
                        }
                    }
                    if (open == s.startedAtMs) {
                        Spacer(Modifier.height(8.dp))
                        Text(Report.text(s), color = spec.dim, fontSize = 12.sp, fontFamily = androidx.compose.ui.text.font.FontFamily.Monospace)
                        Row {
                            IconButton(onClick = { onShare("EEzy Monitor report", Report.text(s)) }) { Icon(Icons.Filled.Share, "Share", tint = spec.accent) }
                            IconButton(onClick = { onDelete(s) }) { Icon(Icons.Filled.Delete, "Delete", tint = spec.dim) }
                        }
                    }
                }
            }
        }
    }
}

