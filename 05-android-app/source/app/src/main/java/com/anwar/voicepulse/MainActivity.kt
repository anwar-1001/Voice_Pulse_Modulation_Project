package com.anwar.voicepulse

import android.Manifest
import android.content.pm.PackageManager
import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.compose.setContent
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.core.content.ContextCompat
import com.anwar.voicepulse.ui.AppRoot
import com.anwar.voicepulse.ui.Palette
import com.anwar.voicepulse.ui.VoicePulseTheme

class MainActivity : ComponentActivity() {

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        setContent {
            VoicePulseTheme {
                val scope = rememberCoroutineScope()
                val state = remember { VoicePulseState(applicationContext, scope) }
                val picker = rememberLauncherForActivityResult(ActivityResultContracts.OpenDocument()) { uri ->
                    if (uri != null) state.loadFile(uri)
                }
                val microphone = rememberLauncherForActivityResult(ActivityResultContracts.RequestPermission()) { granted ->
                    if (granted) state.startRecording() else state.error = "Microphone permission is needed to record."
                }
                AppRoot(
                    state = state,
                    onLoadFile = { picker.launch(arrayOf("audio/*")) },
                    onRecord = {
                        if (ContextCompat.checkSelfPermission(this, Manifest.permission.RECORD_AUDIO) == PackageManager.PERMISSION_GRANTED) {
                            state.startRecording()
                        } else {
                            microphone.launch(Manifest.permission.RECORD_AUDIO)
                        }
                    }
                )
            }
        }
        window.setBackgroundDrawableResource(R.color.window_bg)
    }
}
