package com.psshare.mirror

import android.app.Notification
import android.app.NotificationChannel
import android.app.NotificationManager
import android.app.PendingIntent
import android.app.Service
import android.content.Context
import android.content.Intent
import android.content.pm.ServiceInfo
import android.graphics.Bitmap
import android.graphics.PixelFormat
import android.hardware.display.DisplayManager
import android.hardware.display.VirtualDisplay
import android.media.ImageReader
import android.media.projection.MediaProjection
import android.media.projection.MediaProjectionManager
import android.os.Build
import android.os.Handler
import android.os.HandlerThread
import android.os.IBinder
import android.os.SystemClock
import android.util.DisplayMetrics
import android.view.WindowManager
import androidx.core.content.ContextCompat
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.cancel
import kotlinx.coroutines.launch
import java.io.ByteArrayOutputStream
import kotlin.math.max
import kotlin.math.min

/**
 * Vordergrund-Dienst: nimmt den Bildschirm per MediaProjection auf,
 * verkleinert ihn, komprimiert als JPEG und schickt ihn an die PS4.
 */
class MirrorService : Service(), FrameSender.Listener {

    companion object {
        private const val EXTRA_RESULT_CODE = "resultCode"
        private const val EXTRA_DATA = "data"
        private const val ACTION_STOP = "com.psshare.mirror.STOP"
        private const val CHANNEL = "mirror"
        private const val NOTIFICATION_ID = 1

        fun start(context: Context, resultCode: Int, data: Intent) {
            val intent = Intent(context, MirrorService::class.java)
                .putExtra(EXTRA_RESULT_CODE, resultCode)
                .putExtra(EXTRA_DATA, data)
            ContextCompat.startForegroundService(context, intent)
        }

        fun stop(context: Context) {
            context.startService(Intent(context, MirrorService::class.java).setAction(ACTION_STOP))
        }
    }

    private val scope = CoroutineScope(SupervisorJob() + Dispatchers.IO)
    private lateinit var config: Config
    private lateinit var thread: HandlerThread
    private lateinit var handler: Handler

    private var projection: MediaProjection? = null
    private var virtualDisplay: VirtualDisplay? = null
    private var reader: ImageReader? = null
    private var captureW = 0
    private var captureH = 0

    @Volatile private var sender: FrameSender? = null
    @Volatile private var running = false
    @Volatile private var everConnected = false
    @Volatile private var requestedW = 0
    @Volatile private var requestedH = 0
    private var target: Triple<String, Int, String?>? = null

    private var fps = 30
    private var quality = 60
    private var lastFrameAt = 0L
    private var lastSendAt = 0L
    private var lastJpeg: ByteArray? = null
    private var sentInWindow = 0
    private var windowStart = SystemClock.elapsedRealtime()
    private var bitmap: Bitmap? = null
    private val jpegStream = ByteArrayOutputStream(256 * 1024)

    override fun onBind(intent: Intent?): IBinder? = null

    override fun onCreate() {
        super.onCreate()
        config = Config(this)
        thread = HandlerThread("psshare-capture").also { it.start() }
        handler = Handler(thread.looper)
    }

    override fun onStartCommand(intent: Intent?, flags: Int, startId: Int): Int {
        if (intent?.action == ACTION_STOP) {
            stopSelf()
            return START_NOT_STICKY
        }
        val resultCode = intent?.getIntExtra(EXTRA_RESULT_CODE, 0) ?: 0
        val data: Intent? = if (Build.VERSION.SDK_INT >= 33) {
            intent?.getParcelableExtra(EXTRA_DATA, Intent::class.java)
        } else {
            @Suppress("DEPRECATION") intent?.getParcelableExtra(EXTRA_DATA)
        }
        if (data == null || running) return START_NOT_STICKY

        startInForeground("Verbinde mit der PS4 …")
        val mpm = getSystemService(MediaProjectionManager::class.java)
        val mp = mpm.getMediaProjection(resultCode, data)
        if (mp == null) {
            fail("Bildschirmaufnahme wurde nicht erlaubt")
            return START_NOT_STICKY
        }
        projection = mp
        mp.registerCallback(object : MediaProjection.Callback() {
            override fun onStop() {
                stopSelf()
            }
        }, handler)

        running = true
        fps = config.fps
        quality = config.jpegQuality
        MirrorState.set(MirrorStatus(MirrorPhase.CONNECTING, "PS4 wird gesucht …"))
        handler.post { setupCapture() }
        scope.launch { resolveAndConnect() }
        handler.postDelayed(tick, 1000)
        return START_NOT_STICKY
    }

