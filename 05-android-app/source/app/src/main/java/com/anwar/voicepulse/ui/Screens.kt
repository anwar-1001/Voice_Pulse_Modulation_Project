package com.anwar.voicepulse.ui

import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.horizontalScroll
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.RowScope
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.anwar.voicepulse.VoicePulseState
import com.anwar.voicepulse.dsp.Engine
import com.anwar.voicepulse.dsp.Metrics
import com.anwar.voicepulse.dsp.Sweep
import com.anwar.voicepulse.dsp.TechniqueRun
import java.util.Locale

@Composable
fun TabBar(state: VoicePulseState, vertical: Boolean = false) {
    if (vertical) {
        Column(Modifier.fillMaxWidth().padding(vertical = 4.dp)) {
            for (index in TabNames.indices) TabItem(state, index, true)
        }
    } else {
        Row(
            Modifier
                .fillMaxWidth()
                .background(Palette.Bg)
                .horizontalScroll(rememberScrollState())
                .padding(horizontal = 10.dp, vertical = 4.dp),
            horizontalArrangement = Arrangement.spacedBy(6.dp)
        ) {
            for (index in TabNames.indices) TabItem(state, index, false)
        }
    }
}

@Composable
private fun TabItem(state: VoicePulseState, index: Int, vertical: Boolean) {
    val selected = state.tab == index
    val color = when {
        index == 0 || index == TabNames.lastIndex -> Palette.Accent
        else -> Palette.techniques[index - 1]
    }
    Column(
        Modifier
            .clip(RoundedCornerShape(8.dp))
            .clickable { state.tab = index }
            .padding(horizontal = 12.dp, vertical = 8.dp),
        horizontalAlignment = Alignment.CenterHorizontally
    ) {
        Row(verticalAlignment = Alignment.CenterVertically) {
            Box(Modifier.size(6.dp).clip(CircleShape).background(color))
            Text(
                TabNames[index],
                fontSize = 13.sp,
                color = if (selected) Palette.Text else Palette.Dim,
                fontWeight = if (selected) FontWeight.Medium else FontWeight.Normal,
                modifier = Modifier.padding(start = 6.dp)
            )
        }
        Spacer(Modifier.height(6.dp))
        Box(
            Modifier
                .width(30.dp)
                .height(3.dp)
                .clip(RoundedCornerShape(2.dp))
                .background(if (selected) color else Color.Transparent)
        )
    }
}

@Composable
fun FileRow(state: VoicePulseState, onLoadFile: () -> Unit, onRecord: () -> Unit) {
    Column(Modifier.fillMaxWidth()) {
        Text(
            state.sourceLabel,
            fontSize = 13.sp,
            color = if (state.raw.isEmpty()) Palette.Dim else Palette.Text
        )
        Spacer(Modifier.height(10.dp))
        Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            ActionButton("Load file", Modifier.weight(1f), enabled = !state.busy, onClick = onLoadFile)
            ActionButton(
                if (state.recorder.recording) "Stop" else "Record",
                Modifier.weight(1f),
                tint = if (state.recorder.recording) Palette.reconstructed else null,
                onClick = onRecord
            )
        }
    }
}

