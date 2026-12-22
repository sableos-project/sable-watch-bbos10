package io.github.aimindseye.sablewatch.wear.link

import android.annotation.SuppressLint
import android.bluetooth.BluetoothDevice
import android.bluetooth.BluetoothGatt
import android.bluetooth.BluetoothGattCharacteristic
import android.bluetooth.BluetoothGattDescriptor
import android.bluetooth.BluetoothGattServer
import android.bluetooth.BluetoothGattServerCallback
import android.bluetooth.BluetoothGattService
import android.bluetooth.BluetoothManager
import android.bluetooth.BluetoothProfile
import android.bluetooth.BluetoothStatusCodes
import android.bluetooth.le.AdvertiseCallback
import android.bluetooth.le.AdvertiseData
import android.bluetooth.le.AdvertiseSettings
import android.bluetooth.le.BluetoothLeAdvertiser
import android.content.Context
import android.os.Build
import android.os.ParcelUuid
import android.util.Log
import io.github.aimindseye.sablewatch.wear.protocol.SableProtocol
import java.util.UUID

/**
 * Bluetooth LE: the watch advertises the Sable service and the BlackBerry
 * connects to it.
 *
 * Android reports every LE connection to every GATT server, including the
 * paired phone's. Only a device that subscribes to our notifications is the
 * BlackBerry, so that is what counts as connected.
 */
