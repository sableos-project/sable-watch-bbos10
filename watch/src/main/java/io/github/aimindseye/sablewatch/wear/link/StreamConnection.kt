package io.github.aimindseye.sablewatch.wear.link

import io.github.aimindseye.sablewatch.wear.protocol.SableProtocol
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.channels.Channel
import kotlinx.coroutines.launch
import java.io.Closeable
import java.io.IOException
import java.io.InputStream
import java.io.OutputStream

/** One open connection that carries frames as a plain byte stream: RFCOMM or TCP. */
class StreamConnection(
    private val input: InputStream,
    private val output: OutputStream,
    private val socket: Closeable,
) : Closeable {
    // A single writer keeps frames whole and in order.
    private val outbox = Channel<ByteArray>(capacity = 64)

    fun send(frame: ByteArray): Boolean = outbox.trySend(frame).isSuccess

    /** Reads until the peer goes away. Call on an IO thread. */
    fun run(scope: CoroutineScope, onFrame: (SableProtocol.Frame) -> Unit) {
        val writer = scope.launch(Dispatchers.IO) {
            try {
                for (frame in outbox) {
                    output.write(frame)
                    output.flush()
                }
            } catch (_: IOException) {
                close() // makes the read below fail too
            }
        }
        val parser = SableProtocol.StreamParser()
        val buffer = ByteArray(4096)
        try {
            while (true) {
                val count = input.read(buffer)
                if (count < 0) break
                parser.push(buffer.copyOf(count))
                parser.drain().forEach(onFrame)
            }
        } catch (_: IOException) {
            // Closed by either side.
        } finally {
            writer.cancel()
            close()
        }
    }

    override fun close() {
        outbox.close()
        runCatching { socket.close() }
    }
}