@Composable
fun ParametersCard(state: VoicePulseState) {
    Column(
        Modifier
            .fillMaxWidth()
            .clip(RoundedCornerShape(10.dp))
            .background(Palette.Panel)
            .border(1.dp, Palette.Divider, RoundedCornerShape(10.dp))
            .padding(horizontal = 14.dp, vertical = 10.dp)
    ) {
        Row(
            Modifier.fillMaxWidth().clickable { state.paramsOpen = !state.paramsOpen },
            verticalAlignment = Alignment.CenterVertically
        ) {
            Column(Modifier.weight(1f)) {
                Text("Parameters", fontSize = 14.sp, color = Palette.Text, fontWeight = FontWeight.Medium)
                if (!state.paramsOpen) {
                    Text(
                        "L ${state.lText} · R ${state.rText} · Bits ${state.bitsText} · SNR ${state.snrText} dB · " +
                            (if (state.noiseOn) "noise on" else "noise off"),
                        fontSize = 11.sp,
                        color = Palette.Dim,
                        modifier = Modifier.padding(top = 2.dp)
                    )
                }
            }
            Text(if (state.paramsOpen) "v" else ">", fontSize = 13.sp, color = Palette.Dim)
        }
        if (state.paramsOpen) {
            SectionLabel("SIGNAL")
            InfoRow("Fs (Hz)", Engine.FS.toString())
            InfoRow(
                "Duration (s)",
                if (state.raw.isEmpty()) "-" else String.format(Locale.US, "%.2f", state.raw.size / state.rawRate.toDouble())
            )
            ParamRow("Bits", state.bitsText, true) { state.bitsText = it }
            SectionLabel("CHANNEL")
            ParamRow("SNR (dB)", state.snrText, true) { state.snrText = it }
            NoiseToggle(state.noiseOn) { state.toggleNoise() }
            SectionLabel("FRAMING")
            ParamRow("L", state.lText, true) {
                state.lText = it
                state.onPitchFieldChanged(8, it)
            }
            ParamRow("R", state.rText, true) { state.rText = it }
            SectionLabel("PWM")
            ParamRow("W0", state.w0Text, true) { state.w0Text = it }
            ParamRow("W1", state.w1Text, true) { state.w1Text = it }
            SectionLabel("PPM")
            ParamRow("PW", state.pwText, true) {
                state.pwText = it
                state.onPitchFieldChanged(6, it)
            }
            ParamRow("P0", state.p0Text, true) { state.p0Text = it }
            ParamRow("P1", state.p1Text, true) { state.p1Text = it }
            SectionLabel("DM")
            ParamRow("delta", state.deltaText, true) { state.deltaText = it }
        }
    }
}

@Composable
fun SignalScreen(state: VoicePulseState, wide: Boolean) {
    val height = if (wide) 230 else 190
    val raw = state.raw
    val originalSpec = if (raw.isEmpty()) {
        PlotSpec("Original recording", "t (s)", "amplitude", emptyList(), "Load a file or record first")
    } else {
        val x = FloatArray(raw.size) { (it / state.rawRate.toDouble()).toFloat() }
        val y = FloatArray(raw.size) { raw[it].toFloat() }
        PlotSpec(
            "Original recording", "t (s)", "amplitude",
            listOf(PlotSeries(x, y, Palette.original, "original", width = 1.2f))
        )
    }
    Chart(originalSpec, Modifier.fillMaxWidth().height(height.dp))
    Spacer(Modifier.height(10.dp))
    Chart(zoomSpec(state), Modifier.fillMaxWidth().height(height.dp))
}

private fun zoomSpec(state: VoicePulseState): PlotSpec {
    val m = state.prepared
    if (m.isEmpty()) return PlotSpec("Prepared message and its samples (zoom)", "t (s)", "", emptyList(), "Load a file or record first")
    val from = if (m.size > 7280) 7200 else maxOf(0, m.size - 81)
    val to = minOf(m.size - 1, 7280)
    if (from >= to) return PlotSpec("Prepared message and its samples (zoom)", "t (s)", "", emptyList(), "Load a file or record first")
    val count = to - from + 1
    val x = FloatArray(count) { ((from + it) / Engine.FS.toDouble()).toFloat() }
    val y = FloatArray(count) { m[from + it].toFloat() }
    return PlotSpec(
        "Prepared message and its samples (zoom)", "t (s)", "",
        listOf(
            PlotSeries(x, y, Palette.reconstructed, "", line = false, markers = true, width = 1f),
            PlotSeries(x, y, Palette.original, "", width = 1.2f),
            PlotSeries(x, y, Palette.reconstructed, "", line = false, dashed = true, width = 0.8f)
        )
    )
}

