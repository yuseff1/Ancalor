package com.ancalor.app

import android.Manifest
import android.content.Intent
import android.content.pm.PackageManager
import android.net.Uri
import android.os.Bundle
import android.provider.Settings
import android.util.Log
import android.view.WindowManager
import androidx.activity.ComponentActivity
import androidx.activity.SystemBarStyle
import androidx.activity.compose.setContent
import androidx.activity.enableEdgeToEdge
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import androidx.core.content.ContextCompat
import com.ancalor.app.ui.AncalorError
import com.ancalor.app.ui.AncalorScreen
import com.ancalor.app.ui.AncalorUiState
import com.ancalor.app.ui.AppLanguage
import com.ancalor.app.ui.DebugMetrics
import com.ancalor.app.ui.EyeState
import com.ancalor.app.ui.PermissionScreen
import com.ancalor.app.ui.theme.AncalorTheme
import java.io.File
import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.util.concurrent.Executors

class MainActivity : ComponentActivity() {
    companion object {
        private const val TAG = "AncalorBench"
    }

    private var uiState by mutableStateOf(AncalorUiState())
    private var hasMicPermission by mutableStateOf(false)
    private var nativeHandle: Long = 0L
    private val audioPipeline = AudioPipeline()
    private val worker = Executors.newSingleThreadExecutor()
    @Volatile
    private var liveLoopRunning = false
    private var liveLoopThread: Thread? = null

    private val micPermissionLauncher = registerForActivityResult(
        ActivityResultContracts.RequestPermission(),
    ) { granted ->
        hasMicPermission = granted
        if (granted) {
            startVoiceService()
            uiState = uiState.copy(error = null, eyeState = EyeState.IDLE, micEnabled = true)
            startLiveVoiceLoop()
        } else {
            uiState = uiState.copy(
                micEnabled = false,
                eyeState = EyeState.MUTED,
                error = AncalorError("Mic blocked.", "Open settings."),
            )
        }
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
        enableEdgeToEdge(
            statusBarStyle = SystemBarStyle.dark(android.graphics.Color.TRANSPARENT),
            navigationBarStyle = SystemBarStyle.dark(android.graphics.Color.TRANSPARENT),
        )
        hasMicPermission = ContextCompat.checkSelfPermission(
            this,
            Manifest.permission.RECORD_AUDIO,
        ) == PackageManager.PERMISSION_GRANTED

        if (hasMicPermission) {
            startVoiceService()
            if (intent?.getBooleanExtra("run_bench_phase5", false) != true &&
                intent?.getStringExtra("demo_state") == null
            ) {
                startLiveVoiceLoop()
            }
        }
        applyDebugIntent(intent)

        setContent {
            AncalorTheme {
                if (!hasMicPermission && !BuildConfig.DEBUG) {
                    PermissionScreen(
                        sentence = "Ancalor needs the mic to hear you. It never leaves this phone.",
                        buttonLabel = "Allow microphone",
                        onContinue = { micPermissionLauncher.launch(Manifest.permission.RECORD_AUDIO) },
                    )
                } else {
                    AncalorScreen(
                        uiState = uiState,
                        onToggleMic = {
                            if (!hasMicPermission) {
                                micPermissionLauncher.launch(Manifest.permission.RECORD_AUDIO)
                                return@AncalorScreen
                            }
                            if (audioPipeline.isSpeaking()) {
                                val stopMs = audioPipeline.triggerBargeIn()
                                if (nativeHandle != 0L) {
                                    NativeBridge.nativeBargeIn(nativeHandle)
                                }
                                Log.i(TAG, "barge_in_stop_ms=$stopMs")
                                uiState = uiState.copy(eyeState = EyeState.LISTENING, micEnabled = true)
                            } else {
                                val nextMic = !uiState.micEnabled
                                uiState = uiState.copy(
                                    micEnabled = nextMic,
                                    eyeState = if (nextMic) EyeState.IDLE else EyeState.MUTED,
                                )
                            }
                        },
                        onOpenSettings = { uiState = uiState.copy(settingsOpen = true) },
                        onDismissSettings = { uiState = uiState.copy(settingsOpen = false) },
                        onCycleVoice = {
                            val next = if (uiState.voiceName == "Lessac") "Davefx" else "Lessac"
                            uiState = uiState.copy(voiceName = next)
                        },
                        onToggleLanguage = {
                            val next = if (uiState.language == AppLanguage.EN) AppLanguage.ES else AppLanguage.EN
                            uiState = uiState.copy(language = next)
                        },
                        onToggleSubtitles = { enabled ->
                            uiState = uiState.copy(
                                subtitlesEnabled = enabled,
                                subtitleText = if (enabled) uiState.subtitleText else null,
                            )
                        },
                        onToggleBody = {
                            uiState = uiState.copy(bodyConnected = !uiState.bodyConnected)
                        },
                        onErrorAction = {
                            val intent = Intent(
                                Settings.ACTION_APPLICATION_DETAILS_SETTINGS,
                                Uri.fromParts("package", packageName, null),
                            )
                            startActivity(intent)
                        },
                        onToggleDebugOverlay = {
                            uiState = uiState.copy(debugOverlayVisible = !uiState.debugOverlayVisible)
                        },
                        onDebugNextState = {
                            val states = EyeState.entries
                            val next = states[(states.indexOf(uiState.eyeState) + 1) % states.size]
                            uiState = uiState.copy(
                                eyeState = next,
                                micEnabled = next != EyeState.MUTED,
                            )
                        },
                    )
                }
            }
        }
    }

