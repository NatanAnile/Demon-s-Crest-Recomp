"""Recorta a tela de pausa do próprio jogo (gravada por dc_teste --tela-de-pausa) e gera gerado/arte.h pro menu.
Peças: placa de pedra lisa, painel pra esticar em 9 partes, brasão, cursor (cetro, espelhado) e a fonte 8 x 8.
Cada pixel é 0xAARRGGBB; 0 = transparente. É derivado da ROM: não publicar. Só biblioteca padrão: roda também no Python que vai no pacote.
"""
import os
import sys

VAZIO = (0, 0, 0, 0)


def recorta(im, x0, y0, x1, y1):                             # imagem = lista de linhas de (r, g, b, a)
    return [lin[x0:x1] for lin in im[y0:y1]]


def pinta(im, cor, x0, y0, x1, y1):
    for y in range(y0, y1):
        im[y][x0:x1] = [cor] * (x1 - x0)


def main(entra, sai):
    d = open(os.path.join(entra, 'pausa.vram'), 'rb').read()
    vram, cg = d[:0x10000], [d[0x10000 + 2 * i] | d[0x10001 + 2 * i] << 8 for i in range(256)]
    cor = [tuple((c >> s & 31) * 255 // 31 for s in (0, 5, 10)) for c in cg]

    def tile(adr, bpp):
        return [[sum((vram[adr + k // 2 * 16 + y * 2 + k % 2] >> (7 - x) & 1) << k for k in range(bpp)) for x in range(8)] for y in range(8)]

    bg = [[VAZIO] * 256 for _ in range(224)]
    for n in range(32 * 28):
        e = vram[0x9000 + 2 * n] | vram[0x9000 + 2 * n + 1] << 8
        t = tile((e & 1023) * 32, 4)
        for y in range(8):
            for x in range(8):
                v = t[7 - y if e & 0x8000 else y][7 - x if e & 0x4000 else x]
                if v:
                    bg[n // 32 * 8 + y][n % 32 * 8 + x] = cor[(e >> 10 & 7) * 16 + v] + (255,)

    cinza, marrom = bg[60][147], bg[165][200]
    placa = [lin[:] for lin in bg]
    pinta(placa, cinza, 17, 17, 243, 200)                    # tira os painéis e deixa a borda da pedra
    painel = recorta(bg, 152, 145, 242, 199)
    pinta(painel, marrom, 9, 6, 53, 15)                      # tira a palavra IDENTIFY
    painel = [[VAZIO if p == cinza else p for p in lin] for lin in painel]
    brasao = recorta(bg, 152, 24, 232, 112)
    bmp = open(os.path.join(entra, 'pausa.bmp'), 'rb').read()[54:]                # 512 x 480, de cima pra baixo, B G R X
    foto = lambda x, y: tuple(bmp[((y * 2 + 17) * 512 + x * 2 + 1) * 4 + k] for k in (2, 1, 0))
    perto = lambda a, b: max(abs(i - j) for i, j in zip(a, b)) <= 10
    cursor = [[VAZIO if perto(foto(x, y), bg[y + 1][x][:3]) else foto(x, y) + (255,) for x in range(28, 52)] for y in range(20, 42)]     # o fundo do SNES sai 1 linha pra cima
    xs = [x for lin in cursor for x, p in enumerate(lin) if p[3]]
    ys = [y for y, lin in enumerate(cursor) if any(p[3] for p in lin)]
    cursor = [lin[::-1] for lin in recorta(cursor, min(xs), min(ys), max(xs) + 1, max(ys) + 1)]

    os.makedirs(os.path.dirname(sai), exist_ok=True)
    L = ['// GERADO por ferramentas/arte.py a partir da tela de pausa do jogo. Não editar, não publicar.', '#pragma once', '#include <stdint.h>']
    for nome, im in (('placa', placa), ('painel', painel), ('brasao', brasao), ('cursor', cursor)):
        v = ['0x%08Xu' % (a << 24 | r << 16 | g << 8 | b if a else 0) for lin in im for r, g, b, a in lin]
        L += ['enum { %s_l = %d, %s_a = %d };' % (nome, len(im[0]), nome, len(im)), 'static const uint32_t %s_px[] = {' % nome]
        L += [','.join(v[i:i + 16]) + ',' for i in range(0, len(v), 16)] + ['};']
    L += ['// fonte: 64 letras a partir do espaço (0x20 a 0x5F); 0 = vazio, 1 a 3 = tom', 'static const uint8_t fonte_px[64][8][8] = {']
    for c in range(0x20, 0x60):
        L.append('{' + ','.join('{' + ','.join(map(str, r)) + '}' for r in tile(0x5000 * 2 + c * 16, 2)) + '},')
    L += ['};', 'static const uint32_t fonte_cor[4] = {0, %s};' % ', '.join('0x%08Xu' % (255 << 24 | r << 16 | g << 8 | b) for r, g, b in cor[1:4]),
          'static const uint32_t marrom = 0x%08Xu;' % (255 << 24 | marrom[0] << 16 | marrom[1] << 8 | marrom[2]), '']
    open(sai, 'w', encoding='utf-8', newline='\n').write('\n'.join(L))
    print('arte do menu: placa, painel %dx%d, cursor %dx%d, fonte' % (len(painel[0]), len(painel), len(cursor[0]), len(cursor)))


if __name__ == '__main__':
    main(*sys.argv[1:3])
