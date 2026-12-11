package com.psshare.mirror.ui

import androidx.compose.animation.AnimatedContent
import androidx.compose.animation.AnimatedVisibility
import androidx.compose.animation.animateContentSize
import androidx.compose.animation.fadeIn
import androidx.compose.animation.fadeOut
import androidx.compose.animation.slideInHorizontally
import androidx.compose.animation.slideInVertically
import androidx.compose.animation.togetherWith
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.imePadding
import androidx.compose.foundation.layout.navigationBarsPadding
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.statusBarsPadding
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.text.KeyboardOptions
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.CastConnected
import androidx.compose.material.icons.filled.CheckCircle
import androidx.compose.material.icons.filled.Language
import androidx.compose.material.icons.filled.Palette
import androidx.compose.material.icons.filled.Router
import androidx.compose.material.icons.filled.Search
import androidx.compose.material.icons.filled.SettingsEthernet
import androidx.compose.material.icons.filled.SportsEsports
import androidx.compose.material.icons.filled.Stop
import androidx.compose.material.icons.filled.Tv
import androidx.compose.material.icons.filled.VolumeOff
import androidx.compose.material.icons.filled.Wifi
import androidx.compose.material3.CircularProgressIndicator
import androidx.compose.material3.ExperimentalMaterial3Api
import androidx.compose.material3.Icon
import androidx.compose.material3.ModalBottomSheet
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.OutlinedTextFieldDefaults
import androidx.compose.material3.Slider
import androidx.compose.material3.SliderDefaults
import androidx.compose.material3.Switch
import androidx.compose.material3.SwitchDefaults
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.alpha
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.input.KeyboardType
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.psshare.mirror.Config
import com.psshare.mirror.MirrorPhase
import com.psshare.mirror.MirrorStatus
import com.psshare.mirror.Mode
import com.psshare.mirror.PS4Finder
import com.psshare.mirror.Resolution
import kotlinx.coroutines.launch

