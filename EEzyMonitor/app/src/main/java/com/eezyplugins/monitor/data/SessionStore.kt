package com.eezyplugins.monitor.data

import android.content.Context
import com.eezyplugins.monitor.dsp.SessionSummary
import com.eezyplugins.monitor.dsp.Verdict
import org.json.JSONArray
import org.json.JSONObject
import java.io.File

/** Measurement history kept as a small JSON file in app storage (newest first, max [MAX]). */
class SessionStore(context: Context) {
    private val file = File(context.filesDir, "sessions.json")

    @Synchronized
    fun all(): List<SessionSummary> = try {
        if (!file.exists()) emptyList() else {
            val arr = JSONArray(file.readText())
            (0 until arr.length()).mapNotNull { fromJson(arr.optJSONObject(it)) }
        }
    } catch (e: Exception) {
        emptyList()
    }

    @Synchronized
    fun add(s: SessionSummary) = write(listOf(s) + all().take(MAX - 1))

    @Synchronized
    fun delete(startedAtMs: Long) = write(all().filterNot { it.startedAtMs == startedAtMs })

    @Synchronized
    fun clear() { file.delete() }

    private fun write(list: List<SessionSummary>) {
        val arr = JSONArray()
        list.forEach { arr.put(toJson(it)) }
        val tmp = File(file.parentFile, file.name + ".tmp")
        tmp.writeText(arr.toString())
        if (!tmp.renameTo(file)) { file.delete(); tmp.renameTo(file) }
    }

    private fun d(v: Double): Any = if (v.isFinite()) v else JSONObject.NULL

    private fun toJson(s: SessionSummary) = JSONObject().apply {
        put("t", s.startedAtMs); put("src", s.source); put("target", s.targetName); put("sec", s.seconds)
        put("sr", s.sampleRate); put("ch", s.channels); put("i", d(s.integrated)); put("lra", d(s.lra))
        put("tp", d(s.truePeakMax)); put("sp", d(s.samplePeakMax)); put("mm", d(s.maxMomentary)); put("ms", d(s.maxShortTerm))
        put("v", s.verdict.name); put("issues", JSONArray(s.issues))
    }

    private fun fromJson(o: JSONObject?): SessionSummary? {
        o ?: return null
        fun g(k: String) = if (o.isNull(k)) Double.NEGATIVE_INFINITY else o.optDouble(k, Double.NEGATIVE_INFINITY)
        val issues = o.optJSONArray("issues")
        return SessionSummary(
            o.optLong("t"), o.optString("src"), o.optString("target"), o.optDouble("sec", 0.0),
            o.optInt("sr"), o.optInt("ch"), g("i"), if (o.isNull("lra")) 0.0 else o.optDouble("lra", 0.0), g("tp"), g("sp"), g("mm"), g("ms"),
            runCatching { Verdict.valueOf(o.optString("v")) }.getOrDefault(Verdict.PENDING),
            if (issues == null) emptyList() else (0 until issues.length()).map { issues.optString(it) },
        )
    }

    companion object { const val MAX = 200 }
}
