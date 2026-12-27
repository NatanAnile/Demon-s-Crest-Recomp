# -*- coding: utf-8 -*-
"""Modo Insano: acha na ROM tudo que se quebra e pode guardar um item. Só lê; escreve dados/insano_mapa.csv.

uso: insano_mapa.py [--tudo]        --tudo inclui as áreas sem fase (cópias, demonstrações, telas)

Quatro sistemas, cada um com a sua rotina no jogo (nomes do decomp):
  pote  objeto $57 nas listas de objetos da área (84:C4A4)
  a0    cenário que quebra com a cabeçada (80:F30E): lista por área em $81:B513, rotina 0 = um bloco, 1 = região fixa, 2 = região em volta, 3 = só troca
  e0    cenário que quebra com a investida da Earth (80:F5D0): registros de 6 bytes em $81:B5C3
  c0    bloco que quebra com tiro (82:E641): lista por área em $81:D632; o jogo não dá nada por ele
"""
import csv
import json
import sys
from pathlib import Path

AQUI = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(AQUI.parent / 'DC_decomp' / 'projeto' / 'ferramentas' / 'combo' / 'auditoria'))
import mapa_colisao as mc          # noqa: E402

ROM, w = mc.ROM, mc.w
FASE = {**{a: 1 for a in (0, 1, 2, 3, 17)}, **{a: 2 for a in range(4, 10)}, **{a: 3 for a in range(10, 17)}, **{a: 4 for a in range(18, 24)}, **{a: 5 for a in range(24, 29)},
        **{a: 6 for a in range(29, 37)}, **{a: 7 for a in range(37, 46)}}
COPIA = {50: 14, 51: 14, 59: 27, 60: 8, 65: 8}


def o(a):
    return (a >> 16 & 0x7F) * 0x8000 + (a & 0x7FFF)


def s16(v):
    return v - 0x10000 if v & 0x8000 else v


def objetos(area, limpa=False):
    p = o(0x81C9D0 if limpa else 0x81C874) + area * 3
    p = o(w(p) | ROM[p + 2] << 16)
    return [(w(p + 1 + 6 * i), w(p + 3 + 6 * i), w(p + 5 + 6 * i)) for i in range(ROM[p])]


def escondido(area):                       # item preso a um bloco $A0: {(bloco x, bloco y): id}
    r, p = {}, o(0x810000 | w(o(0x81B477) + area * 2))
    while w(p):
        r[w(p) // 16, w(p + 2) // 16] = w(p + 4)
        p += 6
    return r


def regiao(v, bx, by):                     # (x, y, largura, altura) em blocos do que some
    r, k = v >> 12, v & 0xFFF
    if r == 1:
        p = o(0xBE0000 | w(o(0xBE897A) + k))
        d = w(p + 2)
        return ROM[p] * 16 + (d & 0x1F) // 2, ROM[p + 1] * 16 + (d >> 5), ROM[p + 6], ROM[p + 7]
    if r == 2:
        p = o(0xBE0000 | w(o(0xBE9154) + k))
        return bx + s16(w(p)) // 16, by + s16(w(p + 2)) // 16, ROM[p + 4], ROM[p + 5]
    return bx, by, 1, 1


def acha(area):
    larg, alt, atributo = mc.area(area)
    saida, a0, e0, c0 = [], [], {}, []
    guardado = escondido(area) if area < 64 else {}
    for y in range(alt):
        for x in range(larg):
            t = atributo(x, y)
            if t & 0xE0 == 0xA0:
                v = w(o(0x810000 | w(o(0x81B513) + area * 2)) + (t & 31) * 2) if area < 64 else 0
                a0.append(((x, y), v, regiao(v, x, y), guardado.get((x, y))))
            elif t & 0xE0 == 0xE0:
                e0.setdefault(t & 31, []).append((x, y))
            elif t & 0xE0 == 0xC0:
                c0.append((x, y))
    for (x, y), v, reg, item in a0:
        saida.append(dict(tipo='a0', area=area, x=x * 16, y=y * 16, rotina=v >> 12, regiao='%d,%d %dx%d' % (reg[0] * 16, reg[1] * 16, reg[2], reg[3]), item='%04X' % item if item is not None else '', blocos=1))
    for k, bl in sorted(e0.items()):
        p = o(0x810000 | w(o(0x81B5C3) + area * 2)) + k * 6
        i = ROM[p + 5]
        x0, y0 = min(b[0] for b in bl), min(b[1] for b in bl)
        saida.append(dict(tipo='e0', area=area, x=w(p), y=w(p + 2), rotina=k, regiao='%d,%d %dx%d' % (x0 * 16, y0 * 16, max(b[0] for b in bl) - x0 + 1, max(b[1] for b in bl) - y0 + 1),
                          item='%04X' % w(o(0x81B507) + i) if i else '', blocos=len(bl)))
    for x, y in c0:
        saida.append(dict(tipo='c0', area=area, x=x * 16, y=y * 16, rotina='', regiao='', item='', blocos=1))
    limpa = objetos(area, True) if area < 64 else []
    for i, x, y in objetos(area):
        if i & 0xFF == 0x57:
            sub = i >> 8 & 0x7F
            saida.append(dict(tipo='pote', area=area, x=x, y=y, rotina='na limpa' if (i, x, y) in limpa else 'só na normal', regiao='', item='%04X' % w(o(0x81D85C) + sub) if sub else '', blocos=1))
    return saida


def do_randomizer():
    """Os lugares que o randomizer já usa: potes e objetos por (área, x, y)."""
    import re
    txt = (AQUI / 'src' / 'rando_dados.h').read_text(encoding='utf-8')
    usados = set()
    for m in re.finditer(r'\{(\d+), V_(\w+), 0x\w+, (\d+), (\d+), \d+, \{([\d, ]+)\}', txt):
        if m[2] == 'POTE':
            usados |= {(int(a), int(m[3]), int(m[4])) for a in m[5].split(',')}
    return usados


def main():
    tudo, usados = '--tudo' in sys.argv, do_randomizer()
    linhas = []
    for a in range(116):
        if a not in FASE and not tudo:
            continue
        try:
            achado = acha(a)
        except IndexError:
            continue
        for d in achado:
            d['fase'] = FASE.get(a, '')
            d['ja_no_rando'] = 'sim' if d['item'] and (d['tipo'] != 'pote' or (a, d['x'], d['y']) in usados) else ''
            linhas.append(d)
    campos = ['fase', 'area', 'tipo', 'x', 'y', 'rotina', 'regiao', 'blocos', 'item', 'ja_no_rando']
    with open(AQUI / 'dados' / 'insano_mapa.csv', 'w', newline='', encoding='utf-8') as f:
        c = csv.DictWriter(f, campos)
        c.writeheader()
        c.writerows(linhas)
    for d in linhas:
        if d['tipo'] != 'c0':
            print(' '.join('%s' % d[k] if k not in ('x', 'y') else '%4d' % d[k] for k in campos))
    conta = {}
    for d in linhas:
        k = d['fase'], d['tipo'], bool(d['ja_no_rando'])
        conta[k] = conta.get(k, 0) + 1
    print(json.dumps({'%s %s %s' % (k[0], k[1], 'ja' if k[2] else 'novo'): v for k, v in sorted(conta.items(), key=str)}, indent=0))


if __name__ == '__main__':
    main()
