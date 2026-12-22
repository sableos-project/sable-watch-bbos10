package io.github.aimindseye.sablewatch.wear.service

import android.annotation.SuppressLint
import android.app.Notification
import android.app.NotificationChannel
import android.app.NotificationManager
import android.app.PendingIntent
import android.content.Context
import android.content.Intent
import androidx.core.app.NotificationCompat
import androidx.core.app.NotificationManagerCompat
import androidx.core.app.RemoteInput
import io.github.aimindseye.sablewatch.wear.R
import io.github.aimindseye.sablewatch.wear.protocol.Messages
import io.github.aimindseye.sablewatch.wear.ui.MainActivity

/** The service's own status notification and the alerts from the BlackBerry. */
@SuppressLint("MissingPermission") // without POST_NOTIFICATIONS, Android drops them silently
class HubNotifications(private val context: Context) {
    private val manager = NotificationManagerCompat.from(context)

    init {
        manager.createNotificationChannel(
            NotificationChannel(
                CHANNEL_STATUS,
                context.getString(R.string.channel_status),
                NotificationManager.IMPORTANCE_LOW,
            ),
        )
        manager.createNotificationChannel(
            NotificationChannel(CHANNEL_HUB, context.getString(R.string.channel_hub), NotificationManager.IMPORTANCE_HIGH),
        )
    }

    fun status(text: String): Notification = NotificationCompat.Builder(context, CHANNEL_STATUS)
        .setSmallIcon(R.drawable.ic_watch)
        .setContentTitle(context.getString(R.string.app_name))
        .setContentText(text)
        .setContentIntent(
            PendingIntent.getActivity(
                context,
                0,
                Intent(context, MainActivity::class.java),
                PendingIntent.FLAG_IMMUTABLE,
            ),
        )
        .setOngoing(true)
        .setOnlyAlertOnce(true)
        .build()

    fun updateStatus(text: String) = manager.notify(STATUS_ID, status(text))

    fun show(message: Messages.HubNotification) {
        val id = idOf(message.appId, message.title)
        val intent = Intent(ACTION_REPLY)
            .setPackage(context.packageName)
            .putExtra(EXTRA_APP, message.appId)
            .putExtra(EXTRA_TITLE, message.title)
        val reply = NotificationCompat.Action.Builder(
            R.drawable.ic_watch,
            context.getString(R.string.reply),
            // Mutable, because Android adds the typed text to it.
            PendingIntent.getBroadcast(
                context,
                id,
                intent,
                PendingIntent.FLAG_UPDATE_CURRENT or
                    if (android.os.Build.VERSION.SDK_INT >= 31) PendingIntent.FLAG_MUTABLE else 0,
            ),
        ).addRemoteInput(RemoteInput.Builder(KEY_REPLY).setLabel(context.getString(R.string.reply)).build()).build()

        manager.notify(
            id,
            NotificationCompat.Builder(context, CHANNEL_HUB)
                .setSmallIcon(R.drawable.ic_watch)
                .setContentTitle(message.title)
                .setContentText(message.body)
                .setStyle(NotificationCompat.BigTextStyle().bigText(message.body))
                .setCategory(NotificationCompat.CATEGORY_MESSAGE)
                .addAction(reply)
                .setAutoCancel(true)
                .build(),
        )
    }

    /** Turns the broadcast of a typed reply into a frame payload. */
    fun takeReply(intent: Intent): ByteArray? {
        val text = RemoteInput.getResultsFromIntent(intent)?.getCharSequence(KEY_REPLY)?.toString() ?: return null
        val app = intent.getStringExtra(EXTRA_APP).orEmpty()
        val title = intent.getStringExtra(EXTRA_TITLE).orEmpty()
        manager.cancel(idOf(app, title))
        return Messages.quickReply(app, title, text)
    }

    private fun idOf(app: String, title: String) = (app + title).hashCode()

    companion object {
        const val STATUS_ID = 1001
        const val ACTION_REPLY = "io.github.aimindseye.sablewatch.REPLY"
        private const val CHANNEL_STATUS = "status"
        private const val CHANNEL_HUB = "hub"
        private const val KEY_REPLY = "text"
        private const val EXTRA_APP = "app"
        private const val EXTRA_TITLE = "title"
    }
}
