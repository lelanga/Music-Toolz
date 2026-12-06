package com.eezyplugins.monitor.audio

import android.Manifest
import android.annotation.SuppressLint
import android.content.Context
import android.content.pm.PackageManager
import android.media.AudioAttributes
import android.media.AudioFormat
import android.media.AudioManager
import android.media.AudioPlaybackCaptureConfiguration
import android.media.AudioRecord
import android.media.MediaRecorder
import android.media.projection.MediaProjection
import android.net.Uri
import android.os.Build
import android.os.Process
import android.os.SystemClock
import androidx.annotation.RequiresApi
import androidx.core.content.ContextCompat
import com.eezyplugins.monitor.data.SessionStore
import com.eezyplugins.monitor.dsp.DemoSignal
import com.eezyplugins.monitor.dsp.Issue
import com.eezyplugins.monitor.dsp.IssueDetector
import com.eezyplugins.monitor.dsp.LoudnessMeter
import com.eezyplugins.monitor.dsp.LoudnessTarget
import com.eezyplugins.monitor.dsp.Loudness
import com.eezyplugins.monitor.dsp.SessionSummary
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow

enum class SourceKind(val label: String) { MIC("Input"), PLAYBACK("Phone playback"), FILE("File"), DEMO("Demo signal") }

data class EngineStatus(
    val running: Boolean = false,
    val source: SourceKind? = null,
    val label: String = "",
    val sampleRate: Int = 0,
    val channels: Int = 0,
    val message: String? = null,
    val isError: Boolean = false,
    /** 0..1 while a file is being analyzed, null otherwise. */
    val fileProgress: Float? = null,
    val finished: Boolean = false,
)

/** Options for live input. */
data class InputOptions(
    val deviceId: Int = 0,
    /** 0 = auto (stereo if possible), else 1, 2, 6 or 8. */
    val channels: Int = 0,
    val calibrationDb: Double = 0.0,
    val monoAsDualMono: Boolean = false,
)

/**
 * Process-wide audio engine: owns one capture/analysis thread and the current [LoudnessMeter].
 * Start/stop calls come from the main thread; the worker never blocks them for long.
 */
object MonitorEngine {
    private val _status = MutableStateFlow(EngineStatus())
    val status: StateFlow<EngineStatus> = _status

    private val _issues = MutableStateFlow<List<Issue>>(emptyList())
    val issues: StateFlow<List<Issue>> = _issues

    @Volatile var meter: LoudnessMeter? = null
        private set

    @Volatile private var target: LoudnessTarget = LoudnessTarget.DEFAULT
    @Volatile private var detector = IssueDetector(target)
    @Volatile private var worker: Thread? = null
    @Volatile private var stopFlag = false
    @Volatile private var startedAtMs = 0L
    @Volatile private var calibrationGain = 1.0
    private var projection: MediaProjection? = null
    private var appContext: Context? = null
    private var lastInput: InputOptions = InputOptions()

    fun init(context: Context) { if (appContext == null) appContext = context.applicationContext }

    fun setTarget(t: LoudnessTarget) {
        target = t
        detector.target = t
    }

    fun setCalibration(db: Double) {
        calibrationGain = Loudness.gain(db)
        meter?.inputGain = calibrationGain
    }

    fun reset() {
        meter?.requestReset()
        detector = IssueDetector(target, _status.value.source == SourceKind.MIC)
        _issues.value = emptyList()
        startedAtMs = System.currentTimeMillis()
    }

    val isLive: Boolean get() = _status.value.running && _status.value.source.let { it == SourceKind.MIC || it == SourceKind.PLAYBACK }

    // ---------------------------------------------------------------- live microphone / line / USB

    @SuppressLint("MissingPermission")
    fun startMic(context: Context, options: InputOptions, deviceLabel: String) {
        init(context)
        stop(save = true)
        if (ContextCompat.checkSelfPermission(context, Manifest.permission.RECORD_AUDIO) != PackageManager.PERMISSION_GRANTED) {
            fail("Microphone permission is needed to measure live audio.")
            return
        }
        lastInput = options
        calibrationGain = Loudness.gain(options.calibrationDb)
        val opened = openRecorder(context, options)
        if (opened == null) {
            fail("Could not open the input. Try another input, channel count, or close apps using the mic.")
            return
        }
        val (rec, info) = opened
        launch(SourceKind.MIC, deviceLabel, info, options.monoAsDualMono) { m, buf -> readLoop(rec, info, m, buf) }
    }

