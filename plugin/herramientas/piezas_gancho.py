"""Gancho de 3ds-uikit: sus medidas, con baldosas a la altura del panel."""
import pathlib, re, tempfile
KIT = pathlib.Path(__file__).resolve().parents[2] / "discoteca/uikit"
t = (KIT / "include/ui_layout.h").read_text()
for n, v in (("TILE_H", 70), ("WIDE_H", 40)): t = re.sub(r"(?m)^(#define %s )\d+" % n, r"\g<1>%d" % v, t)
LAYOUT = pathlib.Path(tempfile.mkdtemp()) / "ui_layout.h"
LAYOUT.write_text(t)
STOCK_ONLY = frozenset()
def sprites(i): return []
def sheet(): return []
def main(a): return False
