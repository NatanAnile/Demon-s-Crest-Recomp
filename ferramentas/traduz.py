"""Tradutor estático 65816 -> C do Demon's Crest (US).

Entrada: a ROM, o que o decomp mediu e desmontou (dados/instrucoes.csv, tirado por exporta_decomp.py), as instruções que
os testes e as partidas descobriram depois (dados/faltas.txt) e os ganchos (dados/ganchos.txt).
Saída, em gerado/: ops.h (a semântica de cada opcode, tirada do cpu.c do LakeSnes com M/X constantes), blocoNN.c (o jogo
em C), tabela.c (endereço -> função) e resumo.json.

Cada instrução vira uma chamada com tudo constante, na mesma ordem de acessos do interpretador: por isso os dois modos
têm que dar o mesmo estado, byte a byte (dc_teste --modo compara).
"""
import csv
import json
import os
import re
import sys
from collections import defaultdict

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DADOS, GERADO = os.path.join(RAIZ, 'dados'), os.path.join(RAIZ, 'gerado')
# divisão fixa por endereço: função = 2^BITS_F bytes de ROM, arquivo = 2^BITS_A; assim uma instrução nova só recompila o arquivo dela
BITS_F, BITS_A = int(os.environ.get('BITS_F', 7)), 11

# modo de cada opcode, só pro tamanho do operando: b = 1 byte, w = 2, l = 3, m/x = depende de M/X, . = nenhum
TAM = ('bbbbbbbb.m..wwwl' 'bbbbbbbb.w..wwwl' 'wblbbbbb.m..wwwl' 'bbbbbbbb.w..wwwl'
       '.bbbwbbb.m..wwwl' 'bbbbwbbb.w..lwwl' '.bwbbbbb.m..wwwl' 'bbbbbbbb.w..wwwl'
       'bbwbbbbb.m..wwwl' 'bbbbbbbb.w..wwwl' 'xbxbbbbb.m..wwwl' 'bbbbbbbb.w..wwwl'
       'xbbbbbbb.m..wwwl' 'bbbbbbbb.w..wwwl' 'xbbbbbbb.m..wwwl' 'bbbbwbbb.w..wwwl')
IMEDIATO = {0x09, 0x29, 0x49, 0x69, 0xA9, 0xC9, 0xE9, 0xA0, 0xA2, 0xC0, 0xE0}
DESVIO = {0x10, 0x30, 0x50, 0x70, 0x90, 0xB0, 0xD0, 0xF0}
SEM_SEGUIR = {0x00, 0x02, 0x42, 0xDB}                          # BRK, COP, WDM, STP: dado lido como código
VOLTA = {0x60, 0x6B, 0x40, 0x6C, 0x7C, 0xDC, 0xFC, 0xCB, 0xDB, 0xFB, 0x00, 0x02}   # destino só se sabe rodando


def le_rom(caminho):
    rom = open(caminho, 'rb').read()
    return rom[512:] if len(rom) % 0x8000 == 512 else rom


def arq(a):
    b, lo = a >> 16, a & 0xFFFF
    return None if b in (0x7E, 0x7F) or lo < 0x8000 else (b & 0x3F) * 0x8000 + (lo & 0x7FFF)


