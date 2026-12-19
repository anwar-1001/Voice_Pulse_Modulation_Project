package com.anwar.voicepulse

import android.content.ContentValues
import android.content.Context
import android.net.Uri
import android.os.Environment
import android.provider.MediaStore
import android.provider.OpenableColumns
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateListOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import com.anwar.voicepulse.dsp.AudioFile
import com.anwar.voicepulse.dsp.Engine
import com.anwar.voicepulse.dsp.Metrics
import com.anwar.voicepulse.dsp.NoiseSource
import com.anwar.voicepulse.dsp.Params
import com.anwar.voicepulse.dsp.Player
import com.anwar.voicepulse.dsp.Prepared
import com.anwar.voicepulse.dsp.Recorder
import com.anwar.voicepulse.dsp.Sweep
import com.anwar.voicepulse.dsp.TechniqueRun
import com.anwar.voicepulse.dsp.WavIo
import com.anwar.voicepulse.ui.TechNames
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import java.util.Locale
import java.util.Random
import kotlin.math.roundToLong

class VoicePulseState(private val context: Context, private val scope: CoroutineScope) {

    var raw by mutableStateOf(DoubleArray(0))
        private set
    var rawRate by mutableStateOf(44100)
        private set
    var prepared by mutableStateOf(DoubleArray(0))
        private set
    var sourceLabel by mutableStateOf("No audio loaded")
        private set
    var tab by mutableStateOf(0)
    var busy by mutableStateOf(false)
        private set
    var status by mutableStateOf("")
        private set
    var error by mutableStateOf<String?>(null)
    var noiseOn by mutableStateOf(true)
    var paramsOpen by mutableStateOf(false)

    var bitsText by mutableStateOf("8")
    var snrText by mutableStateOf("9")
    var lText by mutableStateOf("64")
    var rText by mutableStateOf("8")
    var w0Text by mutableStateOf("0.1")
    var w1Text by mutableStateOf("0.9")
    var pwText by mutableStateOf("4")
    var p0Text by mutableStateOf("2")
    var p1Text by mutableStateOf("58")
    var deltaText by mutableStateOf("0.05")

    val results = mutableStateListOf<Metrics?>(null, null, null, null, null)
    val computed = mutableStateListOf(false, false, false, false, false)
    var current by mutableStateOf<TechniqueRun?>(null)
        private set
    var currentIndex by mutableStateOf(-1)
        private set
    var sweep by mutableStateOf<Sweep?>(null)
        private set

    val player = Player(scope)
    val recorder = Recorder(scope)

    fun defaults() {
        bitsText = "8"
        snrText = "9"
        lText = "64"
        rText = "8"
        w0Text = "0.1"
        w1Text = "0.9"
        pwText = "4"
        p0Text = "2"
        p1Text = "58"
        deltaText = "0.05"
        noiseOn = true
    }

    fun onPitchFieldChanged(index: Int, value: String) {
        when (index) {
            6 -> {
                pwText = value
                syncP1()
            }
            8 -> {
                lText = value
                syncP1()
            }
        }
    }

    private fun syncP1() {
        val l = lText.toDoubleOrNull() ?: return
        val pw = pwText.toDoubleOrNull() ?: return
        val value = (l - pw - 2).coerceIn(1.0, 512.0).roundToLong().toDouble()
        p1Text = numberText(value)
    }

    fun readParams(): Params? {
        val texts = listOf(bitsText, snrText, lText, rText, w0Text, w1Text, pwText, p0Text, p1Text, deltaText)
        val names = listOf("Bits", "SNR (dB)", "L", "R", "W0", "W1", "PW", "P0", "P1", "delta")
        val values = DoubleArray(10)
        for (i in 0 until 10) {
            val parsed = texts[i].trim().toDoubleOrNull()
            if (parsed == null || parsed.isNaN()) {
                error = "${names[i]} must be a number."
                return null
            }
            var v = parsed.coerceIn(MINIMUM[i], MAXIMUM[i])
            if (INTEGER[i]) v = v.roundToLong().toDouble()
            values[i] = v
            val text = if (INTEGER[i]) v.toLong().toString() else numberText(v)
            if (text != texts[i]) setField(i, text)
        }
        return Params(
            l = values[2].toInt(),
            bits = values[0].toInt(),
            r = values[3].toInt(),
            pw = values[6].toInt(),
            p0 = values[7].toInt(),
            p1 = values[8].toInt(),
            snr = values[1],
            delta = values[9],
            w0 = values[4],
            w1 = values[5],
            noise = noiseOn
        )
    }

    private fun setField(index: Int, text: String) {
        when (index) {
            0 -> bitsText = text
            1 -> snrText = text
            2 -> lText = text
            3 -> rText = text
            4 -> w0Text = text
            5 -> w1Text = text
            6 -> pwText = text
            7 -> p0Text = text
            8 -> p1Text = text
            else -> deltaText = text
        }
    }

