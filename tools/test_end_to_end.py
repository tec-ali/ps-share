"""End-to-End-Test der PS4-Serverlogik mit der Linux-Testversion.

Aufruf: python3 tools/test_end_to_end.py ps4/build/psshare-linux
Benoetigt Pillow (pip install pillow).
"""

import io
import os
import subprocess
import sys
import tempfile
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from psshare_client import MirrorClient, probe  # noqa: E402

from PIL import Image  # noqa: E402

PORT = 19988


def jpeg(img, quality=90):
    buf = io.BytesIO()
    img.save(buf, "JPEG", quality=quality)
    return buf.getvalue()


def landscape():
    # links rot, rechts blau
    img = Image.new("RGB", (1280, 720), (220, 20, 20))
    img.paste((20, 20, 220), (640, 0, 1280, 720))
    return img


def portrait():
    return Image.new("RGB", (390, 844), (20, 200, 40))


def read_ppm(path):
    with open(path, "rb") as f:
        data = f.read()
    # Header "P6\n1920 1080\n255\n"
    parts = data.split(b"\n", 3)
    w, h = map(int, parts[1].split())
    return w, h, parts[3]


def pixel(ppm, x, y):
    w, _, px = ppm
    i = (y * w + x) * 3
    return tuple(px[i:i + 3])


def close(a, b, tol=40):
    return all(abs(p - q) <= tol for p, q in zip(a, b))


def wait_frame(proc, timeout=10):
    end = time.time() + timeout
    while time.time() < end:
        line = proc.stdout.readline()
        if not line:
            break
        line = line.strip()
        print("  server:", line)
        if line.startswith("FRAME"):
            return line
    raise AssertionError("Kein Bild beim Server angekommen")


def main():
    binary = os.path.abspath(sys.argv[1])
    out = tempfile.mkdtemp(prefix="psshare-test-")
    proc = subprocess.Popen([binary, str(PORT), out, "3"], stdout=subprocess.PIPE, text=True)
    try:
        for _ in range(10):
            line = proc.stdout.readline().strip()
            print("  server:", line)
            if line == "READY":
                break
        else:
            raise AssertionError("Server nicht gestartet")

        # 1) Statusbildschirm wurde gezeichnet
        st = read_ppm(os.path.join(out, "status.ppm"))
        assert st[0] == 1920 and st[1] == 1080
        assert close(pixel(st, 5, 500), (0x10, 0x18, 0x26), 2), "Hintergrund falsch"
        assert close(pixel(st, 5, 1075), (0x10, 0x18, 0x26), 2)
        print("OK  Statusbildschirm")

        # 2) Suche (Probe) findet den Server und stoert nichts
        assert probe("127.0.0.1", PORT), "Probe findet Server nicht"
        print("OK  Probe/Suche")

        # 3) Querformat-Bild fuellt den Bildschirm (16:9)
        c1 = MirrorClient("127.0.0.1", PORT)
        c1.keepalive()
        c1.send_jpeg(jpeg(landscape()))
        line = wait_frame(proc)
        assert "size=1280x720" in line and "connected=1" in line
        fr = read_ppm(os.path.join(out, "frame.ppm"))
        assert close(pixel(fr, 100, 540), (220, 20, 20)), pixel(fr, 100, 540)
        assert close(pixel(fr, 1800, 540), (20, 20, 220)), pixel(fr, 1800, 540)
        assert close(pixel(fr, 400, 1), (220, 20, 20)) and close(pixel(fr, 1500, 1078), (20, 20, 220))
        print("OK  Querformat, skaliert auf 1920x1080")

        # 4) Hochformat: zentriert mit schwarzen Balken
        c1.send_jpeg(jpeg(portrait()))
        line = wait_frame(proc)
        assert "size=390x844" in line
        fr = read_ppm(os.path.join(out, "frame.ppm"))
        assert close(pixel(fr, 960, 540), (20, 200, 40)), pixel(fr, 960, 540)
        assert pixel(fr, 50, 540) == (0, 0, 0), pixel(fr, 50, 540)
        assert pixel(fr, 1870, 540) == (0, 0, 0)
        print("OK  Hochformat mit Balken")

        # 5) Zweites Geraet uebernimmt, erstes wird getrennt
        time.sleep(0.2)
        c2 = MirrorClient("127.0.0.1", PORT)
        c2.send_jpeg(jpeg(landscape()))
        line = wait_frame(proc)
        assert "size=1280x720" in line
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

        rest = proc.communicate(timeout=10)[0]
        print("  server:", rest.strip())
        assert proc.returncode == 0
        print("\nAlle Tests bestanden.")
    finally:
        if proc.poll() is None:
            proc.kill()


if __name__ == "__main__":
    main()
