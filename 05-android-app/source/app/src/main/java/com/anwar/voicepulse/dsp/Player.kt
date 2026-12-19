package com.anwar.voicepulse.dsp

import android.media.AudioAttributes
import android.media.AudioFormat
import android.media.AudioTrack
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.delay
import kotlinx.coroutines.isActive
import kotlinx.coroutines.launch


class Player(private val scope: CoroutineScope) {

    private var job: Job? = null

    fun stop() {
        job?.cancel()
        job = null
    }

    fun play(samples: FloatArray) {
        stop()
        if (samples.isEmpty()) return
        val pcm = ShortArray(samples.size) { Math.rint(samples[it] * 32767.0).toInt().toShort() }
        job = scope.launch(Dispatchers.Default) {
            var track: AudioTrack? = null
            try {
                val bufferSize = maxOf(
                    AudioTrack.getMinBufferSize(Engine.FS, AudioFormat.CHANNEL_OUT_MONO, AudioFormat.ENCODING_PCM_16BIT),
                    8192
                )
                track = AudioTrack.Builder()
                    .setAudioAttributes(
                        AudioAttributes.Builder()
                            .setUsage(AudioAttributes.USAGE_MEDIA)
                            .setContentType(AudioAttributes.CONTENT_TYPE_SPEECH)
                            .build()
                    )
                    .setAudioFormat(
                        AudioFormat.Builder()
                            .setEncoding(AudioFormat.ENCODING_PCM_16BIT)
                            .setSampleRate(Engine.FS)
                            .setChannelMask(AudioFormat.CHANNEL_OUT_MONO)
                            .build()
                    )
                    .setBufferSizeInBytes(bufferSize)
                    .setTransferMode(AudioTrack.MODE_STREAM)
                    .build()
                track.play()
                var offset = 0
                while (isActive && offset < pcm.size) {
                    val chunk = minOf(2048, pcm.size - offset)
                    track.write(pcm, offset, chunk)
                    offset += chunk
                }
                while (isActive && track.playbackHeadPosition < pcm.size) delay(30)
            } catch (_: Exception) {
            } finally {
                try {
                    track?.stop()
                } catch (_: Exception) {
                }
                try {
                    track?.release()
                } catch (_: Exception) {
                }
            }
        }
    }
}
