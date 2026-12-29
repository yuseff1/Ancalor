package com.ancalor.app.ui.theme

import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Typography
import androidx.compose.material3.darkColorScheme
import androidx.compose.runtime.Composable
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp

// Single source of truth for all colors. Zero hex values exist outside this file.
object AncalorColors {
    val Background = Color(0xFF000000)
    val Surface = Color(0xFF101010)
    val Pressed = Color(0xFF1A1A1A)
    val Primary = Color(0xFFF2F2F2)
    val Secondary = Color(0xFFA8A8A8)
    val Hairline = Color(0xFF2A2A2A)
    val ButtonFill = Color(0xFFF2F2F2)
    val ButtonInk = Color(0xFF111111)
    val Error = Color(0xFFF87171)
}

// Spacing tokens only: 4, 8, 12, 16, 24, 32, 48 dp.
object AncalorSpacing {
    val Space4 = 4.dp
    val Space8 = 8.dp
    val Space12 = 12.dp
    val Space16 = 16.dp
    val Space24 = 24.dp
    val Space32 = 32.dp
    val Space48 = 48.dp
    val PreviewCorner = 20.dp
}

object AncalorTypography {
    val Control = TextStyle(
        fontFamily = FontFamily.Default,
        fontWeight = FontWeight.Normal,
        fontSize = 14.sp,
        lineHeight = 20.sp,
    )
    val ControlMedium = TextStyle(
        fontFamily = FontFamily.Default,
        fontWeight = FontWeight.Medium,
        fontSize = 14.sp,
        lineHeight = 20.sp,
    )
    val Subtitle = TextStyle(
        fontFamily = FontFamily.Default,
        fontWeight = FontWeight.Normal,
        fontSize = 16.sp,
        lineHeight = 24.sp,
    )
    val SheetTitle = TextStyle(
        fontFamily = FontFamily.Default,
        fontWeight = FontWeight.Medium,
        fontSize = 20.sp,
        lineHeight = 26.sp,
    )
}

private val AncalorColorScheme = darkColorScheme(
    background = AncalorColors.Background,
    surface = AncalorColors.Surface,
    onBackground = AncalorColors.Primary,
    onSurface = AncalorColors.Primary,
    onSurfaceVariant = AncalorColors.Secondary,
    primary = AncalorColors.ButtonFill,
    onPrimary = AncalorColors.ButtonInk,
    outline = AncalorColors.Hairline,
    error = AncalorColors.Error,
    onError = AncalorColors.Background,
)

private val MaterialTypo = Typography(
    titleMedium = AncalorTypography.SheetTitle,
    bodyLarge = AncalorTypography.Subtitle,
    bodyMedium = AncalorTypography.Control,
    labelLarge = AncalorTypography.ControlMedium,
)

@Composable
fun AncalorTheme(content: @Composable () -> Unit) {
    MaterialTheme(
        colorScheme = AncalorColorScheme,
        typography = MaterialTypo,
        content = content,
    )
}
