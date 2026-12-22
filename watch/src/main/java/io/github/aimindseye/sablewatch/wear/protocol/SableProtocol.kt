package io.github.aimindseye.sablewatch.wear.protocol

import java.io.ByteArrayOutputStream
import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.util.zip.CRC32

/** The wire format shared with the BlackBerry engine. See docs/protocol.md. */
object SableProtocol {
    const val MAGIC: Short = 0x5342 // "SB" (big-endian)
    const val HEADER_SIZE = 11

    private const val MAX_PAYLOAD = 1024 * 1024

    const val SABLE_BLE_SERVICE_UUID = "7a8b0001-5e4d-4c3b-9a8f-1e2d3c4b5a69"
    const val SABLE_BLE_CHAR_TX_TO_WATCH = "7a8b0002-5e4d-4c3b-9a8f-1e2d3c4b5a69"
    const val SABLE_BLE_CHAR_RX_FROM_WATCH = "7a8b0003-5e4d-4c3b-9a8f-1e2d3c4b5a69"
    const val SABLE_SPP_SERVICE_UUID = "7a8b0010-5e4d-4c3b-9a8f-1e2d3c4b5a69"
    const val CCCD_UUID = "00002902-0000-1000-8000-00805f9b34fb"

    const val SABLE_TCP_SYNC_PORT = 47892
    const val SABLE_UDP_DISCOVERY_PORT = 47893

    enum class MsgType(val code: Byte) {
        PING(0x01),
        NOTIFICATION(0x02),   // BB10 Hub -> Watch
        NOTIF_ACTION(0x03),   // Watch quick-reply / dismiss -> BB10
        MEDIA_CONTROL(0x04),  // Watch play/pause/next/prev/vol -> BB10
        HEALTH_BATCH(0x05),   // Watch steps/HR/sleep JSON -> BB10
        WATCH_CONFIG(0x06),   // BB10 World Clock / Agenda Peek -> Watch
        WIFI_HANDOFF(0x07);   // BB10 LAN/Hotspot IP:Port -> Watch over Bluetooth

        companion object {
            fun fromCode(code: Byte): MsgType? = entries.firstOrNull { it.code == code }
        }
    }

    data class Frame(
        val type: MsgType,
        val payload: ByteArray
    )

    fun computeCrc32(data: ByteArray): Int {
        return CRC32().apply { update(data) }.value.toInt()
    }

    fun encode(type: MsgType, payload: ByteArray): ByteArray {
        val crc = computeCrc32(payload)
        val buf = ByteBuffer.allocate(HEADER_SIZE + payload.size).order(ByteOrder.BIG_ENDIAN)
        buf.putShort(MAGIC)
        buf.put(type.code)
        buf.putInt(payload.size)
        buf.putInt(crc)
        buf.put(payload)
        return buf.array()
    }

    fun chunkForBle(frame: ByteArray, attMtu: Int): List<ByteArray> {
        val chunkSize = (attMtu - 3).coerceAtLeast(20)
        val chunks = ArrayList<ByteArray>((frame.size + chunkSize - 1) / chunkSize)
        var offset = 0
        while (offset < frame.size) {
            val end = (offset + chunkSize).coerceAtMost(frame.size)
            chunks.add(frame.copyOfRange(offset, end))
            offset = end
        }
        return chunks
    }

    /** Reassembles frames from a byte stream or BLE chunks. One per connection. */
    class StreamParser {
        private val buffer = ByteArrayOutputStream()

        @Synchronized
        fun push(bytes: ByteArray) {
            buffer.write(bytes)
        }

        @Synchronized
        fun drain(): List<Frame> {
            val out = mutableListOf<Frame>()
            val raw = buffer.toByteArray()
            var offset = 0

            while (raw.size - offset >= HEADER_SIZE) {
                val hdr = ByteBuffer.wrap(raw, offset, HEADER_SIZE).order(ByteOrder.BIG_ENDIAN)
                val magic = hdr.short
                if (magic != MAGIC) {
                    offset += 1
                    continue
                }
                val typeCode = hdr.get()
                val length = hdr.int
                val expectedCrc = hdr.int
                if (length < 0 || length > MAX_PAYLOAD) {
                    offset += 2
                    continue
                }
                if (raw.size - offset < HEADER_SIZE + length) {
                    break // Wait for the rest of the frame
                }
                val payload = raw.copyOfRange(offset + HEADER_SIZE, offset + HEADER_SIZE + length)
                offset += HEADER_SIZE + length
                if (computeCrc32(payload) == expectedCrc) {
                    // Unknown types are skipped, so an older watch app keeps working.
                    MsgType.fromCode(typeCode)?.let { out.add(Frame(it, payload)) }
                }
            }

            buffer.reset()
            if (offset < raw.size) {
                buffer.write(raw, offset, raw.size - offset)
            }
            return out
        }
    }
}
