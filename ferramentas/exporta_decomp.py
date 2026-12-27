"""Tira do decomp o que o tradutor precisa: dados/instrucoes.csv, dados/saida_mx.csv e dados/nomes.csv.

uso: python exporta_decomp.py PASTA_DO_DECOMP      (só precisa rodar de novo se as fontes do decomp mudarem)
"""
import contextlib
import csv
import io
import os
import re
import shutil
import sys

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DADOS = os.path.join(RAIZ, 'dados')
decomp = sys.argv[1]
combo = os.path.join(decomp, 'projeto', 'ferramentas', 'combo')
sys.path.insert(0, combo)
with contextlib.redirect_stdout(io.StringIO()):
    import dc_refs as R                 # regrava dc_refs.csv e dc_indiretos.csv do decomp com o mesmo conteúdo (é o desenho dele)

linhas = set()
for pc, flags in R.exec_flags.items():
    for p in flags:
        linhas.add((pc, p >> 5 & 1, p >> 4 & 1, 'executado'))
for o, d in R.insn.items():
    if d['origem'] != 'executado':
        for m, x in {(d['m8'], d['x8'])} | R.outra_chegada.get(o, set()):
            linhas.add((d['pc'], int(m), int(x), 'inferido'))
os.makedirs(DADOS, exist_ok=True)
with open(os.path.join(DADOS, 'instrucoes.csv'), 'w', encoding='utf-8', newline='') as f:
    w = csv.writer(f, delimiter=';', lineterminator='\n')
    w.writerows(('%06X' % a, m, x, o) for a, m, x, o in sorted(linhas))
shutil.copy(os.path.join(R.DADOS, 'dc_saida_mx.csv'), os.path.join(DADOS, 'saida_mx.csv'))
nomes = []
for l in open(os.path.join(decomp, 'projeto', 'descompilacao', 'demons_crest', 'nomes.txt'), encoding='utf-8'):
    m = re.match(r'([0-9A-F]{2}):([0-9A-F]{4})\s+(\S+)', l)
    if m and not m.group(3).startswith('op_'):
        nomes.append((m.group(1) + m.group(2), m.group(3)))
with open(os.path.join(DADOS, 'nomes.csv'), 'w', encoding='utf-8', newline='') as f:
    csv.writer(f, delimiter=';', lineterminator='\n').writerows(sorted(set(nomes)))
print('exportado: %d instruções com M/X, %d nomes' % (len(linhas), len(nomes)))
