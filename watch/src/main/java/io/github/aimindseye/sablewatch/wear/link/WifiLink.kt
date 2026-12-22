package io.github.aimindseye.sablewatch.wear.link

import android.content.Context
import android.net.ConnectivityManager
import android.net.Network
import android.net.NetworkCapabilities
import android.net.NetworkRequest
import android.util.Log
import io.github.aimindseye.sablewatch.wear.protocol.Messages
import io.github.aimindseye.sablewatch.wear.protocol.SableProtocol
import kotlinx.coroutines.CompletableDeferred
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.currentCoroutineContext
import kotlinx.coroutines.delay
import kotlinx.coroutines.ensureActive
import kotlinx.coroutines.isActive
import kotlinx.coroutines.launch
import java.io.IOException
import java.net.DatagramPacket
import java.net.DatagramSocket
import java.net.Inet4Address
import java.net.InetAddress
import java.net.InetSocketAddress
import java.net.SocketTimeoutException

/**
 * Wi-Fi: the watch opens a TCP connection to the BlackBerry.
 *
 * It learns the address from an offer sent over Bluetooth, or finds it with
 * a UDP broadcast, so it also works with no Bluetooth link at all.
 *
 * Every socket is bound to the Wi-Fi network. While the watch is connected
 * to its Android phone, unbound traffic goes through that phone, which
 * cannot reach the BlackBerry's local address.
 */
