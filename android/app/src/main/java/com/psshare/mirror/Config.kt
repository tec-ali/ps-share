package com.psshare.mirror

import android.content.Context

/** Protokoll-Konstanten (identisch mit PS4-App und iPhone-App). */
object Protocol {
    const val PORT = 9988
    const val RELAY_PORT = 9989
    const val HELLO_LEN = 11
    val HELLO_PREFIX = "PSMIRROR ".toByteArray(Charsets.US_ASCII)

    /** "host" oder "host:port" -> Paar, null wenn leer. */
    fun split(address: String, defaultPort: Int): Pair<String, Int>? {
        val t = address.trim()
        if (t.isEmpty()) return null
        if (t.count { it == ':' } == 1) {
            val host = t.substringBefore(':')
            val port = t.substringAfter(':').toIntOrNull()?.takeIf { it in 1..65535 } ?: defaultPort
            return if (host.isEmpty()) null else host to port
        }
        return t to defaultPort
    }
}

enum class Mode(val title: String) { AUTO("WLAN"), MANUAL("Adresse"), REMOTE("Von überall") }

enum class Resolution(val title: String, val detail: String, val width: Int, val height: Int) {
    AUTO("Auto", "Die PS4 entscheidet (Standard 720p)", 0, 0),
    P540("540p", "960×540 – am flüssigsten", 960, 540),
    P720("720p", "1280×720 – HD", 1280, 720),
    P1080("1080p", "1920×1080 – Full HD, braucht starkes WLAN", 1920, 1080),
}

/** Einstellungen, gespeichert in SharedPreferences. */
class Config(context: Context) {
    private val p = context.applicationContext.getSharedPreferences("psshare", Context.MODE_PRIVATE)

    var mode: Mode
        get() = runCatching { Mode.valueOf(p.getString("mode", null) ?: "AUTO") }.getOrDefault(Mode.AUTO)
        set(v) = p.edit().putString("mode", v.name).apply()

    var lastFoundHost: String?
        get() = p.getString("lastFoundHost", null)?.takeIf { it.isNotBlank() }
        set(v) = p.edit().putString("lastFoundHost", v).apply()

    var manualAddress: String
        get() = p.getString("manualAddress", "") ?: ""
        set(v) = p.edit().putString("manualAddress", v).apply()

    var relayAddress: String
        get() = p.getString("relayAddress", "") ?: ""
        set(v) = p.edit().putString("relayAddress", v).apply()

    var relayCode: String
        get() = p.getString("relayCode", "") ?: ""
        set(v) = p.edit().putString("relayCode", v.filter { it.isLetterOrDigit() }).apply()

    var resolution: Resolution
        get() = runCatching { Resolution.valueOf(p.getString("resolution", null) ?: "AUTO") }.getOrDefault(Resolution.AUTO)
        set(v) = p.edit().putString("resolution", v.name).apply()

    var fps: Int
        get() = p.getInt("fps", 30).takeIf { it in FPS_OPTIONS } ?: 30
        set(v) = p.edit().putInt("fps", v).apply()

    var jpegQuality: Int
        get() = p.getInt("jpegQuality", 60).coerceIn(30, 90)
        set(v) = p.edit().putInt("jpegQuality", v.coerceIn(30, 90)).apply()

    var theme: Int
        get() = p.getInt("theme", 0)
        set(v) = p.edit().putInt("theme", v).apply()

    var animations: Boolean
        get() = p.getBoolean("animations", true)
        set(v) = p.edit().putBoolean("animations", v).apply()

    companion object {
        val FPS_OPTIONS = listOf(15, 24, 30, 60)
    }
}
