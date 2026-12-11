package com.psshare.mirror

import java.io.IOException
import java.io.InputStream
import java.net.InetSocketAddress
import java.net.Socket
import java.nio.ByteBuffer
import java.util.concurrent.Executors
import java.util.concurrent.atomic.AtomicBoolean

/** TCP-Verbindung zur PS4 – direkt oder ueber einen Relay-Server. */
class FrameSender(
    private val host: String,
    private val port: Int,
    private val relayCode: String?,
    private val listener: Listener,
) {
    interface Listener {
        fun onConnected()
        fun onDisconnected(reason: String?)
        fun onResolution(width: Int, height: Int)
    }

    @Volatile private var socket: Socket? = null
    @Volatile var ready = false
        private set
    private val closed = AtomicBoolean(false)
    private val busy = AtomicBoolean(false)
    private val writer = Executors.newSingleThreadExecutor()

    val isBusy: Boolean get() = busy.get()

    fun connect() {
        Thread({ run() }, "psshare-net").start()
    }

    private fun run() {
        try {
            val s = Socket()
            socket = s
            s.tcpNoDelay = true
            s.connect(InetSocketAddress(host, port), 6000)
            val out = s.getOutputStream()
            val input = s.getInputStream()
            if (relayCode != null) {
                out.write("PSRELAY JOIN $relayCode\n".toByteArray(Charsets.US_ASCII))
                out.flush()
            }
            s.soTimeout = 15000
            val hello = String(readExact(input, Protocol.HELLO_LEN), Charsets.US_ASCII)
            if (hello.startsWith("ERR")) {
                throw IOException(
                    if (hello.contains("NOHOST")) "Keine PS4 mit diesem Code beim Relay. Ist die Fernverbindung auf der PS4 an?"
                    else "Relay meldet: ${hello.trim()}",
                )
            }
            if (!hello.startsWith("PSMIRROR ")) throw IOException("Dort läuft kein PS-Share")
            s.soTimeout = 0
            ready = true
            listener.onConnected()

            val reader = input.bufferedReader(Charsets.US_ASCII)
            while (true) {
                val line = reader.readLine() ?: break
                val parts = line.trim().split(" ")
                if (parts.size == 3 && parts[0] == "RES") {
                    listener.onResolution(parts[1].toIntOrNull() ?: 0, parts[2].toIntOrNull() ?: 0)
                }
            }
            throw IOException("Die PS4 hat die Verbindung beendet")
        } catch (e: Exception) {
            fail(e.message ?: e.javaClass.simpleName)
        }
    }

    private fun readExact(input: InputStream, n: Int): ByteArray {
        val buf = ByteArray(n)
        var got = 0
        while (got < n) {
            val r = input.read(buf, got, n - got)
            if (r < 0) {
                if (got >= 3 && String(buf, 0, 3, Charsets.US_ASCII) == "ERR") return buf
                throw IOException("Verbindung geschlossen")
            }
            got += r
        }
        return buf
    }

    /** Sendet ein JPEG, falls gerade nichts anderes gesendet wird. */
    fun trySend(jpeg: ByteArray): Boolean {
        val s = socket ?: return false
        if (!ready || closed.get() || !busy.compareAndSet(false, true)) return false
        writer.execute {
            try {
                val header = ByteBuffer.allocate(8).put("PSMF".toByteArray(Charsets.US_ASCII)).putInt(jpeg.size).array()
                val out = s.getOutputStream()
                out.write(header)
                out.write(jpeg)
                out.flush()
            } catch (e: Exception) {
                fail(e.message)
            } finally {
                busy.set(false)
            }
        }
        return true
    }

    private fun fail(reason: String?) {
        if (!closed.compareAndSet(false, true)) return
        ready = false
        runCatching { socket?.close() }
        writer.shutdown()
        listener.onDisconnected(reason)
    }

    fun close() {
        closed.set(true)
        ready = false
        runCatching { socket?.close() }
        writer.shutdown()
    }
}
