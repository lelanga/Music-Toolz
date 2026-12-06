package com.eezyplugins.monitor

import android.Manifest
import android.content.Intent
import android.content.pm.PackageManager
import android.media.projection.MediaProjectionManager
import android.net.Uri
import android.os.Build
import android.os.Bundle
import android.provider.OpenableColumns
import android.view.WindowManager
import androidx.activity.ComponentActivity
import androidx.activity.compose.BackHandler
import androidx.activity.compose.setContent
import androidx.activity.enableEdgeToEdge
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.animation.core.animateFloatAsState
import androidx.compose.animation.core.tween
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.horizontalScroll
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.WindowInsets
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.safeDrawing
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.layout.windowInsetsPadding
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.filled.List
import androidx.compose.material.icons.filled.Close
import androidx.compose.material.icons.filled.Edit
import androidx.compose.material.icons.filled.Refresh
import androidx.compose.material.icons.filled.Settings
import androidx.compose.material3.DropdownMenu
import androidx.compose.material3.DropdownMenuItem
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.LinearProgressIndicator
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.CompositionLocalProvider
import androidx.compose.runtime.DisposableEffect
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.derivedStateOf
import androidx.compose.runtime.rememberUpdatedState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableLongStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.runtime.withFrameMillis
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import androidx.core.content.ContextCompat
import com.eezyplugins.monitor.audio.InputDevice
import com.eezyplugins.monitor.audio.InputDevices
import com.eezyplugins.monitor.audio.InputOptions
import com.eezyplugins.monitor.audio.MeterService
import com.eezyplugins.monitor.audio.MonitorEngine
import com.eezyplugins.monitor.audio.SourceKind
import com.eezyplugins.monitor.data.AppSettings
import com.eezyplugins.monitor.data.MeterType
import com.eezyplugins.monitor.data.SessionStore
import com.eezyplugins.monitor.data.SettingsStore
import com.eezyplugins.monitor.dsp.MeterSnapshot
import com.eezyplugins.monitor.dsp.SessionSummary
import com.eezyplugins.monitor.ui.Chip
import com.eezyplugins.monitor.ui.FocusView
import com.eezyplugins.monitor.ui.HistoryScreen
import com.eezyplugins.monitor.ui.LocalSpec
import com.eezyplugins.monitor.ui.MeterData
import com.eezyplugins.monitor.ui.MeterGrid
import com.eezyplugins.monitor.ui.PeakHold
import com.eezyplugins.monitor.ui.SettingsScreen
import com.eezyplugins.monitor.ui.Themes

class MainActivity : ComponentActivity() {
    private lateinit var settingsStore: SettingsStore
    private lateinit var inputs: InputDevices
    private var settings by mutableStateOf(AppSettings())
    private var pendingStart: (() -> Unit)? = null

    private val micPermission = registerForActivityResult(ActivityResultContracts.RequestPermission()) { granted ->
        val run = pendingStart
        pendingStart = null
        if (granted) run?.invoke() else MonitorEngine.reportError("Microphone permission denied. Enable it in system settings to measure live audio.")
    }

    private val notificationPermission = registerForActivityResult(ActivityResultContracts.RequestPermission()) { }

    private val openFile = registerForActivityResult(ActivityResultContracts.OpenDocument()) { uri -> if (uri != null) analyzeFile(uri) }

    private val projection = registerForActivityResult(ActivityResultContracts.StartActivityForResult()) { r ->
        val data = r.data
        if (r.resultCode == RESULT_OK && data != null) MeterService.startPlayback(this, r.resultCode, data)
        else MonitorEngine.reportError("Playback capture was not allowed.")
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        enableEdgeToEdge()
        super.onCreate(savedInstanceState)
        MonitorEngine.init(this)
        settingsStore = SettingsStore(this)
        settings = settingsStore.load()
        intent?.getStringExtra("theme")?.let { settings = settings.copy(themeId = it) }
        MonitorEngine.setTarget(settings.target)
        inputs = InputDevices(this)
        inputs.onChange = ::onDeviceChange

        handleIntent(intent, fresh = savedInstanceState == null)
        setContent { App() }
    }

    override fun onNewIntent(intent: Intent) {
        super.onNewIntent(intent)
        handleIntent(intent, fresh = true)
    }

    override fun onDestroy() {
        inputs.release()
        if (isFinishing && !MonitorEngine.isLive) MonitorEngine.stop(save = true)
        super.onDestroy()
    }

