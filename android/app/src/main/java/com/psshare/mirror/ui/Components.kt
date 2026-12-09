package com.psshare.mirror.ui

import androidx.compose.animation.core.FastOutSlowInEasing
import androidx.compose.animation.core.LinearEasing
import androidx.compose.animation.core.RepeatMode
import androidx.compose.animation.core.animateDpAsState
import androidx.compose.animation.core.animateFloat
import androidx.compose.animation.core.infiniteRepeatable
import androidx.compose.animation.core.rememberInfiniteTransition
import androidx.compose.animation.core.spring
import androidx.compose.animation.core.tween
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.interaction.MutableInteractionSource
import androidx.compose.foundation.interaction.collectIsPressedAsState
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ColumnScope
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.offset
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.PhonelinkRing
import androidx.compose.material3.Icon
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.remember
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.draw.scale
import androidx.compose.ui.draw.shadow
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import kotlin.math.cos
import kotlin.math.sin

/** Verlauf mit langsam treibenden, weichen Lichtflecken. */
@Composable
fun AnimatedBackground(theme: AppTheme, animated: Boolean) {
    val transition = rememberInfiniteTransition(label = "bg")
    val t by transition.animateFloat(
        initialValue = 0f,
        targetValue = (2 * Math.PI).toFloat(),
        animationSpec = infiniteRepeatable(tween(24000, easing = LinearEasing)),
        label = "t",
    )
    val time = if (animated) t else 0f
    Canvas(Modifier.fillMaxSize()) {
        drawRect(Brush.verticalGradient(listOf(theme.top, theme.bottom)))
        val blobs = listOf(
            Triple(Offset(0.15f, 0.18f), 0.75f, theme.accent),
            Triple(Offset(0.85f, 0.55f), 0.85f, theme.accent2),
            Triple(Offset(0.35f, 0.92f), 0.70f, theme.accent),
        )
        blobs.forEachIndexed { i, (pos, r, color) ->
            val phase = i * 2.1f
            val c = Offset(
                size.width * (pos.x + 0.10f * sin(time + phase)),
                size.height * (pos.y + 0.06f * cos(time * 0.9f + phase)),
            )
            val radius = size.width * r * 0.6f
            drawCircle(
                Brush.radialGradient(listOf(color.copy(alpha = if (theme.isLight) 0.28f else 0.38f), Color.Transparent), c, radius),
                radius, c,
            )
        }
    }
}

/** Logo mit pulsierenden Ringen. */
@Composable
fun PulseLogo(theme: AppTheme, animated: Boolean, modifier: Modifier = Modifier) {
    val transition = rememberInfiniteTransition(label = "pulse")
    val p by transition.animateFloat(0f, 1f, infiniteRepeatable(tween(2400, easing = LinearEasing)), label = "p")
    Box(modifier.size(120.dp), contentAlignment = Alignment.Center) {
        Canvas(Modifier.fillMaxSize()) {
            if (animated) {
                for (i in 0 until 3) {
                    val q = (p + i / 3f) % 1f
                    drawCircle(theme.accent.copy(alpha = (1 - q) * 0.6f), radius = size.minDimension * (0.3f + q * 0.2f),
                        style = Stroke(width = 2.dp.toPx()))
                }
            }
        }
        Box(
            Modifier.size(72.dp).shadow(18.dp, CircleShape, ambientColor = theme.accent, spotColor = theme.accent)
                .clip(CircleShape).background(theme.gradient),
            contentAlignment = Alignment.Center,
        ) {
            Icon(Icons.Filled.PhonelinkRing, null, tint = Color.White, modifier = Modifier.size(34.dp))
        }
    }
}

/** Karte mit leicht transparentem Hintergrund. */
@Composable
fun GlassCard(theme: AppTheme, modifier: Modifier = Modifier, content: @Composable ColumnScope.() -> Unit) {
    Column(
        modifier
            .fillMaxWidth()
            .clip(RoundedCornerShape(24.dp))
            .background(theme.card)
            .border(1.dp, theme.accent.copy(alpha = 0.25f), RoundedCornerShape(24.dp))
            .padding(18.dp),
        verticalArrangement = Arrangement.spacedBy(12.dp),
        content = content,
    )
}

