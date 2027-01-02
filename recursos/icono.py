# Dibuja el icono del programa: tres láminas apiladas (solo hace falta si quieres cambiarlo). Necesita Python con Pillow.
from PIL import Image, ImageDraw
import os
def icono(s):
    k = 8 if s <= 64 else 4; n = s * k; im = Image.new('RGBA', (n, n)); d = ImageDraw.Draw(im); small = s <= 24
    w, h, gap = (.47, .25, .22) if small else (.44, .25, .19)
    for i, col in ((2, (62, 86, 200)), (1, (214, 224, 255)), (0, None)):
        cy = n * (.5 + (i - 1) * gap); p = [(n * .5, cy - n * h), (n * (.5 + w), cy), (n * .5, cy + n * h), (n * (.5 - w), cy)]
        m = Image.new('L', (n, n)); md = ImageDraw.Draw(m); r = n * .035
        md.polygon(p, fill=255); md.line(p + p[:2], fill=255, width=int(2 * r), joint='curve')
        if i < 2:      # hueco entre láminas
            q = Image.new('L', (n, n)); qd = ImageDraw.Draw(q); qd.polygon(p, fill=255); qd.line(p + p[:2], fill=255, width=int(2 * r + n * (.10 if small else .075)), joint='curve')
            im.paste((0, 0, 0, 0), (0, 0), q)
        if col: f = Image.new('RGBA', (n, n), col + (255,))
        else:
            g = Image.linear_gradient('L').resize((n, n)); f = Image.merge('RGBA', [g.point(lambda v, a=a, b=b: int(a + (b - a) * v / 255)) for a, b in ((122, 47), (138, 98), (255, 240))] + [Image.new('L', (n, n), 255)])
        im.paste(f, (0, 0), m)
    return im.resize((s, s), Image.LANCZOS)
sizes = (16, 20, 24, 32, 40, 48, 64, 256); ims = [icono(s) for s in sizes]
os.chdir(os.path.dirname(os.path.abspath(__file__)))
ims[-1].save('fondo.ico', sizes=[(s, s) for s in sizes], append_images=ims[:-1])
