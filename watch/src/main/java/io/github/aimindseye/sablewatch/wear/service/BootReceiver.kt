package io.github.aimindseye.sablewatch.wear.service

import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent

/** Brings the links back after the watch restarts or the app is updated. */
class BootReceiver : BroadcastReceiver() {
    override fun onReceive(context: Context, intent: Intent) {
        when (intent.action) {
            Intent.ACTION_BOOT_COMPLETED,
            Intent.ACTION_MY_PACKAGE_REPLACED,
            -> SableBridgeService.start(context)
        }
    }
}