@Composable
fun TechniqueScreen(state: VoicePulseState, index: Int, wide: Boolean) {
    val run = if (state.currentIndex == index) state.current else null
    val color = Palette.techniques[index]
    val name = TechNames[index]
    val snr = state.snrText
    val plotHeight = if (wide) 240 else 165
    val zoomHeight = if (wide) 260 else 200

    Chart(
        if (run == null) PlotSpec("$name transmitted", "t (ms)", "amplitude", emptyList(), "Press Run to see this")
        else PlotSpec("$name transmitted", "t (ms)", "amplitude", listOf(PlotSeries(run.tx.x, run.tx.y, color, "", width = 2f))),
        Modifier.fillMaxWidth().height(plotHeight.dp)
    )
    Spacer(Modifier.height(10.dp))
    Chart(
        if (run == null) PlotSpec("$name received (SNR $snr dB)", "t (ms)", "amplitude", emptyList(), "Press Run to see this")
        else PlotSpec("$name received (SNR $snr dB)", "t (ms)", "amplitude", listOf(PlotSeries(run.rx.x, run.rx.y, color, "", width = 1f))),
        Modifier.fillMaxWidth().height(plotHeight.dp)
    )
    Spacer(Modifier.height(10.dp))
    Chart(reconstructionSpec(state, index, run, name), Modifier.fillMaxWidth().height(zoomHeight.dp))
    Spacer(Modifier.height(10.dp))
    Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        ActionButton("Play original", Modifier.weight(1f), enabled = state.raw.isNotEmpty()) { state.playOriginal() }
        ActionButton("Play reconstructed", Modifier.weight(1f), enabled = run != null) { state.playReconstructed() }
        ActionButton("Save WAV", Modifier.weight(1f), enabled = run != null) { state.saveWav() }
    }
}

private fun reconstructionSpec(state: VoicePulseState, index: Int, run: TechniqueRun?, name: String): PlotSpec {
    if (run == null) {
        return PlotSpec("$name reconstructed", "t (s)", "", emptyList(), "Run this technique first.")
    }
    val m = state.prepared
    val original = FloatArray(m.size) { m[it].toFloat() }
    val x = FloatArray(m.size) { (it / Engine.FS.toDouble()).toFloat() }
    val title = String.format(Locale.US, "%s: MSE = %.2e", name, run.metrics.mse)
    return PlotSpec(
        title, "t (s)", "",
        listOf(
            PlotSeries(x, original, Palette.original, "original", width = 1.2f),
            PlotSeries(x, run.rec, Palette.reconstructed, "reconstructed", width = 1.2f)
        )
    )
}

@Composable
fun ComparisonScreen(state: VoicePulseState, wide: Boolean) {
    val sweep = state.sweep
    Chart(sweepSpec(sweep, 0), Modifier.fillMaxWidth().height((if (wide) 240 else 190).dp))
    Spacer(Modifier.height(10.dp))
    Chart(sweepSpec(sweep, 1), Modifier.fillMaxWidth().height((if (wide) 240 else 190).dp))
    Spacer(Modifier.height(10.dp))
    Chart(sweepSpec(sweep, 2), Modifier.fillMaxWidth().height((if (wide) 240 else 190).dp))
    Spacer(Modifier.height(10.dp))
    ActionButton("Run noise sweep", Modifier.fillMaxWidth(), enabled = state.raw.isNotEmpty() && !state.busy) {
        state.runSweep()
    }
    Spacer(Modifier.height(12.dp))
    MetricsTable(state)
}

private fun sweepSpec(sweep: Sweep?, kind: Int): PlotSpec {
    val title = when (kind) {
        0 -> "MSE vs SNR"
        1 -> "Output SNR vs SNR"
        else -> "BER vs SNR"
    }
    val yLabel = when (kind) {
        0 -> "MSE"
        1 -> "output SNR (dB)"
        else -> "BER"
    }
    if (sweep == null) {
        return PlotSpec(title, "channel SNR (dB)", yLabel, emptyList(), "Run noise sweep to see this", logY = kind != 1)
    }
    val series = ArrayList<PlotSeries>()
    val indices = if (kind == 2) listOf(3, 4) else listOf(0, 1, 2, 3, 4)
    for (index in indices) {
        val values = when (kind) {
            0 -> sweep.mse[index]
            1 -> sweep.snrOut[index]
            else -> sweep.ber[index]
        } ?: continue
        val x = FloatArray(sweep.snr.size) { sweep.snr[it].toFloat() }
        val y = FloatArray(values.size) { values[it].toFloat() }
        series.add(PlotSeries(x, y, Palette.techniques[index], TechNames[index], markers = true, width = 1.8f))
    }
    return PlotSpec(title, "channel SNR (dB)", yLabel, series, "", logY = kind != 1)
}

