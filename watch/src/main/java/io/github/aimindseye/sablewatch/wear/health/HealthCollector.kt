package io.github.aimindseye.sablewatch.wear.health

import android.Manifest
import android.content.Context
import android.util.Log
import androidx.health.services.client.HealthServices
import androidx.health.services.client.PassiveListenerCallback
import androidx.health.services.client.data.DataPointContainer
import androidx.health.services.client.data.DataType
import androidx.health.services.client.data.PassiveListenerConfig
import io.github.aimindseye.sablewatch.wear.Permissions

/**
 * Steps and heart rate from Health Services, which batches them so the watch
 * can sleep. [onChange] runs on the main thread.
 */
class HealthCollector(private val context: Context, private val onChange: () -> Unit) {
    var steps = 0
        private set
    var heartRate = 0
        private set

    private val client = HealthServices.getClient(context).passiveMonitoringClient

    private val callback = object : PassiveListenerCallback {
        override fun onNewDataPointsReceived(dataPoints: DataPointContainer) {
            dataPoints.getData(DataType.STEPS_DAILY).lastOrNull()?.let { steps = it.value.toInt() }
            dataPoints.getData(DataType.HEART_RATE_BPM).lastOrNull()?.let { heartRate = it.value.toInt() }
            onChange()
        }

        override fun onRegistrationFailed(throwable: Throwable) {
            Log.e(TAG, "Health Services refused the listener", throwable)
        }
    }

    /** Safe to call again after the user grants another permission. */
    fun start() {
        // One data type without its permission makes the whole request fail.
        val types = buildSet {
            if (Permissions.has(context, Manifest.permission.ACTIVITY_RECOGNITION)) add(DataType.STEPS_DAILY)
            if (Permissions.has(context, Manifest.permission.BODY_SENSORS)) add(DataType.HEART_RATE_BPM)
        }
        if (types.isEmpty()) return
        client.setPassiveListenerCallback(PassiveListenerConfig.builder().setDataTypes(types).build(), callback)
    }

    fun stop() {
        client.clearPassiveListenerCallbackAsync()
    }

    private companion object {
        const val TAG = "SableHealth"
    }
}
