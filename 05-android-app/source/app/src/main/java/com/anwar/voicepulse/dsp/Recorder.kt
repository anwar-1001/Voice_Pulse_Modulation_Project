package com.anwar.voicepulse.dsp

import android.annotation.SuppressLint
import android.media.AudioFormat
import android.media.AudioRecord
import android.media.MediaRecorder
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.isActive
import kotlinx.coroutines.launch

class Recorder(private val scope: CoroutineScope) {

    private var job: Job? = null
    private var record: AudioRecord? = null

    val recording: Boolean
        get() = job != null

    fun stop() {
        job?.cancel()
        job = null
        try {
            record?.stop()
        } catch (_: Exception) {
        }
        record = null
    }

    @SuppressLint("MissingPermission")
    fun start(onFinished: (DoubleArray?, String?) -> Unit) {
        stop()
        job = scope.launch(Dispatchers.Default) {
            var audio: AudioRecord? = null
            try {
                val rate = RECORD_RATE
                val minBuffer = maxOf(AudioRecord.getMinBufferSize(rate, AudioFormat.CHANNEL_IN_MONO, AudioFormat.ENCODING_PCM_16BIT), rate / 5)
                audio = AudioRecord(MediaRecorder.AudioSource.MIC, rate, AudioFormat.CHANNEL_IN_MONO, AudioFormat.ENCODING_PCM_16BIT, minBuffer)
                if (audio.state != AudioRecord.STATE_INITIALIZED) {
                    audio.release()
                    onFinished(null, "Could not start the microphone.")
                    return@launch
                }
                record = audio
                val total = rate * MAX_SECONDS
                val captured = ShortArray(total)
                val chunk = ShortArray(minBuffer / 2)
                audio.startRecording()
                var filled = 0
                while (isActive && filled < total) {
                    val read = audio.read(chunk, 0, chunk.size)
                    if (read > 0) {
                        val take = minOf(read, total - filled)
                        System.arraycopy(chunk, 0, captured, filled, take)
                        filled += take
                    }
                }
                try {
                    audio.stop()
                } catch (_: Exception) {
                }
                if (filled < rate) {
                    onFinished(null, "The recording is too short. Record 5 seconds or more.")
                } else {
                    val samples = DoubleArray(filled) { captured[it] / 32768.0 }
                    onFinished(samples, null)
                }
            } catch (_: Exception) {
                onFinished(null, "Could not start the microphone.")
            } finally {
                try {
                    audio?.release()
                } catch (_: Exception) {
                }
                record = null
                job = null
            }
        }
    }

    companion object {
        const val RECORD_RATE = 44100
        const val MAX_SECONDS = 10
    }
}
