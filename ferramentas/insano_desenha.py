# -*- coding: utf-8 -*-
"""Modo Insano: desenha cada área com os lugares numerados (saida/insano/, só neste PC: as imagens saem da ROM).

Verde = já é lugar do randomizer; amarelo = pote novo; vermelho = cabeçada ($A0) novo; azul = Earth ($E0) novo; roxo = tiro ($C0).
uso: insano_desenha.py [AREA ...]
"""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import insano_mapa as im                          # noqa: E402
ED = im.AQUI.parent / "Demon's Rando" / 'DemonsCrest Editor'
sys.path.insert(0, str(ED))
sys.dont_write_bytecode = True
import level as lv                                # noqa: E402
import numpy as np                                # noqa: E402
from PIL import Image, ImageDraw, ImageFont       # noqa: E402

COR = {'pote': (255, 220, 0), 'a0': (255, 70, 60), 'e0': (70, 170, 255), 'c0': (200, 90, 255)}


def junta(area):
    """Um lugar por coisa que se quebra: os blocos soltos encostados ($A0 rotina 0) viram um só."""
    achado, saida = im.acha(area), []
    usados = im.do_randomizer()
    solto = {(d['x'] // 16, d['y'] // 16) for d in achado if d['tipo'] == 'a0' and d['rotina'] == 0 and not d['item']}
    while solto:
        fila, grupo = [min(solto, key=lambda b: (b[1], b[0]))], []
        solto.discard(fila[0])
        while fila:
            x, y = fila.pop()
            grupo.append((x, y))
            for v in ((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)):
                if v in solto:
                    solto.discard(v)
                    fila.append(v)
        x0, y0, x1, y1 = min(b[0] for b in grupo), min(b[1] for b in grupo), max(b[0] for b in grupo), max(b[1] for b in grupo)
        saida.append(dict(tipo='a0', caixa=(x0 * 16, y0 * 16, (x1 + 1) * 16, (y1 + 1) * 16), ja=False, item='', blocos=len(grupo)))
    for d in achado:
        if d['tipo'] == 'c0' or (d['tipo'] == 'a0' and d['rotina'] == 0 and not d['item']):
            continue
        if d['tipo'] == 'pote':
            cx = (d['x'] - 8, d['y'] - 8, d['x'] + 8, d['y'] + 8)
            ja = (area, d['x'], d['y']) in usados
        else:
            p, t = d['regiao'].split(' ')
            x, y = map(int, p.split(','))
            l, a = map(int, t.split('x'))
            cx, ja = (x, y, x + l * 16, y + a * 16), bool(d['item'])
        saida.append(dict(tipo=d['tipo'], caixa=cx, ja=ja, item=d['item'], blocos=d['blocos'], x=d['x'], y=d['y']))
    return sorted(saida, key=lambda d: (d['tipo'], d['caixa'][0], d['caixa'][1])), [d for d in achado if d['tipo'] == 'c0']


def desenha(area, pasta, amplia=2):
    rom = lv.Rom(im.ROM)
    l = lv.Level(rom, area)
    img = Image.fromarray(lv.render(l, lv.bg_tiles(rom, area), lv.bg_palette(rom, area))[..., :3]).convert('RGB')
    img = img.resize((img.width * amplia, img.height * amplia), Image.NEAREST)
    d = ImageDraw.Draw(img)
    fonte = ImageFont.truetype('arialbd.ttf', 9 * amplia)
    lugares, c0 = junta(area)
    for b in c0:
        x, y = b['x'] * amplia, b['y'] * amplia
        d.rectangle((x + 4, y + 4, x + 16 * amplia - 5, y + 16 * amplia - 5), outline=COR['c0'])
    for i, p in enumerate(lugares, 1):
        cor = (60, 255, 90) if p['ja'] else COR[p['tipo']]
        cx = [v * amplia for v in p['caixa']]
        d.rectangle(cx, outline=cor, width=amplia)
        t = str(i)
        larg = d.textlength(t, font=fonte)
        d.rectangle((cx[0], cx[1] - 11 * amplia, cx[0] + larg + 4, cx[1]), fill=(0, 0, 0))
        d.text((cx[0] + 2, cx[1] - 11 * amplia), t, fill=cor, font=fonte)
    pasta.mkdir(parents=True, exist_ok=True)
    img.save(pasta / ('area_%02d.png' % area))
    return lugares


if __name__ == '__main__':
    quais = [int(a) for a in sys.argv[1:]] or sorted(im.FASE)
    for a in quais:
        try:
            ls = desenha(a, im.AQUI / 'saida' / 'insano')
        except Exception as e:                    # área sem mapa desenhável
            print(a, 'pulada:', repr(e))
            continue
        for i, p in enumerate(ls, 1):
            print('área %d nº %d %s %s blocos=%s item=%s%s' % (a, i, p['tipo'], p['caixa'], p['blocos'], p['item'], ' JÁ' if p['ja'] else ''))
