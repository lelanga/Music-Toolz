package com.eezyplugins.monitor.ui

import java.util.Locale

fun fmt(v: Double, decimals: Int = 1): String =
    if (v.isFinite() && v > -199) String.format(Locale.US, "%.${decimals}f", v) else "--"

fun fmtSigned(v: Double, decimals: Int = 1): String =
    if (!v.isFinite()) "--" else String.format(Locale.US, "%+.${decimals}f", v)

fun clock(seconds: Double): String {
    val t = seconds.toLong()
    return if (t >= 3600) String.format(Locale.US, "%d:%02d:%02d", t / 3600, t / 60 % 60, t % 60)
    else String.format(Locale.US, "%d:%02d", t / 60, t % 60)
}

/** Shows a loudness either as absolute LUFS or relative LU to the target (EBU "LU" mode). */
fun loud(v: Double, target: Double, relative: Boolean): String =
    if (relative) fmtSigned(v - target) else fmt(v)

fun loudUnit(relative: Boolean) = if (relative) "LU" else "LUFS"