    fun check(params: Params): Boolean {
        val message = params.validationError()
        if (message != null) {
            error = message
            return false
        }
        if (prepared.size.toDouble() * params.l > 2.4e7) {
            error = "L is too large for this recording. Use a smaller L or a shorter recording."
            return false
        }
        return true
    }

    fun runCurrent() {
        if (raw.isEmpty()) {
            error = "Load a file or record first."
            return
        }
        if (busy) return
        if (tab == 0 || tab == 6) {
            runAll()
            return
        }
        val params = readParams() ?: return
        if (!check(params)) return
        runTechnique(tab - 1, params)
    }

    fun runAll() {
        if (raw.isEmpty()) {
            error = "Load a file or record first."
            return
        }
        if (busy) return
        val params = readParams() ?: return
        if (!check(params)) return
        clearResults()
        busy = true
        status = "Running all five"
        scope.launch {
            try {
                val noise = NoiseSource(Random())
                for (k in 0 until 5) {
                    status = "Running ${TechNames[k]}"
                    val result = withContext(Dispatchers.Default) { Engine.run(k + 1, prepared, params, noise) }
                    results[k] = result.metrics
                    computed[k] = true
                }
                tab = 6
            } catch (t: Throwable) {
                error = if (t is OutOfMemoryError) OUT_OF_MEMORY else "Could not run the techniques."
            } finally {
                busy = false
                status = ""
            }
        }
    }

    private fun runTechnique(index: Int, params: Params) {
        busy = true
        status = "Running ${TechNames[index]}"
        current = null
        currentIndex = -1
        scope.launch {
            try {
                val result = withContext(Dispatchers.Default) { Engine.run(index + 1, prepared, params, NoiseSource(Random())) }
                current = result
                currentIndex = index
                results[index] = result.metrics
                computed[index] = true
            } catch (t: Throwable) {
                error = if (t is OutOfMemoryError) OUT_OF_MEMORY else "Could not run this technique."
            } finally {
                busy = false
                status = ""
            }
        }
    }

    fun toggleNoise() {
        noiseOn = !noiseOn
        if (raw.isEmpty() || busy) return
        if (computed.none { it }) return
        val params = readParams() ?: return
        if (!check(params)) return
        val rerun = computed.indices.filter { computed[it] }
        busy = true
        current = null
        currentIndex = -1
        scope.launch {
            try {
                val noise = NoiseSource(Random())
                for (k in rerun) {
                    status = "Running ${TechNames[k]}"
                    val result = withContext(Dispatchers.Default) { Engine.run(k + 1, prepared, params, noise) }
                    results[k] = result.metrics
                    if (k == tab - 1) {
                        current = result
                        currentIndex = k
                    }
                }
            } catch (t: Throwable) {
                error = if (t is OutOfMemoryError) OUT_OF_MEMORY else "Could not rerun the techniques."
            } finally {
                busy = false
                status = ""
            }
        }
    }

    fun runSweep() {
        if (raw.isEmpty()) {
            error = "Load a file or record first."
            return
        }
        if (busy) return
        val params = readParams() ?: return
        if (!check(params)) return
        val sweepParams = params.copy(noise = true)
        sweep = null
        busy = true
        scope.launch {
            try {
                var result: Sweep? = null
                withContext(Dispatchers.Default) {
                    result = computeSweep(sweepParams)
                }
                sweep = result
            } catch (t: Throwable) {
                error = if (t is OutOfMemoryError) OUT_OF_MEMORY else "Could not finish the noise sweep."
            } finally {
                busy = false
                status = ""
            }
        }
    }

    private fun computeSweep(params: Params): Sweep {
        val mse = ArrayList<DoubleArray?>(5)
        val snr = ArrayList<DoubleArray?>(5)
        val ber = ArrayList<DoubleArray?>(5)
        for (k in 0 until 5) {
            mse.add(DoubleArray(Engine.SWEEP_SNR.size))
            snr.add(DoubleArray(Engine.SWEEP_SNR.size))
            ber.add(if (k >= 3) DoubleArray(Engine.SWEEP_SNR.size) else null)
        }
        for ((step, level) in Engine.SWEEP_SNR.withIndex()) {
            status = "Noise sweep ${step + 1}/8"
            val run = params.copy(snr = level, noise = true)
            for (k in 0 until 5) {
                val result = Engine.run(k + 1, prepared, run, NoiseSource(Random()))
                mse[k]!![step] = result.metrics.mse
                snr[k]!![step] = result.metrics.snrOut
                ber[k]?.set(step, result.metrics.ber)
            }
        }
        return Sweep(Engine.SWEEP_SNR.copyOf(), mse, snr, ber)
    }