    override fun onDestroy() {
        running = false
        handler.removeCallbacksAndMessages(null)
        sender?.close()
        sender = null
        runCatching { virtualDisplay?.release() }
        runCatching { reader?.close() }
        runCatching { projection?.stop() }
        thread.quitSafely()
        scope.cancel()
        if (MirrorState.status.value.phase != MirrorPhase.ERROR) {
            MirrorState.set(MirrorStatus(MirrorPhase.IDLE, "Beendet"))
        }
        super.onDestroy()
    }

    // ---------------------------------------------------------------- Ziel

    private suspend fun resolveAndConnect() {
        val t: Triple<String, Int, String?> = when (config.mode) {
            Mode.MANUAL -> {
                val hp = Protocol.split(config.manualAddress, Protocol.PORT)
                    ?: return fail("Keine Adresse eingetragen.")
                Triple(hp.first, hp.second, null)
            }
            Mode.REMOTE -> {
                val hp = Protocol.split(config.relayAddress, Protocol.RELAY_PORT)
                    ?: return fail("Kein Relay-Server eingetragen.")
                val code = config.relayCode
                if (code.isEmpty()) return fail("Kein Code eingetragen. Der Code steht auf dem Fernseher.")
                Triple(hp.first, hp.second, code)
            }
            Mode.AUTO -> {
                val saved = config.lastFoundHost
                val host = if (saved != null && PS4Finder.probe(saved)) saved else PS4Finder.find().firstOrNull()
                    ?: return fail("Keine PS4 im WLAN gefunden. Läuft PS-Share auf der PS4? Für andere Netze „Von überall“ wählen.")
                config.lastFoundHost = host
                Triple(host, Protocol.PORT, null)
            }
        }
        target = t
        connect()
    }

    private fun connect() {
        val t = target ?: return
        if (!running) return
        val label = if (t.third != null) "über Relay" else t.first
        MirrorState.update { it.copy(phase = MirrorPhase.CONNECTING, detail = "Verbinde mit $label …") }
        sender = FrameSender(t.first, t.second, t.third, this).also { it.connect() }
    }

    override fun onConnected() {
        everConnected = true
        val t = target
        val text = if (t?.third != null) "Verbunden über Relay" else "Verbunden mit ${t?.first}"
        MirrorState.update { it.copy(phase = MirrorPhase.LIVE, detail = text) }
        updateNotification(text)
        handler.post { lastJpeg?.let { sender?.trySend(it) } }
    }

    override fun onDisconnected(reason: String?) {
        if (!running) return
        if (!everConnected) {
            fail("Verbindung fehlgeschlagen: ${reason ?: "unbekannt"}")
            return
        }
        MirrorState.update { it.copy(phase = MirrorPhase.CONNECTING, detail = "Unterbrochen – verbinde neu …") }
        handler.postDelayed({ connect() }, 2000)
    }

    override fun onResolution(width: Int, height: Int) {
        requestedW = width
        requestedH = height
        handler.post { setupCapture() }
    }

    private fun fail(message: String) {
        MirrorState.set(MirrorStatus(MirrorPhase.ERROR, message))
        running = false
        handler.post { stopSelf() }
    }

    // ---------------------------------------------------------------- Aufnahme

    private fun realScreenSize(): Pair<Int, Int> {
        val wm = getSystemService(WindowManager::class.java)
        return if (Build.VERSION.SDK_INT >= 30) {
            val b = wm.maximumWindowMetrics.bounds
            b.width() to b.height()
        } else {
            val m = DisplayMetrics()
            @Suppress("DEPRECATION") wm.defaultDisplay.getRealMetrics(m)
            m.widthPixels to m.heightPixels
        }
    }

    private fun targetBox(): Pair<Int, Int> {
        val r = config.resolution
        if (r != Resolution.AUTO) return r.width to r.height
        if (requestedW > 0 && requestedH > 0) return requestedW to requestedH
        return 1280 to 720
    }

