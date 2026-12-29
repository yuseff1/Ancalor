package com.ancalor.app

object NativeBridge {
    private var loaded: Boolean = false
    var loadError: String? = null
        private set

    fun ensureLoaded(): Boolean {
        if (loaded) return true
        return try {
            System.loadLibrary("ancalor_jni")
            loaded = true
            true
        } catch (t: Throwable) {
            loadError = t.message ?: "Native library unavailable"
            false
        }
    }

    external fun nativeCreate(
        whisperModelPath: String,
        llamaModelPath: String,
        piperModelPath: String,
        espeakDataPath: String,
    ): Long

    external fun nativeDestroy(handle: Long)
    external fun nativeBargeIn(handle: Long)
    external fun nativeProcessTurn(handle: Long, pcm16: ShortArray): Boolean
    external fun nativeGetLastPcm(handle: Long): ShortArray?
    external fun nativeGetLastReply(handle: Long): String
    external fun nativeGetLastTotalMs(handle: Long): Double
    external fun nativeGetLastSttMs(handle: Long): Double
}
