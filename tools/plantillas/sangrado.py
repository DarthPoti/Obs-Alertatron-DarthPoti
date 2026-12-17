# Alertatron by DarthPoti - "sangrado" de color antes de pasar a WebM VP9
# En los huecos transparentes el canvas deja RGB negro; al submuestrear el
# color (yuva420p) eso mancha los bordes finos de verde/amarillo. Aqui se
# rellena el RGB de los pixeles poco opacos con el color de sus vecinos
# (el alfa no se toca). Uso: python3 sangrado.py <carpeta con 0000.png...>
import sys, glob
import numpy as np
from PIL import Image, ImageFilter
for f in sorted(glob.glob(sys.argv[1] + '/*.png')):
    im = Image.open(f).convert('RGBA')
    a = np.asarray(im.getchannel('A'), dtype=np.float32) / 255.0
    rgb = np.asarray(im.convert('RGB'), dtype=np.float32)
    pre = Image.fromarray(np.clip(rgb * a[..., None], 0, 255).astype(np.uint8))
    al = Image.fromarray((a * 255).astype(np.uint8))
    bleed = np.zeros_like(rgb)
    hecho = np.zeros(a.shape + (1,), dtype=bool)
    for r in (2, 6, 16):  # primero los vecinos cercanos; luego mas lejos
        pb = np.asarray(pre.filter(ImageFilter.BoxBlur(r)), dtype=np.float32)
        ab = np.asarray(al.filter(ImageFilter.BoxBlur(r)), dtype=np.float32)[..., None] / 255.0
        ok = (ab > 0.003) & ~hecho
        bleed = np.where(ok, pb / np.maximum(ab, 0.003), bleed)
        hecho |= ok
    k = (a < 0.98)[..., None]
    out = np.where(k, bleed, rgb)
    res = np.dstack([np.clip(out, 0, 255).astype(np.uint8), (a * 255 + 0.5).astype(np.uint8)])
    Image.fromarray(res, 'RGBA').save(f)
