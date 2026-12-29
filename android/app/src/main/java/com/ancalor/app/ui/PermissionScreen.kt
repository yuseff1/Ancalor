package com.ancalor.app.ui

import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.safeDrawingPadding
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.text.style.TextAlign
import com.ancalor.app.ui.theme.AncalorColors
import com.ancalor.app.ui.theme.AncalorSpacing
import com.ancalor.app.ui.theme.AncalorTypography

// DESIGN.md First launch: one screen per permission, one sentence, one white button.
@Composable
fun PermissionScreen(
    sentence: String,
    buttonLabel: String,
    onContinue: () -> Unit,
) {
    Box(
        modifier = Modifier
            .fillMaxSize()
            .background(AncalorColors.Background)
            .safeDrawingPadding()
            .padding(horizontal = AncalorSpacing.Space24, vertical = AncalorSpacing.Space32),
    ) {
        Column(
            modifier = Modifier
                .align(Alignment.Center)
                .fillMaxWidth(),
            horizontalAlignment = Alignment.CenterHorizontally,
            verticalArrangement = Arrangement.Center,
        ) {
            Text(
                text = sentence,
                style = AncalorTypography.Subtitle,
                color = AncalorColors.Primary,
                textAlign = TextAlign.Center,
            )
            Spacer(modifier = Modifier.height(AncalorSpacing.Space32))
            Box(
                modifier = Modifier
                    .height(AncalorSpacing.Space48)
                    .clip(RoundedCornerShape(AncalorSpacing.Space24))
                    .background(AncalorColors.ButtonFill)
                    .clickable(onClick = onContinue)
                    .padding(horizontal = AncalorSpacing.Space24),
                contentAlignment = Alignment.Center,
            ) {
                Text(
                    text = buttonLabel,
                    style = AncalorTypography.ControlMedium,
                    color = AncalorColors.ButtonInk,
                )
            }
        }
    }
}
