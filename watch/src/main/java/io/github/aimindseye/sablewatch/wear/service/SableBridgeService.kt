package io.github.aimindseye.sablewatch.wear.service

import android.Manifest
import android.bluetooth.BluetoothAdapter
import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import android.content.IntentFilter
import android.content.pm.ServiceInfo
import android.os.BatteryManager
import android.os.Build
import android.util.Log
import androidx.core.app.ServiceCompat
import androidx.core.content.ContextCompat
import androidx.lifecycle.LifecycleService
import androidx.lifecycle.lifecycleScope
import io.github.aimindseye.sablewatch.wear.Permissions
import io.github.aimindseye.sablewatch.wear.R
import io.github.aimindseye.sablewatch.wear.health.HealthCollector
import io.github.aimindseye.sablewatch.wear.link.BleLink
import io.github.aimindseye.sablewatch.wear.link.BridgeStatus
import io.github.aimindseye.sablewatch.wear.link.ClassicLink
import io.github.aimindseye.sablewatch.wear.link.WifiLink
import io.github.aimindseye.sablewatch.wear.protocol.Messages
import io.github.aimindseye.sablewatch.wear.protocol.SableProtocol
import io.github.aimindseye.sablewatch.wear.protocol.SableProtocol.MsgType
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.collectLatest
import kotlinx.coroutines.flow.distinctUntilChanged
import kotlinx.coroutines.flow.map
import kotlinx.coroutines.launch
import java.net.InetSocketAddress

/**
 * Keeps the links to the BlackBerry up while the app is closed.
 *
 * Bluetooth is always on offer. Wi-Fi costs far more battery, so it is used
 * when the user asks for it or when the Bluetooth link is lost.
 */
class SableBridgeService : LifecycleService() {
    private lateinit var notifications: HubNotifications
    private lateinit var health: HealthCollector
    private lateinit var classic: ClassicLink
    private lateinit var ble: BleLink
    private lateinit var wifi: WifiLink
    private var wifiAskedByUser = false

    private val receiver = object : BroadcastReceiver() {
        override fun onReceive(context: Context, intent: Intent) {
            when (intent.action) {
                HubNotifications.ACTION_REPLY ->
                    notifications.takeReply(intent)?.let { send(MsgType.NOTIF_ACTION, it) }
                BluetoothAdapter.ACTION_STATE_CHANGED ->
                    when (intent.getIntExtra(BluetoothAdapter.EXTRA_STATE, 0)) {
                        BluetoothAdapter.STATE_ON -> startBluetooth()
                        BluetoothAdapter.STATE_TURNING_OFF -> stopBluetooth()
                    }
            }
        }
    }

    override fun onCreate() {
        super.onCreate()
        notifications = HubNotifications(this)
        health = HealthCollector(this) { sendHealth() }

        // Links call back on their own threads; everything below runs on main.
        val onFrame = { frame: SableProtocol.Frame ->
            lifecycleScope.launch { handleFrame(frame) }
            Unit
        }
        classic = ClassicLink(this, lifecycleScope, onFrame) { state -> BridgeStatus.update { it.copy(classic = state) } }
        ble = BleLink(this, onFrame) { state -> BridgeStatus.update { it.copy(ble = state) } }
        wifi = WifiLink(this, lifecycleScope, onFrame) { state -> BridgeStatus.update { it.copy(wifi = state) } }

        val filter = IntentFilter(HubNotifications.ACTION_REPLY).apply {
            addAction(BluetoothAdapter.ACTION_STATE_CHANGED)
        }
        ContextCompat.registerReceiver(this, receiver, filter, ContextCompat.RECEIVER_NOT_EXPORTED)

        BridgeStatus.update { it.copy(running = true) }
        lifecycleScope.launch {
            BridgeStatus.flow.map { it.connected }.distinctUntilChanged().collect { connected ->
                notifications.updateStatus(statusText(connected))
                if (connected) sendHealth()
            }
        }
        lifecycleScope.launch {
            var wasUp = false
            BridgeStatus.flow.map { it.classic.connected || it.ble.connected }.distinctUntilChanged().collect { up ->
                if (up && !wifiAskedByUser) wifi.stop()
                if (!up && wasUp) wifi.connect()
                wasUp = up
            }
        }
        lifecycleScope.launch {
            // On Wi-Fi this also tells the phone that the link is alive.
            BridgeStatus.flow.map { it.wifi.connected }.distinctUntilChanged().collectLatest { onWifi ->
                while (true) {
                    delay(if (onWifi) WIFI_INTERVAL_MS else HEALTH_INTERVAL_MS)
                    sendHealth()
                }
            }
        }
    }

