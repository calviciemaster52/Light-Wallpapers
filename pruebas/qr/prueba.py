# Comprueba src/qr.h con un lector de verdad. Uso: pip install zxing-cpp pillow; g++ -std=c++20 pruebas/qr/prueba.cpp -o qr; python3 pruebas/qr/prueba.py ./qr
import subprocess, sys, random, string
from PIL import Image
import zxingcpp
random.seed(7); mal = 0
textos = ["otpauth://totp/Light%20Wallpapers:ana_1?secret=JBSWY3DPEHPK3PXPJBSWY3DPEHPK3PXP&issuer=Light%20Wallpapers&algorithm=SHA1&digits=6&period=30"] + [''.join(random.choice(string.ascii_letters + string.digits + ':/?&=%') for _ in range(n)) for n in (1, 14, 15, 26, 42, 62, 84, 106, 122, 152, 180, 213, 251, 287, 331, 362, 412)]
for t in textos:
    f = subprocess.run([sys.argv[1], t], capture_output=True, text=True).stdout.split(); n = len(f); im = Image.new('L', (n + 8, n + 8), 255)
    for y in range(n):
        for x in range(n):
            if f[y][x] == '#': im.putpixel((x + 4, y + 4), 0)
    r = zxingcpp.read_barcodes(im.resize(((n + 8) * 5,) * 2, 0)); ok = len(r) == 1 and r[0].text == t; mal += not ok
    print('bien ' if ok else 'FALLA', n, len(t))
sys.exit(mal)
