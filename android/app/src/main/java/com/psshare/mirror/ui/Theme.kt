package com.psshare.mirror.ui

import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.darkColorScheme
import androidx.compose.material3.lightColorScheme
import androidx.compose.runtime.Composable
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color

/** Farbthemen – dieselben wie auf der PS4 und dem iPhone. */
enum class AppTheme(
    val title: String,
    val top: Color,
    val bottom: Color,
    val accent: Color,
    val accent2: Color,
    val isLight: Boolean = false,
) {
    OCEAN("Ozean", Color(0xFF0A1428), Color(0xFF10325E), Color(0xFF3FA9F5), Color(0xFF7B61FF)),
    SUNSET("Sonnenuntergang", Color(0xFF22091F), Color(0xFF6E2236), Color(0xFFFF8A4C), Color(0xFFFF4F8B)),
    FOREST("Wald", Color(0xFF07170F), Color(0xFF184530), Color(0xFF4CD98A), Color(0xFFB6F36B)),
    NEON("Neon", Color(0xFF0B0220), Color(0xFF290A4D), Color(0xFFFF2ED1), Color(0xFF00F0FF)),
    MIDNIGHT("Mitternacht", Color(0xFF050507), Color(0xFF1B1B24), Color(0xFFE5E5EA), Color(0xFF8E8E93)),
    LIGHT("Hell", Color(0xFFF3F6FB), Color(0xFFD5E0F1), Color(0xFF2F6FEB), Color(0xFF8B5CF6), isLight = true);

    val text: Color get() = if (isLight) Color(0xFF0F172A) else Color.White
    val textDim: Color get() = if (isLight) Color(0xFF4B5875) else Color.White.copy(alpha = 0.68f)
    val card: Color get() = if (isLight) Color.White.copy(alpha = 0.75f) else Color.White.copy(alpha = 0.07f)
    val gradient: Brush get() = Brush.linearGradient(listOf(accent, accent2))
    val onAccent: Color get() = if (this == MIDNIGHT) Color.Black else Color.White

    companion object {
        fun of(index: Int): AppTheme = entries.getOrElse(index) { OCEAN }
    }
}

@Composable
fun PSShareTheme(theme: AppTheme, content: @Composable () -> Unit) {
    val scheme = if (theme.isLight) {
        lightColorScheme(primary = theme.accent, secondary = theme.accent2, background = theme.top,
            surface = theme.top, onBackground = theme.text, onSurface = theme.text)
    } else {
        darkColorScheme(primary = theme.accent, secondary = theme.accent2, background = theme.top,
            surface = theme.top, onBackground = theme.text, onSurface = theme.text)
    }
    MaterialTheme(colorScheme = scheme, content = content)
}