    /** Legt die Aufnahme an bzw. passt die Groesse an (Drehung, Wunsch der PS4). */
    private fun setupCapture() {
        val mp = projection ?: return
        val (sw, sh) = realScreenSize()
        val (bw, bh) = targetBox()
        val scale = min(1.0, min(bw.toDouble() / sw, bh.toDouble() / sh))
        val w = max(2, (sw * scale).toInt() and 1.inv())
        val h = max(2, (sh * scale).toInt() and 1.inv())
        if (w == captureW && h == captureH && virtualDisplay != null) return

        val dpi = resources.displayMetrics.densityDpi
        val newReader = ImageReader.newInstance(w, h, PixelFormat.RGBA_8888, 2)
        newReader.setOnImageAvailableListener({ onImage(it) }, handler)
        val vd = virtualDisplay
        if (vd == null) {
            virtualDisplay = mp.createVirtualDisplay(
                "PS-Share", w, h, dpi, DisplayManager.VIRTUAL_DISPLAY_FLAG_AUTO_MIRROR,
                newReader.surface, null, handler,
            )
        } else {
            // Ab Android 14 darf pro Freigabe nur ein VirtualDisplay erzeugt werden.
            vd.resize(w, h, dpi)
            vd.surface = newReader.surface
        }
        reader?.close()
        reader = newReader
        captureW = w
        captureH = h
        bitmap = null
        MirrorState.update { it.copy(width = w, height = h) }
    }

    private fun onImage(r: ImageReader) {
        val image = runCatching { r.acquireLatestImage() }.getOrNull() ?: return
        try {
            val now = SystemClock.elapsedRealtime()
            val s = sender
            if (s == null || !s.ready || s.isBusy || now - lastFrameAt < (900 / fps)) return
            lastFrameAt = now

            val plane = image.planes[0]
            val pixelStride = plane.pixelStride
            val rowStride = plane.rowStride
            val fullW = rowStride / pixelStride
            var bmp = bitmap
            if (bmp == null || bmp.width != fullW || bmp.height != image.height) {
                bmp = Bitmap.createBitmap(fullW, image.height, Bitmap.Config.ARGB_8888)
                bitmap = bmp
            }
            plane.buffer.rewind()
            bmp.copyPixelsFromBuffer(plane.buffer)
            val frame = if (fullW != image.width) Bitmap.createBitmap(bmp, 0, 0, image.width, image.height) else bmp

            jpegStream.reset()
            frame.compress(Bitmap.CompressFormat.JPEG, quality, jpegStream)
            if (frame !== bmp) frame.recycle()
            val jpeg = jpegStream.toByteArray()
            lastJpeg = jpeg
            if (s.trySend(jpeg)) {
                lastSendAt = now
                sentInWindow++
            }
        } finally {
            image.close()
        }
    }

    /** Jede Sekunde: Keepalive, Drehung pruefen, Status aktualisieren. */
    private val tick = object : Runnable {
        override fun run() {
            if (!running) return
            val now = SystemClock.elapsedRealtime()
            val s = sender
            if (s != null && s.ready && now - lastSendAt > 1000) {
                lastJpeg?.let { if (s.trySend(it)) lastSendAt = now }
            }
            setupCapture()
            val secs = (now - windowStart) / 1000.0
            if (secs > 0) {
                val f = sentInWindow / secs
                sentInWindow = 0
                windowStart = now
                MirrorState.update { if (it.phase == MirrorPhase.LIVE) it.copy(fps = f) else it }
            }
            handler.postDelayed(this, 1000)
        }
    }

    // ---------------------------------------------------------------- Benachrichtigung

    private fun notification(text: String): Notification {
        val nm = getSystemService(NotificationManager::class.java)
        if (nm.getNotificationChannel(CHANNEL) == null) {
            nm.createNotificationChannel(NotificationChannel(CHANNEL, "Spiegeln", NotificationManager.IMPORTANCE_LOW))
        }
        val open = PendingIntent.getActivity(
            this, 0, Intent(this, MainActivity::class.java), PendingIntent.FLAG_IMMUTABLE,
        )
        val stop = PendingIntent.getService(
            this, 1, Intent(this, MirrorService::class.java).setAction(ACTION_STOP), PendingIntent.FLAG_IMMUTABLE,
        )
        return Notification.Builder(this, CHANNEL)
            .setSmallIcon(R.drawable.ic_stat_mirror)
            .setContentTitle("PS-Share spiegelt")
            .setContentText(text)
            .setContentIntent(open)
            .setOngoing(true)
            .addAction(Notification.Action.Builder(null, "Beenden", stop).build())
            .build()
    }

    private fun startInForeground(text: String) {
        if (Build.VERSION.SDK_INT >= 29) {
            startForeground(NOTIFICATION_ID, notification(text), ServiceInfo.FOREGROUND_SERVICE_TYPE_MEDIA_PROJECTION)
        } else {
            startForeground(NOTIFICATION_ID, notification(text))
        }
    }

    private fun updateNotification(text: String) {
        getSystemService(NotificationManager::class.java).notify(NOTIFICATION_ID, notification(text))
    }
}