def gera_ops(fonte):
    """ops.h: recorta do cpu.c os modos de endereçamento e os opcodes e troca M, X, banco e bytes de operando por constantes."""
    t = open(fonte, encoding='utf-8').read()
    funcs = t[t.index('// addressing modes\n\nstatic void cpu_adrImp'):t.index('static void cpu_doOpcode(Cpu* cpu, uint8_t opcode) {')]
    corpo = t[t.index('static void cpu_doOpcode(Cpu* cpu, uint8_t opcode) {'):]
    casos = re.findall(r'\n    case 0x([0-9a-f]{2}): \{ // ([^\n]*)\n(.*?)\n      break;\n    \}', corpo, re.S)
    assert len(casos) == 256, len(casos)

    def troca(s):
        s = s.replace('(Cpu* cpu', '(CTXP').replace('(cpu,', '(CTX,').replace('(cpu)', '(CTX)')
        s = s.replace('cpu->mf', 'M').replace('cpu->xf', 'XF').replace('cpu->pc', '(*pc)')
        s = re.sub(r'cpu->k(?!\s*=[^=])', 'K', s)
        return s.replace('static void', 'static __forceinline void').replace('static uint32_t', 'static __forceinline uint32_t')

    out = ['// GERADO por ferramentas/traduz.py a partir de nucleo/cpu.c (LakeSnes, licença MIT). Não editar.',
           '#pragma once', '#include "../src/ops_base.h"', '', troca(funcs)]
    for op, com, c in casos:
        out.append('static __forceinline void op_%s(CTXP) { // %s\n  cpu_readOpcode(CTX);\n%s\n}\n' % (op.upper(), com, troca(c)))
    return '\n'.join(out)


def le_nomes():
    nomes = {}
    p = os.path.join(DADOS, 'nomes.csv')
    if os.path.exists(p):
        for r in csv.reader(open(p, encoding='utf-8'), delimiter=';'):
            nomes[int(r[0], 16)] = r[1]
    return nomes


