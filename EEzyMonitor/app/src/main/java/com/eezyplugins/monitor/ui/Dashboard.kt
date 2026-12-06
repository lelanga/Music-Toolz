package com.eezyplugins.monitor.ui

import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.lazy.grid.GridCells
import androidx.compose.foundation.lazy.grid.GridItemSpan
import androidx.compose.foundation.lazy.grid.LazyVerticalGrid
import androidx.compose.foundation.lazy.grid.items
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.Close
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.eezyplugins.monitor.data.AppSettings
import com.eezyplugins.monitor.data.MeterType
import com.eezyplugins.monitor.data.TileConfig
import com.eezyplugins.monitor.data.TileSize
import com.eezyplugins.monitor.dsp.Issue
import com.eezyplugins.monitor.dsp.LoudnessMeter
import com.eezyplugins.monitor.dsp.MeterSnapshot
import kotlin.math.min

/** Everything a tile needs to draw. [frame] is read only inside draw code. */
class MeterData(
    val snap: MeterSnapshot,
    val meter: LoudnessMeter?,
    val issues: List<Issue>,
    val hold: PeakHold,
    val frame: () -> Long,
)

@Composable
fun TileContent(type: MeterType, d: MeterData, settings: AppSettings, modifier: Modifier = Modifier) {
    val t = settings.target
    val rel = settings.relativeLu
    when (type) {
        MeterType.LOUDNESS -> LoudnessTile(d.snap, t, rel, modifier)
        MeterType.BARS -> BarsTile(d.snap, t, rel, d.hold, modifier)
        MeterType.HISTORY -> HistoryTile(d.meter, d.snap, t, settings.historyMinutes, modifier)
        MeterType.ORBIT -> OrbitTile(d.meter, d.snap, t, settings.historyMinutes, rel, modifier)
        MeterType.COMPLIANCE -> ComplianceTile(d.snap, t, modifier)
        MeterType.STATS -> StatsTile(d.snap, modifier)
        MeterType.PLATFORMS -> PlatformsTile(d.snap, modifier)
        MeterType.SPECTRUM -> SpectrumTile(d.meter, d.frame, modifier)
        MeterType.STEREO -> StereoTile(d.meter, d.snap, d.frame, modifier)
        MeterType.ISSUES -> IssuesTile(d.issues, modifier)
    }
}

/**
 * Responsive meter grid: 2 columns on phones, up to 6 on large tablets. Tiles can be moved,
 * resized (width S/M/L/Full and height), hidden, or opened full screen.
 */
@Composable
fun MeterGrid(
    d: MeterData,
    settings: AppSettings,
    editing: Boolean,
    onSettings: (AppSettings) -> Unit,
    onFocus: (MeterType) -> Unit,
    modifier: Modifier = Modifier,
) {
    val spec = LocalSpec.current
    BoxWithConstraints(modifier.fillMaxSize()) {
        val cols = (maxWidth / 170.dp).toInt().coerceIn(2, 6)
        val visible = settings.tiles.filter { it.visible }
        val hidden = settings.tiles.filter { !it.visible }
        fun update(tile: TileConfig, change: (TileConfig) -> TileConfig) =
            onSettings(settings.copy(tiles = settings.tiles.map { if (it.type == tile.type) change(it) else it }))
        fun move(tile: TileConfig, dir: Int) {
            val list = settings.tiles.toMutableList()
            val vis = list.filter { it.visible }
            val i = vis.indexOfFirst { it.type == tile.type }
            val j = i + dir
            if (i < 0 || j !in vis.indices) return
            val a = list.indexOf(vis[i])
            val b = list.indexOf(vis[j])
            list[a] = vis[j]; list[b] = vis[i]
            onSettings(settings.copy(tiles = list))
        }
        LazyVerticalGrid(
            columns = GridCells.Fixed(cols),
            contentPadding = PaddingValues(12.dp),
            horizontalArrangement = Arrangement.spacedBy(10.dp),
            verticalArrangement = Arrangement.spacedBy(10.dp),
            modifier = Modifier.fillMaxSize(),
        ) {
            items(visible, key = { it.type.name }, span = { GridItemSpan(min(cols, it.size.columns)) }) { tile ->
                TileCard(
                    tile, spec, settings.scale, editing,
                    onUp = { move(tile, -1) }, onDown = { move(tile, 1) },
                    onSize = { update(tile) { it.copy(size = TileSize.entries[(it.size.ordinal + 1) % TileSize.entries.size]) } },
                    onTaller = { update(tile) { it.copy(height = (it.height + 0.25f).coerceAtMost(3f)) } },
                    onShorter = { update(tile) { it.copy(height = (it.height - 0.25f).coerceAtLeast(0.6f)) } },
                    onHide = { update(tile) { it.copy(visible = false) } },
                    onFocus = { onFocus(tile.type) },
                    minutes = if (tile.type == MeterType.HISTORY || tile.type == MeterType.ORBIT) settings.historyMinutes else null,
                    onMinutes = {
                        val opts = listOf(1, 5, 15, 60)
                        onSettings(settings.copy(historyMinutes = opts[(opts.indexOf(settings.historyMinutes) + 1) % opts.size]))
                    },
                ) { TileContent(tile.type, d, settings, Modifier.fillMaxSize()) }
            }
            if (editing) item(span = { GridItemSpan(cols) }) {
                Column(Modifier.fillMaxWidth().padding(vertical = 8.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
                    if (hidden.isNotEmpty()) Text("Add meters", color = spec.dim, fontWeight = FontWeight.Bold)
                    Row(horizontalArrangement = Arrangement.spacedBy(8.dp), modifier = Modifier.fillMaxWidth()) {
                        hidden.take(4).forEach { h -> Chip("+ ${h.type.title}", spec.accent) { update(h) { it.copy(visible = true) } } }
                    }
                    if (hidden.size > 4) Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                        hidden.drop(4).forEach { h -> Chip("+ ${h.type.title}", spec.accent) { update(h) { it.copy(visible = true) } } }
                    }
                    Chip("Reset layout", spec.dim) { onSettings(settings.copy(tiles = AppSettings.DEFAULT_TILES)) }
                }
            }
        }
    }
}

