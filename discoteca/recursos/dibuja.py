"""El icono y el cartel del menú HOME: un ecualizador de puntos y un disco, dibujos propios. python3 dibuja.py"""
import pathlib
from PIL import Image, ImageDraw, ImageFilter, ImageFont
A = pathlib.Path(__file__).resolve().parent; K = 8
AZ, AZ2, MG, NA, CI = (78, 150, 244), (26, 92, 206), (236, 24, 122), (250, 118, 40), (52, 200, 240)
def fondo(w, h, a, b):
    im = Image.new("RGBA", (w, h)); d = ImageDraw.Draw(im)
    for y in range(h): d.line([(0, y), (w, y)], fill=tuple(int(u + (v - u) * y / h) for u, v in zip(a, b)) + (255,))
    return im
def puntos(d, x0, y0, paso, r, alturas, off=None, filas=8):
    for c, h in enumerate(alturas):
        col = (NA, MG, CI)[c // 2 % 3]
        for f in range(filas):
            k = col if f < h else off
            if k: x, y = x0 + c * paso, y0 - f * paso; d.ellipse([x - r, y - r, x + r, y + r], fill=k + (255,))
def nota(n, color):
    im = Image.new("RGBA", (n, n)); d = ImageDraw.Draw(im); s = lambda v: v * n / 24
    for x, y in ((6.3, 18.2), (16.6, 16.2)): d.ellipse([s(x - 3.4), s(y - 2.7), s(x + 3.4), s(y + 2.7)], fill=color)
    d.rectangle([s(7.7), s(5), s(9.7), s(18.2)], fill=color); d.rectangle([s(18), s(3), s(20), s(16.2)], fill=color)
    d.polygon([(s(7.7), s(4.4)), (s(20), s(2)), (s(20), s(6.8)), (s(7.7), s(9.2))], fill=color); return im
def sombra(im, m, x, y, f, a=110):
    s = Image.new("RGBA", im.size); s.paste((10, 30, 80, a), (x, y + f), m); im.alpha_composite(s.filter(ImageFilter.GaussianBlur(f * .8)))
def icono(t):
    n = t * K; im = fondo(n, n, AZ, AZ2); d = ImageDraw.Draw(im); p = n / 8
    d.rounded_rectangle([n * .07, n * .52, n * .93, n * .93], n * .06, fill=(34, 38, 42, 255))
    puntos(d, n * .145, n * .865, n * .089, n * .035, (2, 3, 4, 3, 2, 4, 3, 1, 2), (62, 70, 75), 4)
    q = nota(int(n * .56), (255, 255, 255, 255)); o = (int(n * .22), int(-n * .03)); sombra(im, q.split()[3], *o, int(n * .02)); im.alpha_composite(q, (o[0], max(0, o[1])))
    return im.resize((t, t), Image.LANCZOS).convert("RGB")
icono(48).save(A / "icono.png")
W, H = 1024, 512; c = Image.new("RGBA", (W, H)); m = Image.new("L", (W, H)); ImageDraw.Draw(m).rounded_rectangle([24, 40, W - 24, H - 40], 54, fill=255)
sombra(c, m, 0, 0, 12); p = fondo(W, H, AZ, AZ2); d = ImageDraw.Draw(p); d.rectangle([0, 270, W, H], fill=(30, 34, 38, 255))
puntos(d, 60, 452, 29, 11, [2, 3, 4, 5, 6, 5, 4, 3, 2, 3, 5, 6, 5, 4, 3, 2, 3, 4, 6, 5, 4, 3, 4, 5, 4, 3, 2, 3, 4, 5, 3, 2], (56, 63, 68), 6)
q = nota(190, (255, 255, 255, 255)); sombra(p, q.split()[3], 60, 62, 6); p.alpha_composite(q, (60, 62))
f = ImageFont.truetype(str(A.parent / "uikit/tools/flows/font/Nunito.ttf"), 132)
try: f.set_variation_by_axes([900])
except Exception: pass
t = Image.new("RGBA", (W, H)); ImageDraw.Draw(t).text((272, 160), "Discoteca", font=f, anchor="lm", fill=(255, 255, 255, 255)); sombra(p, t.split()[3], 0, 0, 6); p.alpha_composite(t)
c.paste(p, (0, 0), m); c.resize((256, 128), Image.LANCZOS).save(A / "cartel.png")