    /** Restarts live input with new options (e.g. after hot-plug), keeping nothing from the old run. */
    fun restartMic(context: Context, options: InputOptions, deviceLabel: String, note: String?) {
        startMic(context, options, deviceLabel)
        if (note != null && _status.value.running) _status.value = _status.value.copy(message = note, isError = false)
    }

    val currentInput: InputOptions get() = lastInput

    private class RecInfo(val sampleRate: Int, val channels: Int, val float: Boolean)

    @SuppressLint("MissingPermission")
    private fun openRecorder(context: Context, o: InputOptions): Pair<AudioRecord, RecInfo>? {
        val am = context.getSystemService(Context.AUDIO_SERVICE) as AudioManager
        val wanted = if (o.channels == 0) 2 else o.channels
        val channelTries = linkedSetOf(wanted, 2, 1).toList()
        val rates = intArrayOf(48000, 44100, 96000, 32000, 16000)
        val unprocessed = Build.VERSION.SDK_INT >= 24 &&
            am.getProperty(AudioManager.PROPERTY_SUPPORT_AUDIO_SOURCE_UNPROCESSED) == "true"
        val sources = buildList {
            if (unprocessed) add(MediaRecorder.AudioSource.UNPROCESSED)
            add(MediaRecorder.AudioSource.VOICE_RECOGNITION)
            add(MediaRecorder.AudioSource.MIC)
        }
        val floats = if (Build.VERSION.SDK_INT >= 23) listOf(true, false) else listOf(false)
        for (ch in channelTries) for (rate in rates) for (fl in floats) for (src in sources) {
            val rec = tryOpen(src, rate, ch, fl) ?: continue
            if (Build.VERSION.SDK_INT >= 23 && o.deviceId != 0) {
                val dev = am.getDevices(AudioManager.GET_DEVICES_INPUTS).firstOrNull { it.id == o.deviceId }
                if (dev != null) rec.setPreferredDevice(dev)
            }
            try {
                rec.startRecording()
            } catch (e: IllegalStateException) {
                rec.release(); continue
            }
            if (rec.recordingState != AudioRecord.RECORDSTATE_RECORDING) { rec.release(); continue }
            return rec to RecInfo(rec.sampleRate, rec.channelCount, fl)
        }
        return null
    }

    @SuppressLint("MissingPermission")
    private fun tryOpen(source: Int, rate: Int, channels: Int, float: Boolean): AudioRecord? {
        val encoding = if (float) AudioFormat.ENCODING_PCM_FLOAT else AudioFormat.ENCODING_PCM_16BIT
        val bytes = if (float) 4 else 2
        return try {
            val rec = if (channels <= 2) {
                val mask = if (channels == 1) AudioFormat.CHANNEL_IN_MONO else AudioFormat.CHANNEL_IN_STEREO
                val min = AudioRecord.getMinBufferSize(rate, mask, encoding)
                if (min <= 0) return null
                val size = maxOf(min * 2, rate / 10 * channels * bytes)
                AudioRecord(source, rate, mask, encoding, size)
            } else {
                if (Build.VERSION.SDK_INT < 23) return null
                buildIndexed(source, rate, channels, encoding, rate / 10 * channels * bytes * 2)
            }
            if (rec.state == AudioRecord.STATE_INITIALIZED) rec else { rec.release(); null }
        } catch (e: Exception) {
            null
        }
    }

    @SuppressLint("MissingPermission")
    @RequiresApi(23)
    private fun buildIndexed(source: Int, rate: Int, channels: Int, encoding: Int, size: Int): AudioRecord =
        AudioRecord.Builder()
            .setAudioSource(source)
            .setAudioFormat(
                AudioFormat.Builder().setSampleRate(rate).setEncoding(encoding)
                    .setChannelIndexMask((1 shl channels) - 1).build(),
            )
            .setBufferSizeInBytes(size)
            .build()