@OptIn(ExperimentalMaterial3Api::class)
@Composable
fun MainScreen(config: Config, status: MirrorStatus, onStart: () -> Unit, onStop: () -> Unit) {
    var themeIndex by remember { mutableIntStateOf(config.theme) }
    var animations by remember { mutableStateOf(config.animations) }
    val theme = AppTheme.of(themeIndex)

    var mode by remember { mutableStateOf(config.mode) }
    var manual by remember { mutableStateOf(config.manualAddress) }
    var relay by remember { mutableStateOf(config.relayAddress) }
    var code by remember { mutableStateOf(config.relayCode) }
    var resolution by remember { mutableStateOf(config.resolution) }
    var fps by remember { mutableIntStateOf(config.fps) }
    var quality by remember { mutableFloatStateOf(config.jpegQuality.toFloat()) }

    var searching by remember { mutableStateOf(false) }
    var found by remember { mutableStateOf(listOf<String>()) }
    var selectedHost by remember { mutableStateOf(config.lastFoundHost) }
    var searchMessage by remember { mutableStateOf<String?>(null) }
    var showThemes by remember { mutableStateOf(false) }
    var appeared by remember { mutableStateOf(false) }
    val scope = rememberCoroutineScope()

    fun search() {
        if (searching) return
        searching = true
        searchMessage = null
        scope.launch {
            val result = PS4Finder.find()
            found = result
            searching = false
            if (result.isEmpty()) {
                searchMessage = "Keine PS4 gefunden. Läuft PS-Share auf der PS4 und seid ihr im selben Netz? Sonst „Adresse“ oder „Von überall“ nutzen."
            } else if (selectedHost == null || selectedHost !in result) {
                selectedHost = result.first()
                config.lastFoundHost = result.first()
            }
        }
    }

    LaunchedEffect(Unit) {
        appeared = true
        if (mode == Mode.AUTO && selectedHost == null) search()
    }

    val live = status.phase == MirrorPhase.LIVE || status.phase == MirrorPhase.CONNECTING

    PSShareTheme(theme) {
        Box(Modifier.fillMaxSize()) {
            AnimatedBackground(theme, animations)
            AnimatedVisibility(appeared, enter = fadeIn() + slideInVertically { it / 12 }) {
                Column(
                    Modifier
                        .fillMaxSize()
                        .verticalScroll(rememberScrollState())
                        .statusBarsPadding()
                        .navigationBarsPadding()
                        .imePadding()
                        .padding(horizontal = 20.dp, vertical = 8.dp),
                    verticalArrangement = Arrangement.spacedBy(18.dp),
                ) {
                    // Kopf
                    Row(verticalAlignment = Alignment.CenterVertically) {
                        PulseLogo(theme, animations)
                        Column(Modifier.weight(1f)) {
                            Text("PS-Share", color = theme.text, fontSize = 32.sp, fontWeight = FontWeight.ExtraBold)
                            Text("Dein Handy auf der PS4", color = theme.textDim, fontSize = 14.sp)
                        }
                        Box(
                            Modifier.size(46.dp).clip(CircleShape).background(theme.card).clickable { showThemes = true },
                            contentAlignment = Alignment.Center,
                        ) { Icon(Icons.Filled.Palette, "Thema", tint = theme.text) }
                    }

                    StatusBanner(status, theme)

                    SlidingPicker(Mode.entries, mode, { it.title }, theme) {
                        mode = it
                        config.mode = it
                    }

                    AnimatedContent(
                        targetState = mode,
                        transitionSpec = { (fadeIn() + slideInHorizontally { it / 6 }) togetherWith fadeOut() },
                        label = "mode",
                    ) { m ->
                        when (m) {
                            Mode.AUTO -> GlassCard(theme, Modifier.animateContentSize()) {
                                CardTitle("Im selben WLAN", Icons.Filled.Wifi, theme)
                                Row(
                                    Modifier.fillMaxWidth().clip(RoundedCornerShape(14.dp))
                                        .background(theme.accent.copy(alpha = 0.18f)).clickable { search() }
                                        .padding(14.dp),
                                    verticalAlignment = Alignment.CenterVertically,
                                ) {
                                    Icon(Icons.Filled.Search, null, tint = theme.accent)
                                    Spacer(Modifier.width(10.dp))
                                    Text(if (searching) "Suche läuft …" else "PS4 suchen", color = theme.text,
                                        fontWeight = FontWeight.SemiBold, modifier = Modifier.weight(1f))
                                    if (searching) CircularProgressIndicator(Modifier.size(20.dp), color = theme.accent, strokeWidth = 2.dp)
                                }
                                found.forEach { ip ->
                                    Row(
                                        Modifier.fillMaxWidth().clip(RoundedCornerShape(12.dp)).clickable {
                                            selectedHost = ip
                                            config.lastFoundHost = ip
                                        }.padding(vertical = 8.dp, horizontal = 4.dp),
                                        verticalAlignment = Alignment.CenterVertically,
                                    ) {
                                        Icon(Icons.Filled.SportsEsports, null, tint = theme.accent)
                                        Spacer(Modifier.width(10.dp))
                                        Text("PS4 · $ip", color = theme.text, modifier = Modifier.weight(1f))
                                        if (ip == selectedHost) Icon(Icons.Filled.CheckCircle, null, tint = theme.accent)
                                    }
                                }
                                Hint(searchMessage ?: "Starte zuerst „PS-Share“ auf der PS4. Die Suche findet sie automatisch.", theme)
                            }
                            Mode.MANUAL -> GlassCard(theme) {
                                CardTitle("Adresse eingeben", Icons.Filled.Router, theme)
                                Field(manual, "z. B. 192.168.0.42 oder meinhaus.ddns.net:9988", theme, KeyboardType.Uri) {
                                    manual = it
                                    config.manualAddress = it
                                }
                                Hint("Für ein anderes Netz zu Hause (Repeater, Gast-WLAN) die IP vom Fernseher eintragen. Von unterwegs nur mit Portweiterleitung (TCP 9988) – einfacher ist „Von überall“.", theme)
                            }
                            Mode.REMOTE -> GlassCard(theme) {
                                CardTitle("Von überall verbinden", Icons.Filled.Language, theme)
                                Text("Code vom Fernseher", color = theme.textDim, fontSize = 12.sp)
                                Field(code, "000 000", theme, KeyboardType.Number, big = true) {
                                    code = it.filter { c -> c.isLetterOrDigit() }.take(16)
                                    config.relayCode = code
                                }
                                Text("Relay-Server", color = theme.textDim, fontSize = 12.sp)
                                Field(relay, "z. B. relay.meinserver.de", theme, KeyboardType.Uri) {
                                    relay = it
                                    config.relayAddress = it
                                }
                                Hint("Klappt auch mit mobilen Daten oder fremdem WLAN. Auf der PS4 im Menü „Fernverbindung“ einschalten und denselben Relay-Server eintragen.", theme)
                            }
                        }
                    }

                    // Bild
                    GlassCard(theme) {
                        CardTitle("Bild", Icons.Filled.Tv, theme)
                        Text("Auflösung", color = theme.textDim, fontSize = 12.sp)
                        SlidingPicker(Resolution.entries, resolution, { it.title }, theme) {
                            resolution = it
                            config.resolution = it
                        }
                        Hint(resolution.detail, theme)
                        Text("Bilder pro Sekunde", color = theme.textDim, fontSize = 12.sp)
                        SlidingPicker(Config.FPS_OPTIONS, fps, { "$it" }, theme) {
                            fps = it
                            config.fps = it
                        }
                        Row {
                            Text("Schärfe", color = theme.textDim, fontSize = 12.sp, modifier = Modifier.weight(1f))
                            Text("${quality.toInt()} %", color = theme.text, fontSize = 12.sp)
                        }
                        Slider(
                            value = quality,
                            onValueChange = { quality = it },
                            onValueChangeFinished = { config.jpegQuality = quality.toInt() },
                            valueRange = 30f..90f,
                            colors = SliderDefaults.colors(thumbColor = theme.accent, activeTrackColor = theme.accent,
                                inactiveTrackColor = theme.text.copy(alpha = 0.15f)),
                        )
                    }

                    if (live) {
                        GlowButton("Spiegeln beenden", Icons.Filled.Stop,
                            Brush.linearGradient(listOf(Color(0xFFFF4D4D), Color(0xFFFF2E8A))), Color.Red, Color.White, onStop)
                    } else {
                        GlowButton("Spiegeln starten", Icons.Filled.CastConnected, theme.gradient, theme.accent, theme.onAccent, onStart)
                    }

                    Tip(Icons.Filled.SettingsEthernet, "PS4 am besten per LAN-Kabel anschließen – das macht das Bild flüssiger.", theme)
                    Tip(Icons.Filled.VolumeOff, "Es wird nur das Bild übertragen, kein Ton.", theme)
                    Text("Made by tec-ali", color = theme.textDim, fontSize = 13.sp, fontWeight = FontWeight.SemiBold,
                        textAlign = TextAlign.Center, modifier = Modifier.fillMaxWidth().padding(top = 8.dp))
                    Spacer(Modifier.height(24.dp))
                }
            }
        }

        if (showThemes) {
            ModalBottomSheet(onDismissRequest = { showThemes = false }, containerColor = theme.top) {
                Column(Modifier.padding(horizontal = 20.dp).padding(bottom = 32.dp), verticalArrangement = Arrangement.spacedBy(14.dp)) {
                    Text("Thema", color = theme.text, fontSize = 22.sp, fontWeight = FontWeight.Bold)
                    AppTheme.entries.chunked(2).forEach { row ->
                        Row(horizontalArrangement = Arrangement.spacedBy(14.dp)) {
                            row.forEach { t ->
                                ThemeSwatch(t, t.ordinal == themeIndex, Modifier.weight(1f)) {
                                    themeIndex = t.ordinal
                                    config.theme = t.ordinal
                                }
                            }
                        }
                    }
                    Row(verticalAlignment = Alignment.CenterVertically) {
                        Column(Modifier.weight(1f)) {
                            Text("Animationen", color = theme.text, fontWeight = FontWeight.SemiBold)
                            Text("Bewegter Hintergrund und Effekte", color = theme.textDim, fontSize = 12.sp)
                        }
                        Switch(animations, {
                            animations = it
                            config.animations = it
                        }, colors = SwitchDefaults.colors(checkedTrackColor = theme.accent))
                    }
                }
            }
        }
    }
}

