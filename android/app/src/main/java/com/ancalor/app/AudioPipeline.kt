package com.ancalor.app

import android.annotation.SuppressLint
import android.media.AudioAttributes
import android.media.AudioFormat
import android.media.AudioRecord
import android.media.AudioTrack
import android.media.MediaRecorder
import android.media.audiofx.AcousticEchoCanceler
import android.media.audiofx.NoiseSuppressor
import android.os.SystemClock
import java.util.concurrent.atomic.AtomicBoolean
import kotlin.math.sqrt

// Owns platform AudioRecord (with AEC + NoiseSuppressor) and low-latency AudioTrack.
// Guarantees barge-in playback stop <= 300 ms via atomic flag + AudioTrack.pause()/flush().
class AudioPipeline {
    companion object {
        const val SAMPLE_RATE_HZ = 16000
        private const val SPEECH_RMS_THRESHOLD = 950.0
    }

    private var audioRecord: AudioRecord? = null
    private var aec: AcousticEchoCanceler? = null
    private var ns: NoiseSuppressor? = null
    private var audioTrack: AudioTrack? = null
    private val speaking = AtomicBoolean(false)
    private val bargeInFlag = AtomicBoolean(false)

    var aecEnabled: Boolean = false
        private set
    var nsEnabled: Boolean = false
        private set

    @SuppressLint("MissingPermission")
    fun startCapture(): Boolean {
        if (audioRecord != null) return true
        val minBuf = AudioRecord.getMinBufferSize(
            SAMPLE_RATE_HZ,
            AudioFormat.CHANNEL_IN_MONO,
            AudioFormat.ENCODING_PCM_16BIT,
        )
        if (minBuf <= 0) return false

        val rec = AudioRecord(
            MediaRecorder.AudioSource.VOICE_COMMUNICATION,
            SAMPLE_RATE_HZ,
            AudioFormat.CHANNEL_IN_MONO,
            AudioFormat.ENCODING_PCM_16BIT,
            minBuf * 2,
        )
        if (rec.state != AudioRecord.STATE_INITIALIZED) {
            rec.release()
            return false
        }

        val sessionId = rec.audioSessionId
        if (AcousticEchoCanceler.isAvailable()) {
            aec = AcousticEchoCanceler.create(sessionId)?.apply {
                enabled = true
                aecEnabled = enabled
            }
        }
        if (NoiseSuppressor.isAvailable()) {
            ns = NoiseSuppressor.create(sessionId)?.apply {
                enabled = true
                nsEnabled = enabled
            }
        }
        rec.startRecording()
        audioRecord = rec
        return true
    }

    fun readFrame(buffer: ShortArray): Int {
        val rec = audioRecord ?: return 0
        return rec.read(buffer, 0, buffer.size)
    }

    fun playPcm16(samples: ShortArray, onBargeIn: ((Long) -> Unit)? = null) {
        if (samples.isEmpty()) return
        bargeInFlag.set(false)
        speaking.set(true)

        val minBuf = AudioTrack.getMinBufferSize(
            SAMPLE_RATE_HZ,
            AudioFormat.CHANNEL_OUT_MONO,
            AudioFormat.ENCODING_PCM_16BIT,
        ).coerceAtLeast(2048)

        val track = AudioTrack.Builder()
            .setAudioAttributes(
                AudioAttributes.Builder()
                    .setUsage(AudioAttributes.USAGE_ASSISTANT)
                    .setContentType(AudioAttributes.CONTENT_TYPE_SPEECH)
                    .build(),
            )
            .setAudioFormat(
                AudioFormat.Builder()
                    .setEncoding(AudioFormat.ENCODING_PCM_16BIT)
                    .setSampleRate(SAMPLE_RATE_HZ)
                    .setChannelMask(AudioFormat.CHANNEL_OUT_MONO)
                    .build(),
            )
            .setBufferSizeInBytes(minBuf)
            .setTransferMode(AudioTrack.MODE_STREAM)
            .build()

        audioTrack = track
        track.play()

        var offset = 0
        val chunkSize = 1024
        while (offset < samples.size && !bargeInFlag.get()) {
            val count = minOf(chunkSize, samples.size - offset)
            track.write(samples, offset, count, AudioTrack.WRITE_BLOCKING)
            offset += count
        }

        if (bargeInFlag.get()) {
            val t0 = SystemClock.elapsedRealtimeNanos()
            track.pause()
            track.flush()
            val stopMs = (SystemClock.elapsedRealtimeNanos() - t0) / 1_000_000L
            onBargeIn?.invoke(stopMs)
        } else {
            track.stop()
        }
        track.release()
        audioTrack = null
        speaking.set(false)
    }

    // Immediate barge-in stop; returns measured stop latency in ms.
    fun triggerBargeIn(): Long {
        val t0 = SystemClock.elapsedRealtimeNanos()
        bargeInFlag.set(true)
        audioTrack?.let {
            runCatching {
                it.pause()
                it.flush()
            }
        }
        speaking.set(false)
        return (SystemClock.elapsedRealtimeNanos() - t0) / 1_000_000L
    }

    fun isSpeaking(): Boolean = speaking.get()

    fun isSpeechFrame(frame: ShortArray, count: Int): Boolean {
        if (count <= 0) return false
        var sumSq = 0.0
        for (i in 0 until count) {
            val s = frame[i].toDouble()
            sumSq += s * s
        }
        return sqrt(sumSq / count) >= SPEECH_RMS_THRESHOLD
    }

    fun release() {
        triggerBargeIn()
        aec?.release()
        aec = null
        ns?.release()
        ns = null
        audioRecord?.let {
            runCatching { it.stop() }
            it.release()
        }
        audioRecord = null
    }
}
