package com.ancalor.app.ui

enum class EyeState {
    IDLE,
    LISTENING,
    THINKING,
    SPEAKING,
    SEEING,
    MUTED,
}

enum class AppLanguage(val label: String) {
    EN("English"),
    ES("Español"),
}

data class AncalorError(
    val message: String,
    val actionLabel: String,
)

data class DebugMetrics(
    val voiceLoopMs: Int = 978,
    val tokensPerSec: Float = 13.8f,
    val ramMb: Int = 1480,
    val tempC: Float = 30.4f,
)

data class AncalorUiState(
    val eyeState: EyeState = EyeState.IDLE,
    val micEnabled: Boolean = true,
    val subtitlesEnabled: Boolean = false,
    val subtitleText: String? = null,
    val voiceName: String = "Lessac",
    val language: AppLanguage = AppLanguage.EN,
    val bodyConnected: Boolean = false,
    val settingsOpen: Boolean = false,
    val error: AncalorError? = null,
    val debugOverlayVisible: Boolean = false,
    val debugMetrics: DebugMetrics = DebugMetrics(),
)
