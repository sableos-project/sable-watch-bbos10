package io.github.aimindseye.sablewatch.wear.health

import android.Manifest
import android.content.Context
import android.os.SystemClock
import android.util.Log
import androidx.core.content.ContextCompat
import androidx.health.services.client.HealthServices
import androidx.health.services.client.PassiveListenerCallback
import androidx.health.services.client.data.DataPointContainer
import androidx.health.services.client.data.DataType
import androidx.health.services.client.data.DeltaDataType
import androidx.health.services.client.data.IntervalDataPoint
import androidx.health.services.client.data.PassiveListenerConfig
import io.github.aimindseye.sablewatch.wear.Permissions
import java.time.Duration
import java.time.Instant
import java.time.LocalDate
import java.time.ZoneId

/**
 * Activity totals and heart rate from Health Services, which batches them so
 * the watch can sleep. [onChange] runs on the main thread.
 */
class HealthCollector(private val context: Context, private val onChange: () -> Unit) {
    /** What to report now. Null: the watch has not measured it, or may not. */
    data class Reading(
        val steps: Int?,
        val distanceMetres: Int?,
        val calories: Int?,
        val floors: Int?,
        val heartRate: Int?,
    )

    private val steps = DailyTotal()
    private val distance = DailyTotal()
    private val calories = DailyTotal()
    private val floors = DailyTotal()

    private var heartRate = 0
    private var heartRateAt = Instant.EPOCH

    private val client = HealthServices.getClient(context).passiveMonitoringClient

    private val callback = object : PassiveListenerCallback {
        override fun onNewDataPointsReceived(dataPoints: DataPointContainer) {
            val boot = Instant.now().minusMillis(SystemClock.elapsedRealtime())
            record(dataPoints, DataType.STEPS_DAILY, steps, boot)
            record(dataPoints, DataType.DISTANCE_DAILY, distance, boot)
            record(dataPoints, DataType.CALORIES_DAILY, calories, boot)
            record(dataPoints, DataType.FLOORS_DAILY, floors, boot)
            dataPoints.getData(DataType.HEART_RATE_BPM).lastOrNull { it.value > 0 }?.let {
                heartRate = it.value.toInt()
                heartRateAt = it.getTimeInstant(boot)
            }
            onChange()
        }

        override fun onRegistrationFailed(throwable: Throwable) {
            Log.e(TAG, "Health Services refused the listener", throwable)
        }
    }

    private fun <T : Number> record(
        dataPoints: DataPointContainer,
        type: DeltaDataType<T, IntervalDataPoint<T>>,
        total: DailyTotal,
        boot: Instant,
    ) {
        val point = dataPoints.getData(type).lastOrNull() ?: return
        total.record(point.value.toDouble(), point.getEndInstant(boot).atZone(ZoneId.systemDefault()).toLocalDate())
    }

    fun reading(): Reading {
        val today = LocalDate.now()
        val fresh = Duration.between(heartRateAt, Instant.now()) < HEART_RATE_MAX_AGE
        return Reading(
            steps = steps.on(today),
            distanceMetres = distance.on(today),
            calories = calories.on(today),
            floors = floors.on(today),
            heartRate = heartRate.takeIf { fresh },
        )
    }

    /** Call when a reading reached the phone, so one measurement counts once. */
    fun heartRateSent() {
        heartRateAt = Instant.EPOCH
    }

    /** Safe to call again after the user grants another permission. */
    fun start() {
        val capabilities = client.getCapabilitiesAsync()
        capabilities.addListener(
            {
                runCatching { capabilities.get().supportedDataTypesPassiveMonitoring }
                    .onSuccess(::listen)
                    .onFailure { Log.e(TAG, "Health Services did not answer", it) }
            },
            ContextCompat.getMainExecutor(context),
        )
    }

    private fun listen(supported: Set<DataType<*, *>>) {
        // One data type that is unsupported, or that lacks its permission,
        // makes the whole request fail.
        val types = buildSet {
            if (Permissions.has(context, Manifest.permission.ACTIVITY_RECOGNITION)) {
                add(DataType.STEPS_DAILY)
                add(DataType.DISTANCE_DAILY)
                add(DataType.CALORIES_DAILY)
                add(DataType.FLOORS_DAILY)
            }
            if (Permissions.has(context, Manifest.permission.BODY_SENSORS)) add(DataType.HEART_RATE_BPM)
        }.intersect(supported)
        Log.i(TAG, "listening for ${types.joinToString { it.name }}")
        if (types.isEmpty()) return
        client.setPassiveListenerCallback(PassiveListenerConfig.builder().setDataTypes(types).build(), callback)
    }

    fun stop() {
        client.clearPassiveListenerCallbackAsync()
    }

    private companion object {
        const val TAG = "SableHealth"

        // Longer than the time between two reports.
        val HEART_RATE_MAX_AGE: Duration = Duration.ofMinutes(10)
    }
}
