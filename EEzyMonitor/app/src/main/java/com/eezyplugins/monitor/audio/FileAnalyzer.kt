package com.eezyplugins.monitor.audio

import android.content.Context
import android.media.AudioFormat
import android.media.MediaCodec
import android.media.MediaExtractor
import android.media.MediaFormat
import android.net.Uri
import android.os.Build
import com.eezyplugins.monitor.dsp.LoudnessMeter
import java.nio.ByteBuffer
import java.nio.ByteOrder

/**
 * Decodes an audio file with the platform codecs (WAV, MP3, AAC/M4A, FLAC, OGG/Opus where supported)
 * and feeds it to a meter faster than real time.
 */
class FileAnalyzer(private val context: Context, private val uri: Uri) {

    /** Returns null on success or a user-facing error message. */
    fun run(
        shouldStop: () -> Boolean,
        onFormat: (sampleRate: Int, channels: Int) -> LoudnessMeter,
        onAudio: (LoudnessMeter, FloatArray, Int) -> Unit,
        onProgress: (Float) -> Unit,
    ): String? {
        val extractor = MediaExtractor()
        var codec: MediaCodec? = null
        try {
            extractor.setDataSource(context, uri, null)
            val track = (0 until extractor.trackCount).firstOrNull {
                extractor.getTrackFormat(it).getString(MediaFormat.KEY_MIME)?.startsWith("audio/") == true
            } ?: return "This file has no audio track."
            extractor.selectTrack(track)
            val inFormat = extractor.getTrackFormat(track)
            val mime = inFormat.getString(MediaFormat.KEY_MIME)!!
            val durationUs = if (inFormat.containsKey(MediaFormat.KEY_DURATION)) inFormat.getLong(MediaFormat.KEY_DURATION) else 0L
            if (Build.VERSION.SDK_INT >= 24) inFormat.setInteger(MediaFormat.KEY_PCM_ENCODING, AudioFormat.ENCODING_PCM_FLOAT)
            codec = try {
                MediaCodec.createDecoderByType(mime)
            } catch (e: Exception) {
                return "This audio format ($mime) is not supported on this device."
            }
            try {
                codec.configure(inFormat, null, null, 0)
            } catch (e: Exception) {
                // Some decoders refuse float output; retry with their default (16-bit).
                if (Build.VERSION.SDK_INT >= 24) inFormat.setInteger(MediaFormat.KEY_PCM_ENCODING, AudioFormat.ENCODING_PCM_16BIT)
                codec.configure(inFormat, null, null, 0)
            }
            codec.start()

            val info = MediaCodec.BufferInfo()
            var inputDone = false
            var meter: LoudnessMeter? = null
            var channels = inFormat.getIntegerOr(MediaFormat.KEY_CHANNEL_COUNT, 2)
            var rate = inFormat.getIntegerOr(MediaFormat.KEY_SAMPLE_RATE, 48000)
            var encoding = AudioFormat.ENCODING_PCM_16BIT
            var floats = FloatArray(0)
            var lastProgress = -1f

            while (!shouldStop()) {
                if (!inputDone) {
                    val inIndex = codec.dequeueInputBuffer(10_000)
                    if (inIndex >= 0) {
                        val buf = inputBuffer(codec, inIndex)
                        val size = extractor.readSampleData(buf, 0)
                        if (size < 0) {
                            codec.queueInputBuffer(inIndex, 0, 0, 0, MediaCodec.BUFFER_FLAG_END_OF_STREAM)
                            inputDone = true
                        } else {
                            codec.queueInputBuffer(inIndex, 0, size, extractor.sampleTime, 0)
                            extractor.advance()
                        }
                    }
                }
                val outIndex = codec.dequeueOutputBuffer(info, 10_000)
                when {
                    outIndex == MediaCodec.INFO_OUTPUT_FORMAT_CHANGED -> {
                        val f = codec.outputFormat
                        channels = f.getIntegerOr(MediaFormat.KEY_CHANNEL_COUNT, channels)
                        rate = f.getIntegerOr(MediaFormat.KEY_SAMPLE_RATE, rate)
                        encoding = f.getIntegerOr(MediaFormat.KEY_PCM_ENCODING, AudioFormat.ENCODING_PCM_16BIT)
                        if (meter == null || meter.sampleRate != rate || meter.channels != channels) {
                            if (channels !in 1..16) return "Unsupported channel count: $channels."
                            meter = onFormat(rate, channels)
                        }
                    }
                    outIndex >= 0 -> {
                        if (info.size > 0) {
                            if (meter == null) {
                                if (channels !in 1..16) return "Unsupported channel count: $channels."
                                meter = onFormat(rate, channels)
                            }
                            val out = outputBuffer(codec, outIndex)
                            out.position(info.offset)
                            out.limit(info.offset + info.size)
                            val samples = toFloats(out.slice().order(ByteOrder.nativeOrder()), encoding, floats)
                            floats = samples.first
                            val frames = samples.second / channels
                            if (frames > 0) onAudio(meter, floats, frames)
                        }
                        codec.releaseOutputBuffer(outIndex, false)
                        if (durationUs > 0) {
                            val p = (info.presentationTimeUs.toFloat() / durationUs).coerceIn(0f, 1f)
                            if (p - lastProgress >= 0.01f) { lastProgress = p; onProgress(p) }
                        }
                        if (info.flags and MediaCodec.BUFFER_FLAG_END_OF_STREAM != 0) break
                    }
                }
            }
            if (meter == null) return "No audio could be decoded from this file."
            onProgress(1f)
            return null
        } catch (e: Exception) {
            return "Could not read this file: ${e.message ?: e.javaClass.simpleName}"
        } finally {
            try { codec?.stop() } catch (_: Exception) {}
            try { codec?.release() } catch (_: Exception) {}
            extractor.release()
        }
    }

