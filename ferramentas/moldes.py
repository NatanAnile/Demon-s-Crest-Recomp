"""Gera gerado/moldes.c: o código de máquina x64 de cada instrução do 65816 (x M/X), com buracos no lugar do endereço, dos bytes e dos destinos.

No PC da pessoa, src/monta.c copia o molde de cada instrução do jogo, preenche os buracos com o que está na ROM dela e liga um no outro: sai o jogo inteiro
em código nativo, na memória, sem compilador lá. É a técnica copy-and-patch (Xu e Kjolstad, 2021). O Clang só é usado aqui, na hora de fazer o pacote.
Os moldes vêm da mesma semântica do gerado/ops.h e não têm nada da ROM.

  python ferramentas/moldes.py clang.exe
"""
import os
import re
import struct
import subprocess
import sys

os.chdir(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, 'ferramentas')
from traduz import IMEDIATO, DESVIO, VOLTA  # noqa: E402

COND, DIN = DESVIO | {0x44, 0x54}, VOLTA | {0x28}
QUEM = ['H_END', 'H_BYTES', 'H_ALVO_PC', 'H_PROX', 'H_ALVO', 'snes_cpuBusca', 'snes_cpuRead', 'snes_cpuWrite', 'snes_cpuIdle', 'rt_gancho']      # a mesma ordem do modulo.h

F = ['''// GERADO por ferramentas/moldes.py. Não editar.
#include "ops.h"
#define N __attribute__((preserve_none))
#define SEGUE(f) __attribute__((musttail)) return f(cpu, snes)
#define SAIU __builtin_expect(PARE, 0)
extern N void H_PROX(Cpu*, Snes*), H_ALVO(Cpu*, Snes*);
#define BURACO(n) ({ uint32_t v; __asm__("movl $" #n ", %k0" : "=r"(v)); v; })
void entra(Cpu* cpu, Snes* snes, N void (*f)(Cpu*, Snes*)) { f(cpu, snes); }
N void sai(Cpu* cpu, Snes* snes) { cpu->pc = (uint16_t) BURACO(H_END); }
N void gancho(Cpu* cpu, Snes* snes) { uint32_t e = BURACO(H_END); cpu->pc = (uint16_t) e; if(rt_gancho(snes, e)) return; SEGUE(H_PROX); }
''']
for op in range(256):
    for mx in range(4):
        fim = 'cpu->pc = pc;' if op in DIN else 'if(SAIU) { cpu->pc = pc; return; } SEGUE(H_PROX);'
        if op in COND:
            fim = 'if(pc == (uint16_t) BURACO(H_ALVO_PC)) { if(SAIU) { cpu->pc = pc; return; } SEGUE(H_ALVO); } ' + fim
        F.append('N void m_%02X_%d(Cpu* cpu, Snes* snes) { uint32_t e = BURACO(H_END), b = BURACO(H_BYTES); uint16_t pc = (uint16_t) e; op_%02X(cpu, %d, %d, e >> 16, b, (uint16_t) e, %d, &pc); %s }'
                 % (op, mx, op, mx >> 1, mx & 1, op in IMEDIATO, fim))
open('gerado/moldes_fonte.c', 'w', encoding='utf-8', newline='\n').write('\n'.join(F) + '\n')
clang = os.path.abspath(sys.argv[1])
inc = os.path.join(os.path.dirname(os.path.dirname(clang)), 'lib', 'clang')
subprocess.run([clang, '--target=x86_64-w64-mingw32', '-c', '-O2', '-std=gnu11', '-ffreestanding', '-fms-extensions', '-fno-strict-aliasing', '-fwrapv', '-mno-stack-arg-probe', '-mno-sse', '-w',
                '-ffunction-sections', '-fno-asynchronous-unwind-tables', '-fno-jump-tables', '-fno-stack-protector', '-nostdinc', '-isystem', os.path.join(inc, os.listdir(inc)[0], 'include'),
                'gerado/moldes_fonte.c', '-o', 'gerado/moldes.o'], check=True)

d = open('gerado/moldes.o', 'rb').read()
maq, nsec, _, psim, nsim, topt, _ = struct.unpack_from('<HHIIIHH', d)
assert maq == 0x8664
textos = psim + 18 * nsim
nome = lambda b: d[textos + struct.unpack('<I', b[4:])[0]:].split(b'\0', 1)[0].decode() if b[:4] == b'\0\0\0\0' else b.rstrip(b'\0').decode()
simbolos, i = {}, 0
while i < nsim:
    b = d[psim + 18 * i:psim + 18 * i + 18]
    simbolos[i] = nome(b[:8])
    i += 1 + b[17]
moldes = {}
for s in range(nsec):
    h = d[20 + topt + 40 * s:][:40]
    n = h[:8].rstrip(b'\0').decode()
    if n.startswith('/'):
        n = d[textos + int(n[1:]):].split(b'\0', 1)[0].decode()
    tam, pos, prel, nrel = struct.unpack_from('<I', h, 16)[0], *struct.unpack_from('<II', h, 20), struct.unpack_from('<H', h, 32)[0]
    if not n.startswith('.text$'):
        assert not tam or n in ('.text', '.data', '.bss', '.llvm_addrsig', '.drectve', '.debug$S'), 'dados fora do código: ' + n       # um molde não pode depender de tabela
        continue
    rel = []
    for k in range(nrel):
        r, sim, tipo = struct.unpack_from('<IIH', d, prel + 10 * k)
        assert tipo in (2, 4) and not struct.unpack_from('<i', d, pos + r)[0], (n, tipo, simbolos[sim])                 # ADDR32 ou REL32, sem soma
        rel.append((r, tipo == 4, QUEM.index(simbolos[sim])))
    c = d[pos:pos + tam].rstrip(b'\x90') if n != '.text$entra' else d[pos:pos + tam]
    moldes[n[6:]] = (c, rel)
ordem = ['entra', 'sai', 'gancho'] + ['m_%02X_%d' % (op, mx) for op in range(256) for mx in range(4)]
blob, rels, tab = b'', [], []
for n in ordem:
    c, rel = moldes[n]
    tab.append('{%d,%d,%d,%d}' % (len(blob), len(c), len(rels), len(rel)))
    blob += c
    rels += rel
T = ['// GERADO por ferramentas/moldes.py. Código de máquina das instruções, com buracos; nada da ROM. Não editar.', '#include "../src/modulo.h"', 'const uint8_t rt_molde_codigo[] = {']
T += [','.join(map(str, blob[i:i + 40])) + ',' for i in range(0, len(blob), 40)]
T += ['};', 'const RtBuraco rt_buracos[] = {'] + [','.join('{%d,%d,%d}' % r for r in rels[i:i + 16]) + ',' for i in range(0, len(rels), 16)]
T += ['};', 'const RtMolde rt_moldes[] = {'] + [','.join(tab[i:i + 8]) + ',' for i in range(0, len(tab), 8)] + ['};', '']
t = '\n'.join(T)
if not os.path.exists('gerado/moldes.c') or open('gerado/moldes.c', encoding='utf-8').read() != t:
    open('gerado/moldes.c', 'w', encoding='utf-8', newline='\n').write(t)
print('moldes: %d, %d KB de código, média de %d bytes' % (len(ordem), len(blob) // 1024, len(blob) // len(ordem)))