@Composable
private fun StatusBanner(status: MirrorStatus, theme: AppTheme) {
    AnimatedVisibility(status.phase != MirrorPhase.IDLE, enter = fadeIn() + slideInVertically(), exit = fadeOut()) {
        val color = when (status.phase) {
            MirrorPhase.LIVE -> Color(0xFF4CD98A)
            MirrorPhase.ERROR -> Color(0xFFFF5A5A)
            else -> Color(0xFFFFB347)
        }
        Row(
            Modifier.fillMaxWidth().clip(RoundedCornerShape(18.dp)).background(theme.card).padding(14.dp),
            verticalAlignment = Alignment.CenterVertically,
        ) {
            StatusDot(color)
            Spacer(Modifier.width(10.dp))
            Column(Modifier.weight(1f)) {
                Text(
                    when (status.phase) {
                        MirrorPhase.LIVE -> "Live auf der PS4"
                        MirrorPhase.ERROR -> "Fehler"
                        else -> "Verbinde …"
                    },
                    color = theme.text, fontWeight = FontWeight.Bold, fontSize = 15.sp,
                )
                Text(status.detail, color = theme.textDim, fontSize = 12.sp, maxLines = 3)
            }
            if (status.phase == MirrorPhase.LIVE && status.fps > 0) {
                Text("${status.fps.toInt()} FPS", color = theme.text, fontSize = 12.sp, fontWeight = FontWeight.Bold,
                    modifier = Modifier.clip(CircleShape).background(theme.accent.copy(alpha = 0.25f))
                        .padding(horizontal = 10.dp, vertical = 6.dp))
            }
        }
    }
}

