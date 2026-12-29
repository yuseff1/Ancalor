package com.ancalor.app.ui

import androidx.compose.animation.AnimatedVisibility
import androidx.compose.animation.fadeIn
import androidx.compose.animation.fadeOut
import androidx.compose.animation.core.tween
import androidx.compose.foundation.ExperimentalFoundationApi
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.combinedClickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.safeDrawingPadding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.hapticfeedback.HapticFeedbackType
import androidx.compose.ui.platform.LocalHapticFeedback
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import com.ancalor.app.BuildConfig
import com.ancalor.app.R
import com.ancalor.app.ui.theme.AncalorColors
import com.ancalor.app.ui.theme.AncalorSpacing
import com.ancalor.app.ui.theme.AncalorTypography

@OptIn(ExperimentalFoundationApi::class)
@Composable
fun AncalorScreen(
    uiState: AncalorUiState,
    onToggleMic: () -> Unit,
    onOpenSettings: () -> Unit,
    onDismissSettings: () -> Unit,
    onCycleVoice: () -> Unit,
    onToggleLanguage: () -> Unit,
    onToggleSubtitles: (Boolean) -> Unit,
    onToggleBody: () -> Unit,
    onErrorAction: () -> Unit,
    onToggleDebugOverlay: () -> Unit,
    onDebugNextState: () -> Unit,
) {
    val haptic = LocalHapticFeedback.current

    Box(
        modifier = Modifier
            .fillMaxSize()
            .background(AncalorColors.Background)
            .safeDrawingPadding()
            .padding(horizontal = AncalorSpacing.Space24, vertical = AncalorSpacing.Space16),
    ) {
        // Top-right: single Settings icon (48 x 48 dp touch target)
        IconButton(
            onClick = onOpenSettings,
            modifier = Modifier
                .align(Alignment.TopEnd)
                .size(AncalorSpacing.Space48),
        ) {
            Icon(
                painter = painterResource(R.drawable.ic_settings),
                contentDescription = stringResource(R.string.cd_settings),
                tint = AncalorColors.Primary,
                modifier = Modifier.size(AncalorSpacing.Space24),
            )
        }

        // Debug-only engineering overlay (compiled out of release builds)
        if (BuildConfig.DEBUG && uiState.debugOverlayVisible) {
            val m = uiState.debugMetrics
            Column(
                modifier = Modifier
                    .align(Alignment.TopStart)
                    .background(AncalorColors.Surface, RoundedCornerShape(AncalorSpacing.Space12))
                    .border(1.dp, AncalorColors.Hairline, RoundedCornerShape(AncalorSpacing.Space12))
                    .padding(AncalorSpacing.Space12),
                verticalArrangement = Arrangement.spacedBy(AncalorSpacing.Space4),
            ) {
                Text("loop ${m.voiceLoopMs} ms", style = AncalorTypography.Control, color = AncalorColors.Secondary)
                Text("gen ${m.tokensPerSec} tok/s", style = AncalorTypography.Control, color = AncalorColors.Secondary)
                Text("ram ${m.ramMb} MB · ${m.tempC} C", style = AncalorTypography.Control, color = AncalorColors.Secondary)
            }
        }

        // Center: eyes + optional 1-line subtitle
        Column(
            modifier = Modifier
                .align(Alignment.Center)
                .fillMaxWidth(),
            horizontalAlignment = Alignment.CenterHorizontally,
        ) {
            Box(
                modifier = Modifier
                    .fillMaxWidth()
                    .combinedClickable(
                        onClick = {},
                        onLongClick = {
                            if (BuildConfig.DEBUG) {
                                onToggleDebugOverlay()
                            }
                        },
                    ),
                contentAlignment = Alignment.Center,
            ) {
                AncalorEyes(state = uiState.eyeState)
            }

            Spacer(modifier = Modifier.height(AncalorSpacing.Space24))

            AnimatedVisibility(
                visible = uiState.subtitlesEnabled && !uiState.subtitleText.isNullOrBlank(),
                enter = fadeIn(tween(160)),
                exit = fadeOut(tween(180)),
            ) {
                Text(
                    text = uiState.subtitleText.orEmpty(),
                    style = AncalorTypography.Subtitle,
                    color = AncalorColors.Secondary,
                    maxLines = 1,
                    overflow = TextOverflow.Ellipsis,
                    textAlign = TextAlign.Center,
                    modifier = Modifier.fillMaxWidth(),
                )
            }
        }

        // Bottom area: optional Seeing frame preview or Error line + single Mic button
        Column(
            modifier = Modifier
                .align(Alignment.BottomCenter)
                .fillMaxWidth()
                .padding(bottom = AncalorSpacing.Space16),
            horizontalAlignment = Alignment.CenterHorizontally,
        ) {
            // Seeing: 20 dp rounded frame preview above the mic button
            AnimatedVisibility(
                visible = uiState.eyeState == EyeState.SEEING,
                enter = fadeIn(tween(160)),
                exit = fadeOut(tween(160)),
            ) {
                Box(
                    modifier = Modifier
                        .padding(bottom = AncalorSpacing.Space24)
                        .size(width = 180.dp, height = 120.dp)
                        .clip(RoundedCornerShape(AncalorSpacing.PreviewCorner))
                        .background(AncalorColors.Surface)
                        .border(1.dp, AncalorColors.Hairline, RoundedCornerShape(AncalorSpacing.PreviewCorner)),
                    contentAlignment = Alignment.Center,
                ) {
                    Icon(
                        painter = painterResource(R.drawable.ic_camera),
                        contentDescription = stringResource(R.string.cd_camera_frame),
                        tint = AncalorColors.Secondary,
                        modifier = Modifier.size(AncalorSpacing.Space24),
                    )
                }
            }

            // Error: 1 line in AncalorColors.Error above the button, with 1 action
            val err = uiState.error
            if (err != null) {
                Row(
                    modifier = Modifier
                        .padding(bottom = AncalorSpacing.Space24)
                        .clickable(onClick = onErrorAction)
                        .padding(vertical = AncalorSpacing.Space8),
                    horizontalArrangement = Arrangement.spacedBy(AncalorSpacing.Space8),
                    verticalAlignment = Alignment.CenterVertically,
                ) {
                    Text(
                        text = "${err.message} ${err.actionLabel}",
                        style = AncalorTypography.ControlMedium,
                        color = AncalorColors.Error,
                        maxLines = 1,
                        overflow = TextOverflow.Ellipsis,
                    )
                }
            }

            // Single permanent bottom-center mic button (>= 48 x 48 dp)
            val buttonFill = if (uiState.micEnabled) AncalorColors.ButtonFill else AncalorColors.Surface
            val buttonInk = if (uiState.micEnabled) AncalorColors.ButtonInk else AncalorColors.Primary
            Box(
                modifier = Modifier
                    .size(AncalorSpacing.Space48 + AncalorSpacing.Space12)
                    .clip(CircleShape)
                    .background(buttonFill)
                    .let {
                        if (!uiState.micEnabled) {
                            it.border(1.dp, AncalorColors.Hairline, CircleShape)
                        } else {
                            it
                        }
                    }
                    .clickable {
                        haptic.performHapticFeedback(HapticFeedbackType.TextHandleMove)
                        onToggleMic()
                    },
                contentAlignment = Alignment.Center,
            ) {
                Icon(
                    painter = painterResource(
                        if (uiState.micEnabled) R.drawable.ic_mic else R.drawable.ic_mic_off,
                    ),
                    contentDescription = stringResource(
                        if (uiState.micEnabled) R.string.cd_mic_on else R.string.cd_mic_off,
                    ),
                    tint = buttonInk,
                    modifier = Modifier.size(AncalorSpacing.Space24),
                )
            }
        }

        // Debug-only Step 1 state cycler (compiled out of release builds)
        if (BuildConfig.DEBUG) {
            Box(
                modifier = Modifier
                    .align(Alignment.BottomStart)
                    .padding(bottom = AncalorSpacing.Space16)
                    .height(AncalorSpacing.Space48)
                    .clip(RoundedCornerShape(AncalorSpacing.Space12))
                    .background(AncalorColors.Surface)
                    .border(1.dp, AncalorColors.Hairline, RoundedCornerShape(AncalorSpacing.Space12))
                    .clickable(onClick = onDebugNextState)
                    .padding(horizontal = AncalorSpacing.Space12),
                contentAlignment = Alignment.Center,
            ) {
                Text(
                    text = "Next",
                    style = AncalorTypography.Control,
                    color = AncalorColors.Secondary,
                )
            }
        }

        if (uiState.settingsOpen) {
            SettingsSheet(
                uiState = uiState,
                onDismiss = onDismissSettings,
                onCycleVoice = onCycleVoice,
                onToggleLanguage = onToggleLanguage,
                onToggleSubtitles = onToggleSubtitles,
                onToggleBody = onToggleBody,
            )
        }
    }
}
