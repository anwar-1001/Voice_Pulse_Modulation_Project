package com.anwar.voicepulse.dsp

import java.io.ByteArrayOutputStream
import java.nio.ByteBuffer
import java.nio.ByteOrder
import kotlin.math.abs


class AudioFile(val samples: DoubleArray, val sampleRate: Int)

object WavIo {

    fun decode(bytes: ByteArray): AudioFile? {
        if (bytes.size < 44) return null
        val buffer = ByteBuffer.wrap(bytes).order(ByteOrder.LITTLE_ENDIAN)
        if (tag(buffer, 0) != "RIFF" || tag(buffer, 8) != "WAVE") return null

        var format = 0
        var channels = 0
        var rate = 0
        var bits = 0
        var dataOffset = -1
        var dataLength = 0

        var pos = 12
        while (pos + 8 <= bytes.size) {
            val id = tag(buffer, pos)
            val size = buffer.getInt(pos + 4)
            val body = pos + 8
            if (size < 0) break
            when (id) {
                "fmt " -> {
                    format = buffer.getShort(body).toInt() and 0xFFFF
                    channels = buffer.getShort(body + 2).toInt() and 0xFFFF
                    rate = buffer.getInt(body + 4)
                    bits = buffer.getShort(body + 14).toInt() and 0xFFFF
                    if (format == 0xFFFE && size >= 40) format = buffer.getShort(body + 24).toInt() and 0xFFFF
                }
                "data" -> {
                    dataOffset = body
                    dataLength = minOf(size, bytes.size - body)
                }
            }
            pos = body + size + (size and 1)
        }
        if (dataOffset < 0 || channels < 1 || rate < 1) return null

        val frameSize = channels * (bits / 8)
        if (frameSize < 1) return null
        val frames = dataLength / frameSize
        if (frames < 1) return null
        val out = DoubleArray(frames)
        val buf = buffer
        for (i in 0 until frames) {
            var sum = 0.0
            for (c in 0 until channels) {
                val at = dataOffset + i * frameSize + c * (bits / 8)
                sum += sample(buf, at, bits, format)
            }
            out[i] = sum / channels
        }
        return AudioFile(out, rate)
    }

    private fun sample(buffer: ByteBuffer, at: Int, bits: Int, format: Int): Double = when {
        format == 3 && bits == 32 -> buffer.getFloat(at).toDouble()
        format == 3 && bits == 64 -> buffer.getDouble(at).toDouble()
        bits == 8 -> ((buffer.get(at).toInt() and 0xFF) - 128) / 128.0
        bits == 16 -> buffer.getShort(at) / 32768.0
        bits == 24 -> {
            val b0 = buffer.get(at).toInt() and 0xFF
            val b1 = buffer.get(at + 1).toInt() and 0xFF
            val b2 = buffer.get(at + 2).toByte().toInt()
            ((b2 shl 16) or (b1 shl 8) or b0) / 8388608.0
        }
        bits == 32 -> buffer.getInt(at) / 2147483648.0
        else -> 0.0
    }

    private fun tag(buffer: ByteBuffer, at: Int): String {
        if (at + 4 > buffer.capacity()) return ""
        val b = ByteArray(4)
        for (i in 0 until 4) b[i] = buffer.get(at + i)
        return String(b, Charsets.US_ASCII)
    }

    fun encode(samples: FloatArray, sampleRate: Int = Engine.FS): ByteArray {
        var peak = 0.0
        for (v in samples) {
            val a = abs(v.toDouble())
            if (a > peak) peak = a
        }
        if (peak < 1.0) peak = 1.0
        val data = ByteBuffer.allocate(samples.size * 2).order(ByteOrder.LITTLE_ENDIAN)
        for (v in samples) {
            val scaled = (v / peak) * 32767.0
            val clamped = if (scaled > 32767.0) 32767.0 else if (scaled < -32768.0) -32768.0 else scaled
            data.putShort(Math.rint(clamped).toInt().toShort())
        }
        val out = ByteArrayOutputStream(44 + data.capacity())
        val header = ByteBuffer.allocate(44).order(ByteOrder.LITTLE_ENDIAN)
        header.put("RIFF".toByteArray(Charsets.US_ASCII))
        header.putInt(data.capacity() + 36)
        header.put("WAVE".toByteArray(Charsets.US_ASCII))
        header.put("fmt ".toByteArray(Charsets.US_ASCII))
        header.putInt(16)
        header.putShort(1)
        header.putShort(1)
        header.putInt(sampleRate)
        header.putInt(sampleRate * 2)
        header.putShort(2)
        header.putShort(16)
        header.put("data".toByteArray(Charsets.US_ASCII))
        header.putInt(data.capacity())
        out.write(header.array())
        out.write(data.array())
        return out.toByteArray()
    }
}