    private fun handleIntent(i: Intent?, fresh: Boolean) {
        if (i == null || !fresh) return
        if (i.getBooleanExtra("demo", false)) { MonitorEngine.startDemo(this); return }
        val uri: Uri? = when (i.action) {
            Intent.ACTION_VIEW -> i.data
            Intent.ACTION_SEND -> {
                @Suppress("DEPRECATION")
                i.getParcelableExtra(Intent.EXTRA_STREAM)
            }
            else -> null
        }
        if (uri != null) analyzeFile(uri)
    }

    private fun updateSettings(s: AppSettings) {
        val targetChanged = s.target != settings.target
        settings = s
        settingsStore.save(s)
        if (targetChanged) MonitorEngine.setTarget(s.target)
    }

    // ------------------------------------------------------------------ sources

    private fun withMic(run: () -> Unit) {
        if (ContextCompat.checkSelfPermission(this, Manifest.permission.RECORD_AUDIO) == PackageManager.PERMISSION_GRANTED) run()
        else { pendingStart = run; micPermission.launch(Manifest.permission.RECORD_AUDIO) }
        if (Build.VERSION.SDK_INT >= 33 &&
            ContextCompat.checkSelfPermission(this, Manifest.permission.POST_NOTIFICATIONS) != PackageManager.PERMISSION_GRANTED
        ) notificationPermission.launch(Manifest.permission.POST_NOTIFICATIONS)
    }

    private fun resolveDevice(id: Int): InputDevice {
        val list = inputs.devices.value
        if (id != 0) list.firstOrNull { it.id == id }?.let { return it }
        return inputs.bestDevice() ?: InputDevice.AUTO
    }

    private fun startInput(note: String? = null) = withMic {
        val dev = resolveDevice(settings.inputDeviceId)
        val o = InputOptions(dev.id, settings.inputChannels, settings.calibrationDb, settings.monoAsDualMono)
        MeterService.startMic(this, o, if (dev.id == 0) "Default input" else dev.label, note)
    }

    private fun startPlayback() {
        if (Build.VERSION.SDK_INT < 29) {
            MonitorEngine.reportError("Measuring other apps' playback needs Android 10 or newer.")
            return
        }
        withMic {
            val mpm = getSystemService(MEDIA_PROJECTION_SERVICE) as MediaProjectionManager
            try { projection.launch(mpm.createScreenCaptureIntent()) } catch (e: Exception) {
                MonitorEngine.reportError("Playback capture is not available on this device.")
            }
        }
    }

    private fun analyzeFile(uri: Uri) {
        MeterService.stop(this)
        MonitorEngine.startFile(this, uri, displayName(uri))
    }

    private fun displayName(uri: Uri): String = try {
        contentResolver.query(uri, arrayOf(OpenableColumns.DISPLAY_NAME), null, null, null)?.use { c ->
            if (c.moveToFirst()) c.getString(0) else null
        } ?: uri.lastPathSegment ?: "Audio file"
    } catch (e: Exception) {
        uri.lastPathSegment ?: "Audio file"
    }

    /** Hot-plug: follow the best input in Auto mode, fall back when the used device disappears. */
    private fun onDeviceChange(device: InputDevice, added: Boolean) {
        val st = MonitorEngine.status.value
        if (!st.running || st.source != SourceKind.MIC) return
        val current = MonitorEngine.currentInput.deviceId
        if (added && settings.inputDeviceId == 0 && device.kind.rank > (inputs.devices.value.firstOrNull { it.id == current }?.kind?.rank ?: 0)) {
            startInput("Switched to ${device.label}.")
        } else if (!added && device.id == current) {
            val fallbackNote = "${device.label} was unplugged. Switched to ${(inputs.bestDevice() ?: InputDevice.AUTO).label}."
            if (settings.inputDeviceId == device.id) updateSettings(settings.copy(inputDeviceId = 0))
            startInput(fallbackNote)
        }
    }

    private fun share(title: String, text: String) {
        val send = Intent(Intent.ACTION_SEND).setType("text/plain").putExtra(Intent.EXTRA_SUBJECT, title).putExtra(Intent.EXTRA_TEXT, text)
        try { startActivity(Intent.createChooser(send, title)) } catch (_: Exception) {}
    }

    private fun openPrivacy() {
        try {
            startActivity(Intent(Intent.ACTION_VIEW, Uri.parse("https://github.com/lelanga/Music-Toolz/blob/main/EEzyMonitor/store/privacy-policy.md")))
        } catch (_: Exception) {}
    }

    // ------------------------------------------------------------------ UI

    private enum class Screen { METERS, SETTINGS, HISTORY }

