package com.anwar.voicepulse.dsp

import java.util.Random
import kotlin.math.floor
import kotlin.math.log10
import kotlin.math.pow

import kotlin.math.sqrt

object Engine {

    const val FS = 8000
    val SWEEP_SNR = doubleArrayOf(0.0, 3.0, 6.0, 9.0, 12.0, 15.0, 20.0, 30.0)
    private const val WINDOW_MS = 900.8

    fun prepare(input: DoubleArray, fs: Int): Prepared {
        if (input.isEmpty()) return Prepared(Prepared.EMPTY, DoubleArray(0))
        if (input.size < 1000) return Prepared(Prepared.SHORT, DoubleArray(0))
        if (fs <= 0) return Prepared(Prepared.EMPTY, DoubleArray(0))
        var cut = 3400.0 / (fs / 2.0)
        if (cut >= 1.0) cut = 0.99
        val h = Signals.lowpass(cut, 254)
        val filtered = Signals.filtfilt(h, input)
        val resampled = Signals.resample(filtered, FS, fs)
        if (resampled.isEmpty()) return Prepared(Prepared.EMPTY, DoubleArray(0))
        var peak = 0.0
        for (v in resampled) {
            val a = kotlin.math.abs(v)
            if (a > peak) peak = a
        }
        if (peak <= 0.0) return Prepared(Prepared.SILENT, DoubleArray(0))
        val out = DoubleArray(resampled.size) { resampled[it] / peak }
        return Prepared(Prepared.OK, out)
    }

    fun run(index: Int, m: DoubleArray, p: Params, noise: NoiseSource): TechniqueRun {
        val l = p.l
        val unit = if (index == 5 && p.r > 0) l / p.r else l
        val dt = 1000.0 / (unit * FS.toDouble())
        return when (index) {
            1 -> runPam(m, p, dt, noise)
            2 -> runPwm(m, p, dt, noise)
            3 -> runPpm(m, p, dt, noise)
            4 -> runPcm(m, p, dt, noise)
            else -> runDm(m, p, dt, noise)
        }
    }

    private fun runPam(m: DoubleArray, p: Params, dt: Double, noise: NoiseSource): TechniqueRun {
        val l = p.l
        val w = DoubleArray(m.size * l)
        for (i in m.indices) {
            val a = (m[i] + 1.0) / 2.0
            val base = i * l
            for (k in 0 until l / 2) w[base + k] = a
        }
        val clean = pamRx(w, l)
        val tx = window(w, dt)
        addNoise(w, sigma(w, p), noise)
        val rx = window(w, dt)
        val rec = pamRx(w, l)
        return TechniqueRun(tx, rx, toFloat(rec), metrics(m, rec, clean, -1.0, -1.0))
    }

    private fun runPwm(m: DoubleArray, p: Params, dt: Double, noise: NoiseSource): TechniqueRun {
        val l = p.l
        val w = DoubleArray(m.size * l)
        for (i in m.indices) {
            val a = (m[i] + 1.0) / 2.0
            var width = Math.rint((p.w0 + (p.w1 - p.w0) * a) * l).toInt()
            if (width < 0) width = 0
            if (width > l) width = l
            val base = i * l
            for (k in 0 until width) w[base + k] = 1.0
        }
        val clean = pwmRx(w, l, p.w0, p.w1)
        val tx = window(w, dt)
        addNoise(w, sigma(w, p), noise)
        val rx = window(w, dt)
        val rec = pwmRx(w, l, p.w0, p.w1)
        return TechniqueRun(tx, rx, toFloat(rec), metrics(m, rec, clean, -1.0, -1.0))
    }

    private fun runPpm(m: DoubleArray, p: Params, dt: Double, noise: NoiseSource): TechniqueRun {
        val l = p.l
        val w = DoubleArray(m.size * l)
        for (i in m.indices) {
            val a = (m[i] + 1.0) / 2.0
            val pos = Math.rint(p.p0 + (p.p1 - p.p0) * a).toInt()
            val base = i * l
            for (k in 0 until p.pw) {
                val idx = pos + k
                if (idx in 0 until l) w[base + idx] = 1.0
            }
        }
        val clean = ppmRx(w, l, p.pw, p.p0, p.p1)
        val tx = window(w, dt)
        addNoise(w, sigma(w, p), noise)
        val rx = window(w, dt)
        val rec = ppmRx(w, l, p.pw, p.p0, p.p1)
        return TechniqueRun(tx, rx, toFloat(rec), metrics(m, rec, clean, -1.0, -1.0))
    }