    private fun MediaFormat.getIntegerOr(key: String, default: Int): Int =
        if (containsKey(key)) getInteger(key) else default

    @Suppress("DEPRECATION")
    private fun inputBuffer(codec: MediaCodec, index: Int): ByteBuffer =
        if (Build.VERSION.SDK_INT >= 21) codec.getInputBuffer(index)!! else codec.inputBuffers[index]

    @Suppress("DEPRECATION")
    private fun outputBuffer(codec: MediaCodec, index: Int): ByteBuffer =
        if (Build.VERSION.SDK_INT >= 21) codec.getOutputBuffer(index)!! else codec.outputBuffers[index]

    /** Converts PCM bytes to floats, reusing [reuse] when large enough. Returns (array, sampleCount). */
    private fun toFloats(b: ByteBuffer, encoding: Int, reuse: FloatArray): Pair<FloatArray, Int> {
        val bytesPer = when (encoding) {
            AudioFormat.ENCODING_PCM_FLOAT -> 4
            AudioFormat.ENCODING_PCM_8BIT -> 1
            ENCODING_PCM_24BIT_PACKED -> 3
            ENCODING_PCM_32BIT -> 4
            else -> 2
        }
        val n = b.remaining() / bytesPer
        val out = if (reuse.size >= n) reuse else FloatArray(n)
        when (encoding) {
            AudioFormat.ENCODING_PCM_FLOAT -> b.asFloatBuffer().get(out, 0, n)
            AudioFormat.ENCODING_PCM_8BIT -> for (i in 0 until n) out[i] = ((b.get().toInt() and 0xff) - 128) / 128f
            ENCODING_PCM_24BIT_PACKED -> for (i in 0 until n) {
                val lo = b.get().toInt() and 0xff
                val mid = b.get().toInt() and 0xff
                val hi = b.get().toInt()
                out[i] = ((hi shl 16) or (mid shl 8) or lo) / 8388608f
            }
            ENCODING_PCM_32BIT -> for (i in 0 until n) out[i] = (b.getInt() / 2147483648.0).toFloat()
            else -> { val s = b.asShortBuffer(); for (i in 0 until n) out[i] = s.get() / 32768f }
        }
        return out to n
    }

    private companion object {
        const val ENCODING_PCM_24BIT_PACKED = 21
        const val ENCODING_PCM_32BIT = 22
    }
}
