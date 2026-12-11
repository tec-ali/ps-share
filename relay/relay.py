#!/usr/bin/env python3
"""PS-Share Relay-Server – verbindet Handy und PS4 auch über verschiedene Netzwerke.

Die PS4 baut eine ausgehende Verbindung zum Relay auf und wartet dort unter
einem Kopplungscode. Das Handy verbindet sich ebenfalls mit dem Relay und nennt
den Code. Das Relay leitet ab dann alle Bytes unverändert in beide Richtungen
weiter. Weder PS4 noch Handy brauchen offene Ports im Router.

Protokoll (Port 9989, Textzeilen mit \\n):
  PS4   -> Relay:  "PSRELAY HOST <code>"
  Relay -> PS4:    "OK"            danach alle 20 s "PING"
  Handy -> Relay:  "PSRELAY JOIN <code>"
  Relay -> PS4:    "GO"            ab hier rohe Weiterleitung
  Relay -> Handy:  (nichts – das Erste, was das Handy liest, ist das Hello der PS4)
  Fehler:          "ERR <grund>"   und Verbindung wird geschlossen

Start:   python3 relay.py [--port 9989]
Nur Python 3.8+, keine weiteren Pakete nötig.
"""

import argparse
import asyncio
import logging
import re
import time

CODE_RE = re.compile(r"^[A-Za-z0-9]{4,16}$")
PING_INTERVAL = 20
LINE_TIMEOUT = 15
MAX_JOINS_PER_MINUTE = 30  # pro IP, gegen Code-Raten

log = logging.getLogger("psshare-relay")


class Relay:
    def __init__(self):
        # code -> (reader, writer, ready_event, pair_future)
        self.hosts = {}
        self.join_times = {}

    async def handle(self, reader: asyncio.StreamReader, writer: asyncio.StreamWriter):
        peer = writer.get_extra_info("peername")
        ip = peer[0] if peer else "?"
        try:
            line = await asyncio.wait_for(reader.readline(), LINE_TIMEOUT)
        except (asyncio.TimeoutError, ConnectionError):
            writer.close()
            return
        parts = line.decode("ascii", "replace").strip().split()
        if len(parts) != 3 or parts[0] != "PSRELAY" or not CODE_RE.match(parts[2]):
            await self._error(writer, "PROTOCOL")
            return
        role, code = parts[1], parts[2].upper()
        if role == "HOST":
            await self._host(code, reader, writer, ip)
        elif role == "JOIN":
            await self._join(code, reader, writer, ip)
        else:
            await self._error(writer, "PROTOCOL")

    async def _host(self, code, reader, writer, ip):
        old = self.hosts.pop(code, None)
        if old:
            old["pair"].cancel()
            old["writer"].close()
        pair = asyncio.get_running_loop().create_future()
        entry = {"reader": reader, "writer": writer, "pair": pair}
        self.hosts[code] = entry
        log.info("PS4 wartet: code=%s ip=%s", code, ip)
        try:
            writer.write(b"OK\n")
            await writer.drain()
            while True:
                try:
                    phone = await asyncio.wait_for(asyncio.shield(pair), PING_INTERVAL)
                    break
                except asyncio.TimeoutError:
                    if reader.at_eof():
                        raise ConnectionError("PS4 weg")
                    writer.write(b"PING\n")
                    await writer.drain()
        except (asyncio.CancelledError, ConnectionError, OSError):
            if self.hosts.get(code) is entry:
                del self.hosts[code]
            writer.close()
            return
        if self.hosts.get(code) is entry:
            del self.hosts[code]

        p_reader, p_writer = phone
        log.info("Gekoppelt: code=%s", code)
        try:
            writer.write(b"GO\n")
            await writer.drain()
        except OSError:
            p_writer.close()
            writer.close()
            return
        await asyncio.gather(self._pipe(reader, p_writer), self._pipe(p_reader, writer))
        log.info("Getrennt: code=%s", code)

    async def _join(self, code, reader, writer, ip):
        now = time.monotonic()
        times = [t for t in self.join_times.get(ip, []) if now - t < 60]
        times.append(now)
        self.join_times[ip] = times
        if len(times) > MAX_JOINS_PER_MINUTE:
            await self._error(writer, "RATELIMIT")
            return
        entry = self.hosts.get(code)
        if not entry or entry["pair"].done():
            await self._error(writer, "NOHOST")
            return
        entry["pair"].set_result((reader, writer))
        # Die Weiterleitung übernimmt _host().

    @staticmethod
    async def _pipe(src: asyncio.StreamReader, dst: asyncio.StreamWriter):
        try:
            while True:
                data = await src.read(65536)
                if not data:
                    break
                dst.write(data)
                await dst.drain()
        except (ConnectionError, OSError):
            pass
        finally:
            dst.close()

    @staticmethod
    async def _error(writer, reason):
        try:
            writer.write(f"ERR {reason}\n".encode())
            await writer.drain()
        except OSError:
            pass
        writer.close()


async def main_async(host, port):
    relay = Relay()
    server = await asyncio.start_server(relay.handle, host, port)
    log.info("PS-Share Relay läuft auf %s:%d", host, port)
    async with server:
        await server.serve_forever()


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--host", default="0.0.0.0")
    ap.add_argument("--port", type=int, default=9989)
    args = ap.parse_args()
    logging.basicConfig(level=logging.INFO, format="%(asctime)s %(message)s")
    try:
        asyncio.run(main_async(args.host, args.port))
    except KeyboardInterrupt:
        pass


if __name__ == "__main__":
    main()
