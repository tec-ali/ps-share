"""Testbild vom PC an die PS4 senden – praktisch, um die PS4-App ohne iPhone zu pruefen.

    pip install pillow
    python3 tools/send_test.py 192.168.0.42          # bewegtes Testbild
    python3 tools/send_test.py 192.168.0.42 bild.jpg # eigenes Bild
    python3 tools/send_test.py --find                 # PS4 im Netz suchen (/24)
"""

import io
import socket
import sys
import time
from concurrent.futures import ThreadPoolExecutor

from psshare_client import MirrorClient, probe


def find():
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    s.connect(("10.255.255.255", 1))  # kein Paket wird gesendet, nur Route bestimmen
    own = s.getsockname()[0]
    s.close()
    prefix = own.rsplit(".", 1)[0]
    hosts = [f"{prefix}.{i}" for i in range(1, 255) if f"{prefix}.{i}" != own]
    with ThreadPoolExecutor(64) as pool:
        return [h for h, ok in zip(hosts, pool.map(probe, hosts)) if ok]


def pattern(t):
    from PIL import Image, ImageDraw

    img = Image.new("RGB", (1280, 720), (16, 24, 38))
    d = ImageDraw.Draw(img)
    bars = [(255, 255, 255), (255, 255, 0), (0, 255, 255), (0, 255, 0), (255, 0, 255), (255, 0, 0), (0, 0, 255)]
    for i, c in enumerate(bars):
        d.rectangle((i * 1280 // 7, 0, (i + 1) * 1280 // 7, 360), fill=c)
    x = int((t * 300) % 1180)
    d.ellipse((x, 450, x + 100, 550), fill=(47, 125, 246))
    d.text((40, 620), f"PS-Share Testbild  {time.strftime('%H:%M:%S')}", fill=(255, 255, 255))
    buf = io.BytesIO()
    img.save(buf, "JPEG", quality=70)
    return buf.getvalue()


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        return
    if sys.argv[1] == "--find":
        found = find()
        print("\n".join(found) if found else "Keine PS4 mit PS-Share gefunden.")
        return

    client = MirrorClient(sys.argv[1])
    print("Verbunden. Strg+C beendet.")
    if len(sys.argv) > 2:
        data = open(sys.argv[2], "rb").read()
        while True:
            client.send_jpeg(data)
            time.sleep(1)
    start = time.time()
    frames = 0
    while True:
        client.send_jpeg(pattern(time.time() - start))
        frames += 1
        if frames % 60 == 0:
            print(f"{frames / (time.time() - start):.1f} Bilder/s")
        time.sleep(1 / 30)


if __name__ == "__main__":
    main()
