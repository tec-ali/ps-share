package com.psshare.mirror

import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.async
import kotlinx.coroutines.awaitAll
import kotlinx.coroutines.coroutineScope
import kotlinx.coroutines.sync.Semaphore
import kotlinx.coroutines.sync.withPermit
import kotlinx.coroutines.withContext
import java.net.Inet4Address
import java.net.InetSocketAddress
import java.net.NetworkInterface
import java.net.Socket

/** Sucht PS4-Konsolen mit laufender PS-Share-App im eigenen /24-Netz. */
object PS4Finder {

    fun probe(host: String, port: Int = Protocol.PORT, timeoutMs: Int = 1200): Boolean = try {
        Socket().use { s ->
            s.connect(InetSocketAddress(host, port), timeoutMs)
            s.soTimeout = timeoutMs
            val buf = ByteArray(Protocol.HELLO_LEN)
            val input = s.getInputStream()
            var n = 0
            while (n < buf.size) {
                val r = input.read(buf, n, buf.size - n)
                if (r < 0) break
                n += r
            }
            n == buf.size && buf.copyOfRange(0, Protocol.HELLO_PREFIX.size).contentEquals(Protocol.HELLO_PREFIX)
        }
    } catch (e: Exception) {
        false
    }

    /** Eigene IPv4-Adresse und Praefixlaenge (WLAN bevorzugt). */
    private fun localIPv4(): Pair<Int, Int>? {
        var fallback: Pair<Int, Int>? = null
        val interfaces = runCatching { NetworkInterface.getNetworkInterfaces()?.toList() }.getOrNull() ?: return null
        for (nif in interfaces) {
            if (!nif.isUp || nif.isLoopback) continue
            for (ia in nif.interfaceAddresses) {
                val addr = ia.address as? Inet4Address ?: continue
                val b = addr.address
                val ip = ((b[0].toInt() and 0xFF) shl 24) or ((b[1].toInt() and 0xFF) shl 16) or
                    ((b[2].toInt() and 0xFF) shl 8) or (b[3].toInt() and 0xFF)
                val entry = ip to ia.networkPrefixLength.toInt()
                if (nif.name.startsWith("wlan") || nif.name.startsWith("eth")) return entry
                if (fallback == null && !nif.name.startsWith("rmnet") && !nif.name.startsWith("tun")) fallback = entry
            }
        }
        return fallback
    }

    private fun ipString(v: Int) = "${(v ushr 24) and 0xFF}.${(v ushr 16) and 0xFF}.${(v ushr 8) and 0xFF}.${v and 0xFF}"

    fun candidateHosts(): List<String> {
        val (ip, prefix) = localIPv4() ?: return emptyList()
        val p = if (prefix < 24) 24 else prefix
        if (p >= 31) return emptyList()
        val mask = (-1 shl (32 - p))
        val network = ip and mask
        val broadcast = network or mask.inv()
        return ((network + 1) until broadcast).filter { it != ip }.map(::ipString)
    }

    suspend fun find(): List<String> = withContext(Dispatchers.IO) {
        val semaphore = Semaphore(48)
        coroutineScope {
            candidateHosts().map { host ->
                async { semaphore.withPermit { if (probe(host)) host else null } }
            }.awaitAll().filterNotNull()
        }
    }
}
