package com.anwar.voicepulse

import com.anwar.voicepulse.dsp.Engine
import com.anwar.voicepulse.dsp.NoiseSource
import com.anwar.voicepulse.dsp.Params
import com.anwar.voicepulse.dsp.WavIo
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test
import java.util.Random
import kotlin.math.PI
import kotlin.math.sin

class DspReferenceTest {

    private fun signal(n: Int = 16000): DoubleArray = DoubleArray(n) { i ->
        val t = i / 8000.0
        0.6 * sin(2 * PI * 220 * t) + 0.3 * sin(2 * PI * 610 * t) + 0.1 * sin(2 * PI * 1330 * t)
    }

    private fun prepared(): DoubleArray {
        val result = Engine.prepare(signal(), 8000)
        assertEquals(0, result.code)
        return result.samples
    }

    @Test
    fun prepareMatchesReference() {
        val m = prepared()
        assertEquals(16000, m.size)
        assertEquals(0.006849619377, m.sum(), 1e-9)
        assertEquals(3855.911125132396, m.sumOf { it * it }, 1e-6)
    }

    @Test
    fun techniquesMatchReferenceWithoutNoise() {
        val m = prepared()
        val params = Params(noise = false)
        val expected = listOf(
            doubleArrayOf(0.0, 302.240434407609, -1.0, -1.0, 256000.109594, 0.006850),
            doubleArrayOf(0.000123062730, 32.918804859817, -1.0, -1.0, 512001.0, 0.039062),
            doubleArrayOf(0.000107403468, 33.509887298030, -1.0, -1.0, 64000.0, -0.000000),
            doubleArrayOf(0.000004904167, 46.914417525842, 0.0, 64.0, 511760.0, 0.039062),
            doubleArrayOf(0.000031214903, 38.876450439958, 0.0, 64.0, 511960.0, 0.102116)
        )
        for (k in 0 until 5) {
            val run = Engine.run(k + 1, m, params, NoiseSource(Random(1)))
            val metrics = run.metrics
            assertEquals("mse $k", expected[k][0], metrics.mse, 1e-9)
            assertEquals("snr $k", expected[k][1], metrics.snrOut, 1e-2)
            assertEquals("ber $k", expected[k][2], metrics.ber, 1e-9)
            assertEquals("rate $k", expected[k][3], metrics.rateKbps, 1e-9)
            assertTrue("tx window $k", run.tx.x.isNotEmpty() && run.tx.y.size == run.tx.x.size)
            val recSum = run.rec.sumOf { it.toDouble() }
            assertEquals("rec sum $k", expected[k][5], recSum, 2e-4)
        }
    }

    @Test
    fun noiseChangesTheResult() {
        val m = prepared()
        val params = Params(noise = true)
        val quiet = Engine.run(1, m, params, NoiseSource(Random(7)))
        val noisy = Engine.run(1, m, params, NoiseSource(Random(7)))
        assertTrue(quiet.metrics.snrOut < 300.0)
        assertEquals(quiet.metrics.mse, noisy.metrics.mse, 1e-12)
        assertEquals(-1.0, quiet.metrics.rateKbps, 1e-9)
    }

    @Test
    fun sweepCoversEveryLevel() {
        val m = prepared().copyOfRange(0, 8000)
        val sweep = Engine.sweep(m, Params(noise = true))
        assertEquals(8, sweep.snr.size)
        assertEquals(5, sweep.mse.size)
        assertEquals(8, sweep.mse[0]!!.size)
        assertTrue(sweep.ber[0] == null && sweep.ber[1] == null && sweep.ber[2] == null)
        assertTrue(sweep.ber[3] != null && sweep.ber[4] != null)
    }

    @Test
    fun wavRoundTrip() {
        val source = FloatArray(800) { (0.5 * sin(2 * PI * 440 * it / 8000.0)).toFloat() }
        val bytes = WavIo.encode(source)
        val decoded = WavIo.decode(bytes)!!
        assertEquals(8000, decoded.sampleRate)
        assertEquals(800, decoded.samples.size)
        for (i in source.indices) {
            assertEquals(source[i].toDouble(), decoded.samples[i], 1e-4)
        }
    }
}
