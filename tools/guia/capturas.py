#!/usr/bin/env python3
# Alertatron by DarthPoti - imagenes de la guia a partir de capturas reales
# del panel en OBS (xvfb; ver docs/PRUEBAS.md) y del logo.
# Uso: python3 capturas.py <carpeta con capturas> <data/guia/xx>
# Copyright (C) 2026 DarthPoti
# SPDX-License-Identifier: GPL-3.0-or-later
import sys, os
from PIL import Image
src, out = sys.argv[1], sys.argv[2]
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '../..')
W, H, BG = 1120, 520, (17, 22, 29)
os.makedirs(out, exist_ok=True)

def fit(img, box=None):
    if box:
        img = img.crop(box)
    img = img.convert('RGB')
    img.thumbnail((W - 40, H - 40), Image.LANCZOS)
    c = Image.new('RGB', (W, H), BG)
    c.paste(img, ((W - img.width) // 2, (H - img.height) // 2))
    # franja gama Tron abajo
    for x in range(W):
        for y in range(H - 6, H):
            c.putpixel((x, y), (196, 59, 59) if x < W // 2 else (79, 128, 209))
    return c.quantize(256)

logo = Image.open(os.path.join(ROOT, 'assets/alertatron-social-1280x640.png'))
fit(logo).save(f'{out}/paso-1.png')
fit(logo).save(f'{out}/paso-7.png')
fit(logo).save(f'{out}/novedades.png')
fit(Image.open(f'{src}/general.png'), (200, 100, 1380, 820)).save(f'{out}/paso-2.png')
fit(Image.open(f'{src}/twitch.png'), (10, 110, 1170, 380)).save(f'{out}/paso-3.png')
fit(Image.open(f'{src}/twitch.png'), (10, 160, 1170, 690)).save(f'{out}/paso-4.png')
fit(Image.open(f'{src}/variacion.png'), (270, 170, 1170, 600)).save(f'{out}/paso-5.png')
fit(Image.open(f'{src}/dock.png'), (0, 150, 1080, 720)).save(f'{out}/paso-6.png')
print('listo', out)
