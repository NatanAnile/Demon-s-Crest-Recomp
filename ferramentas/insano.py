# -*- coding: utf-8 -*-
"""Modo Insano: lê dados/insano.txt, confere cada lugar com o que a ROM tem mesmo ali e escreve src/insano_dados.h."""
import re
import sys

sys.dont_write_bytecode = True
sys.stdout.reconfigure(encoding='utf-8', errors='replace')
import insano_desenha as desenho      # noqa: E402
import insano_mapa as im              # noqa: E402

TIPO = {'pote': 'IN_POTE', 'a0': 'IN_CABECADA', 'e0': 'IN_EARTH'}


def capacidades():
    """O que um requisito pode citar: as capacidades e os itens do sorteio_dados.h."""
    t = (im.AQUI / 'src' / 'sorteio_dados.h').read_text(encoding='utf-8')
    return set(re.findall(r'\{"(can\w+)"', t)) | set(re.findall(r'"([^"]+)"', re.search(r'nome_item\[N_ITENS\] = \{(.*?)\}', t)[1])), set(re.findall(r'^  \{"([^"]+)", "', t, re.M))


def le():
    salas, erros = [], []
    sabe, lugares = capacidades()
    for n, linha in enumerate((im.AQUI / 'dados' / 'insano.txt').read_text(encoding='utf-8').splitlines(), 1):
        linha = linha.strip()
        if not linha or linha.startswith('#'):
            continue
        m = re.fullmatch(r'\[(\d+)(?:\s*=\s*([\d ]+))?\]\s*(.+)', linha)
        if m:
            area = int(m[1])
            salas.append(dict(area=area, areas=[area] + [int(a) for a in (m[2] or '').split()], lugares=[]))
            tem = {}
            for p in desenho.junta(area)[0]:
                x, y = (p['x'], p['y']) if p['tipo'] == 'pote' else p['caixa'][:2]
                tem[p['tipo'], x, y] = p
            indice = {(d['regiao']): d['rotina'] for d in im.acha(area) if d['tipo'] == 'e0'}
            continue
        try:
            onde, pt, en, req = [c.strip() for c in linha.split('|')]
            tipo, x, y = onde.split()
            p = tem[tipo, int(x), int(y)]
        except (ValueError, KeyError):
            erros.append('linha %d: não há isso na ROM: %s' % (n, linha))
            continue
        if p['ja']:
            erros.append('linha %d: já é um dos 60 lugares: %s' % (n, linha))
        if req != 'n/a':
            for t in (t.strip() for alt in req.split('/') for t in alt.split(',')):
                if not (t in sabe or re.fullmatch(r'\d+\+ HP', t) or (t.startswith('beat ') and t[5:] in lugares)):
                    erros.append('linha %d: requisito que o jogo não conhece: %r' % (n, t))
        cx = p['caixa']
        extra = 0
        if tipo == 'e0':
            extra = indice['%d,%d %dx%d' % (cx[0], cx[1], (cx[2] - cx[0]) // 16, (cx[3] - cx[1]) // 16)]
        elif tipo == 'pote':
            extra = next(i for i, ox, oy in im.objetos(salas[-1]['area']) if i & 0xFF == 0x57 and (ox, oy) == (int(x), int(y)))
            cx = (int(x), int(y), 0, 0)
        salas[-1]['lugares'].append((TIPO[tipo], cx, extra, pt, en, req))
    for s in salas:
        if not s['lugares'] or len(s['areas']) > 3:
            erros.append('sala %d sem lugar, ou com cópias demais' % s['area'])
    if erros:
        sys.exit('PAROU: dados/insano.txt\n  ' + '\n  '.join(erros))
    return salas


def main():
    salas = le()
    t = lambda s: '"%s"' % s.replace('"', '\\"')
    v = ['// GERADO por ferramentas/insano.py a partir de dados/insano.txt. Não editar: mudar lá e rodar recomp.py insano.', '// Só há posições medidas, nomes e regras: nenhum trecho da ROM.', '#pragma once',
         '#include "sorteio.h"', '', 'enum { IN_POTE, IN_CABECADA, IN_EARTH };',
         'typedef struct { uint8_t tipo; uint16_t x0, y0, x1, y1, extra; const char *nome, *ingles, *requisito; } InLugar;      // extra: o id do pote no jogo, ou o registro da Earth',
         'typedef struct { uint8_t area, fase, n_areas, areas[3]; uint16_t de, n; } InSala;                                     // de, n: quais lugares são dela', 'static const InLugar in_lugares[] = {']
    k, linhas = 0, []
    for s in salas:
        for tipo, cx, extra, pt, en, req in s['lugares']:
            v.append('  {%s, %d, %d, %d, %d, 0x%04X, %s, %s, %s},' % (tipo, *cx, extra, t(pt), t(en), t(req)))
        linhas.append('  {%d, %d, %d, {%s}, %d, %d},' % (s['area'], im.FASE[s['area']], len(s['areas']), ', '.join(map(str, s['areas'])), k, len(s['lugares'])))
        k += len(s['lugares'])
    v += ['};', 'static const InSala in_salas[N_SALAS] = {'] + linhas + ['};', '']
    n = int(re.search(r'N_SALAS = (\d+)', (im.AQUI / 'src' / 'sorteio.h').read_text(encoding='utf-8'))[1])
    if n != len(salas):
        sys.exit('PAROU: são %d salas, e o src/sorteio.h diz N_SALAS = %d' % (len(salas), n))
    arq, novo = im.AQUI / 'src' / 'insano_dados.h', '\n'.join(v)
    if not arq.exists() or arq.read_text(encoding='utf-8') != novo:
        arq.write_text(novo, encoding='utf-8', newline='\n')
        print('escrito: src/insano_dados.h')
    print('insano: %d salas, %d lugares, todos conferidos na ROM' % (len(salas), k))


if __name__ == '__main__':
    main()
