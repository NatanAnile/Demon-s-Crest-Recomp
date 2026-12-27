# -*- coding: utf-8 -*-
"""Sorteia N seeds com a lógica atual e opções variadas (3 de cada 4 no Insano) e confere as regras: nada fecha errado, no máximo 1 item por sala, os 60 itens lá, nenhum pote cedo demais. uso: insano_mede.py ROM TESTE.exe N"""
import collections
import os
import random
import re
import subprocess
import sys

sys.stdout.reconfigure(encoding='utf-8', errors='replace')
COMUM, NADA, SALAS = 30, 19, 62
QUEBRA_POTE = {1, 3, 7, 8, 26, 28, 29}               # canBreakgroundpot: Air, Buster, Demon Fire, Earth, Time, Vellum, Water
PALAVRAS = 'Somulo Hippogriff Arma Belth Ovnunu Skulla Flier Crawler Holothurion Grewon Pago Phalanx Buster Tornado Claw Earth Air Water Time Crest'.split()


def casos(n, semente):
    r = random.Random(semente)
    b = lambda p=0.5: int(r.random() < p)
    for i in range(n):
        nome, fim = ' '.join(r.sample(PALAVRAS, 5)), '%d %d %d L1' % (r.randrange(3), r.randint(4, 12), b(0.4))
        insano = i % 8 < 6
        if i % 2:
            yield 'A %d %d %d %d %d %d 0 2 %d %d 1 %d %d 0 %d %d %d 0 %s %s\t%s' % (
                r.randint(1, 5), r.randint(0, 100), 255 if insano else 127, r.choice([0, 1, 3, 5, 6]), r.choice([-1, -2]), b(), b(), b(), r.randrange(3), r.randrange(3), b(), b(), b(), ' '.join(['0'] * 30), fim, nome)
        else:
            d = r.randint(1, 5)
            yield 'S %d %d %d %d %d %d %d %s\t%s' % (3 if insano else r.randrange(3), d, r.choice([0, 1, 3, 5, 6] if d == 5 else [0, 1, 2, 3, 5, 6]), b(), b(), b(), b(), fim, nome)


def insano(c):
    p = c.split()
    return p[1] == '3' if p[0] == 'S' else int(p[3]) > 127


def modo(c):
    p = c.split()
    return ('limitado', 'clássico', 'extra', 'insano')[int(p[1])] if p[0] == 'S' else 'avançado insano' if insano(c) else 'avançado'


def main(rom, teste, n):
    semente = int(os.environ.get('SEMENTE') or 1)
    os.makedirs('build/insano', exist_ok=True)
    lista, partes = list(casos(n, semente)), min(8, os.cpu_count() or 4)
    ps = []
    for i in range(partes):
        arq = 'build/insano/casos%d.txt' % i
        open(arq, 'w', encoding='utf-8', newline='\n').write('\n'.join(lista[i::partes]) + '\n')
        ps.append((lista[i::partes], subprocess.Popen([os.path.abspath(teste), rom, '--sorteio', arq], stdout=subprocess.PIPE, text=True, encoding='utf-8')))
    potes = [int(m) for m in re.findall(r'^  \{(\d+), V_POTE', open('src/rando_dados.h', encoding='utf-8').read(), re.M)]
    por_modo = collections.Counter()
    nada, erros, por_sala, itens, esferas, quantos = collections.Counter(), [], collections.Counter(), collections.Counter(), collections.Counter(), []
    for cs, p in ps:
        linhas = p.communicate()[0].splitlines()
        if len(linhas) != len(cs):
            erros.append('o teste parou no meio: %d de %d (código %d)' % (len(linhas), len(cs), p.returncode))
        for c, l in zip(cs, linhas):
            if l.endswith('NADA'):
                nada[modo(c)] += 1
                continue
            v = [tuple(x.split(':')) for x in l.split('|')[2].split()]
            it = [int(x[0]) for x in v]
            reais = [i for i in it if i not in (COMUM, NADA)]
            if len(v) not in ((86,) if insano(c) else (60, 62)) or len(reais) != 60:
                erros.append('%d itens de verdade em vez de 60: %s' % (len(reais), c))
            por_modo[modo(c)] += 1
            if any(int(x[2]) == 0 and int(x[0]) != NADA for x in v):
                erros.append('item em lugar que não se alcança: ' + c)
            crest = int(l.split('|')[5])
            quebra = 0 if crest in QUEBRA_POTE else min(int(x[2]) for x in v if int(x[0]) in QUEBRA_POTE)
            if any(int(v[k][2]) <= quebra for k in potes):
                erros.append('pote aberto antes de haver o que quebre pote: ' + c)
            if not insano(c):
                continue
            com = [k for k in range(SALAS, 86) if it[k] != COMUM]
            quantos.append(len(com))
            por_sala.update(k - SALAS for k in com)
            itens.update(it[k] for k in com)
            esferas[max(int(x[2]) for x in v)] += 1
    print('lógica atual: %d seeds, %d erros, %d que não fecham' % (len(lista), len(erros), sum(nada.values())))
    print('  por modo (não fecham):', ', '.join('%s %d (%d)' % (m, k, nada[m]) for m, k in sorted(por_modo.items())))
    for e in erros[:5]:
        print('  RUIM', e)
    print('  salas com item: de %d a %d, média %.1f de 24' % (min(quantos), max(quantos), sum(quantos) / len(quantos)))
    print('  vezes que cada sala teve item:', ' '.join('%d' % por_sala[k] for k in range(24)))
    print('  etapas da seed:', ' '.join('%d:%d' % e for e in sorted(esferas.items())))
    sys.exit(1 if erros else 0)


if __name__ == '__main__':
    main(sys.argv[1], sys.argv[2], int(sys.argv[3]))