    private fun runPcm(m: DoubleArray, p: Params, dt: Double, noise: NoiseSource): TechniqueRun {
        val l = p.l
        val bits = p.bits
        val levels = 1 shl bits
        val perBit = l / bits
        val w = DoubleArray(m.size * l)
        val sent = DoubleArray(m.size * bits)
        for (i in m.indices) {
            val a = (m[i] + 1.0) / 2.0
            var q = floor(a * levels).toLong()
            if (q < 0) q = 0
            if (q > levels - 1) q = levels - 1L
            val base = i * l
            for (b in 0 until bits) {
                val bit = ((q shr (bits - 1 - b)) and 1L).toDouble()
                sent[i * bits + b] = bit
                val off = base + b * perBit
                for (k in 0 until perBit) w[off + k] = bit
            }
        }
        val clean = pcmDecode(bits, sent)
        val tx = window(w, dt)
        addNoise(w, sigma(w, p), noise)
        val rx = window(w, dt)
        val received = pcmDetect(w, l / bits)
        val rec = pcmDecode(bits, received)
        val ber = berOf(received, sent)
        return TechniqueRun(tx, rx, toFloat(rec), metrics(m, rec, clean, ber, bits * FS / 1000.0))
    }

    private fun runDm(m: DoubleArray, p: Params, dt: Double, noise: NoiseSource): TechniqueRun {
        val l = p.l
        val perBit = l / p.r
        val mi = Signals.resample(m, p.r, 1)
        val sent = DoubleArray(mi.size)
        var acc = 0.0
        for (i in mi.indices) {
            if (mi[i] >= acc) {
                sent[i] = 1.0
                acc += p.delta
            } else {
                acc -= p.delta
            }
        }
        val w = DoubleArray(mi.size * perBit)
        for (i in mi.indices) {
            val base = i * perBit
            for (k in 0 until perBit) w[base + k] = sent[i]
        }
        val clean = slice(dmRx(sent, p.delta, p.r), m.size)
        val tx = window(w, dt)
        addNoise(w, sigma(w, p), noise)
        val rx = window(w, dt)
        val received = pcmDetect(w, perBit)
        val rec = slice(dmRx(received, p.delta, p.r), m.size)
        val ber = berOf(received, sent)
        return TechniqueRun(tx, rx, toFloat(rec), metrics(m, rec, clean, ber, p.r * FS / 1000.0))
    }

    fun sweep(m: DoubleArray, p: Params): Sweep {
        val mse = ArrayList<DoubleArray?>(5)
        val snr = ArrayList<DoubleArray?>(5)
        val ber = ArrayList<DoubleArray?>(5)
        for (k in 0 until 5) {
            mse.add(DoubleArray(SWEEP_SNR.size))
            snr.add(DoubleArray(SWEEP_SNR.size))
            ber.add(if (k >= 3) DoubleArray(SWEEP_SNR.size) else null)
        }
        for ((step, level) in SWEEP_SNR.withIndex()) {
            val run = p.copy(snr = level, noise = true)
            for (k in 0 until 5) {
                val result = run(k + 1, m, run, NoiseSource(Random()))
                mse[k]!![step] = result.metrics.mse
                snr[k]!![step] = result.metrics.snrOut
                ber[k]?.set(step, result.metrics.ber)
            }
        }
        return Sweep(SWEEP_SNR.copyOf(), mse, snr, ber)
    }

    fun sigma(x: DoubleArray, p: Params): Double {
        if (!p.noise) return 0.0
        var power = 0.0
        for (v in x) power += v * v
        if (x.isNotEmpty()) power /= x.size
        return sqrt(power) * 10.0.pow(-p.snr / 20.0)
    }

    fun addNoise(x: DoubleArray, sigma: Double, noise: NoiseSource) {
        if (sigma <= 0.0) return
        for (i in x.indices) x[i] += sigma * noise.next()
    }

    private fun pamRx(r: DoubleArray, l: Int): DoubleArray {
        val count = r.size / l
        val out = DoubleArray(count)
        val k0 = 4
        val k1 = l / 2 - 5
        val span = k1 - k0 + 1
        if (span < 1) return out
        for (i in 0 until count) {
            val base = i * l
            var sum = 0.0
            for (k in k0..k1) sum += r[base + k]
            out[i] = 2.0 * (sum / span) - 1.0
        }
        return out
    }

    private fun pwmRx(r: DoubleArray, l: Int, w0: Double, w1: Double): DoubleArray {
        val count = r.size / l
        val out = DoubleArray(count)
        val span = w1 - w0
        if (span == 0.0) return out
        for (i in 0 until count) {
            val base = i * l
            var on = 0
            for (k in 0 until l) if (r[base + k] > 0.5) on++
            out[i] = clamp(2.0 * (on.toDouble() / l - w0) / span - 1.0)
        }
        return out
    }

    private fun ppmRx(r: DoubleArray, l: Int, pw: Int, p0: Int, p1: Int): DoubleArray {
        val count = r.size / l
        val out = DoubleArray(count)
        val span = (p1 - p0).toDouble()
        if (span == 0.0 || pw < 1 || pw > l) return out
        for (i in 0 until count) {
            val base = i * l
            var current = 0.0
            for (k in 0 until pw) current += r[base + k]
            var best = current
            var bestPos = 0
            var p = 1
            while (p + pw <= l) {
                current += r[base + p + pw - 1] - r[base + p - 1]
                if (current > best) {
                    best = current
                    bestPos = p
                }
                p++
            }
            out[i] = clamp(2.0 * (bestPos - p0) / span - 1.0)
        }
        return out
    }

