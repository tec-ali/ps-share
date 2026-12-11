"""End-to-End-Test der PS4-Serverlogik (Linux-Testversion) und des Relay-Servers.

Aufruf: python3 tools/test_end_to_end.py ps4/build/psshare-linux
Benoetigt Pillow (pip install pillow).
"""

import io
import os
import subprocess
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from psshare_client import MirrorClient, probe  # noqa: E402

from PIL import Image  # noqa: E402

PORT = 19988
RELAY_PORT = 19989


def jpeg(img, quality=90):
    buf = io.BytesIO()
    img.save(buf, "JPEG", quality=quality)
    return buf.getvalue()


def landscape():
    img = Image.new("RGB", (1280, 720), (220, 20, 20))
    img.paste((20, 20, 220), (640, 0, 1280, 720))
    return img


def portrait():
    return Image.new("RGB", (390, 844), (20, 200, 40))


def read_ppm(path):
    with open(path, "rb") as f:
        data = f.read()
    parts = data.split(b"\n", 3)
    w, h = map(int, parts[1].split())
    return w, h, parts[3]


def pixel(ppm, x, y):
    w, _, px = ppm
    i = (y * w + x) * 3
    return tuple(px[i:i + 3])


def close(a, b, tol=40):
    return all(abs(p - q) <= tol for p, q in zip(a, b))


class Server:
    def __init__(self, binary, frames, extra=()):
        self.out = tempfile.mkdtemp(prefix="psshare-test-")
        self.proc = subprocess.Popen([binary, "serve", str(PORT), self.out, str(frames), *extra],
                                     stdout=subprocess.PIPE, text=True)
        self.wait_for("READY")

    def wait_for(self, prefix, timeout=15):
        end = time.time() + timeout
        while time.time() < end:
            line = self.proc.stdout.readline()
            if not line:
                break
            line = line.strip()
            print("  server:", line)
            if line.startswith(prefix):
                return line
        raise AssertionError(f"Server hat nicht '{prefix}' gemeldet")

    def frame(self):
        return read_ppm(os.path.join(self.out, "frame.ppm"))

    def finish(self):
        rest = self.proc.communicate(timeout=15)[0]
        for line in rest.strip().splitlines():
            print("  server:", line)
        assert self.proc.returncode == 0, "Server-Testlauf fehlgeschlagen"

    def kill(self):
        if self.proc.poll() is None:
            self.proc.kill()


def test_direct(binary):
    print("\n== Direkte Verbindung (WLAN) ==")
    srv = Server(binary, 3)
    try:
        assert probe("127.0.0.1", PORT), "Probe findet Server nicht"
        print("OK  Suche/Probe")

        c1 = MirrorClient("127.0.0.1", PORT)
        assert c1.version == 2, c1.version
        assert c1.requested_size == (1280, 720), c1.requested_size
        print("OK  Hello v2 + Aufloesungswunsch RES 1280 720")

        c1.keepalive()
        c1.send_jpeg(jpeg(landscape()))
        line = srv.wait_for("FRAME")
        assert "size=1280x720" in line and "connected=1" in line and "remote=0" in line
        fr = srv.frame()
        assert close(pixel(fr, 100, 540), (220, 20, 20)), pixel(fr, 100, 540)
        assert close(pixel(fr, 1800, 540), (20, 20, 220)), pixel(fr, 1800, 540)
        assert close(pixel(fr, 400, 1), (220, 20, 20)) and close(pixel(fr, 1500, 1078), (20, 20, 220))
        print("OK  Querformat, skaliert auf 1920x1080")

        c1.send_jpeg(jpeg(portrait()))
        line = srv.wait_for("FRAME")
        assert "size=390x844" in line
        fr = srv.frame()
        assert close(pixel(fr, 960, 540), (20, 200, 40)), pixel(fr, 960, 540)
        assert pixel(fr, 50, 540) == (0, 0, 0) and pixel(fr, 1870, 540) == (0, 0, 0)
        print("OK  Hochformat mit Balken")

        time.sleep(0.2)
        c2 = MirrorClient("127.0.0.1", PORT)
        c2.send_jpeg(jpeg(landscape()))
        srv.wait_for("FRAME")
        time.sleep(0.3)
        try:
            for _ in range(20):
                c1.keepalive()
                time.sleep(0.05)
            raise AssertionError("Alter Client wurde nicht getrennt")
        except OSError:
            pass
        print("OK  Neues Geraet uebernimmt, altes wird getrennt")
        c2.close()
        srv.finish()
    finally:
        srv.kill()


def test_relay(binary):
    print("\n== Fernverbindung ueber Relay ==")
    relay = subprocess.Popen([sys.executable, os.path.join(HERE, "..", "relay", "relay.py"),
                              "--host", "127.0.0.1", "--port", str(RELAY_PORT)])
    time.sleep(0.8)
    srv = None
    try:
        srv = Server(binary, 2, extra=(f"127.0.0.1:{RELAY_PORT}", "123456"))
        srv.wait_for("RELAY state=2")  # Waiting
        print("OK  PS4 beim Relay angemeldet")

        try:
            MirrorClient("127.0.0.1", RELAY_PORT, relay_code="999999")
            raise AssertionError("Falscher Code wurde akzeptiert")
        except ConnectionError as e:
            assert "NOHOST" in str(e), e
        print("OK  Falscher Code wird abgelehnt")

        c = MirrorClient("127.0.0.1", RELAY_PORT, relay_code="123456")
        assert c.version == 2 and c.requested_size == (1280, 720)
        c.send_jpeg(jpeg(landscape()))
        line = srv.wait_for("FRAME")
        assert "remote=1" in line and "size=1280x720" in line, line
        print("OK  Bild ueber Relay angekommen")

        # PS4 meldet sich nach der Kopplung sofort wieder an -> zweites Handy moeglich
        time.sleep(0.5)
        c2 = MirrorClient("127.0.0.1", RELAY_PORT, relay_code="123456")
        c2.send_jpeg(jpeg(portrait()))
        line = srv.wait_for("FRAME")
        assert "size=390x844" in line and "remote=1" in line
        print("OK  Erneute Kopplung ueber Relay")
        c.close()
        c2.close()
        srv.finish()
    finally:
        if srv:
            srv.kill()
        relay.terminate()


def main():
    binary = os.path.abspath(sys.argv[1])
    test_direct(binary)
    test_relay(binary)
    print("\nAlle Tests bestanden.")


if __name__ == "__main__":
    main()
