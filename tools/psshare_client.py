"""Minimaler PS-Share-Client (gleiches Protokoll wie die iPhone-App).

Protokoll: Server schickt b"PSMIRROR 1\\n"; danach sendet der Client Pakete
b"PSMF" + Laenge (uint32 big endian) + JPEG-Daten. Laenge 0 = Keepalive.
"""

import socket
import struct

HELLO = b"PSMIRROR 1\n"
DEFAULT_PORT = 9988


class MirrorClient:
    def __init__(self, host, port=DEFAULT_PORT, timeout=5.0):
        self.sock = socket.create_connection((host, port), timeout=timeout)
        self.sock.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        hello = b""
        while len(hello) < len(HELLO):
            chunk = self.sock.recv(len(HELLO) - len(hello))
            if not chunk:
                raise ConnectionError("Verbindung geschlossen, bevor Hello kam")
            hello += chunk
        if hello != HELLO:
            raise ConnectionError(f"Kein PS-Share-Server (Antwort: {hello!r})")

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
            while len(data) < len(HELLO):
                chunk = s.recv(len(HELLO) - len(data))
                if not chunk:
                    break
                data += chunk
            return data == HELLO
    except OSError:
        return False
