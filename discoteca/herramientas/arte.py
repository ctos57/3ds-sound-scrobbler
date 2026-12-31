"""Los dibujos propios (gancho de 3ds-uikit, uikit/docs/part.md)."""
import pathlib
import art
AQ = pathlib.Path(__file__).resolve().parent
LAYOUT = AQ.parent / "uikit/include/ui_layout.h"
STOCK_ONLY = frozenset()
def simbolo(nombre, icono, n, color, ancho):
    return art.Sprite(nombre, art.symbol(art.tabler(icono), n, art.rgb(color), ancho), (0, 0, 0, 1))
def liso(nombre, icono, n, color, ancho):
    return art.Sprite(nombre, art.symbol(art.tabler(icono), n, art.rgb(color), ancho, light=False))
def sprites(indice):
    g = 0x6F685C
    s = [simbolo("M_" + a.upper(), i, 44, g, 1.7) for a, i in (("busca", "search"), ("escuchas", "history"), ("barras", "barras"), ("para_ti", "corazon"), ("baja", "download"))]
    s += [simbolo("B_" + a.upper(), i, 24, g, 2.0) for a, i in (("disco", "disco"), ("persona", "persona"), ("nota", "music"), ("lista", "corazon"))]
    s += [liso("G_NOTA", "music", 72, 0xB9C4CE, 1.4), liso("G_PERSONA", "persona", 72, 0xB9C4CE, 1.4), liso("G_DISCO", "disco", 72, 0xB9C4CE, 1.4), liso("G_LISTA", "corazon", 72, 0xB9C4CE, 1.4)]
    s += [liso("T_NOTA", "music", 18, 0xFFFFFF, 2.4), liso("R_BIEN", "check", 16, 0x2A74DE, 3.2), liso("R_BAJA", "download", 16, 0x2A74DE, 2.6), liso("R_MAL", "alert-triangle", 16, 0xC4281C, 2.4)]
    p = art.Image(6, 6)                 # un punto del ecualizador, blanco: se tiñe al dibujarlo
    d = art.sd_circle(2.5, 2.5, 2.45)
    p.paint(lambda x, y: (art.cover(d(x, y)), (255.0, 255.0, 255.0)))
    return s + [art.Sprite("PUNTO", p)]
def sheet(): return []
def main(args): return False
