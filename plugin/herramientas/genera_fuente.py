#!/usr/bin/env python3
"""Genera src/fuente.h: letras suavizadas (4 bits por pixel) de M PLUS Rounded 1c (licencia SIL OFL 1.1).
Uso: genera_fuente.py Medium.ttf Bold.ttf > src/fuente.h      (necesita Pillow)"""
import sys
from PIL import Image, ImageDraw, ImageFont
TEXTO = ''.join(chr(c) for c in range(32, 127)) + 'áéíóúñÁÉÍÓÚÑ¿¡'
JUEGOS = [('F13', 1, 13, TEXTO), ('F16', 1, 16, TEXTO), ('F20', 2, 20, '0123456789 '), ('F36', 2, 36, '0123456789: Dabcdeimnopstv')]
print('/* Generado por herramientas/genera_fuente.py. M PLUS Rounded 1c, (c) The M+ Project Authors, SIL OFL 1.1 */')
for nombre, peso, tam, letras in JUEGOS:
    f = ImageFont.truetype(sys.argv[peso], tam)
    asc = -f.getbbox('H', anchor='ls')[1]
    datos, tabla = [], []
    for c in sorted(set(letras)):
        x0, y0, x1, y1 = f.getbbox(c, anchor='ls')
        w, h = max(0, x1 - x0), max(0, y1 - y0)
        if c == ' ': w = h = 0
        tabla.append((ord(c), len(datos), w, h, x0, y0 + asc, round(f.getlength(c) * 16)))
        if w and h:
            im = Image.new('L', (w, h)); ImageDraw.Draw(im).text((-x0, -y0), c, 255, f, anchor='ls')
            p = [(v * 15 + 127) // 255 for v in im.tobytes()]
            if len(p) & 1: p.append(0)
            datos += [p[i] | p[i + 1] << 4 for i in range(0, len(p), 2)]
    print(f'static const uint8_t {nombre}_d[]={{' + ','.join(map(str, datos)) + '};')
    print(f'static const Letra {nombre}_l[]={{' + ','.join('{%d,%d,%d,%d,%d,%d,%d}' % t for t in tabla) + '};')
    print(f'static const Fuente {nombre}={{{nombre}_l,{nombre}_d,{len(tabla)},{asc}}};')