    @Composable
    private fun App() {
        val context = LocalContext.current
        val spec = remember(settings.themeId) { Themes.resolve(settings.themeId, context) }
        val status by MonitorEngine.status.collectAsState()
        val issues by MonitorEngine.issues.collectAsState()
        val devices by inputs.devices.collectAsState()
        var screen by remember { mutableStateOf(Screen.METERS) }
        var editing by remember { mutableStateOf(false) }
        var focus by remember { mutableStateOf<MeterType?>(null) }
        var sessions by remember { mutableStateOf<List<SessionSummary>>(emptyList()) }

        // Snapshot polling: state changes only when the meter publishes (10 Hz); frame drives scopes.
        var snap by remember { mutableStateOf(MeterSnapshot.empty(48000, 2)) }
        val frame = remember { mutableLongStateOf(0L) }
        val hold = remember(snap.channels) { PeakHold(snap.channels) }
        val currentHold by rememberUpdatedState(hold)
        var flashUntil by remember { mutableLongStateOf(0L) }
        val flashing by remember { derivedStateOf { settings.peakFlash && frame.longValue < flashUntil } }
        LaunchedEffect(Unit) {
            var last = 0L
            while (true) {
                withFrameMillis { now ->
                    frame.longValue = now
                    val s = MonitorEngine.meter?.snapshot
                    if (s != null && s !== snap) {
                        snap = s
                        val over = s.channelTruePeak.any { it > settings.target.truePeakMax }
                        if (over && s.segments > 0) flashUntil = now + 600
                    }
                    currentHold.update(snap.channelTruePeak, now, if (last == 0L) 16 else now - last)
                    last = now
                }
            }
        }

        val keepOn = settings.keepScreenOn && status.running
        DisposableEffect(keepOn) {
            if (keepOn) window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
            else window.clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
            onDispose { }
        }

        BackHandler(enabled = screen != Screen.METERS || focus != null || editing) {
            when {
                focus != null -> focus = null
                screen != Screen.METERS -> screen = Screen.METERS
                else -> editing = false
            }
        }

        MaterialTheme(colorScheme = spec.colorScheme()) {
            CompositionLocalProvider(LocalSpec provides spec) {
                val flash by animateFloatAsState(if (flashing) 1f else 0f, tween(150), label = "flash")
                Box(
                    Modifier.fillMaxSize().background(Brush.verticalGradient(listOf(spec.bgTop, spec.bgBottom)))
                        .border((4 * flash).dp, spec.over.copy(alpha = flash)),
                ) {
                    Column(Modifier.fillMaxSize().windowInsetsPadding(WindowInsets.safeDrawing)) {
                        when (screen) {
                            Screen.METERS -> {
                                TopBar(editing, onEdit = { editing = !editing }, onReset = { MonitorEngine.reset() },
                                    onHistory = { sessions = SessionStore(context).all(); screen = Screen.HISTORY },
                                    onSettings = { screen = Screen.SETTINGS })
                                SourceBar(devices)
                                StatusLine()
                                val d = MeterData(snap, MonitorEngine.meter, issues, hold) { frame.longValue }
                                MeterGrid(d, settings, editing, ::updateSettings, onFocus = { focus = it })
                            }
                            Screen.SETTINGS -> SettingsScreen(settings, devices, snap, ::updateSettings, { screen = Screen.METERS }, ::openPrivacy)
                            Screen.HISTORY -> HistoryScreen(
                                sessions, { screen = Screen.METERS }, ::share,
                                onDelete = { s -> SessionStore(context).delete(s.startedAtMs); sessions = SessionStore(context).all() },
                                onClear = { SessionStore(context).clear(); sessions = emptyList() },
                            )
                        }
                    }
                    focus?.let { f ->
                        Box(Modifier.fillMaxSize().windowInsetsPadding(WindowInsets.safeDrawing)) {
                            FocusView(f, MeterData(snap, MonitorEngine.meter, issues, hold) { frame.longValue }, settings) { focus = null }
                        }
                    }
                }
            }
        }
    }