    override fun onNewIntent(intent: Intent) {
        super.onNewIntent(intent)
        applyDebugIntent(intent)
    }

    override fun onDestroy() {
        super.onDestroy()
        liveLoopRunning = false
        liveLoopThread?.interrupt()
        audioPipeline.release()
        if (nativeHandle != 0L) {
            NativeBridge.nativeDestroy(nativeHandle)
            nativeHandle = 0L
        }
        worker.shutdownNow()
    }

    private fun startVoiceService() {
        ContextCompat.startForegroundService(
            this,
            Intent(this, AncalorForegroundService::class.java),
        )
    }

    private fun applyDebugIntent(intent: Intent?) {
        if (!BuildConfig.DEBUG || intent == null) return
        when (intent.getStringExtra("demo_state")?.lowercase()) {
            "idle" -> uiState = AncalorUiState(eyeState = EyeState.IDLE, micEnabled = true)
            "listening" -> uiState = AncalorUiState(eyeState = EyeState.LISTENING, micEnabled = true)
            "thinking" -> uiState = AncalorUiState(eyeState = EyeState.THINKING, micEnabled = true)
            "speaking" -> uiState = AncalorUiState(eyeState = EyeState.SPEAKING, micEnabled = true)
            "seeing" -> uiState = AncalorUiState(eyeState = EyeState.SEEING, micEnabled = true)
            "muted" -> uiState = AncalorUiState(eyeState = EyeState.MUTED, micEnabled = false)
            "settings" -> uiState = AncalorUiState(eyeState = EyeState.IDLE, settingsOpen = true)
            "subtitles" -> uiState = AncalorUiState(
                eyeState = EyeState.SPEAKING,
                subtitlesEnabled = true,
                subtitleText = "I see a black and white coffee mug on your desk.",
            )
            "error" -> uiState = AncalorUiState(
                eyeState = EyeState.MUTED,
                micEnabled = false,
                error = AncalorError("Mic blocked.", "Open settings."),
            )
        }
        if (intent.getBooleanExtra("run_bench_phase5", false)) {
            runInAppPhase5Benchmark()
        }
    }

