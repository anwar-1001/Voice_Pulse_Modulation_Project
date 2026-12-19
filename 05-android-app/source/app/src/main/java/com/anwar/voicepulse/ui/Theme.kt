package com.anwar.voicepulse.ui

import androidx.compose.foundation.isSystemInDarkTheme
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Typography
import androidx.compose.material3.darkColorScheme
import androidx.compose.runtime.Composable
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.sp

object Palette {
    val Bg = Color(0xFF17171A)
    val Panel = Color(0xFF202025)
    val Inset = Color(0xFF1A1A1E)
    val Border = Color(0xFF3A3A44)
    val Divider = Color(0xFF2C2C34)
    val Text = Color(0xFFEAEAEE)
    val Dim = Color(0xFF92929E)
    val Faint = Color(0xFF7E7E8A)
    val PlotBg = Color(0xFF121215)
    val Grid = Color(0xFF32323A)
    val Axis = Color(0xFF60606C)
    val Button = Color(0xFF292930)
    val Accent = Color(0xFF4A9EFF)
    val Error = Color(0xFFE8703E)

    val techniques = listOf(
        Color(0xFF3A98DE),
        Color(0xFFE8703E),
        Color(0xFFF0C048),
        Color(0xFFB060C4),
        Color(0xFF8EC44A)
    )

    val original = Color(0xFF3A98DE)
    val reconstructed = Color(0xFFE8703E)
}

val TechNames = listOf("PAM", "PWM", "PPM", "PCM", "DM")
val TabNames = listOf("Signal") + TechNames + listOf("Comparison")

private val scheme = darkColorScheme(
    primary = Palette.Accent,
    background = Palette.Bg,
    surface = Palette.Panel,
    onBackground = Palette.Text,
    onSurface = Palette.Text
)

private val typography = Typography(
    bodyLarge = TextStyle(fontSize = 15.sp, color = Palette.Text),
    bodyMedium = TextStyle(fontSize = 13.sp, color = Palette.Text),
    bodySmall = TextStyle(fontSize = 12.sp, color = Palette.Dim),
    titleMedium = TextStyle(fontSize = 15.sp, fontWeight = FontWeight.SemiBold, color = Palette.Text)
)

@Composable
fun VoicePulseTheme(content: @Composable () -> Unit) {
    MaterialTheme(colorScheme = scheme, typography = typography, content = content)
}
