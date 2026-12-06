package com.eezyplugins.monitor.ui

import android.content.Context
import android.os.Build
import androidx.compose.material3.ColorScheme
import androidx.compose.material3.darkColorScheme
import androidx.compose.material3.dynamicDarkColorScheme
import androidx.compose.material3.lightColorScheme
import androidx.compose.runtime.staticCompositionLocalOf
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.dp

/** How bar meters are drawn. */
enum class MeterStyle { GLOW, LED, FLAT, NEEDLE }

/** A complete design language: colours, meter drawing style, shapes and type. */
data class ThemeSpec(
    val id: String,
    val name: String,
    val dark: Boolean,
    val bgTop: Color,
    val bgBottom: Color,
    val card: Color,
    val cardEdge: Color,
    val well: Color,
    val text: Color,
    val dim: Color,
    val accent: Color,
    val accent2: Color,
    val ok: Color,
    val warn: Color,
    val over: Color,
    val style: MeterStyle,
    val corner: Dp,
    val numberFont: FontFamily,
    val glow: Boolean,
    val series: List<Color>,
) {
    /** Colour for a level relative to the target: below, near, above, over the peak limit. */
    fun levelColor(deltaLu: Double): Color = when {
        deltaLu > 3 -> over
        deltaLu > 1 -> warn
        deltaLu > -3 -> ok
        else -> accent2
    }

    fun colorScheme(): ColorScheme = if (dark) darkColorScheme(
        primary = accent, secondary = accent2, background = bgBottom, surface = card,
        onPrimary = bgBottom, onSurface = text, onBackground = text, surfaceVariant = cardEdge, onSurfaceVariant = dim,
        error = over,
    ) else lightColorScheme(
        primary = accent, secondary = accent2, background = bgBottom, surface = card,
        onPrimary = Color.White, onSurface = text, onBackground = text, surfaceVariant = cardEdge, onSurfaceVariant = dim,
        error = over,
    )
}

val LocalSpec = staticCompositionLocalOf { Themes.EEZY }

object Themes {
    private val eezySeries = listOf(
        Color(0xff35d0c0), Color(0xff4cc3ff), Color(0xff8a7dff), Color(0xffff6bd0),
        Color(0xffff6b7a), Color(0xffffb547), Color(0xffb5e655), Color(0xff3fd08a),
    )

    val EEZY = ThemeSpec(
        "eezy", "EEzy Dark", true, Color(0xff12151c), Color(0xff0b0d11), Color(0xff171a21), Color(0xff262b35),
        Color(0xff0d0f13), Color(0xffe6e9ef), Color(0xff7d8596), Color(0xff35d0c0), Color(0xff4cc3ff),
        Color(0xff3fd08a), Color(0xffffb547), Color(0xffff6b7a), MeterStyle.GLOW, 18.dp, FontFamily.SansSerif, true, eezySeries,
    )

    val LED = ThemeSpec(
        "led", "Hardware LED", true, Color(0xff050505), Color(0xff000000), Color(0xff0c0c0c), Color(0xff1f1f1f),
        Color(0xff030303), Color(0xffd8ffd8), Color(0xff5f7a5f), Color(0xff39ff6a), Color(0xffffc640),
        Color(0xff39ff6a), Color(0xffffc640), Color(0xffff3b30), MeterStyle.LED, 4.dp, FontFamily.Monospace, false,
        listOf(Color(0xff39ff6a), Color(0xffffc640), Color(0xff4cc3ff), Color(0xffff3b30)),
    )

    val NEON = ThemeSpec(
        "neon", "Neon Night", true, Color(0xff1a0b2e), Color(0xff07020f), Color(0xff1d0f33), Color(0xff3a1f63),
        Color(0xff0d0519), Color(0xfff3e9ff), Color(0xff9c86c4), Color(0xffff3df2), Color(0xff00e5ff),
        Color(0xff00e5ff), Color(0xffffe066), Color(0xffff3d7f), MeterStyle.GLOW, 22.dp, FontFamily.SansSerif, true,
        listOf(Color(0xffff3df2), Color(0xff00e5ff), Color(0xffffe066), Color(0xff7c4dff)),
    )

    val DAYLIGHT = ThemeSpec(
        "daylight", "Daylight", false, Color(0xfff4f6fa), Color(0xffe6eaf1), Color(0xffffffff), Color(0xffd3d9e4),
        Color(0xffeef1f6), Color(0xff10141c), Color(0xff5a6475), Color(0xff006e66), Color(0xff1565c0),
        Color(0xff00875a), Color(0xffd97706), Color(0xffd32f2f), MeterStyle.FLAT, 14.dp, FontFamily.SansSerif, false,
        listOf(Color(0xff006e66), Color(0xff1565c0), Color(0xff6a1b9a), Color(0xffd97706)),
    )

    val MONO = ThemeSpec(
        "mono", "Mono Pro", true, Color(0xff161616), Color(0xff101010), Color(0xff1b1b1b), Color(0xff2e2e2e),
        Color(0xff0c0c0c), Color(0xfff2f2f2), Color(0xff8a8a8a), Color(0xffff7a1a), Color(0xffd0d0d0),
        Color(0xffd0d0d0), Color(0xffff9a40), Color(0xffff4d2e), MeterStyle.FLAT, 6.dp, FontFamily.SansSerif, false,
        listOf(Color(0xfff2f2f2), Color(0xffff7a1a), Color(0xff9a9a9a), Color(0xff5a5a5a)),
    )

    val VINTAGE = ThemeSpec(
        "vintage", "Vintage VU", true, Color(0xff2b2118), Color(0xff1a140e), Color(0xff33281d), Color(0xff4d3c2b),
        Color(0xfff1e3c4), Color(0xfff6ead0), Color(0xffbfa985), Color(0xffffb547), Color(0xffe0c38c),
        Color(0xff8fbf5a), Color(0xffffb547), Color(0xffe0483e), MeterStyle.NEEDLE, 12.dp, FontFamily.Serif, false,
        listOf(Color(0xffffb547), Color(0xffe0c38c), Color(0xff8fbf5a), Color(0xffe0483e)),
    )

    val ALL = listOf(EEZY, LED, NEON, DAYLIGHT, MONO, VINTAGE)

    const val DYNAMIC_ID = "dynamic"

    fun resolve(id: String, context: Context): ThemeSpec {
        if (id == DYNAMIC_ID) return dynamic(context) ?: EEZY
        return ALL.firstOrNull { it.id == id } ?: EEZY
    }

    /** "Material You": colours from the wallpaper on Android 12+. */
    private fun dynamic(context: Context): ThemeSpec? {
        if (Build.VERSION.SDK_INT < 31) return null
        val c = dynamicDarkColorScheme(context)
        return EEZY.copy(
            id = DYNAMIC_ID, name = "Material You", bgTop = c.surface, bgBottom = c.background, card = c.surfaceContainer,
            cardEdge = c.outlineVariant, well = c.surfaceContainerLowest, text = c.onSurface, dim = c.onSurfaceVariant,
            accent = c.primary, accent2 = c.tertiary, ok = c.primary, style = MeterStyle.FLAT, glow = false,
            series = listOf(c.primary, c.secondary, c.tertiary, c.error),
        )
    }

    fun choices(): List<Pair<String, String>> =
        ALL.map { it.id to it.name } + if (Build.VERSION.SDK_INT >= 31) listOf(DYNAMIC_ID to "Material You") else emptyList()
}
