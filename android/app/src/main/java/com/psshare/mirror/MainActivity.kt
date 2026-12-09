package com.psshare.mirror

import android.Manifest
import android.app.Activity
import android.content.pm.PackageManager
import android.media.projection.MediaProjectionManager
import android.os.Build
import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.activity.enableEdgeToEdge
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.runtime.getValue
import androidx.core.content.ContextCompat
import androidx.lifecycle.compose.collectAsStateWithLifecycle
import com.psshare.mirror.ui.MainScreen

class MainActivity : ComponentActivity() {

    private lateinit var config: Config

    private val projectionRequest = registerForActivityResult(ActivityResultContracts.StartActivityForResult()) { result ->
        val data = result.data
        if (result.resultCode == Activity.RESULT_OK && data != null) {
            MirrorService.start(this, result.resultCode, data)
        } else {
            MirrorState.set(MirrorStatus(MirrorPhase.ERROR, "Bildschirmaufnahme wurde abgelehnt"))
        }
    }

    private val notificationPermission = registerForActivityResult(ActivityResultContracts.RequestPermission()) {
        requestProjection()
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        enableEdgeToEdge()
        config = Config(this)
        setContent {
            val status by MirrorState.status.collectAsStateWithLifecycle()
            MainScreen(
                config = config,
                status = status,
                onStart = ::start,
                onStop = { MirrorService.stop(this) },
            )
        }
    }

    private fun start() {
        // Benachrichtigung (fuer den "Beenden"-Knopf) – ist optional
        if (Build.VERSION.SDK_INT >= 33 &&
            ContextCompat.checkSelfPermission(this, Manifest.permission.POST_NOTIFICATIONS) != PackageManager.PERMISSION_GRANTED
        ) {
            notificationPermission.launch(Manifest.permission.POST_NOTIFICATIONS)
        } else {
            requestProjection()
        }
    }

    private fun requestProjection() {
        val mpm = getSystemService(MediaProjectionManager::class.java)
        projectionRequest.launch(mpm.createScreenCaptureIntent())
    }
}
