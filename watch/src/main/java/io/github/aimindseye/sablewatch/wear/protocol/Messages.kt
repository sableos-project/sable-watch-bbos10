package io.github.aimindseye.sablewatch.wear.protocol

import io.github.aimindseye.sablewatch.wear.health.HeartRateLog
import org.json.JSONArray
import org.json.JSONObject

/** Payloads of the frames. The keys are part of the wire format: see docs/protocol.md. */
object Messages {
    data class HubNotification(val appId: String, val title: String, val body: String)

    data class WifiOffer(val ip: String, val port: Int)

    /** The totals count from midnight. Null: not known, and left out of the message. */
    data class HealthSample(
        val timestampSec: Long,
        val steps: Int?,
        val batteryPct: Int,
        val charging: Boolean,
        val distanceMetres: Int?,
        val calories: Int?,
        val floors: Int?,
    )

    /** Heart rates carry the time they were measured, so they are entries of their own. */
    fun heartRates(entries: List<HeartRateLog.Entry>): ByteArray {
        val batch = JSONArray()
        entries.forEach { batch.put(JSONObject().put("ts", it.timestampSec).put("hr", it.bpm)) }
        return batch.toString().toByteArray()
    }

    fun healthTotals(sample: HealthSample): ByteArray =
        JSONArray().put(
            JSONObject()
                .put("ts", sample.timestampSec)
                .put("steps", sample.steps ?: 0)
                .put("sleep", 0) // not available from passive monitoring yet
                .put("bat", sample.batteryPct)
                // put() drops a key whose value is null.
                .put("dist", sample.distanceMetres)
                .put("cal", sample.calories)
                .put("floors", sample.floors)
                .put("chg", if (sample.charging) 1 else 0),
        ).toString().toByteArray()

    fun quickReply(appId: String, title: String, text: String): ByteArray =
        JSONObject()
            .put("action", "reply")
            .put("app", appId)
            .put("title", title)
            .put("text", text)
            .toString().toByteArray()

    fun parseNotification(payload: ByteArray): HubNotification? = parse(payload) { json ->
        HubNotification(json.optString("app"), json.optString("title"), json.optString("body"))
    }

    fun parseWifiOffer(payload: ByteArray): WifiOffer? = parse(payload) { json ->
        WifiOffer(json.optString("ip"), json.optInt("port", SableProtocol.SABLE_TCP_SYNC_PORT))
            .takeIf { it.port in 1..65535 }
    }

    // A frame with a valid checksum can still hold anything, so never throw.
    private fun <T> parse(payload: ByteArray, read: (JSONObject) -> T?): T? =
        runCatching { read(JSONObject(String(payload))) }.getOrNull()
}