@Composable
private fun RowScope.MetricCell(text: String, weight: Float, header: Boolean) {
    Text(
        text,
        fontSize = if (header) 10.sp else 11.sp,
        color = if (header) Palette.Dim else Palette.Text,
        modifier = Modifier.weight(weight).padding(vertical = 3.dp),
        maxLines = 1
    )
}

@Composable
fun MetricsTable(state: VoicePulseState) {
    Column(
        Modifier
            .fillMaxWidth()
            .clip(RoundedCornerShape(10.dp))
            .background(Palette.Panel)
            .border(1.dp, Palette.Divider, RoundedCornerShape(10.dp))
            .padding(horizontal = 10.dp, vertical = 8.dp)
    ) {
        Row(Modifier.fillMaxWidth()) {
            MetricCell("Tech", 1.0f, true)
            MetricCell("MSE (noisy)", 1.15f, true)
            MetricCell("SNRout (noisy)", 1.15f, true)
            MetricCell("SQNR (no noise)", 1.35f, true)
            MetricCell("BER", 0.85f, true)
            MetricCell("Rate kbps", 0.95f, true)
        }
        for (index in 0 until 5) {
            val metrics = state.results[index]
            Row(Modifier.fillMaxWidth().padding(top = 4.dp), verticalAlignment = Alignment.CenterVertically) {
                Row(Modifier.weight(1.0f), verticalAlignment = Alignment.CenterVertically) {
                    TechDot(Palette.techniques[index])
                    Text(
                        TechNames[index],
                        fontSize = 11.sp,
                        color = Palette.Text,
                        modifier = Modifier.padding(start = 5.dp)
                    )
                }
                MetricCell(metrics?.let { scientific(it.mse, 3) } ?: "-", 1.15f, false)
                MetricCell(metrics?.let { fixed(it.snrOut, 2) } ?: "-", 1.15f, false)
                MetricCell(metrics?.let { fixed(it.sqnr, 2) } ?: "-", 1.35f, false)
                MetricCell(metrics?.let { scientific(it.ber, 2) } ?: "-", 0.85f, false)
                MetricCell(metrics?.let { fixed(it.rateKbps, 1) } ?: "-", 0.95f, false)
            }
        }
    }
}

fun scientific(value: Double, digits: Int): String =
    if (value < 0.0) "NaN" else String.format(Locale.US, "%.${digits}e", value)

fun fixed(value: Double, digits: Int): String =
    if (value < 0.0) "NaN" else String.format(Locale.US, "%.${digits}f", value)

@Composable
fun StatusBanner(state: VoicePulseState) {
    val message = state.error ?: state.status
    if (message.isEmpty()) return
    val isError = state.error != null
    Row(
        Modifier
            .fillMaxWidth()
            .padding(horizontal = 10.dp, vertical = 6.dp)
            .clip(RoundedCornerShape(8.dp))
            .background(Palette.Divider)
            .padding(horizontal = 12.dp, vertical = 8.dp),
        verticalAlignment = Alignment.CenterVertically
    ) {
        Text(
            message,
            fontSize = 12.sp,
            color = if (isError) Palette.Error else Palette.Accent,
            modifier = Modifier.weight(1f)
        )
        if (isError) {
            Text(
                "x",
                fontSize = 13.sp,
                color = Palette.Dim,
                modifier = Modifier.clickable { state.dismissError() }.padding(start = 10.dp)
            )
        }
    }
}

@Composable
fun ButtonsCard(state: VoicePulseState) {
    Row(
        Modifier
            .fillMaxWidth()
            .clip(RoundedCornerShape(10.dp))
            .background(Palette.Panel)
            .border(1.dp, Palette.Divider, RoundedCornerShape(10.dp))
            .padding(10.dp),
        horizontalArrangement = Arrangement.spacedBy(8.dp)
    ) {
        ActionButton("Defaults", Modifier.weight(1f), enabled = !state.busy) { state.defaults() }
        ActionButton("Run", Modifier.weight(1f), enabled = !state.busy) { state.runCurrent() }
        ActionButton("Run all five", Modifier.weight(1.5f), enabled = !state.busy) { state.runAll() }
    }
}
