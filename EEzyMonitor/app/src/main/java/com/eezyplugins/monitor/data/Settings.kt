package com.eezyplugins.monitor.data

import android.content.Context
import com.eezyplugins.monitor.dsp.LoudnessTarget

/** Meter tiles that can be placed, resized, reordered and hidden on the dashboard. */
enum class MeterType(val title: String, val baseHeight: Int) {
    LOUDNESS("Loudness", 170),
    BARS("Level meters", 260),
    HISTORY("History", 190),
    ORBIT("Orbit", 280),
    COMPLIANCE("Target check", 150),
    STATS("Statistics", 160),
    PLATFORMS("Streaming preview", 230),
    SPECTRUM("Spectrum", 190),
    STEREO("Stereo & phase", 260),
    ISSUES("Smart issues", 170),
}

/** Tile width in grid columns: 1, 2, 3 or the full row. */
enum class TileSize(val columns: Int, val label: String) { S(1, "S"), M(2, "M"), L(3, "L"), FULL(99, "Full") }

data class TileConfig(val type: MeterType, val size: TileSize, val height: Float, val visible: Boolean)

data class AppSettings(
    val themeId: String = "eezy",
    val targetId: String = LoudnessTarget.DEFAULT.id,
    val customIntegrated: Double = -16.0,
    val customTruePeak: Double = -1.0,
    val inputDeviceId: Int = 0,
    val inputChannels: Int = 0,
    val calibrationDb: Double = 0.0,
    val monoAsDualMono: Boolean = false,
    val keepScreenOn: Boolean = true,
    val relativeLu: Boolean = false,
    val peakFlash: Boolean = true,
    val scale: Float = 1f,
    val historyMinutes: Int = 1,
    val tiles: List<TileConfig> = DEFAULT_TILES,
) {
    val target: LoudnessTarget
        get() = if (targetId == "custom") LoudnessTarget.custom(customIntegrated, customTruePeak)
        else LoudnessTarget.byId(targetId) ?: LoudnessTarget.DEFAULT

    companion object {
        val DEFAULT_TILES = listOf(
            TileConfig(MeterType.LOUDNESS, TileSize.FULL, 1f, true),
            TileConfig(MeterType.BARS, TileSize.M, 1f, true),
            TileConfig(MeterType.COMPLIANCE, TileSize.M, 1f, true),
            TileConfig(MeterType.HISTORY, TileSize.FULL, 1f, true),
            TileConfig(MeterType.STATS, TileSize.M, 1f, true),
            TileConfig(MeterType.ISSUES, TileSize.M, 1f, true),
            TileConfig(MeterType.PLATFORMS, TileSize.M, 1f, true),
            TileConfig(MeterType.STEREO, TileSize.M, 1f, true),
            TileConfig(MeterType.SPECTRUM, TileSize.FULL, 1f, true),
            TileConfig(MeterType.ORBIT, TileSize.M, 1f, false),
        )
    }
}

/** SharedPreferences persistence. Unknown or corrupt values fall back to defaults. */
class SettingsStore(context: Context) {
    private val prefs = context.getSharedPreferences("settings", Context.MODE_PRIVATE)

    fun load(): AppSettings {
        val d = AppSettings()
        return AppSettings(
            themeId = prefs.getString("theme", d.themeId) ?: d.themeId,
            targetId = prefs.getString("target", d.targetId) ?: d.targetId,
            customIntegrated = prefs.getFloat("customI", d.customIntegrated.toFloat()).toDouble(),
            customTruePeak = prefs.getFloat("customTp", d.customTruePeak.toFloat()).toDouble(),
            inputDeviceId = prefs.getInt("device", d.inputDeviceId),
            inputChannels = prefs.getInt("channels", d.inputChannels),
            calibrationDb = prefs.getFloat("cal", 0f).toDouble(),
            monoAsDualMono = prefs.getBoolean("dualMono", d.monoAsDualMono),
            keepScreenOn = prefs.getBoolean("screenOn", d.keepScreenOn),
            relativeLu = prefs.getBoolean("relLu", d.relativeLu),
            peakFlash = prefs.getBoolean("flash", d.peakFlash),
            scale = prefs.getFloat("scale", d.scale).coerceIn(0.6f, 2f),
            historyMinutes = prefs.getInt("histMin", d.historyMinutes),
            tiles = decodeTiles(prefs.getString("tiles", null)),
        )
    }

    fun save(s: AppSettings) {
        prefs.edit()
            .putString("theme", s.themeId).putString("target", s.targetId)
            .putFloat("customI", s.customIntegrated.toFloat()).putFloat("customTp", s.customTruePeak.toFloat())
            .putInt("device", s.inputDeviceId).putInt("channels", s.inputChannels)
            .putFloat("cal", s.calibrationDb.toFloat()).putBoolean("dualMono", s.monoAsDualMono)
            .putBoolean("screenOn", s.keepScreenOn).putBoolean("relLu", s.relativeLu).putBoolean("flash", s.peakFlash)
            .putFloat("scale", s.scale).putInt("histMin", s.historyMinutes)
            .putString("tiles", encodeTiles(s.tiles))
            .apply()
    }

    private fun encodeTiles(t: List<TileConfig>) =
        t.joinToString(";") { "${it.type.name}:${it.size.name}:${it.height}:${if (it.visible) 1 else 0}" }

    private fun decodeTiles(s: String?): List<TileConfig> {
        if (s.isNullOrBlank()) return AppSettings.DEFAULT_TILES
        val parsed = s.split(";").mapNotNull { part ->
            val f = part.split(":")
            if (f.size != 4) return@mapNotNull null
            val type = MeterType.entries.firstOrNull { it.name == f[0] } ?: return@mapNotNull null
            val size = TileSize.entries.firstOrNull { it.name == f[1] } ?: TileSize.M
            TileConfig(type, size, (f[2].toFloatOrNull() ?: 1f).coerceIn(0.6f, 3f), f[3] == "1")
        }.distinctBy { it.type }
        // Tiles added in newer versions are appended hidden-free at the end.
        val missing = AppSettings.DEFAULT_TILES.filter { d -> parsed.none { it.type == d.type } }
        return parsed + missing
    }
}