@Composable
private fun Field(value: String, placeholder: String, theme: AppTheme, type: KeyboardType, big: Boolean = false,
                  onChange: (String) -> Unit) {
    OutlinedTextField(
        value = value,
        onValueChange = onChange,
        placeholder = {
            Text(placeholder, color = theme.textDim.copy(alpha = 0.6f), modifier = Modifier.fillMaxWidth(),
                textAlign = if (big) TextAlign.Center else TextAlign.Start, fontSize = if (big) 30.sp else 15.sp)
        },
        singleLine = true,
        keyboardOptions = KeyboardOptions(keyboardType = type, autoCorrectEnabled = false),
        textStyle = androidx.compose.ui.text.TextStyle(
            color = theme.text, fontSize = if (big) 30.sp else 16.sp,
            fontWeight = if (big) FontWeight.Bold else FontWeight.Normal,
            textAlign = if (big) TextAlign.Center else TextAlign.Start, letterSpacing = if (big) 4.sp else 0.sp,
        ),
        shape = RoundedCornerShape(14.dp),
        colors = OutlinedTextFieldDefaults.colors(
            focusedBorderColor = theme.accent, unfocusedBorderColor = theme.text.copy(alpha = 0.15f),
            cursorColor = theme.accent,
        ),
        modifier = Modifier.fillMaxWidth(),
    )
}

@Composable
private fun Hint(text: String, theme: AppTheme) {
    Text(text, color = theme.textDim, fontSize = 13.sp, lineHeight = 18.sp)
}

@Composable
private fun Tip(icon: ImageVector, text: String, theme: AppTheme) {
    Row(verticalAlignment = Alignment.Top) {
        Icon(icon, null, tint = theme.accent, modifier = Modifier.size(20.dp))
        Spacer(Modifier.width(10.dp))
        Text(text, color = theme.textDim, fontSize = 13.sp)
    }
}

@Composable
private fun ThemeSwatch(t: AppTheme, selected: Boolean, modifier: Modifier, onClick: () -> Unit) {
    Column(
        modifier
            .clip(RoundedCornerShape(20.dp))
            .background(if (t.isLight) Color(0x22000000) else Color(0x22FFFFFF))
            .border(if (selected) 3.dp else 0.dp, if (selected) t.accent else Color.Transparent, RoundedCornerShape(20.dp))
            .clickable(onClick = onClick)
            .padding(10.dp),
    ) {
        Box(
            Modifier.fillMaxWidth().height(80.dp).clip(RoundedCornerShape(14.dp))
                .background(Brush.verticalGradient(listOf(t.top, t.bottom))),
            contentAlignment = Alignment.BottomEnd,
        ) {
            Row(Modifier.padding(10.dp)) {
                Box(Modifier.size(24.dp).clip(CircleShape).background(t.accent))
                Box(Modifier.size(24.dp).clip(CircleShape).background(t.accent2).alpha(0.95f))
            }
        }
        Spacer(Modifier.height(8.dp))
        Text(t.title, fontWeight = FontWeight.SemiBold, fontSize = 14.sp,
            color = if (t.isLight) Color(0xFF0F172A) else Color.White)
    }
}
