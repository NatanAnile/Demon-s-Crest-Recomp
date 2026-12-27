"""Transforma os ícones de 'social media icons' em src/canais.h (precisa do Pillow). Rodar só se os ícones mudarem: python ferramentas/canais.py
A tela do menu tem 256 x 224 e aparece em 4:3: o desenho vai 1/1,1667 mais estreito pra sair na proporção certa.
"""
import os

from PIL import Image

os.chdir(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
P = 'social media icons/'
L = ['// GERADO por ferramentas/canais.py a partir de "social media icons". Não editar. Cada ponto é 0xAARRGGBB.', '#pragma once', '#include <stdint.h>']
for nome, arq in (('youtube', next(f for f in os.listdir(P) if f.lower().startswith('youtube'))), ('twitch', next(f for f in os.listdir(P) if f.lower().startswith('twitch')))):
    im = Image.open(P + arq).convert('RGBA')
    im = im.crop(im.getchannel('A').getbbox())
    a = 70
    im = im.convert('RGBa').resize((round(a * im.width / im.height * (256 / 224) / (4 / 3)), a), Image.LANCZOS).convert('RGBA')
    v = ['0x%02X%02X%02X%02Xu' % (p[3], *p[:3]) if p[3] else '0' for p in (im.getpixel((x, y)) for y in range(a) for x in range(im.width))]
    L += ['enum { %s_l = %d, %s_a = %d };' % (nome, im.width, nome, a), 'static const uint32_t %s_px[] = {' % nome]
    L += [','.join(v[i:i + 16]) + ',' for i in range(0, len(v), 16)] + ['};']
    print(nome, im.size)
open('src/canais.h', 'w', encoding='utf-8', newline='\n').write('\n'.join(L) + '\n')
