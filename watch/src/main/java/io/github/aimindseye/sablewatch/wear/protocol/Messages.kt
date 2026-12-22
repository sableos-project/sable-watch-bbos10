package io.github.aimindseye.sablewatch.wear.protocol

import org.json.JSONArray
import org.json.JSONObject

/** Payloads of the frames. The keys are part of the wire format: see docs/protocol.md. */
object Messages {
    data class HubNotification(val appId: String, val title: String, val body: String)

    data class WifiOffer(val ip: String, val port: Int)

    fun healthSample(timestampSec: Long, steps: Int, heartRate: Int, batteryPct: Int): ByteArray =
        JSONArray().put(
            JSONObject()
                .put("ts", timestampSec)
                .put("steps", steps)
                .put("hr", heartRate)
                .put("sleep", 0) // not available from passive monitoring yet
                .put("bat", batteryPct),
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