    private fun pcmDetect(r: DoubleArray, perBit: Int): DoubleArray {
        if (perBit < 1) return DoubleArray(0)
        val count = r.size / perBit
        val out = DoubleArray(count)
        for (i in 0 until count) {
            val base = i * perBit
            var sum = 0.0
            for (k in 0 until perBit) sum += r[base + k]
            out[i] = if (sum / perBit > 0.5) 1.0 else 0.0
        }
        return out
    }

    private fun pcmDecode(bits: Int, symbols: DoubleArray): DoubleArray {
        val count = symbols.size / bits
        val levels = (1 shl bits).toDouble()
        val out = DoubleArray(count)
        for (i in 0 until count) {
            var q = 0L
            for (b in 0 until bits) {
                q = (q shl 1) or if (symbols[i * bits + b] > 0.5) 1L else 0L
            }
            out[i] = (q + 0.5) / levels * 2.0 - 1.0
        }
        return out
    }

    private fun dmRx(bits: DoubleArray, delta: Double, r: Int): DoubleArray {
        val n = bits.size
        if (n == 0 || r < 1) return DoubleArray(0)
        var cut = 3400.0 / (FS * r / 2.0)
        if (cut >= 1.0) cut = 0.99
        val h = Signals.lowpass(cut, 100)
        val taps = h.size
        val ring = DoubleArray(taps)
        val total = n + 50
        val out = ArrayList<Double>(n / r + 1)
        var acc = 0.0
        var next = 50
        for (i in 0 until total) {
            if (i < n) {
                acc += (if (bits[i] > 0.5) 1.0 else -1.0) * delta
                ring[i % taps] = acc
            }
            var j = i - taps + 1
            if (j < 0) j = 0
            val top = if (i < n) i else n - 1
            var sum = 0.0
            while (j <= top) {
                sum += h[i - j] * ring[j % taps]
                j++
            }
            if (i == next) {
                out.add(sum)
                next += r
            }
        }
        return out.toDoubleArray()
    }

    fun mseOf(a: DoubleArray, b: DoubleArray): Double {
        val n = minOf(a.size, b.size)
        if (n == 0) return 0.0
        var sum = 0.0
        for (i in 0 until n) {
            val d = a[i] - b[i]
            sum += d * d
        }
        return sum / n
    }

    fun sqnrOf(a: DoubleArray, b: DoubleArray): Double {
        val n = minOf(a.size, b.size)
        if (n == 0) return 0.0
        var signal = 0.0
        var noise = 0.0
        for (i in 0 until n) {
            signal += a[i] * a[i]
            val d = a[i] - b[i]
            noise += d * d
        }
        if (noise == 0.0) return 300.0
        if (signal == 0.0) return -300.0
        return 10.0 * log10(signal / noise)
    }

    fun berOf(a: DoubleArray, b: DoubleArray): Double {
        val n = minOf(a.size, b.size)
        if (n == 0) return 0.0
        var bad = 0
        for (i in 0 until n) if ((a[i] > 0.5) != (b[i] > 0.5)) bad++
        return bad.toDouble() / n
    }

    private fun metrics(original: DoubleArray, noisy: DoubleArray, clean: DoubleArray, ber: Double, rate: Double): Metrics {
        return Metrics(
            mse = mseOf(original, noisy),
            snrOut = sqnrOf(original, noisy),
            sqnr = sqnrOf(original, clean),
            ber = ber,
            rateKbps = rate
        )
    }

    private fun window(samples: DoubleArray, dt: Double): Trace {
        val count = minOf(samples.size, (WINDOW_MS / dt).toInt() + 1)
        val x = FloatArray(count)
        val y = FloatArray(count)
        for (i in 0 until count) {
            x[i] = (i * dt).toFloat()
            y[i] = samples[i].toFloat()
        }
        return Trace(x, y)
    }

    private fun toFloat(values: DoubleArray): FloatArray = FloatArray(values.size) { values[it].toFloat() }

    private fun slice(values: DoubleArray, n: Int): DoubleArray =
        if (values.size <= n) values else values.copyOfRange(0, n)

    private fun clamp(v: Double): Double = if (v < -1.0) -1.0 else if (v > 1.0) 1.0 else v
}

class NoiseSource(private val random: Random) {
    private var cached = 0.0
    private var hasCached = false

    fun next(): Double {
        if (hasCached) {
            hasCached = false
            return cached
        }
        var u: Double
        var v: Double
        var s: Double
        do {
            u = random.nextDouble() * 2.0 - 1.0
            v = random.nextDouble() * 2.0 - 1.0
            s = u * u + v * v
        } while (s >= 1.0 || s == 0.0)
        val f = sqrt(-2.0 * kotlin.math.ln(s) / s)
        cached = v * f
        hasCached = true
        return u * f
    }
}