def main():
    rom = le_rom(sys.argv[1])
    os.makedirs(GERADO, exist_ok=True)
    nomes = le_nomes()

    # ---------------------------------------------------------------- 1. sementes: (endereço, m, x)
    fila, origem = [], {}

    def semente(a, m, x, de):
        o = arq(a)
        if o is not None and o < len(rom) and (a, m, x) not in origem:
            origem[a, m, x] = de
            fila.append((a, m, x))

    for r in csv.reader(open(os.path.join(DADOS, 'instrucoes.csv'), encoding='utf-8'), delimiter=';'):
        semente(int(r[0], 16), int(r[1]), int(r[2]), r[3])
    faltas = os.path.join(DADOS, 'faltas.txt')
    if os.path.exists(faltas):
        for l in open(faltas):
            if l.strip():
                a, mx = l.split()
                semente(int(a, 16), int(mx) >> 1, int(mx) & 1, 'falta')
    saida_mx = {}
    for r in list(csv.reader(open(os.path.join(DADOS, 'saida_mx.csv'), encoding='utf-8'), delimiter=';'))[1:]:
        saida_mx[int(r[0], 16), int(r[1]), int(r[2])] = r[3:5]
    ganchos = {}
    for l in open(os.path.join(DADOS, 'ganchos.txt'), encoding='utf-8'):
        l = l.split(';')[0].split()
        if l:
            ganchos[int(l[0].replace(':', ''), 16)] = l[1]

    # ---------------------------------------------------------------- 2. segue o fluxo com M/X concretos
    nos = {}                              # (a, m, x) -> (op, bytes, tamanho, seguinte ou None, alvo ou None)
    while fila:
        a, m, x = fila.pop()
        if (a, m, x) in nos:
            continue
        o, bk = arq(a), a & 0xFF0000
        op = rom[o]
        c = TAM[op]
        n = 1 + {'.': 0, 'b': 1, 'w': 2, 'l': 3, 'm': 2 - m, 'x': 2 - x}[c]
        if op in SEM_SEGUIR and origem[a, m, x] not in ('executado', 'falta'):
            continue
        by = int.from_bytes(rom[o:o + n], 'little')
        arg = by >> 8
        seg = bk | ((a + n) & 0xFFFF)
        m2, x2 = m, x
        if op == 0xC2:
            m2, x2 = m & ~(arg >> 5) & 1, x & ~(arg >> 4) & 1
        elif op == 0xE2:
            m2, x2 = m | (arg >> 5) & 1, x | (arg >> 4) & 1
        prox, alvo = (seg, m2, x2), None
        if op in DESVIO or op == 0x80:
            alvo = (bk | ((a + 2 + (arg - 256 if arg > 127 else arg)) & 0xFFFF), m, x)
            if op == 0x80:
                prox = None
        elif op == 0x82:
            alvo, prox = (bk | ((a + 3 + arg) & 0xFFFF), m, x), None
        elif op == 0x4C:
            alvo, prox = (bk | arg, m, x), None
        elif op == 0x5C:
            alvo, prox = (arg, m, x), None
        elif op in (0x20, 0x22):
            alvo, prox = (bk | arg if op == 0x20 else arg, m, x), None
            s = saida_mx.get((0x800000 | alvo[0] & 0x3FFFFF, m, x))
            if s and '?' not in s:
                semente(seg, int(s[0]), int(s[1]), 'fluxo')
        elif op in VOLTA or op in (0x44, 0x54, 0x28):
            prox = None
            if op in (0x44, 0x54):        # MVN/MVP repete nela mesma até acabar
                prox, alvo = (seg, m, x), (a, m, x)
        nos[a, m, x] = (op, by, n, prox, alvo)
        for d in (prox, alvo):
            if d:
                semente(*d, 'fluxo')

    # ---------------------------------------------------------------- 3. trechos em linha reta, agrupados em funções
    feito, trechos = set(), []
    for no in sorted(nos):
        t = []
        while no and no in nos and no not in feito and (not t or no[0] >> BITS_F == t[0][0] >> BITS_F):
            feito.add(no)
            t.append(no)
            no = nos[no][3]
        if t:
            trechos.append(t)
    funcoes, atual = [], []
    for t in trechos:
        if atual and atual[0][0] >> BITS_F != t[0][0] >> BITS_F:
            funcoes.append(atual)
            atual = []
        atual = atual + t
    if atual:
        funcoes.append(atual)

    onde = {no: (i, j) for i, f in enumerate(funcoes) for j, no in enumerate(f)}
    por_end = defaultdict(list)
    for no in nos:
        por_end[no[0]].append(no)

    # ---------------------------------------------------------------- 4. C
    rot = lambda no: 'L_%06X_%d%d' % no
    textos, nome_f = [], []
    for i, f in enumerate(funcoes):
        ini = f[0][0]
        nm = 'dc_%06X_%d%d' % f[0] + ('_' + re.sub(r'\W', '_', nomes[ini]) if ini in nomes else '')
        nome_f.append(nm)
        alvos = {d for no in f for d in [nos[no][4], nos[no][3]] if d}
        for no in f:                      # PLP pode seguir em qualquer variante
            if nos[no][0] == 0x28:
                alvos.update(por_end.get(no[0] & 0xFF0000 | (no[0] + 1) & 0xFFFF, ()))
        L = ['void %s(Cpu* cpu, Snes* snes, int entrada) {' % nm, '  uint16_t pc;', '  switch(entrada) {']

        def vai(no, folga='    '):
            if no in onde and onde[no][0] == i:
                return '%sgoto %s;' % (folga, rot(no))
            return '%sSAI(0x%06X)' % (folga, no[0])

        for j, no in enumerate(f):
            a, m, x = no
            op, by, n, prox, alvo = nos[no]
            if a in nomes:
                L.append('    // ---- %s' % nomes[a])
            L.append('    case %d:%s' % (j, ' ' + rot(no) + ':;' if no in alvos else ''))
            if a in ganchos:
                L.append('    GANCHO(0x%06X)' % a)
            L.append('    OP(%02X, %d, %d, 0x%06X, 0x%X, %d)' % (op, m, x, a, by, op in IMEDIATO))
            dep = f[j + 1] if j + 1 < len(f) else None
            if op in DESVIO or op in (0x44, 0x54):
                L.append('    if(pc == 0x%04X) { CONFERE(0x%06X) %s }' % (alvo[0] & 0xFFFF, alvo[0], vai(alvo, '')))
            elif alvo:
                if op in (0x5C, 0x22):
                    L.append('    CONFERE_K(0x%06X)' % alvo[0])
                else:
                    L.append('    CONFERE(0x%06X)' % alvo[0])
                L.append(vai(alvo))
                continue
            if op == 0x28:
                s = a & 0xFF0000 | (a + 1) & 0xFFFF
                L.append('    CONFERE(0x%06X)' % s)
                for v in sorted(por_end.get(s, ())):
                    if onde[v][0] == i:
                        L.append('    if(cpu->mf == %d && cpu->xf == %d) goto %s;' % (v[1], v[2], rot(v)))
                L.append('    SAI(0x%06X)' % s)
            elif prox is None:
                L.append('    VOLTA')
            else:
                L.append('    CONFERE(0x%06X)' % prox[0])
                if prox != dep:
                    L.append(vai(prox))
        L += ['  }', '}', '']
        textos.append('\n'.join(L))

    def grava(nome, txt):                 # só regrava o que mudou: a compilação seguinte aproveita o resto
        p = os.path.join(GERADO, nome)
        if not os.path.exists(p) or open(p, encoding='utf-8').read() != txt:
            open(p, 'w', encoding='utf-8', newline='\n').write(txt)

    # pro pacote: a lista de endereços (nenhum byte da ROM); os moldes vêm do ferramentas/moldes.py
    antes, by = 0, []
    for k in sorted(a << 2 | m << 1 | x for a, m, x in nos):
        v, antes = k - antes, k
        while v > 127:
            by.append(v & 127 | 128)
            v >>= 7
        by.append(v)
    by.append(0)
    grava('lista.c', '// GERADO por ferramentas/traduz.py. Só endereços. Não editar.\n#include "../src/modulo.h"\nconst uint8_t rt_lista[] = {\n' + '\n'.join(','.join(map(str, by[i:i + 40])) + ',' for i in range(0, len(by), 40)) + '\n};\n')

    grava('ops.h', gera_ops(os.path.join(RAIZ, 'nucleo', 'cpu.c')))
    lotes = defaultdict(list)
    for i, f in enumerate(funcoes):
        lotes['bloco_%04X.c' % (f[0][0] >> BITS_A << BITS_A - 8)].append(textos[i])
    for n, lote in lotes.items():
        grava(n, '// GERADO por ferramentas/traduz.py. Não editar.\n#include "ops.h"\n\n' + '\n'.join(lote))
    for v in os.listdir(GERADO):
        if v.startswith('bloco') and v not in lotes:
            os.remove(os.path.join(GERADO, v))
    T = ['// GERADO por ferramentas/traduz.py. Não editar.', '#include "../src/rt.h"', '']
    T += ['void %s(Cpu*, Snes*, int);' % n for n in nome_f]
    T += ['', 'const RtFuncao rt_funcoes[] = {'] + ['  %s,' % n for n in nome_f] + ['};', '']
    T += ['const RtEntrada rt_entradas[] = {']
    linha = []
    for no in sorted(onde):
        linha.append('{0x%X,%d,%d}' % (no[0] << 2 | no[1] << 1 | no[2], *onde[no]))
        if len(linha) == 8:
            T.append(','.join(linha) + ',')
            linha = []
    T += [','.join(linha + ['{0,0,0}']), '};', 'const int rt_n_entradas = %d;' % len(onde), '']
    grava('tabela.c', '\n'.join(T))
    T = ['// GERADO por ferramentas/traduz.py a partir de dados/ganchos.txt. Não editar.', '#include "../src/rt.h"', '']       # à parte: no pacote, esta fica no programa
    T += ['bool %s(Snes*);' % n for n in sorted(set(ganchos.values()))]
    T += ['const RtGancho rt_ganchos[] = {'] + ['  {0x%06X, %s},' % g for g in sorted(ganchos.items())] + ['  {0, 0}', '};', '']
    grava('ganchos_tab.c', '\n'.join(T))
    r = dict(instrucoes=len({n[0] for n in nos}), variantes=len(nos), funcoes=len(funcoes), arquivos=len(lotes),
             faltas_incorporadas=sum(v == 'falta' for v in origem.values()), bytes_c=sum(map(len, textos)))
    json.dump(r, open(os.path.join(GERADO, 'resumo.json'), 'w'), indent=1)
    print('traduzido: ' + ', '.join('%s %d' % i for i in r.items()))


if __name__ == '__main__':
    main()
