package com.ancalor.app

import android.content.Intent
import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.SystemBarStyle
import androidx.activity.compose.setContent
import androidx.activity.enableEdgeToEdge
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import com.ancalor.app.ui.AncalorError
import com.ancalor.app.ui.AncalorScreen
import com.ancalor.app.ui.AncalorUiState
import com.ancalor.app.ui.AppLanguage
import com.ancalor.app.ui.EyeState
import com.ancalor.app.ui.theme.AncalorTheme

class MainActivity : ComponentActivity() {

    private var uiState by mutableStateOf(AncalorUiState())

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        enableEdgeToEdge(
            statusBarStyle = SystemBarStyle.dark(android.graphics.Color.TRANSPARENT),
            navigationBarStyle = SystemBarStyle.dark(android.graphics.Color.TRANSPARENT),
        )
        applyDebugIntent(intent)

        setContent {
            AncalorTheme {
                AncalorScreen(
                    uiState = uiState,
                    onToggleMic = {
                        val nextMic = !uiState.micEnabled
                        uiState = uiState.copy(
                            micEnabled = nextMic,
                            eyeState = if (nextMic) EyeState.IDLE else EyeState.MUTED,
                        )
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
                            subtitleText = if (enabled) "Good morning, I am ready whenever you are." else null,
                        )
                    },
                    onToggleBody = {
                        uiState = uiState.copy(bodyConnected = !uiState.bodyConnected)
                    },
                    onErrorAction = {
                        uiState = uiState.copy(error = null)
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
                            subtitleText = if (uiState.subtitlesEnabled && next == EyeState.SPEAKING) {
                                "Good morning, I am ready whenever you are."
                            } else {
                                uiState.subtitleText
                            },
                        )
                    },
                )
            }
        }
    }

    override fun onNewIntent(intent: Intent) {
        super.onNewIntent(intent)
        applyDebugIntent(intent)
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
    }
}