@Composable
fun Chip(text: String, color: Color, selected: Boolean = false, onClick: () -> Unit) {
    val spec = LocalSpec.current
    Box(
        Modifier.clip(RoundedCornerShape(50))
            .background(if (selected) color.copy(alpha = 0.25f) else spec.card)
            .border(1.dp, if (selected) color else spec.cardEdge, RoundedCornerShape(50))
            .clickable(onClick = onClick)
            .padding(horizontal = 12.dp, vertical = 7.dp),
    ) { Text(text, color = if (selected) color else spec.text, fontSize = 13.sp, maxLines = 1) }
}

@Composable
private fun TileCard(
    tile: TileConfig, spec: ThemeSpec, scale: Float, editing: Boolean,
    onUp: () -> Unit, onDown: () -> Unit, onSize: () -> Unit, onTaller: () -> Unit, onShorter: () -> Unit,
    onHide: () -> Unit, onFocus: () -> Unit, minutes: Int?, onMinutes: () -> Unit,
    content: @Composable () -> Unit,
) {
    val shape = RoundedCornerShape(spec.corner)
    val color = spec.series[tile.type.ordinal % spec.series.size]
    Column(
        Modifier.fillMaxWidth()
            .height((tile.type.baseHeight * tile.height * scale).dp)
            .clip(shape)
            .background(spec.card)
            .border(1.dp, if (editing) spec.accent.copy(alpha = 0.6f) else spec.cardEdge, shape)
            .clickable(enabled = !editing, onClick = onFocus)
            .padding(12.dp),
    ) {
        Row(verticalAlignment = Alignment.CenterVertically, modifier = Modifier.fillMaxWidth().height(24.dp)) {
            Dot(color)
            Spacer(Modifier.width(8.dp))
            Text(tile.type.title.uppercase(), color = spec.text, fontWeight = FontWeight.Black, fontSize = 12.sp, letterSpacing = 1.sp, maxLines = 1, modifier = Modifier.weight(1f))
            if (editing) {
                SmallButton("‹") { onUp() }
                SmallButton("›") { onDown() }
                SmallButton(tile.size.label) { onSize() }
                SmallButton("−") { onShorter() }
                SmallButton("+") { onTaller() }
                IconButton(onClick = onHide, modifier = Modifier.size(28.dp)) { Icon(Icons.Filled.Close, "Hide", tint = spec.dim) }
            } else if (minutes != null) {
                SmallButton("${minutes}m") { onMinutes() }
            }
        }
        Spacer(Modifier.height(6.dp))
        Box(Modifier.weight(1f).fillMaxWidth()) { content() }
    }
}

@Composable
private fun SmallButton(text: String, onClick: () -> Unit) {
    val spec = LocalSpec.current
    Box(
        Modifier.padding(start = 4.dp).clip(RoundedCornerShape(6.dp)).background(spec.well).clickable(onClick = onClick)
            .padding(horizontal = 8.dp, vertical = 2.dp),
    ) { Text(text, color = spec.text, fontSize = 13.sp, fontWeight = FontWeight.Bold) }
}

/** Full-screen view of one meter, for reading across a room or on a stage. */
@Composable
fun FocusView(type: MeterType, d: MeterData, settings: AppSettings, onClose: () -> Unit) {
    val spec = LocalSpec.current
    Column(Modifier.fillMaxSize().background(spec.bgBottom).padding(16.dp)) {
        Row(verticalAlignment = Alignment.CenterVertically) {
            Text(type.title.uppercase(), color = spec.text, fontWeight = FontWeight.Black, letterSpacing = 1.sp, modifier = Modifier.weight(1f))
            Text("${settings.target.name}  ·  ${clock(d.snap.seconds)}", color = spec.dim, fontSize = 13.sp)
            IconButton(onClick = onClose) { Icon(Icons.Filled.Close, "Close", tint = spec.text) }
        }
        Box(Modifier.weight(1f).fillMaxWidth()) { TileContent(type, d, settings, Modifier.fillMaxSize()) }
        if (type == MeterType.LOUDNESS) {
            Row(Modifier.fillMaxWidth().height(80.dp), horizontalArrangement = Arrangement.SpaceEvenly) {
                Readout("LRA", fmt(d.snap.lra), "LU", spec.text, Modifier.weight(1f))
                Readout("True peak", fmt(d.snap.truePeakMax), "dBTP", if (d.snap.truePeakMax > settings.target.truePeakMax) spec.over else spec.text, Modifier.weight(1f))
                Readout("PLR", fmt(d.snap.plr), "LU", spec.text, Modifier.weight(1f))
            }
        }
    }
}