class WifiLink(
    context: Context,
    private val scope: CoroutineScope,
    private val onFrame: (SableProtocol.Frame) -> Unit,
    private val onState: (LinkState) -> Unit,
) {
    private val connectivity = context.getSystemService(ConnectivityManager::class.java)
    private var job: Job? = null

    @Volatile
    private var offered: InetSocketAddress? = null

    @Volatile
    private var connection: StreamConnection? = null

    fun send(frame: ByteArray): Boolean = connection?.send(frame) ?: false

    /** Remembers where the phone says it is, for the next [connect]. */
    fun remember(offer: InetSocketAddress) {
        offered = offer
    }

    /** Starts looking for the phone, and gives up after a while. */
    @Synchronized
    fun connect() {
        if (job?.isActive == true) return
        job = scope.launch(Dispatchers.IO) { search() }
    }

    private suspend fun search() {
        onState(LinkState(false, "Turning on Wi-Fi"))
        val available = CompletableDeferred<Network?>()
        val callback = object : ConnectivityManager.NetworkCallback() {
            override fun onAvailable(network: Network) {
                available.complete(network)
            }

            override fun onUnavailable() {
                available.complete(null)
            }

            override fun onLost(network: Network) {
                connection?.close()
            }
        }
        val request = NetworkRequest.Builder()
            .addTransportType(NetworkCapabilities.TRANSPORT_WIFI)
            // The BlackBerry's own hotspot may have no internet access.
            .removeCapability(NetworkCapabilities.NET_CAPABILITY_INTERNET)
            .build()
        try {
            connectivity.requestNetwork(request, callback, WIFI_TIMEOUT_MS)
            val network = available.await()
            if (network == null) {
                onState(LinkState(false, "No Wi-Fi. Join a network in the watch's settings"))
                return
            }
            connectRepeatedly(network)
        } finally {
            // Lets the watch turn Wi-Fi off again.
            runCatching { connectivity.unregisterNetworkCallback(callback) }
        }
    }

    private suspend fun connectRepeatedly(network: Network) {
        var failures = 0
        while (failures < MAX_FAILURES) {
            // An offer is tried once; if it is stale, the search finds the phone.
            val target = offered.also { offered = null } ?: discover(network)
            if (target != null && runConnection(network, target)) {
                failures = 0
            } else {
                failures++
            }
            onState(LinkState(false, "Looking for the BlackBerry"))
            delay(RETRY_MS * (failures + 1))
        }
        onState(LinkState(false, "BlackBerry not found on this Wi-Fi"))
    }

    /** Returns whether a connection was made; by then it has ended again. */
    private suspend fun runConnection(network: Network, target: InetSocketAddress): Boolean {
        val socket = network.socketFactory.createSocket()
        try {
            socket.tcpNoDelay = true
            socket.connect(target, CONNECT_TIMEOUT_MS)
        } catch (e: IOException) {
            Log.w(TAG, "TCP to ${target.address}: ${e.message}")
            runCatching { socket.close() }
            return false
        }
        val link = StreamConnection(socket.getInputStream(), socket.getOutputStream(), socket)
        connection = link
        if (!currentCoroutineContext().isActive) link.close() // stopped while connecting
        onState(LinkState(true, "Connected"))
        link.run(scope, onFrame)
        connection = null
        currentCoroutineContext().ensureActive()
        return true
    }

    /** Asks the whole network; the phone answers this socket directly. */
    private fun discover(network: Network): InetSocketAddress? {
        val probe = SableProtocol.encode(SableProtocol.MsgType.PING, ByteArray(0))
        return try {
            DatagramSocket().use { socket ->
                network.bindSocket(socket)
                socket.broadcast = true
                socket.soTimeout = REPLY_TIMEOUT_MS
                for (address in broadcastAddresses(network)) {
                    val to = InetSocketAddress(address, SableProtocol.SABLE_UDP_DISCOVERY_PORT)
                    // Some routers drop one kind of broadcast; one reply is enough.
                    runCatching { socket.send(DatagramPacket(probe, probe.size, to)) }
                }
                awaitOffer(socket)
            }
        } catch (_: SocketTimeoutException) {
            null
        } catch (e: IOException) {
            Log.w(TAG, "discovery: ${e.message}")
            null
        }
    }

    private fun awaitOffer(socket: DatagramSocket): InetSocketAddress? {
        repeat(MAX_REPLIES) {
            val packet = DatagramPacket(ByteArray(512), 512)
            socket.receive(packet)
            val parser = SableProtocol.StreamParser()
            parser.push(packet.data.copyOf(packet.length))
            val frame = parser.drain().firstOrNull { it.type == SableProtocol.MsgType.WIFI_HANDOFF }
            val offer = frame?.let { Messages.parseWifiOffer(it.payload) }
            // The sender's address is certain to be reachable; the one in the
            // payload could belong to another of the phone's networks.
            if (offer != null) return InetSocketAddress(packet.address, offer.port)
        }
        return null
    }

    private fun broadcastAddresses(network: Network): List<InetAddress> {
        val subnet = connectivity.getLinkProperties(network)?.linkAddresses.orEmpty()
            .filter { it.address is Inet4Address }
            .map { subnetBroadcast(it.address.address, it.prefixLength) }
        return (listOf(InetAddress.getByAddress(ByteArray(4) { -1 })) + subnet).distinct()
    }

    @Synchronized
    fun stop() {
        job?.cancel()
        connection?.close()
        connection = null
        onState(LinkState(false, "Off"))
    }

    companion object {
        private const val TAG = "SableWifi"
        private const val WIFI_TIMEOUT_MS = 45_000
        private const val CONNECT_TIMEOUT_MS = 5_000
        private const val REPLY_TIMEOUT_MS = 2_000
        private const val MAX_REPLIES = 8
        private const val RETRY_MS = 2_000L
        private const val MAX_FAILURES = 10

        internal fun subnetBroadcast(address: ByteArray, prefixLength: Int): InetAddress {
            val bits = address.fold(0) { acc, byte -> (acc shl 8) or (byte.toInt() and 0xFF) }
            val hostMask = if (prefixLength >= 32) 0 else -1 ushr prefixLength
            val broadcast = bits or hostMask
            return InetAddress.getByAddress(ByteArray(4) { (broadcast ushr (24 - 8 * it)).toByte() })
        }
    }
}
