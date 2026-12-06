package com.eezyplugins.monitor.audio

import android.app.Notification
import android.app.NotificationChannel
import android.app.NotificationManager
import android.app.PendingIntent
import android.app.Service
import android.content.Context
import android.content.Intent
import android.content.pm.ServiceInfo
import android.media.projection.MediaProjectionManager
import android.os.Build
import android.os.IBinder
import androidx.core.app.NotificationCompat
import androidx.core.app.ServiceCompat
import androidx.core.content.ContextCompat
import com.eezyplugins.monitor.MainActivity
import com.eezyplugins.monitor.R

/**
 * Foreground service that keeps live metering running with the screen off or the app in the
 * background (Android requires one for microphone and playback capture).
 */
class MeterService : Service() {

    override fun onBind(intent: Intent?): IBinder? = null

    override fun onStartCommand(intent: Intent?, flags: Int, startId: Int): Int {
        when (intent?.action) {
            ACTION_MIC -> {
                if (!foreground(ServiceInfo.FOREGROUND_SERVICE_TYPE_MICROPHONE, "Measuring input")) return START_NOT_STICKY
                val o = InputOptions(
                    intent.getIntExtra(EXTRA_DEVICE, 0), intent.getIntExtra(EXTRA_CHANNELS, 0),
                    intent.getDoubleExtra(EXTRA_CAL, 0.0), intent.getBooleanExtra(EXTRA_DUAL, false),
                )
                MonitorEngine.restartMic(this, o, intent.getStringExtra(EXTRA_LABEL) ?: "Input", intent.getStringExtra(EXTRA_NOTE))
                if (!MonitorEngine.status.value.running) stopSelfNow()
            }
            ACTION_PLAYBACK -> {
                if (Build.VERSION.SDK_INT < 29) { stopSelfNow(); return START_NOT_STICKY }
                if (!foreground(ServiceInfo.FOREGROUND_SERVICE_TYPE_MEDIA_PROJECTION, "Measuring phone playback")) return START_NOT_STICKY
                val code = intent.getIntExtra(EXTRA_RESULT_CODE, 0)
                @Suppress("DEPRECATION")
                val data: Intent? = intent.getParcelableExtra(EXTRA_RESULT_DATA)
                val mpm = getSystemService(Context.MEDIA_PROJECTION_SERVICE) as MediaProjectionManager
                val mp = try { data?.let { mpm.getMediaProjection(code, it) } } catch (e: Exception) { null }
                if (mp == null) { stopSelfNow(); return START_NOT_STICKY }
                MonitorEngine.startPlayback(this, mp)
                if (!MonitorEngine.status.value.running) stopSelfNow()
            }
            ACTION_STOP -> {
                MonitorEngine.stop(save = true)
                stopSelfNow()
            }
            else -> stopSelfNow()
        }
        return START_NOT_STICKY
    }

    override fun onDestroy() {
        if (MonitorEngine.isLive) MonitorEngine.stop(save = true)
        super.onDestroy()
    }

    private fun stopSelfNow() {
        ServiceCompat.stopForeground(this, ServiceCompat.STOP_FOREGROUND_REMOVE)
        stopSelf()
    }

    private fun foreground(type: Int, text: String): Boolean {
        val nm = getSystemService(Context.NOTIFICATION_SERVICE) as NotificationManager
        if (Build.VERSION.SDK_INT >= 26 && nm.getNotificationChannel(CHANNEL) == null) {
            nm.createNotificationChannel(NotificationChannel(CHANNEL, "Live metering", NotificationManager.IMPORTANCE_LOW))
        }
        val open = PendingIntent.getActivity(
            this, 0, Intent(this, MainActivity::class.java).addFlags(Intent.FLAG_ACTIVITY_SINGLE_TOP),
            PendingIntent.FLAG_UPDATE_CURRENT or PendingIntent.FLAG_IMMUTABLE,
        )
        val stop = PendingIntent.getService(
            this, 1, Intent(this, MeterService::class.java).setAction(ACTION_STOP),
            PendingIntent.FLAG_UPDATE_CURRENT or PendingIntent.FLAG_IMMUTABLE,
        )
        val n: Notification = NotificationCompat.Builder(this, CHANNEL)
            .setSmallIcon(R.drawable.ic_stat_meter)
            .setContentTitle("EEzy Monitor")
            .setContentText(text)
            .setContentIntent(open)
            .setOngoing(true)
            .addAction(0, "Stop", stop)
            .setPriority(NotificationCompat.PRIORITY_LOW)
            .build()
        return try {
            ServiceCompat.startForeground(this, NOTIFICATION_ID, n, if (Build.VERSION.SDK_INT >= 29) type else 0)
            true
        } catch (e: Exception) {
            // Android 12+ may refuse a foreground start from the background, or the permission is missing.
            MonitorEngine.reportError("Live metering could not start: ${e.message ?: "not allowed now"}")
            stopSelf()
            false
        }
    }

    companion object {
        private const val CHANNEL = "metering"
        private const val NOTIFICATION_ID = 7
        private const val ACTION_MIC = "mic"
        private const val ACTION_PLAYBACK = "playback"
        private const val ACTION_STOP = "stop"
        private const val EXTRA_DEVICE = "device"
        private const val EXTRA_CHANNELS = "channels"
        private const val EXTRA_CAL = "cal"
        private const val EXTRA_DUAL = "dual"
        private const val EXTRA_LABEL = "label"
        private const val EXTRA_NOTE = "note"
        private const val EXTRA_RESULT_CODE = "code"
        private const val EXTRA_RESULT_DATA = "data"

        fun startMic(context: Context, o: InputOptions, label: String, note: String? = null) {
            val i = Intent(context, MeterService::class.java).setAction(ACTION_MIC)
                .putExtra(EXTRA_DEVICE, o.deviceId).putExtra(EXTRA_CHANNELS, o.channels)
                .putExtra(EXTRA_CAL, o.calibrationDb).putExtra(EXTRA_DUAL, o.monoAsDualMono)
                .putExtra(EXTRA_LABEL, label).putExtra(EXTRA_NOTE, note)
            start(context, i)
        }

        fun startPlayback(context: Context, resultCode: Int, data: Intent) {
            start(context, Intent(context, MeterService::class.java).setAction(ACTION_PLAYBACK)
                .putExtra(EXTRA_RESULT_CODE, resultCode).putExtra(EXTRA_RESULT_DATA, data))
        }

        fun stop(context: Context) {
            MonitorEngine.stop(save = true)
            context.stopService(Intent(context, MeterService::class.java))
        }

        private fun start(context: Context, i: Intent) {
            try {
                ContextCompat.startForegroundService(context, i)
            } catch (e: Exception) {
                MonitorEngine.reportError("Live metering could not start: ${e.message ?: "not allowed now"}")
            }
        }
    }
}
