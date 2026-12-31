#!/usr/bin/env python3
"""Genera src/piezas.h con las piezas de 3ds-uikit (aspecto Stock, esquema SAND): python3 genera_piezas.py > src/piezas.h"""
import pathlib, re, sys
A = pathlib.Path(__file__).resolve().parent
KIT = pathlib.Path(__file__).resolve().parents[2] / "discoteca/uikit"
sys.path.insert(0, str(KIT / "art"))
esq = re.findall(r'dict\(name="(\w+)"', (KIT / "art/schemes.py").read_text()).index("SAND")
sys.argv = [str(KIT / "art/art.py"), "--app", str(A / "piezas_gancho.py"), "--look", "stock", "--scheme", str(esq)]  # en este orden
import art
print("/* Generado por herramientas/genera_piezas.py a partir de 3ds-uikit. RGB565 y alfa. */")
print("typedef struct { short w, h, izq, arr, cap; const uint16_t *c; const uint8_t *a; } Pieza;")
for s in art.LOOK.sprites(art.sprites(), esq):
    if s.name not in ("TILE", "TILE_DOWN", "WIDE", "WIDE_DOWN", "TAB_L", "TAB_L_DOWN"): continue
    im = s.img; p = im.rgba()
    c = [(p[i] >> 3) << 11 | (p[i + 1] >> 2) << 5 | p[i + 2] >> 3 for i in range(0, len(p), 4)]
    pad = s.pad; cap = s.cap
    print(f"static const uint16_t {s.name}_c[]={{{','.join(map(str, c))}}}; static const uint8_t {s.name}_a[]={{{','.join(map(str, p[3::4]))}}};")
    print(f"static const Pieza P_{s.name}={{{im.w},{im.h},{pad[0]},{pad[1]},{cap[0]},{s.name}_c,{s.name}_a}};")
    print(s.name, im.w, im.h, pad, cap, file=sys.stderr)
