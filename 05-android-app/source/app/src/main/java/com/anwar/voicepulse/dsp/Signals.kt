package com.anwar.voicepulse.dsp

import kotlin.math.PI
import kotlin.math.abs
import kotlin.math.cos
import kotlin.math.sin
import kotlin.math.sqrt

object Signals {

    private const val TWO_PI = 2.0 * PI

    fun sinc(x: Double): Double {
        if (abs(x) < 1e-12) return 1.0
        val p = PI * x
        return sin(p) / p
    }

    fun besselI0(x: Double): Double {
        var sum = 1.0
        var term = 1.0
        for (k in 1 until 30) {
            val r = x / (2.0 * k)
            term *= r * r
            sum += term
            if (term < 1e-12 * sum) break
        }
        return sum
    }

    fun lowpass(cut: Double, order: Int): DoubleArray {
        val n = order + 1
        val h = DoubleArray(n)
        val mid = order / 2.0
        for (i in 0 until n) {
            val w = 0.54 - 0.46 * cos(TWO_PI * i / order)
            h[i] = sinc(cut * (i - mid)) * w
        }
        val sum = h.sum()
        if (sum != 0.0) for (i in 0 until n) h[i] /= sum
        return h
    }

    fun filter(h: DoubleArray, x: DoubleArray): DoubleArray {
        val len = h.size
        val y = DoubleArray(x.size)
        for (n in x.indices) {
            var k = n - len + 1
            if (k < 0) k = 0
            var acc = 0.0
            while (k <= n) {
                acc += h[n - k] * x[k]
                k++
            }
            y[n] = acc
        }
        return y
    }

    fun mirror(i0: Int, n: Int): Int {
        if (n == 0 || n == 1) return 0
        var i = i0
        while (i < 0 || i >= n) {
            if (i < 0) i = -i
            if (i >= n) i = 2 * n - 2 - i
        }
        return i
    }

    fun filtfilt(h: DoubleArray, x: DoubleArray): DoubleArray {
        val n = x.size
        if (n == 0) return DoubleArray(0)
        val pad = 3 * (h.size - 1)
        val xp = DoubleArray(n + 2 * pad)
        for (i in 0 until pad) xp[i] = 2.0 * x[0] - x[mirror(pad - i, n)]
        for (i in 0 until n) xp[pad + i] = x[i]
        for (i in 0 until pad) xp[pad + n + i] = 2.0 * x[n - 1] - x[mirror(n - 2 - i, n)]
        var y = filter(h, xp)
        y.reverse()
        y = filter(h, y)
        y.reverse()
        return y.copyOfRange(pad, pad + n)
    }

    fun resample(x: DoubleArray, p: Int, q: Int): DoubleArray {
        if (x.isEmpty() || p <= 0 || q <= 0) return DoubleArray(0)
        val g = gcd(p, q)
        val up = p / g
        val down = q / g
        if (up == 1 && down == 1) return x.copyOf()

        val maxf = maxOf(up, down)
        val half = 10 * maxf
        val taps = 2 * half + 1
        val fc = 1.0 / maxf
        val i0b = besselI0(5.0)
        val h = DoubleArray(taps)
        for (i in 0 until taps) {
            val t = i - half
            val r = 2.0 * t / (taps - 1)
            val arg = 1.0 - r * r
            val w = besselI0(5.0 * sqrt(if (arg < 0.0) 0.0 else arg)) / i0b
            h[i] = sinc(fc * t) * w
        }
        val sum = h.sum()
        if (sum != 0.0) for (i in 0 until taps) h[i] = h[i] * up / sum

        val n = x.size
        val pad = half / up + 2
        val xp = DoubleArray(n + 2 * pad)
        for (i in 0 until pad) xp[i] = x[mirror(pad - i, n)]
        for (i in 0 until n) xp[pad + i] = x[i]
        for (i in 0 until pad) xp[pad + n + i] = x[mirror(n - 2 - i, n)]

        val outLen = (n.toLong() * up + down - 1) / down
        val y = DoubleArray(outLen.toInt())
        val shift = pad.toLong() * up + half
        val last = xp.size - 1
        for (k in y.indices) {
            val t = k.toLong() * down + shift
            var j1 = t / up
            var j0 = (t - (taps - 1) + up - 1) / up
            if (j0 < 0) j0 = 0
            if (j1 > last) j1 = last.toLong()
            var acc = 0.0
            var j = j0
            while (j <= j1) {
                acc += xp[j.toInt()] * h[(t - j * up).toInt()]
                j++
            }
            y[k] = acc
        }
        return y
    }

    fun gcd(a0: Int, b0: Int): Int {
        var a = a0
        var b = b0
        while (b != 0) {
            val t = a % b
            a = b
            b = t
        }
        return abs(a)
    }
}