    fun loadFile(uri: Uri) {
        if (busy) return
        busy = true
        status = "Reading audio"
        scope.launch {
            try {
                val name = displayName(uri)
                val bytes = withContext(Dispatchers.IO) {
                    context.contentResolver.openInputStream(uri)?.use { it.readBytes() }
                }
                val file = bytes?.let { decodeAudio(it) }
                if (file == null) {
                    error = "The file has no audio in it."
                    return@launch
                }
                applyRecording(file.samples, file.sampleRate, name)
            } catch (t: Throwable) {
                error = if (t is OutOfMemoryError) OUT_OF_MEMORY else "Could not read the file."
            } finally {
                busy = false
                status = ""
            }
        }
    }

    private fun decodeAudio(bytes: ByteArray): AudioFile? {
        val wav = WavIo.decode(bytes)
        if (wav != null) return wav
        return null
    }

    private fun displayName(uri: Uri): String {
        var name = "Loaded file"
        try {
            context.contentResolver.query(uri, arrayOf(OpenableColumns.DISPLAY_NAME), null, null, null)?.use { cursor ->
                if (cursor.moveToFirst()) name = cursor.getString(0) ?: name
            }
        } catch (_: Exception) {
        }
        return name
    }

    fun startRecording() {
        if (recorder.recording) {
            recorder.stop()
            return
        }
        player.stop()
        recorder.start { samples, message ->
            scope.launch {
                if (message != null) {
                    error = message
                    return@launch
                }
                if (samples == null) return@launch
                busy = true
                status = "Preparing the recording"
                try {
                    applyRecording(samples, Recorder.RECORD_RATE, String.format(Locale.US, "Microphone  %.1f s", samples.size / Recorder.RECORD_RATE.toDouble()))
                } catch (t: Throwable) {
                    error = if (t is OutOfMemoryError) OUT_OF_MEMORY else "Could not prepare the recording."
                } finally {
                    busy = false
                    status = ""
                }
            }
        }
    }

    private suspend fun applyRecording(samples: DoubleArray, rate: Int, label: String) {
        val result = withContext(Dispatchers.Default) { Engine.prepare(samples, rate) }
        when (result.code) {
            Prepared.EMPTY -> error = "The file has no audio in it."
            Prepared.SHORT -> error = "The recording is too short. Record 5 seconds or more."
            Prepared.SILENT -> error = "The recording is silent."
            else -> {
                clearResults()
                sweep = null
                raw = samples
                rawRate = rate
                prepared = result.samples
                sourceLabel = label
            }
        }
    }

    fun playOriginal() {
        if (raw.isEmpty()) {
            error = "Load a file or record first."
            return
        }
        val pcm = FloatArray(raw.size) { raw[it].toFloat() }
        player.play(pcm)
    }

    fun playReconstructed() {
        val run = current ?: return
        player.play(run.rec)
    }

    fun saveWav() {
        val run = current ?: return
        val name = "rec_${TechNames[currentIndex].lowercase(Locale.ROOT)}.wav"
        scope.launch {
            val ok = withContext(Dispatchers.IO) { writeToDownloads(name, WavIo.encode(run.rec)) }
            error = if (ok) null else "Could not save the file."
            if (ok) status = "Saved $name to Downloads/VoicePulse"
        }
    }

    private fun writeToDownloads(name: String, bytes: ByteArray): Boolean {
        return try {
            val values = ContentValues().apply {
                put(MediaStore.MediaColumns.DISPLAY_NAME, name)
                put(MediaStore.MediaColumns.MIME_TYPE, "audio/wav")
                put(MediaStore.MediaColumns.RELATIVE_PATH, Environment.DIRECTORY_DOWNLOADS + "/VoicePulse")
            }
            val uri = context.contentResolver.insert(MediaStore.Downloads.EXTERNAL_CONTENT_URI, values) ?: return false
            context.contentResolver.openOutputStream(uri)?.use { it.write(bytes) } ?: return false
            true
        } catch (_: Exception) {
            false
        }
    }

    fun clearResults() {
        current = null
        currentIndex = -1
        for (i in 0 until 5) {
            results[i] = null
            computed[i] = false
        }
    }

    fun dismissError() {
        error = null
    }

    fun numberText(value: Double): String {
        val whole = value.toLong()
        if (value == whole.toDouble() && kotlin.math.abs(value) < 1e15) return whole.toString()
        val text = String.format(Locale.US, "%.6f", value).trimEnd('0').trimEnd('.')
        return if (text == "-0") "0" else text
    }

    companion object {
        private const val OUT_OF_MEMORY = "Not enough memory for this setting. Try a shorter recording or a smaller L."
        private val MINIMUM = doubleArrayOf(2.0, 0.0, 20.0, 2.0, 0.0, 0.05, 1.0, 0.0, 1.0, 0.001)
        private val MAXIMUM = doubleArrayOf(12.0, 60.0, 512.0, 16.0, 0.9, 1.0, 64.0, 200.0, 512.0, 1.0)
        private val INTEGER = booleanArrayOf(true, false, true, true, false, false, true, true, true, false)
    }
}
