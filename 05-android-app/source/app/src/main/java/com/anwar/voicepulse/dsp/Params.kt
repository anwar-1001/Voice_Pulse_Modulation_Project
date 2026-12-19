package com.anwar.voicepulse.dsp

data class Params(
    val l: Int = 64,
    val bits: Int = 8,
    val r: Int = 8,
    val pw: Int = 4,
    val p0: Int = 2,
    val p1: Int = 58,
    val snr: Double = 9.0,
    val delta: Double = 0.05,
    val w0: Double = 0.1,
    val w1: Double = 0.9,
    val noise: Boolean = true
) {
    val valid: Boolean
        get() = validationError() == null

    fun validationError(): String? = when {
        l % 2 != 0 -> "L must be an even number."
        bits < 1 || l % bits != 0 -> "L must be divisible by NB. Try L = 64."
        r < 1 || l % r != 0 -> "L must be divisible by R. Try L = 64."
        w1 <= w0 -> "W1 must be larger than W0."
        p1 <= p0 -> "P1 must be larger than P0."
        p1 + pw > l - 1 -> "P1 + PW must be smaller than L."
        else -> null
    }
}
