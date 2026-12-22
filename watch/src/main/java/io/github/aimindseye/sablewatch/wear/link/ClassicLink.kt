package io.github.aimindseye.sablewatch.wear.link

import android.annotation.SuppressLint
import android.bluetooth.BluetoothManager
import android.bluetooth.BluetoothServerSocket
import android.content.Context
import android.util.Log
import io.github.aimindseye.sablewatch.wear.protocol.SableProtocol
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.delay
import kotlinx.coroutines.isActive
import kotlinx.coroutines.launch
import java.io.IOException
import java.util.UUID

/**
 * Bluetooth Classic: the watch listens for the paired BlackBerry to open a
 * serial connection. This does not involve the paired Android phone, which
 * keeps its own connection.
 */
@SuppressLint("MissingPermission") // the service starts only once BLUETOOTH_CONNECT is granted
class ClassicLink(
    context: Context,
    private val scope: CoroutineScope,
    private val onFrame: (SableProtocol.Frame) -> Unit,
    private val onState: (LinkState) -> Unit,
) {
    private val adapter = context.getSystemService(BluetoothManager::class.java)?.adapter
    private var job: Job? = null

    @Volatile
    private var server: BluetoothServerSocket? = null

    @Volatile
    private var connection: StreamConnection? = null

    fun start() {
        if (job?.isActive == true) return
        if (adapter == null || !adapter.isEnabled) {
            onState(LinkState(false, "Bluetooth is off"))
            return
        }
        job = scope.launch(Dispatchers.IO) {
            while (isActive) {
                try {
                    listenOnce()
                } catch (e: IOException) {
                    if (!isActive) break
                    Log.w(TAG, "Bluetooth Classic: ${e.message}")
                    onState(LinkState(false, "Cannot listen: ${e.message}"))
                    delay(RETRY_MS)
                }
            }
        }
    }

    private fun listenOnce() {
        val uuid = UUID.fromString(SableProtocol.SABLE_SPP_SERVICE_UUID)
        // The secure variant: only a paired device can connect.
        val listening = adapter!!.listenUsingRfcommWithServiceRecord("SableWatch", uuid)
        server = listening
        onState(LinkState(false, "Waiting for the BlackBerry"))
        val socket = listening.use { it.accept() }
        val link = StreamConnection(socket.inputStream, socket.outputStream, socket)
        connection = link
        onState(LinkState(true, "Connected"))
        Log.i(TAG, "Bluetooth Classic connected")
        link.run(scope, onFrame)
        connection = null
    }

    fun send(frame: ByteArray): Boolean = connection?.send(frame) ?: false

    fun stop() {
        job?.cancel()
        // accept() and read() ignore cancellation; closing ends them.
        runCatching { server?.close() }
        connection?.close()
        connection = null
        onState(LinkState(false, "Off"))
    }

    private companion object {
        const val TAG = "SableClassic"
        const val RETRY_MS = 10_000L
    }
}