    private fun startLiveVoiceLoop() {
        if (liveLoopRunning) return
        liveLoopRunning = true
        liveLoopThread = Thread({
            if (!NativeBridge.ensureLoaded()) {
                runOnUiThread {
                    uiState = uiState.copy(error = AncalorError("Voice core missing.", "Retry."))
                }
                liveLoopRunning = false
                return@Thread
            }
            val baseDir = getExternalFilesDir(null)
            if (baseDir == null) {
                liveLoopRunning = false
                return@Thread
            }
            val modelsDir = File(baseDir, "models")
            val espeakDir = File(baseDir, "espeak-ng-data")
            if (nativeHandle == 0L) {
                nativeHandle = NativeBridge.nativeCreate(
                    File(modelsDir, "ggml-tiny-q5_1.bin").absolutePath,
                    File(modelsDir, "Llama-3.2-1B-Instruct-Q4_0.gguf").absolutePath,
                    File(modelsDir, "en_US-lessac-low.onnx").absolutePath,
                    espeakDir.absolutePath,
                )
            }
            if (nativeHandle == 0L || !audioPipeline.startCapture()) {
                runOnUiThread {
                    uiState = uiState.copy(error = AncalorError("Audio init failed.", "Retry."))
                }
                liveLoopRunning = false
                return@Thread
            }

            val frame = ShortArray(1600) // 100 ms @ 16 kHz
            val utterance = ArrayList<Short>(16000 * 6)
            var inSpeech = false
            var silenceFrames = 0

            while (liveLoopRunning && !Thread.currentThread().isInterrupted) {
                val n = audioPipeline.readFrame(frame)
                if (n <= 0) continue
                if (!uiState.micEnabled) {
                    inSpeech = false
                    utterance.clear()
                    continue
                }
                val isVoice = audioPipeline.isSpeechFrame(frame, n)
                if (audioPipeline.isSpeaking()) {
                    if (isVoice) {
                        audioPipeline.triggerBargeIn()
                        NativeBridge.nativeBargeIn(nativeHandle)
                        runOnUiThread { uiState = uiState.copy(eyeState = EyeState.LISTENING) }
                    }
                    continue
                }
                if (isVoice) {
                    if (!inSpeech) {
                        inSpeech = true
                        utterance.clear()
                        runOnUiThread { uiState = uiState.copy(eyeState = EyeState.LISTENING) }
                    }
                    silenceFrames = 0
                    for (i in 0 until n) utterance.add(frame[i])
                } else if (inSpeech) {
                    for (i in 0 until n) utterance.add(frame[i])
                    silenceFrames++
                    if (silenceFrames >= 6 || utterance.size >= 16000 * 8) { // 600 ms silence or 8 s max
                        inSpeech = false
                        silenceFrames = 0
                        val pcm = ShortArray(utterance.size) { utterance[it] }
                        utterance.clear()
                        runOnUiThread { uiState = uiState.copy(eyeState = EyeState.THINKING) }
                        if (NativeBridge.nativeProcessTurn(nativeHandle, pcm)) {
                            val reply = NativeBridge.nativeGetLastReply(nativeHandle)
                            val outPcm = NativeBridge.nativeGetLastPcm(nativeHandle)
                            val totalMs = NativeBridge.nativeGetLastTotalMs(nativeHandle).toInt()
                            runOnUiThread {
                                uiState = uiState.copy(
                                    eyeState = EyeState.SPEAKING,
                                    subtitleText = reply,
                                    debugMetrics = DebugMetrics(voiceLoopMs = totalMs),
                                )
                            }
                            if (outPcm != null && outPcm.isNotEmpty()) {
                                audioPipeline.playPcm16(outPcm)
                            }
                        }
                        runOnUiThread {
                            uiState = uiState.copy(
                                eyeState = if (uiState.micEnabled) EyeState.IDLE else EyeState.MUTED,
                            )
                        }
                    }
                }
            }
        }, "AncalorLiveLoop").apply { start() }
    }