    private fun readLoop(rec: AudioRecord, info: RecInfo, meter: LoudnessMeter, buf: FloatArray) {
        val shorts = if (info.float) null else ShortArray(buf.size)
        try {
            while (!stopFlag) {
                val n = if (info.float && Build.VERSION.SDK_INT >= 23) {
                    readFloat(rec, buf)
                } else {
                    val s = shorts!!
                    val r = rec.read(s, 0, s.size)
                    for (i in 0 until maxOf(0, r)) buf[i] = s[i] / 32768f
                    r
                }
                if (n < 0) { postError("Input stopped (error $n). The device may have been unplugged."); break }
                if (n == 0) continue
                feed(meter, buf, n / info.channels)
            }
        } finally {
            try { rec.stop() } catch (_: IllegalStateException) {}
            rec.release()
        }
    }

    @RequiresApi(23)
    private fun readFloat(rec: AudioRecord, buf: FloatArray): Int = rec.read(buf, 0, buf.size, AudioRecord.READ_BLOCKING)

    // ---------------------------------------------------------------- playback capture (Android 10+)

    @SuppressLint("MissingPermission")
    @RequiresApi(29)
    fun startPlayback(context: Context, mp: MediaProjection) {
        init(context)
        stop(save = true)
        projection = mp
        val rec = try {
            val cfg = AudioPlaybackCaptureConfiguration.Builder(mp)
                .addMatchingUsage(AudioAttributes.USAGE_MEDIA)
                .addMatchingUsage(AudioAttributes.USAGE_GAME)
                .addMatchingUsage(AudioAttributes.USAGE_UNKNOWN)
                .build()
            AudioRecord.Builder()
                .setAudioPlaybackCaptureConfig(cfg)
                .setAudioFormat(
                    AudioFormat.Builder().setEncoding(AudioFormat.ENCODING_PCM_FLOAT).setSampleRate(48000)
                        .setChannelMask(AudioFormat.CHANNEL_IN_STEREO).build(),
                )
                .setBufferSizeInBytes(48000 / 5 * 2 * 4)
                .build()
        } catch (e: Exception) {
            null
        }
        if (rec == null || rec.state != AudioRecord.STATE_INITIALIZED) {
            rec?.release()
            fail("Playback capture is not available on this device.")
            stopProjection()
            return
        }
        try { rec.startRecording() } catch (e: IllegalStateException) {
            rec.release(); fail("Playback capture could not start."); stopProjection(); return
        }
        val info = RecInfo(rec.sampleRate, rec.channelCount, true)
        launch(SourceKind.PLAYBACK, "Phone playback", info, false) { m, buf -> readLoop(rec, info, m, buf) }
        _status.value = _status.value.copy(message = "Apps that block capture (some music apps) will read as silence.")
    }

    private fun stopProjection() {
        try { projection?.stop() } catch (_: Exception) {}
        projection = null
    }

    // ---------------------------------------------------------------- file and demo

    fun startFile(context: Context, uri: Uri, name: String) {
        init(context)
        stop(save = true)
        val ctx = context.applicationContext
        stopFlag = false
        startedAtMs = System.currentTimeMillis()
        detector = IssueDetector(target, false)
        _issues.value = emptyList()
        _status.value = EngineStatus(running = true, source = SourceKind.FILE, label = name, fileProgress = 0f)
        val t = Thread({
            val result = try {
                FileAnalyzer(ctx, uri).run(
                    shouldStop = { stopFlag },
                    onFormat = { rate, ch ->
                        val m = LoudnessMeter(rate, ch.coerceIn(1, 16)).also { it.inputGain = 1.0 }
                        meter = m
                        _status.value = _status.value.copy(sampleRate = rate, channels = ch)
                        m
                    },
                    onAudio = { m, buf, frames -> feed(m, buf, frames) },
                    onProgress = { p -> _status.value = _status.value.copy(fileProgress = p) },
                )
            } catch (e: Exception) {
                e.message ?: "Could not read this file."
            }
            val s = _status.value
            if (result != null) {
                _status.value = s.copy(running = false, fileProgress = null, message = result, isError = true)
            } else {
                saveSession()
                _status.value = s.copy(
                    running = false, fileProgress = null, finished = !stopFlag,
                    message = if (stopFlag) "Analysis stopped." else "Analysis complete. Saved to history.",
                )
            }
        }, "eezy-file")
        worker = t
        t.start()
    }

