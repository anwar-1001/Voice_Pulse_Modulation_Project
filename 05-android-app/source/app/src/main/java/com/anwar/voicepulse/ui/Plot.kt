package com.anwar.voicepulse.ui

import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.graphics.PathEffect
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.graphics.drawscope.DrawScope
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.drawText
import androidx.compose.ui.text.rememberTextMeasurer
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import java.util.Locale
import kotlin.math.abs
import kotlin.math.ceil
import kotlin.math.floor
import kotlin.math.log10
import kotlin.math.pow

data class PlotSeries(
    val x: FloatArray,
    val y: FloatArray,
    val color: Color,
    val label: String = "",
    val line: Boolean = true,
    val markers: Boolean = false,
    val dashed: Boolean = false,
    val width: Float = 1.6f
)

data class PlotSpec(
    val title: String,
    val xLabel: String = "",
    val yLabel: String = "",
    val series: List<PlotSeries> = emptyList(),
    val emptyMessage: String = "",
    val logY: Boolean = false
)

@Composable
fun Chart(spec: PlotSpec, modifier: Modifier = Modifier) {
    val measurer = rememberTextMeasurer()
    Column(
        modifier
            .fillMaxWidth()
            .clip(RoundedCornerShape(10.dp))
            .background(Palette.PlotBg)
            .border(1.dp, Palette.Border, RoundedCornerShape(10.dp))
            .padding(horizontal = 10.dp, vertical = 8.dp)
    ) {
        Text(spec.title, fontSize = 12.sp, color = Palette.Text, maxLines = 1)
        Box(Modifier.weight(1f).fillMaxWidth()) {
            if (spec.series.isEmpty() || spec.series.all { it.x.isEmpty() }) {
                Text(
                    spec.emptyMessage,
                    fontSize = 11.sp,
                    color = Palette.Dim,
                    modifier = Modifier.align(Alignment.Center)
                )
            } else {
                Canvas(Modifier.fillMaxSize()) {
                    drawChart(spec, measurer)
                }
            }
        }
        if (spec.series.isNotEmpty()) {
            Row(
                Modifier.fillMaxWidth().padding(top = 6.dp),
                horizontalArrangement = Arrangement.spacedBy(10.dp)
            ) {
                for (series in spec.series) {
                    if (series.label.isEmpty()) continue
                    Row(verticalAlignment = Alignment.CenterVertically) {
                        Box(Modifier.size(6.dp).clip(CircleShape).background(series.color))
                        Text(
                            series.label,
                            fontSize = 10.sp,
                            color = Palette.Dim,
                            modifier = Modifier.padding(start = 4.dp)
                        )
                    }
                }
            }
        }
    }
}

