package com.ancalor.app.ui

import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.navigationBarsPadding
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.ExperimentalMaterial3Api
import androidx.compose.material3.HorizontalDivider
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.ModalBottomSheet
import androidx.compose.material3.Switch
import androidx.compose.material3.SwitchDefaults
import androidx.compose.material3.Text
import androidx.compose.material3.rememberModalBottomSheetState
import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.res.stringResource
import com.ancalor.app.BuildConfig
import com.ancalor.app.R
import com.ancalor.app.ui.theme.AncalorColors
import com.ancalor.app.ui.theme.AncalorSpacing
import com.ancalor.app.ui.theme.AncalorTypography

@OptIn(ExperimentalMaterial3Api::class)
@Composable
fun SettingsSheet(
    uiState: AncalorUiState,
    onDismiss: () -> Unit,
    onCycleVoice: () -> Unit,
    onToggleLanguage: () -> Unit,
    onToggleSubtitles: (Boolean) -> Unit,
    onToggleBody: () -> Unit,
) {
    val sheetState = rememberModalBottomSheetState(skipPartiallyExpanded = true)

    ModalBottomSheet(
        onDismissRequest = onDismiss,
        sheetState = sheetState,
        containerColor = AncalorColors.Surface,
        contentColor = AncalorColors.Primary,
        scrimColor = AncalorColors.Background.copy(alpha = 0.72f),
        shape = RoundedCornerShape(
            topStart = AncalorSpacing.Space24,
            topEnd = AncalorSpacing.Space24,
        ),
        dragHandle = {
            Box(
                modifier = Modifier
                    .padding(top = AncalorSpacing.Space12, bottom = AncalorSpacing.Space8)
                    .size(width = AncalorSpacing.Space32, height = AncalorSpacing.Space4)
                    .background(
                        color = AncalorColors.Hairline,
                        shape = RoundedCornerShape(AncalorSpacing.Space4),
                    ),
            )
        },
    ) {
        Column(
            modifier = Modifier
                .fillMaxWidth()
                .navigationBarsPadding()
                .padding(horizontal = AncalorSpacing.Space24)
                .padding(bottom = AncalorSpacing.Space24),
        ) {
            Row(
                modifier = Modifier.fillMaxWidth(),
                horizontalArrangement = Arrangement.SpaceBetween,
                verticalAlignment = Alignment.CenterVertically,
            ) {
                Text(
                    text = "Settings",
                    style = AncalorTypography.SheetTitle,
                    color = AncalorColors.Primary,
                )
                IconButton(
                    onClick = onDismiss,
                    modifier = Modifier.size(AncalorSpacing.Space48),
                ) {
                    Icon(
                        painter = painterResource(R.drawable.ic_close),
                        contentDescription = stringResource(R.string.cd_close),
                        tint = AncalorColors.Primary,
                        modifier = Modifier.size(AncalorSpacing.Space24),
                    )
                }
            }

            Spacer(modifier = Modifier.height(AncalorSpacing.Space12))

            // 1. Voice
            SettingsRow(
                label = "Voice",
                onClick = onCycleVoice,
            ) {
                Text(
                    text = uiState.voiceName,
                    style = AncalorTypography.Control,
                    color = AncalorColors.Secondary,
                )
            }
            SettingsDivider()

            // 2. Language
            SettingsRow(
                label = "Language",
                onClick = onToggleLanguage,
            ) {
                Text(
                    text = uiState.language.label,
                    style = AncalorTypography.Control,
                    color = AncalorColors.Secondary,
                )
            }
            SettingsDivider()

            // 3. Subtitles
            SettingsRow(
                label = "Subtitles",
                onClick = { onToggleSubtitles(!uiState.subtitlesEnabled) },
            ) {
                Switch(
                    checked = uiState.subtitlesEnabled,
                    onCheckedChange = onToggleSubtitles,
                    colors = SwitchDefaults.colors(
                        checkedThumbColor = AncalorColors.ButtonInk,
                        checkedTrackColor = AncalorColors.Primary,
                        uncheckedThumbColor = AncalorColors.Secondary,
                        uncheckedTrackColor = AncalorColors.Pressed,
                        uncheckedBorderColor = AncalorColors.Hairline,
                    ),
                )
            }
            SettingsDivider()

            // 4. Body (ESP32)
            SettingsRow(
                label = "Body",
                onClick = onToggleBody,
            ) {
                Row(
                    verticalAlignment = Alignment.CenterVertically,
                    horizontalArrangement = Arrangement.spacedBy(AncalorSpacing.Space8),
                ) {
                    Icon(
                        painter = painterResource(
                            if (uiState.bodyConnected) R.drawable.ic_body else R.drawable.ic_body_off,
                        ),
                        contentDescription = stringResource(
                            if (uiState.bodyConnected) R.string.cd_body_connected else R.string.cd_body_disconnected,
                        ),
                        tint = if (uiState.bodyConnected) AncalorColors.Primary else AncalorColors.Secondary,
                        modifier = Modifier.size(AncalorSpacing.Space24),
                    )
                    Text(
                        text = if (uiState.bodyConnected) "Connected" else "Offline",
                        style = AncalorTypography.Control,
                        color = if (uiState.bodyConnected) AncalorColors.Primary else AncalorColors.Secondary,
                    )
                }
            }
            SettingsDivider()

            // 5. About
            SettingsRow(
                label = "About",
                onClick = null,
            ) {
                Text(
                    text = "v${BuildConfig.VERSION_NAME} · MIT / GPL-3.0",
                    style = AncalorTypography.Control,
                    color = AncalorColors.Secondary,
                )
            }
        }
    }
}

@Composable
private fun SettingsRow(
    label: String,
    onClick: (() -> Unit)?,
    trailing: @Composable () -> Unit,
) {
    Row(
        modifier = Modifier
            .fillMaxWidth()
            .heightIn(min = AncalorSpacing.Space48)
            .let { if (onClick != null) it.clickable(onClick = onClick) else it }
            .padding(vertical = AncalorSpacing.Space8),
        horizontalArrangement = Arrangement.SpaceBetween,
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Text(
            text = label,
            style = AncalorTypography.ControlMedium,
            color = AncalorColors.Primary,
        )
        trailing()
    }
}

@Composable
private fun SettingsDivider() {
    HorizontalDivider(color = AncalorColors.Hairline)
}