    fun startDemo(context: Context) {
        init(context)
        stop(save = true)
        val rate = 48000
        val info = RecInfo(rate, 2, true)
        val gen = DemoSignal(rate)
        launch(SourceKind.DEMO, "Demo signal", info, false) { m, buf ->
            val frames = buf.size / 2
            val start = SystemClock.elapsedRealtimeNanos()
            var produced = 0L
            while (!stopFlag) {
                gen.render(buf, frames)
                feed(m, buf, frames)
                produced += frames
                val due = start + produced * 1_000_000_000L / rate
                val wait = (due - SystemClock.elapsedRealtimeNanos()) / 1_000_000L
                if (wait > 0) try { Thread.sleep(wait) } catch (_: InterruptedException) { break }
            }
        }
    }

    // ---------------------------------------------------------------- common

    private fun launch(
        kind: SourceKind, label: String, info: RecInfo, monoAsDual: Boolean,
        body: (LoudnessMeter, FloatArray) -> Unit,
    ) {
        val m = LoudnessMeter(info.sampleRate, info.channels, monoAsDual).also { it.inputGain = if (kind == SourceKind.MIC) calibrationGain else 1.0 }
        meter = m
        stopFlag = false
        startedAtMs = System.currentTimeMillis()
        detector = IssueDetector(target, kind == SourceKind.MIC)
        _issues.value = emptyList()
        _status.value = EngineStatus(true, kind, label, info.sampleRate, info.channels)
        val frames = maxOf(256, info.sampleRate / 50) // 20 ms blocks
        val t = Thread({
            Process.setThreadPriority(Process.THREAD_PRIORITY_AUDIO)
            try {
                body(m, FloatArray(frames * info.channels))
            } catch (e: Exception) {
                postError("Audio error: ${e.message ?: e.javaClass.simpleName}")
            }
        }, "eezy-audio")
        worker = t
        t.start()
    }

    private var lastSegments = -1L

    private fun feed(m: LoudnessMeter, buf: FloatArray, frames: Int) {
        m.process(buf, frames)
        val s = m.snapshot
        if (s.segments != lastSegments) {
            lastSegments = s.segments
            val d = detector
            if (d.update(s)) _issues.value = d.active
        }
    }

    private fun postError(msg: String) {
        _status.value = _status.value.copy(running = false, message = msg, isError = true)
    }

    private fun fail(msg: String) {
        _status.value = EngineStatus(message = msg, isError = true)
    }

    /** Stops the current source. With [save], a measurement of 5 s or more goes to history. */
    fun stop(save: Boolean = true) {
        val t = worker
        stopFlag = true
        if (t != null && t !== Thread.currentThread()) {
            t.interrupt()
            try { t.join(1500) } catch (_: InterruptedException) {}
        }
        worker = null
        val st = _status.value
        if (save && st.running && st.source != SourceKind.FILE) saveSession()
        stopProjection()
        if (st.running) _status.value = st.copy(running = false, fileProgress = null)
    }

    private fun saveSession() {
        val ctx = appContext ?: return
        val m = meter ?: return
        val s = m.snapshot
        if (s.seconds < 5 || !s.integrated.isFinite()) return
        val st = _status.value
        val label = when (st.source) {
            SourceKind.FILE -> st.label
            null -> "Unknown"
            else -> if (st.label.isNotEmpty()) st.label else st.source.label
        }
        SessionStore(ctx).add(SessionSummary.of(s, startedAtMs, label, target, detector.log.toList()))
    }

    fun reportError(msg: String) = postError(msg)

    fun clearMessage() {
        _status.value = _status.value.copy(message = null, isError = false)
    }
}