    override fun onStartCommand(intent: Intent?, flags: Int, startId: Int): Int {
        super.onStartCommand(intent, flags, startId)
        enterForeground()
        if (!Permissions.hasRequired(this)) {
            stopSelf()
            return START_NOT_STICKY
        }
        startBluetooth()
        health.start()
        if (intent?.action == ACTION_WIFI) {
            wifiAskedByUser = true
            wifi.connect()
        }
        return START_STICKY
    }

    private fun enterForeground() {
        var type = ServiceInfo.FOREGROUND_SERVICE_TYPE_CONNECTED_DEVICE
        // Android refuses to start a "health" service without this permission.
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.UPSIDE_DOWN_CAKE &&
            Permissions.has(this, Manifest.permission.ACTIVITY_RECOGNITION)
        ) {
            type = type or ServiceInfo.FOREGROUND_SERVICE_TYPE_HEALTH
        }
        val notification = notifications.status(statusText(BridgeStatus.flow.value.connected))
        ServiceCompat.startForeground(this, HubNotifications.STATUS_ID, notification, type)
    }

    private fun statusText(connected: Boolean) =
        getString(if (connected) R.string.status_connected else R.string.status_waiting)

    private fun startBluetooth() {
        classic.start()
        ble.start()
    }

    private fun stopBluetooth() {
        classic.stop()
        ble.stop()
    }

    private fun handleFrame(frame: SableProtocol.Frame) {
        when (frame.type) {
            MsgType.NOTIFICATION -> Messages.parseNotification(frame.payload)?.let(notifications::show)
            MsgType.WIFI_HANDOFF -> Messages.parseWifiOffer(frame.payload)?.let { offer ->
                // Never resolve a name here: the phone always sends an address.
                if (offer.ip.matches(IPV4)) wifi.remember(InetSocketAddress(offer.ip, offer.port))
            }
            MsgType.PING -> send(MsgType.PING, ByteArray(0))
            // Clocks and the next event: received, but nothing displays them yet.
            MsgType.WATCH_CONFIG -> Log.i(TAG, "watch config received")
            else -> Unit
        }
    }

    private fun sendHealth() {
        val battery = getSystemService(BatteryManager::class.java)
        val reading = health.reading()
        val sample = Messages.HealthSample(
            timestampSec = System.currentTimeMillis() / 1000,
            steps = reading.steps,
            batteryPct = battery.getIntProperty(BatteryManager.BATTERY_PROPERTY_CAPACITY),
            charging = battery.isCharging,
            distanceMetres = reading.distanceMetres,
            calories = reading.calories,
            floors = reading.floors,
        )
        if (!send(MsgType.HEALTH_BATCH, Messages.healthTotals(sample))) return
        do {
            val heartRates = health.heartRates.next()
            val sent = heartRates.isNotEmpty() && send(MsgType.HEALTH_BATCH, Messages.heartRates(heartRates))
            if (sent) health.heartRates.remove(heartRates)
        } while (sent)
    }

    /** Uses the best link that is up; the same order as the phone's engine. */
    private fun send(type: MsgType, payload: ByteArray): Boolean {
        val frame = SableProtocol.encode(type, payload)
        val sent = wifi.send(frame) || classic.send(frame) || ble.send(frame)
        if (!sent) Log.d(TAG, "$type dropped: no link")
        return sent
    }

    override fun onDestroy() {
        unregisterReceiver(receiver)
        health.stop()
        wifi.stop()
        stopBluetooth()
        BridgeStatus.update { it.copy(running = false) }
        super.onDestroy()
    }

    companion object {
        private const val TAG = "SableBridge"
        private const val ACTION_WIFI = "io.github.aimindseye.sablewatch.CONNECT_WIFI"
        private const val HEALTH_INTERVAL_MS = 5 * 60 * 1000L
        private const val WIFI_INTERVAL_MS = 30 * 1000L
        private val IPV4 = Regex("""\d{1,3}(\.\d{1,3}){3}""")

        fun start(context: Context) {
            if (!Permissions.hasRequired(context)) return
            ContextCompat.startForegroundService(context, Intent(context, SableBridgeService::class.java))
        }

        fun connectWifi(context: Context) {
            val intent = Intent(context, SableBridgeService::class.java).setAction(ACTION_WIFI)
            ContextCompat.startForegroundService(context, intent)
        }
    }
}
