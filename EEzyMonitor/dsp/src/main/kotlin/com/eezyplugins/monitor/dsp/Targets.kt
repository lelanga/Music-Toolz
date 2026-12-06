package com.eezyplugins.monitor.dsp

/**
 * Delivery targets. Streaming values are what the services publish or are widely measured to use;
 * services do not publish their exact algorithms, so normalization previews are estimates.
 */
data class LoudnessTarget(
    val id: String,
    val name: String,
    val group: Group,
    val integrated: Double,
    val tolerance: Double,
    val truePeakMax: Double,
    /** Advisory maximum loudness range, or null when the spec sets none. */
    val maxLra: Double? = null,
    /** Normalization behaviour for streaming previews. */
    val turnsUp: Boolean = false,
    val note: String = "",
) {
    enum class Group(val label: String) { BROADCAST("Broadcast"), STREAMING("Music streaming"), VIDEO("Video & social"), SPEECH("Podcast & speech"), CUSTOM("Custom") }

    companion object {
        val ALL: List<LoudnessTarget> = listOf(
            LoudnessTarget("ebu_r128", "EBU R128", Group.BROADCAST, -23.0, 0.5, -1.0, 20.0, note = "Europe broadcast. ±1 LU for live."),
            LoudnessTarget("atsc_a85", "ATSC A/85", Group.BROADCAST, -24.0, 2.0, -2.0, note = "US broadcast (CALM Act)."),
            LoudnessTarget("arib_trb32", "ARIB TR-B32", Group.BROADCAST, -24.0, 1.0, -1.0, note = "Japan broadcast."),
            LoudnessTarget("op59", "Free TV OP-59", Group.BROADCAST, -24.0, 1.0, -2.0, note = "Australia broadcast."),
            LoudnessTarget("netflix", "Netflix", Group.BROADCAST, -27.0, 2.0, -2.0, note = "Spec is dialogue-gated; this meter shows program loudness."),
            LoudnessTarget("spotify", "Spotify", Group.STREAMING, -14.0, 1.0, -1.0, turnsUp = true, note = "Normal setting. Quiet tracks are raised only up to -1 dBTP."),
            LoudnessTarget("spotify_loud", "Spotify Loud", Group.STREAMING, -11.0, 1.0, -1.0, turnsUp = true),
            LoudnessTarget("apple_music", "Apple Music", Group.STREAMING, -16.0, 1.0, -1.0, turnsUp = true, note = "Sound Check."),
            LoudnessTarget("tidal", "Tidal", Group.STREAMING, -14.0, 1.0, -1.0),
            LoudnessTarget("amazon_music", "Amazon Music", Group.STREAMING, -14.0, 1.0, -1.0),
            LoudnessTarget("deezer", "Deezer", Group.STREAMING, -15.0, 1.0, -1.0),
            LoudnessTarget("soundcloud", "SoundCloud", Group.STREAMING, -14.0, 1.0, -1.0),
            LoudnessTarget("youtube", "YouTube", Group.VIDEO, -14.0, 1.0, -1.0, note = "Turns loud uploads down only."),
            LoudnessTarget("social", "TikTok / Instagram", Group.VIDEO, -14.0, 1.5, -1.0, note = "No published spec; -14 LUFS is common practice."),
            LoudnessTarget("apple_podcasts", "Apple Podcasts", Group.SPEECH, -16.0, 1.0, -1.0, 8.0),
            LoudnessTarget("aes_speech", "AES TD1008 speech", Group.SPEECH, -18.0, 1.0, -1.0, 8.0, note = "AES streaming recommendation for speech."),
        )

        val DEFAULT: LoudnessTarget get() = ALL.first { it.id == "spotify" }

        fun byId(id: String?): LoudnessTarget? = ALL.firstOrNull { it.id == id }

        fun custom(integrated: Double, truePeakMax: Double, tolerance: Double = 1.0) =
            LoudnessTarget("custom", "Custom", Group.CUSTOM, integrated, tolerance, truePeakMax)
    }
}

/** What a streaming service would do to a track at [integrated] LUFS with [truePeak] dBTP. */
data class NormalizationPreview(val target: LoudnessTarget, val gainDb: Double, val resultLufs: Double, val limitedByPeak: Boolean)

object Normalization {
    fun preview(target: LoudnessTarget, integrated: Double, truePeak: Double): NormalizationPreview? {
        if (!integrated.isFinite()) return null
        var gain = target.integrated - integrated
        var limited = false
        if (gain > 0) {
            if (!target.turnsUp) gain = 0.0
            else if (truePeak.isFinite()) {
                val headroom = target.truePeakMax - truePeak
                if (gain > headroom) { gain = maxOf(0.0, headroom); limited = true }
            }
        }
        return NormalizationPreview(target, gain, integrated + gain, limited)
    }

    fun streamingTargets(): List<LoudnessTarget> =
        LoudnessTarget.ALL.filter { it.group == LoudnessTarget.Group.STREAMING || it.group == LoudnessTarget.Group.VIDEO }
}
