package com.ancalor.app.ui

import android.provider.Settings
import androidx.compose.animation.core.animateFloatAsState
import androidx.compose.animation.core.tween
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.CornerRadius
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.unit.dp
import com.ancalor.app.R
import com.ancalor.app.ui.theme.AncalorColors
import kotlinx.coroutines.delay
import kotlin.math.PI
import kotlin.math.sin

// Single Canvas drawing Ancalor's eyes in AncalorColors.Primary on AncalorColors.Background.
// 60 fps when active, <= 30 fps when idle, static readable shapes when animations are off.
@Composable
fun AncalorEyes(
    state: EyeState,
    modifier: Modifier = Modifier,
) {
    val context = LocalContext.current
    val animationsEnabled = remember(context) {
        val scale = runCatching {
            Settings.Global.getFloat(
                context.contentResolver,
                Settings.Global.ANIMATOR_DURATION_SCALE,
                1f,
            )
        }.getOrDefault(1f)
        scale > 0f
    }

    var phase by remember { mutableFloatStateOf(0f) }
    var blinkAmount by remember { mutableFloatStateOf(0f) }

    LaunchedEffect(state, animationsEnabled) {
        if (!animationsEnabled) {
            phase = 0f
            blinkAmount = 0f
            return@LaunchedEffect
        }
        val frameDelayMs = if (state == EyeState.IDLE || state == EyeState.MUTED) 34L else 16L
        var elapsedMs = 0L
        while (true) {
            delay(frameDelayMs)
            elapsedMs += frameDelayMs
            phase = (elapsedMs / 1000f)
            // Gentle blink every ~4.2 s while idle
            blinkAmount = if (state == EyeState.IDLE) {
                val cycle = elapsedMs % 4200L
                when {
                    cycle in 3900L..3970L -> (cycle - 3900L) / 70f
                    cycle in 3971L..4040L -> 1f - (cycle - 3970L) / 70f
                    else -> 0f
                }
            } else {
                0f
            }
        }
    }

    val targetHeightRatio = when (state) {
        EyeState.IDLE -> 1.00f
        EyeState.LISTENING -> 1.24f
        EyeState.THINKING -> 0.86f
        EyeState.SPEAKING -> 1.04f
        EyeState.SEEING -> 0.44f
        EyeState.MUTED -> 0.08f
    }
    val targetWidthRatio = when (state) {
        EyeState.IDLE -> 1.00f
        EyeState.LISTENING -> 1.08f
        EyeState.THINKING -> 0.96f
        EyeState.SPEAKING -> 1.02f
        EyeState.SEEING -> 1.26f
        EyeState.MUTED -> 1.10f
    }
    val targetGazeX = when (state) {
        EyeState.THINKING -> 0.24f
        EyeState.LISTENING -> -0.06f
        else -> 0f
    }
    val targetGazeY = when (state) {
        EyeState.THINKING -> -0.22f
        else -> 0f
    }

    val animDuration = if (animationsEnabled) 160 else 0
    val heightRatio by animateFloatAsState(targetHeightRatio, tween(animDuration), label = "eyeH")
    val widthRatio by animateFloatAsState(targetWidthRatio, tween(animDuration), label = "eyeW")
    val gazeX by animateFloatAsState(targetGazeX, tween(animDuration), label = "gazeX")
    val gazeY by animateFloatAsState(targetGazeY, tween(animDuration), label = "gazeY")

    val cd = context.getString(R.string.cd_eyes)

    Canvas(
        modifier = modifier
            .fillMaxWidth()
            .height(160.dp)
            .semantics { contentDescription = cd },
    ) {
        val baseEyeW = size.minDimension * 0.30f
        val baseEyeH = size.minDimension * 0.42f
        val eyeGap = baseEyeW * 0.95f

        val driftX = if (animationsEnabled && state == EyeState.IDLE) {
            sin(phase * 0.7f) * baseEyeW * 0.10f
        } else {
            0f
        }
        val listenSway = if (animationsEnabled && state == EyeState.LISTENING) {
            sin(phase * 2.2f) * baseEyeW * 0.08f
        } else {
            0f
        }
        val speakPulse = if (animationsEnabled && state == EyeState.SPEAKING) {
            1f + 0.14f * sin(phase * 2f * PI.toFloat() * 3.2f)
        } else {
            1f
        }

        val w = baseEyeW * widthRatio
        val blinkScale = (1f - blinkAmount * 0.92f).coerceAtLeast(0.08f)
        val h = (baseEyeH * heightRatio * speakPulse * blinkScale).coerceAtLeast(4.dp.toPx())
        val corner = (minOf(w, h) * 0.48f)

        val centerY = size.height * 0.5f + gazeY * baseEyeH * 0.7f
        val shiftX = gazeX * baseEyeW + driftX + listenSway
        val leftCenterX = size.width * 0.5f - (eyeGap * 0.5f + w * 0.5f) + shiftX
        val rightCenterX = size.width * 0.5f + (eyeGap * 0.5f + w * 0.5f) + shiftX

        // Slight asymmetry when thinking makes the gaze read immediately even in stills
        val leftH = if (state == EyeState.THINKING) h * 0.88f else h
        val rightH = if (state == EyeState.THINKING) h * 1.06f else h

        drawRoundRect(
            color = AncalorColors.Primary,
            topLeft = Offset(leftCenterX - w * 0.5f, centerY - leftH * 0.5f),
            size = Size(w, leftH),
            cornerRadius = CornerRadius(corner, corner),
        )
        drawRoundRect(
            color = AncalorColors.Primary,
            topLeft = Offset(rightCenterX - w * 0.5f, centerY - rightH * 0.5f),
            size = Size(w, rightH),
            cornerRadius = CornerRadius(corner, corner),
        )
    }
}