private fun DrawScope.drawChart(spec: PlotSpec, measurer: androidx.compose.ui.text.TextMeasurer) {
    val labelStyle = TextStyle(fontSize = 9.sp, color = Palette.Dim)
    val left = 46.dp.toPx()
    val right = 8.dp.toPx()
    val top = 6.dp.toPx()
    val bottom = 18.dp.toPx()
    val width = size.width - left - right
    val height = size.height - top - bottom
    if (width <= 0f || height <= 0f) return

    var minX = Float.MAX_VALUE
    var maxX = -Float.MAX_VALUE
    var minY = Float.MAX_VALUE
    var maxY = -Float.MAX_VALUE
    for (series in spec.series) {
        for (v in series.x) {
            if (v < minX) minX = v
            if (v > maxX) maxX = v
        }
        for (v in series.y) {
            if (v < minY) minY = v
            if (v > maxY) maxY = v
        }
    }
    if (!minX.isFinite() || !maxX.isFinite()) return
    if (maxX - minX < 1e-9f) maxX = minX + 1f
    val logY = spec.logY && minY > 0f
    if (logY) {
        minY = log10(minY.toDouble()).toFloat()
        maxY = log10(maxY.toDouble()).toFloat()
        if (maxY - minY < 1e-6f) maxY = minY + 1f
    } else {
        val pad = (maxY - minY) * 0.08f
        if (pad <= 0f) {
            minY -= 1f
            maxY += 1f
        } else {
            minY -= pad
            maxY += pad
        }
    }

    fun px(x: Float) = left + (x - minX) / (maxX - minX) * width
    fun py(y: Float) = top + height - (y - minY) / (maxY - minY) * height

    val yTicks = niceTicks(minY.toDouble(), maxY.toDouble(), 4)
    val xTicks = niceTicks(minX.toDouble(), maxX.toDouble(), 5)
    val stepX = if (xTicks.size > 1) abs(xTicks[1] - xTicks[0]) else 1.0
    val stepY = if (yTicks.size > 1) abs(yTicks[1] - yTicks[0]) else 1.0

    for (t in yTicks) {
        val y = py(t.toFloat())
        if (y < top - 1f || y > top + height + 1f) continue
        drawLine(Palette.Grid, Offset(left, y), Offset(left + width, y), 1f)
        val label = tickLabel(if (logY) 10.0.pow(t) else t, stepY, logY)
        val layout = measurer.measure(label, labelStyle)
        drawText(layout, topLeft = Offset(maxOf(0f, left - layout.size.width - 4.dp.toPx()), y - layout.size.height / 2f))
    }
    for (t in xTicks) {
        val x = px(t.toFloat())
        if (x < left - 1f || x > left + width + 1f) continue
        drawLine(Palette.Grid, Offset(x, top), Offset(x, top + height), 1f)
        val label = tickLabel(t, stepX, false)
        val layout = measurer.measure(label, labelStyle)
        drawText(layout, topLeft = Offset(x - layout.size.width / 2f, top + height + 3.dp.toPx()))
    }

    drawLine(Palette.Axis, Offset(left, top), Offset(left, top + height), 1f)
    drawLine(Palette.Axis, Offset(left, top + height), Offset(left + width, top + height), 1f)

    for (series in spec.series) {
        if (series.x.isEmpty()) continue
        val count = series.x.size
        val stride = maxOf(1, count / maxOf(1, width.toInt() * 2))
        if (series.line) {
            val path = Path()
            var started = false
            var i = 0
            while (i < count) {
                val vx = px(series.x[i])
                val raw = series.y[i].toDouble()
                val vy = if (logY) {
                    if (raw <= 0.0) {
                        i += stride
                        continue
                    }
                    py(log10(raw).toFloat())
                } else {
                    py(series.y[i])
                }
                if (!started) {
                    path.moveTo(vx, vy)
                    started = true
                } else {
                    path.lineTo(vx, vy)
                }
                i += stride
            }
            val effect = if (series.dashed) PathEffect.dashPathEffect(floatArrayOf(6f, 5f)) else null
            drawPath(path, series.color, style = Stroke(width = series.width, cap = StrokeCap.Round, pathEffect = effect))
        }
        if (series.markers) {
            var i = 0
            while (i < count) {
                val raw = series.y[i].toDouble()
                if (!logY || raw > 0.0) {
                    val vy = if (logY) py(log10(raw).toFloat()) else py(series.y[i])
                    drawCircle(series.color, 2.2f, Offset(px(series.x[i]), vy))
                }
                i += stride
            }
        }
    }
}

private fun niceTicks(min: Double, max: Double, target: Int): List<Double> {
    if (max <= min) return listOf(min)
    val step = niceStep((max - min) / target)
    val start = ceil(min / step) * step
    val out = ArrayList<Double>()
    var v = start
    while (v <= max + step * 1e-6) {
        out.add(v)
        v += step
    }
    if (out.isEmpty()) out.add(min)
    return out
}

private fun niceStep(raw: Double): Double {
    if (raw <= 0.0) return 1.0
    val pow = 10.0.pow(floor(log10(raw)))
    val f = raw / pow
    val nf = when {
        f <= 1.0 -> 1.0
        f <= 2.0 -> 2.0
        f <= 5.0 -> 5.0
        else -> 10.0
    }
    return nf * pow
}

private fun tickLabel(value: Double, step: Double, log: Boolean): String {
    if (log) {
        if (value >= 0.01 && abs(value - Math.rint(value)) < 1e-9) return Math.rint(value).toLong().toString()
        if (value >= 0.01 && value < 1e4) return String.format(Locale.US, "%.2f", value).trimEnd('0').trimEnd('.')
        return String.format(Locale.US, "%.0e", value)
    }
    val decimals = when {
        step >= 1.0 -> 0
        step >= 0.1 -> 1
        step >= 0.01 -> 2
        step >= 0.001 -> 3
        else -> 4
    }
    val text = String.format(Locale.US, "%.${decimals}f", value)
    return if (text == "-0") "0" else text
}