@SuppressLint("MissingPermission") // the service starts only once the Bluetooth permissions are granted
class BleLink(
    private val context: Context,
    private val onFrame: (SableProtocol.Frame) -> Unit,
    private val onState: (LinkState) -> Unit,
) {
    private class Peer(val device: BluetoothDevice) {
        val parser = SableProtocol.StreamParser()
        val outbox = ArrayDeque<ByteArray>()
        var mtu = DEFAULT_MTU
        var subscribed = false
        var sending = false
    }

    private val manager = context.getSystemService(BluetoothManager::class.java)
    private var advertiser: BluetoothLeAdvertiser? = null
    private var server: BluetoothGattServer? = null
    private var toPhone: BluetoothGattCharacteristic? = null

    // GATT callbacks and send() run on different threads; lock on this map.
    private val peers = HashMap<String, Peer>()

    fun start() {
        if (server != null) return
        val adapter = manager?.adapter
        if (adapter == null || !adapter.isEnabled) {
            onState(LinkState(false, "Bluetooth is off"))
            return
        }
        advertiser = adapter.bluetoothLeAdvertiser
        if (advertiser == null) {
            onState(LinkState(false, "Not supported by this watch"))
            return
        }
        val opened = manager.openGattServer(context, gattCallback)
        if (opened == null) {
            onState(LinkState(false, "Bluetooth is not ready"))
            return
        }
        server = opened
        // Advertising starts in onServiceAdded, so the service is always there
        // when the phone connects.
        opened.addService(buildService())
    }

    private fun buildService(): BluetoothGattService {
        val fromPhone = BluetoothGattCharacteristic(
            UUID.fromString(SableProtocol.SABLE_BLE_CHAR_TX_TO_WATCH),
            BluetoothGattCharacteristic.PROPERTY_WRITE or BluetoothGattCharacteristic.PROPERTY_WRITE_NO_RESPONSE,
            BluetoothGattCharacteristic.PERMISSION_WRITE,
        )
        val notify = BluetoothGattCharacteristic(
            UUID.fromString(SableProtocol.SABLE_BLE_CHAR_RX_FROM_WATCH),
            BluetoothGattCharacteristic.PROPERTY_NOTIFY,
            0,
        )
        notify.addDescriptor(
            BluetoothGattDescriptor(
                UUID.fromString(SableProtocol.CCCD_UUID),
                BluetoothGattDescriptor.PERMISSION_READ or BluetoothGattDescriptor.PERMISSION_WRITE,
            ),
        )
        toPhone = notify
        return BluetoothGattService(
            UUID.fromString(SableProtocol.SABLE_BLE_SERVICE_UUID),
            BluetoothGattService.SERVICE_TYPE_PRIMARY,
        ).apply {
            addCharacteristic(fromPhone)
            addCharacteristic(notify)
        }
    }

    private fun advertise() {
        val settings = AdvertiseSettings.Builder()
            .setAdvertiseMode(AdvertiseSettings.ADVERTISE_MODE_BALANCED)
            .setConnectable(true)
            .setTimeout(0)
            .setTxPowerLevel(AdvertiseSettings.ADVERTISE_TX_POWER_MEDIUM)
            .build()
        // The UUID must be in the advert itself: the phone scans passively and
        // never asks for the scan response.
        val data = AdvertiseData.Builder()
            .setIncludeDeviceName(false)
            .addServiceUuid(ParcelUuid(UUID.fromString(SableProtocol.SABLE_BLE_SERVICE_UUID)))
            .build()
        advertiser?.startAdvertising(settings, data, advertiseCallback)
    }

    private val advertiseCallback = object : AdvertiseCallback() {
        override fun onStartSuccess(settingsInEffect: AdvertiseSettings) {
            onState(LinkState(false, "Waiting for the BlackBerry"))
        }

        override fun onStartFailure(errorCode: Int) {
            Log.e(TAG, "advertising failed: $errorCode")
            onState(LinkState(false, "Cannot advertise (error $errorCode)"))
        }
    }

    private val gattCallback = object : BluetoothGattServerCallback() {
        override fun onServiceAdded(status: Int, service: BluetoothGattService) {
            if (status == BluetoothGatt.GATT_SUCCESS) {
                advertise()
            } else {
                onState(LinkState(false, "Cannot add the service (error $status)"))
            }
        }

        override fun onConnectionStateChange(device: BluetoothDevice, status: Int, newState: Int) {
            if (newState != BluetoothProfile.STATE_DISCONNECTED) return
            val wasPhone = synchronized(peers) { peers.remove(device.address) }?.subscribed == true
            if (wasPhone) onState(LinkState(false, "Waiting for the BlackBerry"))
        }

        override fun onMtuChanged(device: BluetoothDevice, mtu: Int) {
            synchronized(peers) { peer(device).mtu = mtu }
        }

        override fun onCharacteristicWriteRequest(
            device: BluetoothDevice,
            requestId: Int,
            characteristic: BluetoothGattCharacteristic,
            preparedWrite: Boolean,
            responseNeeded: Boolean,
            offset: Int,
            value: ByteArray?,
        ) {
            if (responseNeeded) server?.sendResponse(device, requestId, BluetoothGatt.GATT_SUCCESS, 0, null)
            if (value == null) return
            val frames = synchronized(peers) {
                val parser = peer(device).parser
                parser.push(value)
                parser.drain()
            }
            frames.forEach(onFrame)
        }

        override fun onDescriptorWriteRequest(
            device: BluetoothDevice,
            requestId: Int,
            descriptor: BluetoothGattDescriptor,
            preparedWrite: Boolean,
            responseNeeded: Boolean,
            offset: Int,
            value: ByteArray?,
        ) {
            if (responseNeeded) server?.sendResponse(device, requestId, BluetoothGatt.GATT_SUCCESS, 0, null)
            val on = value != null && value.isNotEmpty() && value[0].toInt() != 0
            synchronized(peers) { peer(device).subscribed = on }
            Log.i(TAG, "BlackBerry notifications ${if (on) "on" else "off"}")
            onState(LinkState(on, if (on) "Connected" else "Waiting for the BlackBerry"))
        }

        // The stack takes one notification at a time and drops the rest.
        override fun onNotificationSent(device: BluetoothDevice, status: Int) {
            synchronized(peers) {
                val peer = peers[device.address] ?: return
                peer.sending = false
                sendNext(peer)
            }
        }
    }

    private fun peer(device: BluetoothDevice) = peers.getOrPut(device.address) { Peer(device) }

    fun send(frame: ByteArray): Boolean = synchronized(peers) {
        var queued = false
        for (peer in peers.values.filter { it.subscribed }) {
            val chunks = SableProtocol.chunkForBle(frame, peer.mtu)
            // Whole frames only: half a frame would corrupt the next one.
            if (peer.outbox.size + chunks.size > MAX_QUEUED_CHUNKS) continue
            peer.outbox.addAll(chunks)
            queued = true
            sendNext(peer)
        }
        queued
    }

    private fun sendNext(peer: Peer) {
        if (peer.sending) return
        val gatt = server ?: return
        val characteristic = toPhone ?: return
        val chunk = peer.outbox.firstOrNull() ?: return
        val accepted = if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
            gatt.notifyCharacteristicChanged(peer.device, characteristic, false, chunk) == BluetoothStatusCodes.SUCCESS
        } else {
            @Suppress("DEPRECATION")
            characteristic.value = chunk
            @Suppress("DEPRECATION")
            gatt.notifyCharacteristicChanged(peer.device, characteristic, false)
        }
        if (accepted) {
            peer.outbox.removeFirst()
            peer.sending = true
        } else {
            // No callback will come. The phone resynchronizes on the next frame.
            peer.outbox.clear()
        }
    }

    fun stop() {
        runCatching { advertiser?.stopAdvertising(advertiseCallback) }
        runCatching { server?.close() }
        advertiser = null
        server = null
        synchronized(peers) { peers.clear() }
        onState(LinkState(false, "Off"))
    }

    private companion object {
        const val TAG = "SableBle"
        const val DEFAULT_MTU = 23
        const val MAX_QUEUED_CHUNKS = 2000
    }
}
