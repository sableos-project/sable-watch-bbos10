package io.github.aimindseye.sablewatch.wear.protocol

import io.github.aimindseye.sablewatch.wear.health.HeartRateLog
import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Test
import java.io.File

/** Checks this side of the protocol against the frames shared with the C++ engine. */
class SableProtocolTest {
    private class Vector(val type: Int, val payload: ByteArray, val frame: ByteArray)

    private val vectors = File(System.getProperty("sable.vectors")!!).readLines()
        .filter { it.isNotBlank() && !it.startsWith("#") }
        .associate { line ->
            val (name, type, payload, hex) = line.split('\t')
            name to Vector(type.toInt(), payload.toByteArray(), hex.chunked(2).map { it.toInt(16).toByte() }.toByteArray())
        }

    private fun vector(name: String) = vectors.getValue(name)

    @Test
    fun encodesTheSharedFrames() {
        for (v in vectors.values) {
            val type = SableProtocol.MsgType.entries.first { it.code.toInt() == v.type }
            assertArrayEquals(v.frame, SableProtocol.encode(type, v.payload))
        }
    }

    @Test
    fun decodesFramesThatArriveOneByteAtATime() {
        val parser = SableProtocol.StreamParser()
        val frames = mutableListOf<SableProtocol.Frame>()
        for (v in vectors.values) {
            for (byte in v.frame) {
                parser.push(byteArrayOf(byte))
                frames += parser.drain()
            }
        }
        assertEquals(vectors.size, frames.size)
        vectors.values.zip(frames).forEach { (v, f) -> assertArrayEquals(v.payload, f.payload) }
    }

    @Test
    fun recoversAfterGarbageAndDamage() {
        val good = vector("notification").frame
        val damaged = good.copyOf().also { it[it.size - 1] = 0 }
        val parser = SableProtocol.StreamParser()
        parser.push(byteArrayOf(1, 2, 0x53) + damaged + good)
        assertArrayEquals(vector("notification").payload, parser.drain().single().payload)
    }

    @Test
    fun chunksForBleRebuildTheFrame() {
        val frame = vector("notification").frame
        val chunks = SableProtocol.chunkForBle(frame, 23)
        assertEquals(20, chunks.maxOf { it.size })
        assertArrayEquals(frame, chunks.reduce(ByteArray::plus))
    }

    @Test
    fun readsWhatTheEngineSends() {
        val message = Messages.parseNotification(vector("notification").payload)!!
        assertEquals("sys.pim.messages", message.appId)
        assertEquals("Alice", message.title)
        assertEquals("Hello \"BB10\"", message.body)
        assertEquals(Messages.WifiOffer("192.168.43.1", 47892), Messages.parseWifiOffer(vector("wifi_handoff").payload))
    }

    @Test
    fun writesTheKeysTheEngineReads() {
        val sample = Messages.HealthSample(1766380000, 4520, 88, true, 3210, 1480, 7)
        assertSameJson(vector("health").payload, Messages.healthTotals(sample))
        val heartRates = listOf(HeartRateLog.Entry(1766379400, 71), HeartRateLog.Entry(1766379940, 74))
        assertSameJson(vector("heart_rates").payload, Messages.heartRates(heartRates))
        val unknown = Messages.HealthSample(1766380000, null, 88, false, null, null, null)
        assertSameJson(
            """[{"ts":1766380000,"steps":0,"sleep":0,"bat":88,"chg":0}]""".toByteArray(),
            Messages.healthTotals(unknown),
        )
        val reply = Messages.quickReply("sys.pim.messages", "Alice", "On my way")
        assertSameJson(vector("quick_reply").payload, reply)
    }

    @Test
    fun badPayloadsAreIgnored() {
        assertNull(Messages.parseNotification("not json".toByteArray()))
        assertNull(Messages.parseWifiOffer("""{"ip":"1.2.3.4","port":99999}""".toByteArray()))
    }

    private fun assertSameJson(expected: ByteArray, actual: ByteArray) {
        fun parse(bytes: ByteArray) = org.json.JSONTokener(String(bytes)).nextValue()
        val (want, got) = parse(expected) to parse(actual)
        val same = when (want) {
            is org.json.JSONArray -> want.similar(got)
            is org.json.JSONObject -> want.similar(got)
            else -> false
        }
        assertEquals("$want != $got", true, same)
    }
}
