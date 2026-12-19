package com.anwar.voicepulse.dsp

data class Metrics(
    val mse: Double,
    val snrOut: Double,
    val sqnr: Double,
    val ber: Double,
    val rateKbps: Double
)

data class Trace(
    val x: FloatArray,
    val y: FloatArray
)

class TechniqueRun(
    val tx: Trace,
    val rx: Trace,
    val rec: FloatArray,
    val metrics: Metrics
)

class Sweep(
    val snr: DoubleArray,
    val mse: List<DoubleArray?>,
    val snrOut: List<DoubleArray?>,
    val ber: List<DoubleArray?>
)

class Prepared(val code: Int, val samples: DoubleArray) {
    companion object {
        const val OK = 0
        const val EMPTY = 1
        const val SHORT = 2
        const val SILENT = 3
    }
}