@Composable
fun CardTitle(text: String, icon: ImageVector, theme: AppTheme) {
    Row(verticalAlignment = Alignment.CenterVertically) {
        Icon(icon, null, tint = theme.accent, modifier = Modifier.size(16.dp))
        Spacer(Modifier.width(6.dp))
        Text(text.uppercase(), color = theme.accent, fontSize = 12.sp, fontWeight = FontWeight.Bold, letterSpacing = 0.8.sp)
    }
}

/** Segmentauswahl mit gleitender Markierung. */
@Composable
fun <T> SlidingPicker(items: List<T>, selected: T, label: (T) -> String, theme: AppTheme, onSelect: (T) -> Unit) {
    BoxWithConstraints(
        Modifier.fillMaxWidth().height(44.dp).clip(RoundedCornerShape(22.dp))
            .background(theme.text.copy(alpha = 0.08f)).padding(4.dp),
    ) {
        val segment = maxWidth / items.size
        val index = items.indexOf(selected).coerceAtLeast(0)
        val x by animateDpAsState(segment * index, spring(dampingRatio = 0.75f, stiffness = 400f), label = "x")
        Box(Modifier.offset(x = x).width(segment).fillMaxHeight().clip(RoundedCornerShape(18.dp)).background(theme.gradient))
        Row(Modifier.fillMaxSize()) {
            items.forEach { item ->
                val sel = item == selected
                Box(
                    Modifier.weight(1f).fillMaxHeight().clip(RoundedCornerShape(18.dp)).clickable { onSelect(item) },
                    contentAlignment = Alignment.Center,
                ) {
                    Text(label(item), color = if (sel) theme.onAccent else theme.textDim,
                        fontWeight = if (sel) FontWeight.SemiBold else FontWeight.Normal, fontSize = 14.sp)
                }
            }
        }
    }
}

/** Grosser, leuchtender Knopf. */
@Composable
fun GlowButton(text: String, icon: ImageVector, brush: Brush, glowColor: Color, textColor: Color, onClick: () -> Unit) {
    val transition = rememberInfiniteTransition(label = "glow")
    val glow by transition.animateFloat(0f, 1f,
        infiniteRepeatable(tween(1600, easing = FastOutSlowInEasing), RepeatMode.Reverse), label = "g")
    val interaction = remember { MutableInteractionSource() }
    val pressed by interaction.collectIsPressedAsState()
    Box(
        Modifier
            .fillMaxWidth()
            .scale(if (pressed) 0.96f else 1f + glow * 0.012f)
            .shadow((10 + 14 * glow).dp, RoundedCornerShape(32.dp), ambientColor = glowColor, spotColor = glowColor)
            .clip(RoundedCornerShape(32.dp))
            .background(brush)
            .clickable(interactionSource = interaction, indication = null, onClick = onClick)
            .padding(vertical = 20.dp),
        contentAlignment = Alignment.Center,
    ) {
        Row(verticalAlignment = Alignment.CenterVertically) {
            Icon(icon, null, tint = textColor, modifier = Modifier.size(26.dp))
            Spacer(Modifier.width(10.dp))
            Text(text, color = textColor, fontSize = 19.sp, fontWeight = FontWeight.Bold)
        }
    }
}

/** Blinkender Statuspunkt. */
@Composable
fun StatusDot(color: Color) {
    val transition = rememberInfiniteTransition(label = "dot")
    val q by transition.animateFloat(0f, 1f, infiniteRepeatable(tween(1200)), label = "q")
    Canvas(Modifier.size(22.dp)) {
        drawCircle(color.copy(alpha = 1 - q), radius = size.minDimension / 2 * (0.4f + q * 0.6f))
        drawCircle(color, radius = size.minDimension * 0.22f)
    }
}
