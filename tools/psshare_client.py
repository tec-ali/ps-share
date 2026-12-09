"""Minimaler PS-Share-Client (gleiches Protokoll wie die Handy-Apps).

Protokoll v2:
  PS4 -> Handy:  b"PSMIRROR 2\\n", danach jederzeit Zeilen wie b"RES 1280 720\\n"
  Handy -> PS4:  b"PSMF" + Laenge (uint32 big endian) + JPEG-Daten; Laenge 0 = Keepalive
Ueber ein Relay sendet das Handy vorher b"PSRELAY JOIN <code>\\n".
"""

import socket
import struct

HELLO_PREFIX = b"PSMIRROR "
HELLO_LEN = 11
DEFAULT_PORT = 9988
RELAY_PORT = 9989


class MirrorClient:
    def __init__(self, host, port=DEFAULT_PORT, timeout=5.0, relay_code=None):
        self.sock = socket.create_connection((host, port), timeout=timeout)
        self.sock.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        if relay_code is not None:
            self.sock.sendall(f"PSRELAY JOIN {relay_code}\n".encode())
        hello = self._read_exact(HELLO_LEN)
        if hello.startswith(b"ERR "):
            raise ConnectionError(f"Relay: {hello.decode(errors='replace').strip()}")
        if not hello.startswith(HELLO_PREFIX):
            raise ConnectionError(f"Kein PS-Share-Server (Antwort: {hello!r})")
        self.version = int(hello[len(HELLO_PREFIX):].strip() or b"1")
        self.requested_size = (0, 0)
        self._buf = b""
        if self.version >= 2:
            self.read_control(timeout)

    def _read_exact(self, n):
        data = b""
        while len(data) < n:
            chunk = self.sock.recv(n - len(data))
            if not chunk:
                if data.startswith(b"ERR"):
                    return data
                raise ConnectionError("Verbindung geschlossen")
            data += chunk
        return data

    def read_control(self, timeout=0.5):
        """Liest eine Steuerzeile (z. B. RES) und merkt sich den Wunsch der PS4."""
        old = self.sock.gettimeout()
        self.sock.settimeout(timeout)
        try:
            while b"\n" not in self._buf:
                chunk = self.sock.recv(256)
                if not chunk:
                    raise ConnectionError("Verbindung geschlossen")
                self._buf += chunk
        except socket.timeout:
            return None
        finally:
            self.sock.settimeout(old)
        line, self._buf = self._buf.split(b"\n", 1)
        parts = line.decode().split()
        if len(parts) == 3 and parts[0] == "RES":
            self.requested_size = (int(parts[1]), int(parts[2]))
        return line.decode()

    def send_jpeg(self, data: bytes):
        self.sock.sendall(b"PSMF" + struct.pack(">I", len(data)) + data)

    def keepalive(self):
        self.sock.sendall(b"PSMF" + struct.pack(">I", 0))

    def close(self):
        self.sock.close()


def probe(host, port=DEFAULT_PORT, timeout=1.0) -> bool:
    """True, wenn unter host:port ein PS-Share-Server laeuft."""
    try:
        with socket.create_connection((host, port), timeout=timeout) as s:
            s.settimeout(timeout)
            data = b""
            while len(data) < HELLO_LEN:
                chunk = s.recv(HELLO_LEN - len(data))
                if not chunk:
                    break
                data += chunk
            return data.startswith(HELLO_PREFIX)
    except OSError:
        return False