    private fun runInAppPhase5Benchmark() {
        worker.execute {
            if (!NativeBridge.ensureLoaded()) {
                Log.e(TAG, "JNI load failed: ${NativeBridge.loadError}")
                runOnUiThread {
                    uiState = uiState.copy(error = AncalorError("Voice core missing.", "Retry."))
                }
                return@execute
            }
            val baseDir = getExternalFilesDir(null) ?: return@execute
            val modelsDir = File(baseDir, "models")
            val wavsDir = File(baseDir, "wavs")
            val espeakDir = File(baseDir, "espeak-ng-data")

            if (nativeHandle == 0L) {
                nativeHandle = NativeBridge.nativeCreate(
                    File(modelsDir, "ggml-tiny-q5_1.bin").absolutePath,
                    File(modelsDir, "Llama-3.2-1B-Instruct-Q4_0.gguf").absolutePath,
                    File(modelsDir, "en_US-lessac-low.onnx").absolutePath,
                    espeakDir.absolutePath,
                )
            }
            if (nativeHandle == 0L) {
                Log.e(TAG, "nativeCreate returned 0")
                return@execute
            }

            val wavFiles = listOf("en_01.wav", "en_02.wav", "en_03.wav", "en_05.wav")
                .map { File(wavsDir, it) }
                .filter { it.exists() }
            if (wavFiles.isEmpty()) {
                Log.e(TAG, "No golden WAV files in ${wavsDir.absolutePath}")
                return@execute
            }
            val pcms = wavFiles.map { loadWavPcm16(it) }

            // 1 warmup + 20 timed turns with eyes animating on screen
            val totals = mutableListOf<Double>()
            for (iter in -1 until 20) {
                val pcm = pcms[(if (iter < 0) 0 else iter) % pcms.size]
                runOnUiThread { uiState = uiState.copy(eyeState = EyeState.THINKING) }
                val ok = NativeBridge.nativeProcessTurn(nativeHandle, pcm)
                if (!ok) continue
                val totalMs = NativeBridge.nativeGetLastTotalMs(nativeHandle)
                val sttMs = NativeBridge.nativeGetLastSttMs(nativeHandle)
                val reply = NativeBridge.nativeGetLastReply(nativeHandle)
                if (iter >= 0) {
                    totals.add(totalMs)
                    Log.i(TAG, "turn=${iter + 1} total_ms=%.1f stt_ms=%.1f reply='%s'".format(totalMs, sttMs, reply))
                }
                runOnUiThread {
                    uiState = uiState.copy(
                        eyeState = EyeState.SPEAKING,
                        subtitleText = reply,
                        debugMetrics = DebugMetrics(voiceLoopMs = totalMs.toInt()),
                    )
                }
            }
            totals.sort()
            if (totals.isNotEmpty()) {
                val med = totals[totals.size / 2]
                val p90 = totals[((totals.size * 0.9).toInt()).coerceAtMost(totals.size - 1)]
                Log.i(TAG, "PHASE5_LOOP n=${totals.size} median_ms=%.1f p90_ms=%.1f".format(med, p90))
            }

            // 10/10 barge-in stop latency test (<= 300 ms gate)
            val bargeInMsList = mutableListOf<Long>()
            val syntheticTone = ShortArray(16000) { i -> ((i % 64) * 200).toShort() }
            for (i in 1..10) {
                val playThread = Thread { audioPipeline.playPcm16(syntheticTone) }
                playThread.start()
                Thread.sleep(120)
                val stopMs = audioPipeline.triggerBargeIn()
                NativeBridge.nativeBargeIn(nativeHandle)
                playThread.join(500)
                bargeInMsList.add(stopMs)
                Log.i(TAG, "barge_in=$i stop_ms=$stopMs")
            }
            Log.i(TAG, "PHASE5_BARGE_IN pass=${bargeInMsList.count { it <= 300 }} / 10 max_ms=${bargeInMsList.maxOrNull()}")
            runOnUiThread { uiState = uiState.copy(eyeState = EyeState.IDLE) }
        }
    }

    private fun loadWavPcm16(file: File): ShortArray {
        val bytes = file.readBytes()
        var pos = 12
        while (pos + 8 <= bytes.size) {
            val tag = String(bytes, pos, 4)
            val size = ByteBuffer.wrap(bytes, pos + 4, 4).order(ByteOrder.LITTLE_ENDIAN).int
            pos += 8
            if (tag == "data") {
                val avail = minOf(size, bytes.size - pos)
                val count = avail / 2
                val out = ShortArray(count)
                ByteBuffer.wrap(bytes, pos, count * 2).order(ByteOrder.LITTLE_ENDIAN).asShortBuffer().get(out)
                return out
            }
            pos += size
        }
        return ShortArray(0)
    }
}
