package com.anwar.voicepulse

import android.graphics.Bitmap
import android.graphics.Canvas
import android.os.Looper
import android.view.View
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.ui.Modifier
import androidx.compose.ui.unit.dp
import com.anwar.voicepulse.ui.Chart
import com.anwar.voicepulse.ui.Palette
import com.anwar.voicepulse.ui.PlotSeries
import com.anwar.voicepulse.ui.PlotSpec
import com.anwar.voicepulse.ui.VoicePulseTheme
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner
import org.robolectric.Shadows.shadowOf
import org.robolectric.annotation.Config
import org.robolectric.annotation.GraphicsMode
import java.io.File
import kotlin.math.PI
import kotlin.math.pow
import kotlin.math.sin

@RunWith(RobolectricTestRunner::class)
@Config(sdk = [34], qualifiers = "w411dp-h891dp-xhdpi")
@GraphicsMode(GraphicsMode.Mode.NATIVE)
class ChartRenderTest {

    @Test
    fun chartsDraw() {
        val activity = Robolectric.buildActivity(ComponentActivity::class.java).setup().get()
        activity.setContent {
            VoicePulseTheme {
                Column(Modifier.fillMaxSize().background(Palette.Bg).padding(10.dp)) {
                    val n = 4000
                    val x = FloatArray(n) { it * 1000f / 8000f }
                    val a = FloatArray(n) { (0.6 * sin(2 * PI * 40 * it / 8000.0) + 0.2 * sin(2 * PI * 130 * it / 8000.0)).toFloat() }
                    val b = FloatArray(n) { (a[it] * 0.7f + 0.1f * sin(2 * PI * 200 * it / 8000.0)).toFloat() }
                    Chart(
                        PlotSpec("PAM received (SNR 9 dB)", "t (ms)", "amplitude",
                            listOf(PlotSeries(x, b, Palette.techniques[0], "", width = 1.4f))),
                        Modifier.fillMaxWidth().height(180.dp)
                    )
                    val snr = floatArrayOf(0f, 3f, 6f, 9f, 12f, 15f, 20f, 30f)
                    val mse = FloatArray(8) { (0.4 * 10.0.pow(-it * 0.4)).toFloat() }
                    val ber = FloatArray(8) { (0.2 * 10.0.pow(-it * 0.55)).toFloat() }
                    Chart(
                        PlotSpec("MSE vs SNR", "channel SNR (dB)", "MSE",
                            listOf(
                                PlotSeries(snr, mse, Palette.techniques[0], "PAM", markers = true),
                                PlotSeries(snr, ber, Palette.techniques[3], "PCM", markers = true)
                            ), logY = true),
                        Modifier.fillMaxWidth().height(180.dp)
                    )
                }
            }
        }
        shadowOf(Looper.getMainLooper()).idle()
        val view = activity.window.decorView
        val width = 1080
        val height = 1200
        view.measure(View.MeasureSpec.makeMeasureSpec(width, View.MeasureSpec.EXACTLY), View.MeasureSpec.makeMeasureSpec(height, View.MeasureSpec.EXACTLY))
        view.layout(0, 0, width, height)
        shadowOf(Looper.getMainLooper()).idle()
        val bitmap = Bitmap.createBitmap(width, height, Bitmap.Config.ARGB_8888)
        view.draw(Canvas(bitmap))
        File("/tmp/screen-charts.png").outputStream().use { bitmap.compress(Bitmap.CompressFormat.PNG, 100, it) }
    }
}