    @Composable
    private fun TopBar(editing: Boolean, onEdit: () -> Unit, onReset: () -> Unit, onHistory: () -> Unit, onSettings: () -> Unit) {
        val spec = LocalSpec.current
        Row(Modifier.fillMaxWidth().padding(start = 16.dp, end = 4.dp, top = 6.dp), verticalAlignment = Alignment.CenterVertically) {
            Column(Modifier.weight(1f)) {
                Row(verticalAlignment = Alignment.CenterVertically) {
                    Text("EEzy", color = spec.text, fontWeight = FontWeight.Black, fontSize = 20.sp, maxLines = 1, softWrap = false)
                    Spacer(Modifier.width(5.dp))
                    Text(
                        "Monitor", fontWeight = FontWeight.Black, fontSize = 20.sp, maxLines = 1, softWrap = false,
                        style = TextStyle(brush = Brush.linearGradient(listOf(spec.series[0], spec.series[1 % spec.series.size], spec.series[2 % spec.series.size]))),
                    )
                }
                Text("by lelanga", color = spec.dim, fontSize = 11.sp, maxLines = 1)
            }
            IconButton(onClick = onReset, modifier = Modifier.size(40.dp)) { Icon(Icons.Filled.Refresh, "Reset measurement", tint = spec.text) }
            IconButton(onClick = onEdit, modifier = Modifier.size(40.dp)) { Icon(if (editing) Icons.Filled.Close else Icons.Filled.Edit, "Edit layout", tint = if (editing) spec.accent else spec.text) }
            IconButton(onClick = onHistory, modifier = Modifier.size(40.dp)) { Icon(Icons.AutoMirrored.Filled.List, "History", tint = spec.text) }
            IconButton(onClick = onSettings, modifier = Modifier.size(40.dp)) { Icon(Icons.Filled.Settings, "Settings", tint = spec.text) }
        }
    }

    @Composable
    private fun SourceBar(devices: List<InputDevice>) {
        val spec = LocalSpec.current
        val status by MonitorEngine.status.collectAsState()
        var menu by remember { mutableStateOf(false) }
        Row(
            Modifier.fillMaxWidth().horizontalScroll(rememberScrollState()).padding(horizontal = 12.dp, vertical = 6.dp),
            horizontalArrangement = Arrangement.spacedBy(8.dp), verticalAlignment = Alignment.CenterVertically,
        ) {
            val running = status.running
            Box(
                Modifier.clip(RoundedCornerShape(50)).background(if (running) spec.over else spec.accent)
                    .clickable { if (running) MeterService.stop(this@MainActivity) else startInput() }
                    .padding(horizontal = 18.dp, vertical = 8.dp),
            ) { Text(if (running) "STOP" else "START", color = spec.bgBottom, fontWeight = FontWeight.Black) }
            Box {
                val dev = devices.firstOrNull { it.id == settings.inputDeviceId } ?: InputDevice.AUTO
                Chip("Input: ${dev.label} ▾", spec.accent, status.running && status.source == SourceKind.MIC) { menu = true }
                DropdownMenu(expanded = menu, onDismissRequest = { menu = false }) {
                    devices.forEach { d ->
                        DropdownMenuItem(text = { Text(d.label) }, onClick = {
                            menu = false
                            updateSettings(settings.copy(inputDeviceId = d.id))
                            startInput()
                        })
                    }
                }
            }
            if (Build.VERSION.SDK_INT >= 29) Chip("Phone playback", spec.accent, status.running && status.source == SourceKind.PLAYBACK) { startPlayback() }
            Chip("Analyse file", spec.accent, status.source == SourceKind.FILE && status.running) { openFile.launch(arrayOf("audio/*")) }
            Chip("Demo", spec.accent, status.running && status.source == SourceKind.DEMO) {
                MeterService.stop(this@MainActivity); MonitorEngine.startDemo(this@MainActivity)
            }
        }
    }

    @Composable
    private fun StatusLine() {
        val spec = LocalSpec.current
        val status by MonitorEngine.status.collectAsState()
        Column(Modifier.fillMaxWidth().padding(horizontal = 16.dp)) {
            val src = status.source
            if (src != null) {
                val live = if (status.running) "● " else ""
                val fmtInfo = if (status.sampleRate > 0) "  ·  ${status.sampleRate / 1000.0} kHz  ·  ${status.channels} ch" else ""
                Text("$live${status.label}$fmtInfo  ·  target ${settings.target.name}", color = if (status.running) spec.ok else spec.dim, fontSize = 12.sp, maxLines = 2)
            } else {
                Text("Tap START to measure, or analyse a file. Target: ${settings.target.name}", color = spec.dim, fontSize = 12.sp)
            }
            status.fileProgress?.let { LinearProgressIndicator(progress = { it }, modifier = Modifier.fillMaxWidth().padding(top = 4.dp)) }
            status.message?.let { msg ->
                Row(verticalAlignment = Alignment.CenterVertically, modifier = Modifier.padding(top = 4.dp)) {
                    Text(msg, color = if (status.isError) spec.over else spec.accent2, fontSize = 12.sp, modifier = Modifier.weight(1f))
                    IconButton(onClick = { MonitorEngine.clearMessage() }) { Icon(Icons.Filled.Close, "Dismiss", tint = spec.dim) }
                }
            }
        }
    }
}
