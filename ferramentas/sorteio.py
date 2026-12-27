"""Randomizer: tabelas do DCOR em C, e a prova de que o sorteio do recomp dá as mesmas seeds.

  sorteio.py tabelas PASTA_DCOR ROM                escreve src/sorteio_dados.h (lugares, requisitos, gráficos medidos)
  sorteio.py par PASTA_DCOR ROM TESTE.exe N        N seeds: gera a ROM com o DCOR e roda cada trecho mudado nela e no recomp, com a mesma RAM
  sorteio.py confere PASTA_DCOR ROM TESTE.exe N    N seeds com opções sorteadas, no Python do DCOR e no C: item, id, esfera, preço, VRAM e paleta

A pasta do DCOR é de outro projeto: aqui só se lê (nem o __pycache__ é criado lá).
"""
import concurrent.futures as cf
import json
import os
import random
import re
import subprocess
import sys
import tempfile
import time
from collections import Counter

sys.dont_write_bytecode = True
sys.stdout.reconfigure(encoding='utf-8', errors='replace', line_buffering=True)

ITENS = sorted(['20G', 'Air Crest', 'Armor', 'Buster', 'Claw', 'Crown', 'Death', 'Demon Fire', 'Earth Crest', 'Elixir', 'Fang', 'Fire Crest', 'Ginseng', 'HP', 'Hand', 'Herb', 'Hold', 'Imp',
                'Mercury', 'Nada', 'Potion', 'Recarga', 'Shadow', 'Shock', 'Skull', 'Sulfur', 'Time Crest', 'Tornado', 'Vellum', 'Water Crest'])       # a ordem do enum do sorteio.h
MODOS, OBJETIVOS = ('limitado', 'classico', 'extra'), ('vellum', 'bosses', 'crests', 'hp', 'rando')


def abre(dcor):
    sys.path.insert(0, os.path.join(dcor, 'data'))
    import dcor_gui
    import insanity_gfx
    import insanity_rando
    import insanity_rom
    return dcor_gui, insanity_rando, insanity_rom, insanity_gfx


def tabelas(dcor, rom):
    D, R, M, G = abre(dcor)
    van = D.read_vanilla(rom)
    import pal_usage
    s = lambda t: '"%s"' % t
    fase = lambda a: R.STAGE_NO[R.stage(a)]
    locs = R.LOCATIONS + R.SHOP_SLOTS
    nomes = {n.lower(): n for n in ITENS} | {k: v for k, v in R.ITEM_ALIASES.items()}

    def req(t):                                      # os nomes dos itens como no jogo; o resto do texto fica igual
        if t.lower().startswith('n/a'):
            return 'n/a'
        alts = []
        for alt in t.split('/'):
            ts = []
            for x in (x.strip() for x in alt.split(',')):
                m = re.fullmatch(r'(\d+)\s*\+?\s*hp', x.lower())
                if m:
                    x = m.group(1) + '+ HP'
                elif x.lower() in nomes:
                    x = nomes[x.lower()]
                elif x.lower() in R.CAN:
                    x = next(c for c in R.CAN if c == x.lower())
                elif not x.startswith('beat '):
                    sys.exit('PAROU: requisito que o C não lê: %r em %r' % (x, t))
                ts.append(x)
            alts.append(', '.join(ts))
        return ' / '.join(alts)
    area = lambda a: int(a.split('-')[0].rstrip('?'))
    quem = {'L_TRIO': 'Trio the Pago', 'L_SOMULO': 'Somulo (cabeça)', 'L_HIPPO1': 'Hippogriff 1', 'L_ARMA1': 'Arma 1', 'L_OVNUNU': 'Ovnunu', 'L_BELTH': 'Belth', 'L_SKULLA': 'Skulla',
            'L_FLAMELORD': 'Flame Lord', 'L_FLIER1': 'Flier 1', 'L_HIPPO2': 'Hippogriff 2', 'L_ARMA2': 'Arma 2', 'L_HOLOTHURION': 'Holothurion', 'L_CRAWLER': 'Crawler', 'L_GREWON': 'Grewon',
            'L_FLIER2': 'Flier 2', 'L_ARMA3': 'Arma 3', 'L_SINO': 'Sino HP 10', 'L_FANG': 'Fang'}
    indice = {l[0]: i for i, l in enumerate(locs)}
    o = ['// GERADO por ferramentas/sorteio.py a partir do DCOR %s (Natan Anile). Não editar: mudar lá e rodar recomp.py sorteio --tabelas.' % D.VERSION,
         '// Só há nomes, regras, endereços e medidas: nenhum trecho da ROM.', '#pragma once', '#include "sorteio.h"', '']
    o += ['enum { ' + ', '.join('%s = %d' % (k, indice[v]) for k, v in quem.items()) + ' };', '']
    o += ['static const char* const nome_item[N_ITENS] = {' + ', '.join(map(s, ITENS)) + '};']
    o += ['static const char* const nome_item_en[N_ITENS] = {' + ', '.join(s(R.en(i)) for i in ITENS) + '};']
    ids = lambda n: M.FILLER_IDS[n] if n in M.FILLER_IDS else M.VANILLA_IDS[n][0]
    o += ['static const uint16_t id_item[N_ITENS] = {' + ', '.join('0x%04X' % ids(i) for i in ITENS) + '};      // HP, Vellum e Potion têm vários: este é o primeiro', '']
    o += ['typedef struct { const char *nome, *requisito; uint8_t piso; bool cabecada; } Capacidade;      // piso = nível de lógica a partir do qual vale', 'static const Capacidade capacidades[] = {']
    o += ['  {%s, %s, %d, %s},' % (s(k), s(req(v)), R.CAN_FLOOR.get(k, 1), 'true' if k == 'canheadbutt' else 'false') for k, v in R.CAN.items()]
    o += ['};', 'enum { N_CAPACIDADES = sizeof capacidades / sizeof *capacidades };', '']
    o += ['typedef struct { const char *nome, *ingles; uint8_t area, fase, item; bool pote; const char* requisito; } LugarItem;      // item = o do jogo original',
          'static const LugarItem lugares[MAX_LUGARES] = {']
    o += ['  {%s, %s, %d, %d, %d, %s, %s},' % (s(n), s(R.en(n)), area(a), fase(a), ITENS.index(it), 'true' if n in R.POTS else 'false', s(req(r))) for n, a, _, it, r in locs]
    o += ['};', '']
    o += ['typedef struct { uint8_t lugar; uint16_t original; bool chefe, meio; uint8_t n, areas[3]; } GfxLugar;      // original = conjunto de tiles do item que ficava ali (0 = HP, 20G, recarga)',
          'static const GfxLugar gfx_lugares[MAX_LUGARES] = {']
    for i, l in enumerate(locs):
        areas, lista, item, chefe = G.GFX_INFO[l[0]]
        orig = 0 if item == 'Hp' else G.VANILLA_SET.get(item, 0xF4 if 'Crest' in item else 0xFC)
        o.append('  {%d, 0x%03X, %s, %s, %d, {%s}},' % (i, orig, 'true' if chefe else 'false', 'true' if lista == 'MidStage' else 'false', len(areas), ', '.join(map(str, areas))))
    o += ['};', '', 'static const uint16_t cores_area[116][5] = {      // índices de cor que os sprites de cada área desenham, por slot de paleta (1 a 5)']
    linha = lambda a: '{' + ', '.join('0x%04X' % pal_usage.USED.get(a, {}).get(k, 0) for k in range(1, 6)) + '}'
    o += ['  ' + ', '.join(linha(a) for a in range(i, min(i + 4, 116))) + ',' for i in range(0, 116, 4)]
    o += ['};', '', 'static const char* const palavras[] = {' + ', '.join(map(s, D.WORDS)) + '};', 'enum { N_PALAVRAS = sizeof palavras / sizeof *palavras };', '']
    grava_h('src/sorteio_dados.h', o)
    v = ['// GERADO por ferramentas/sorteio.py a partir do DCOR %s (Natan Anile). Não editar.' % D.VERSION, '// Onde o jogo guarda cada item: endereços e posições medidos, nenhum trecho da ROM. Na ordem em que os potes ganham subtipo.', '#pragma once',
         '#include "sorteio.h"', '', 'enum { V_CODIGO, V_OBJETO, V_POTE, V_TABELA, V_SINO };', 'typedef struct { uint8_t lugar, tipo; uint16_t original, x, y; uint8_t n, areas[3]; uint32_t end; } Vaga_;', 'static const Vaga_ vagas_item[] = {']
    for nome, spec in M.SLOTS.items():
        k, i = spec[0], indice[nome]
        if k == 'obj':
            l = (i, 'V_OBJETO', spec[3], spec[1], spec[2], [], 0)
        elif k == 'pot':
            l = (i, 'V_POTE', spec[4], spec[2], spec[3], spec[1], 0)
        elif k == 'bell':
            l = (i, 'V_SINO', spec[2], 0, 0, [], 0)
        elif k == 'word' and spec[1][0] >> 16 == 0x81:
            assert len(spec[1]) == 1
            l = (i, 'V_TABELA', spec[2], 0, 0, [], spec[1][0])
        else:                                        # Hippogriff 2: recarga, não mexe no quica; Grewon: a Demon Fire
            l = (i, 'V_CODIGO', {'hippo': 0x0623, 'grewon': 0x0648}.get(k) or spec[-1], 0, 0, [], 0)
        v.append('  {%d, %s, 0x%04X, %d, %d, %d, {%s}, 0x%06X},      // %s' % (l[0], l[1], l[2], l[3], l[4], len(l[5]), ', '.join(map(str, l[5])) or '0', l[6], nome))
    v += ['};', 'enum { N_VAGAS = sizeof vagas_item / sizeof *vagas_item };', '']
    v += ['static const char* const nome_loja[N_ITENS] = {' + ', '.join(s(M.SHOP_LABEL.get(i, '')) for i in ITENS) + '};      // como o item aparece na lista da loja (até 7 letras)', '']
    v += mapas(D, M, van)
    grava_h('src/rando_dados.h', v)
    textos(D)


def textos(D):
    """src/rando_textos.h: os nomes e as explicações das opções, em português e em inglês, como estão no DCOR."""
    c = lambda s: '"%s"' % s.replace('\\', '\\\\').replace('"', '\\"').replace('\n', '\\n')
    par = lambda f: '{%s, %s}' % (c(f(D.TEXTS['pt'])), c(f(D.TEXTS['en'])))
    v = ['// GERADO por ferramentas/sorteio.py a partir do DCOR %s (Natan Anile). Não editar: mudar lá e rodar recomp.py sorteio --tabelas.' % D.VERSION, '#pragma once', '']
    um = lambda n, f: v.append('static const char* const %s[2] = %s;' % (n, par(f)))
    varios = lambda n, fs: v.extend(['static const char* const %s[%d][2] = {' % (n, len(fs))] + ['  %s,' % par(f) for f in fs] + ['};'])
    for n in ('tab_simple', 'tab_adv', 'diff', 'go', 'mode', 'extras', 'seed', 'seed_ph', 'roll', 'on', 'off', 'soon', 'no_d5', 'locked_removal', 'locked_crests', 'locked_anti', 'locked_key', 'fixed_crests', 'early_none', 'summary'):
        um('t_' + n, lambda t, n=n: t[n])
    varios('t_modos', [lambda t, i=i: t['modes'][i] for i in range(4)])
    varios('t_modos_desc', [lambda t, i=i: t['mode_desc'][i] for i in range(4)])
    varios('t_dif_desc', [lambda t, i=i: t['diff_desc'][i] for i in range(1, 6)])
    varios('t_objetivos', [lambda t, k=k: t['go_names'][k] for k in D.GO_KEYS])
    varios('t_objetivos_desc', [lambda t, k=k: t['go_desc'][k] for k in D.GO_KEYS])
    varios('t_extra', [lambda t, k=k: t[k] for k in ('anti', 'skip', 'x_crest', 'x_head')])
    varios('t_extra_desc', [lambda t, k=k: t[k + '_desc'] for k in ('anti', 'skip', 'x_crest', 'x_head')])
    varios('t_pool', [lambda t, k=k: t['pool_names'][k] for k in D.POOL_KEYS + ('rando',)])
    campos = ['preset', 'diff', 'level', 'access', 'goal', 'starter', 'head', 'somulo', 'anti', 'pool', 'density', 'removal', 'hp', 'early', 'shop', 'value', 'pace', 'placement', 'prio_strength', 'prio', 'prog']
    v.append('enum { %s, N_CAMPOS };      // campos da guia Avançado' % ', '.join('F_' + k.upper() for k in campos))
    varios('t_campo', [lambda t, k=k: t['adv_names'][k] for k in campos])
    varios('t_campo_desc', [lambda t, k=k: t['adv_desc'].get(k, '') for k in campos])
    valores = sorted(D.TEXTS['pt']['adv_values'])
    v.append('enum { %s };' % ', '.join('V_' + k.upper() for k in valores))
    varios('t_valor', [lambda t, k=k: t['adv_values'][k] for k in valores])
    varios('t_preco', [lambda t, k=k: t['value_names'][k] for k in ('cheap', 'moderate', 'expensive', 'insane')])
    grava_h('src/rando_textos.h', v + [''])


def mapas(D, M, van):
    """Os mapas do anti-softlock (feitos pelo Neitan no editor), como os bytes que mudam na ROM. Só o que muda entra."""
    v = ['', '// Mapas do anti-softlock: áreas 27 e 59 sempre; 29 e 38 junto quando Air e Tornado estão fora do jogo', 'typedef struct { uint32_t end; uint8_t valor; } MapaByte;']
    for nome, areas in (('mapa_anti', [27, 59]), ('mapa_anti_garra', [27, 59, 29, 38])):
        d = bytearray(van)
        M.apply_map_patches(d, areas)
        dif = ['{0x%06X, 0x%02X}' % (0x808000 | (i >> 15) << 16 | i & 0x7FFF, d[i]) for i in range(len(van)) if d[i] != van[i] and not 0x7FDC <= i < 0x7FE0]        # menos a soma do cabeçalho
        v += ['static const MapaByte %s[%d] = {' % (nome, len(dif))] + ['  ' + ', '.join(dif[i:i + 9]) + ',' for i in range(0, len(dif), 9)] + ['};']
    return v + ['']


def grava_h(arq, linhas):
    novo = '\n'.join(linhas)
    if not os.path.exists(arq) or open(arq, encoding='utf-8').read() != novo:
        open(arq, 'w', encoding='utf-8', newline='\n').write(novo)
        print('escrito:', arq)


def caso(D, R, k, r):
    """Opções sorteadas: metade na guia Simples, metade na Avançado. Devolve (nome, linha pro C, função que monta a Logic do DCOR)."""
    nome = D.seed_name(r) if r.random() < 0.9 else r.choice(['Live de Sexta', 'ação e Reação', 'x', 'ÉPICO  çá', 'Seed %d' % r.randrange(10 ** 6), 'a' * 60 + ' b'])
    b = lambda p=0.5: int(r.random() < p)
    if k % 2 == 0:
        dif = r.randint(1, 5)
        modo, obj, anti, pulo, crest, cab = r.randrange(3), r.choice([0, 1, 3] if dif == 5 else [0, 1, 2, 3]), b(), b(), b(), b()
        return nome, 'S %d %d %d %d %d %d %d' % (modo, dif, obj, anti, pulo, crest, cab), ('S', modo, dif, obj, anti, pulo, crest, cab)
    pega = lambda campo: r.choice(D.ADV_CHOICES[campo])
    a = {'preset': 'custom', 'pool': sorted(r.sample(D.POOL_CLASSIC_EXTRA, r.choice([7, 7, 7, 6, 5, 4, 3, 2, 1])), key=D.POOL_KEYS.index), 'pool_rando': r.random() < 0.2, 'density': r.randint(0, 100)}
    for c in D.ADV_CHOICES:
        a[c] = pega(c)
    a['prio'] = {i: r.choice(['early', 'late']) for i in r.sample(R.PRIO_ITEMS, r.choice([0, 0, 1, 3, 6]))}
    a['early'] = [i for i in R.EARLY_ITEMS if r.random() < r.choice([0, 0.3])]
    if a['removal'] != 'none' and a['goal'] == 'crests':
        a['goal'] = 'vellum'
    if D.adv_needs_crests(a) and 'crests' not in a['pool']:
        a['pool'] = ['crests'] + a['pool']
    return nome, caso_linha(D, R, a), ('A', a)


def caso_linha(D, R, a):
    """As opções do Avançado do DCOR como a linha do C (sorteio_escreve_avancado)."""
    ix = lambda c, v: v.index(a[c])
    cats = sum(1 << D.POOL_CLASSIC_EXTRA.index(p) for p in a['pool'])
    crest = {'vanilla': -1, 'rando': -2, 'earth': ITENS.index('Earth Crest'), 'buster': ITENS.index('Buster'), 'claw': ITENS.index('Claw')}[a['starter']]
    v = [int(a['level']), a['density'], cats, OBJETIVOS.index(a['goal']), crest, ix('access', ['all', 'vanilla', 'rando']), {'none': 0, '2': 2, '3': 3, '4': 4, 'rando': 5}[a['removal']],
         ix('hp', ['sparse', 'medium', 'full', 'rando']), ix('head', ['no', 'yes', 'rando']), ix('shop', ['no', 'yes', 'rando']), ix('value', list(R.SHOP_TIERS) + ['rando']),
         ix('pace', ['slow', 'uniform', 'fast']), ix('placement', ['neutral', 'forced', 'local']), int(a['pool_rando']), int(a['somulo'] == 'yes'), int(a['anti'] == 'yes'), int(a['prio_strength'] == 'strong'),
         sum(1 << ITENS.index(i) for i in a['early'])] + [{'early': 1, 'late': -1}.get(a['prio'].get(i), 0) for i in ITENS]
    return 'A ' + ' '.join(map(str, v))


def do_dcor(dcor, rom, de, ate, semente):
    """Roda no processo filho: o que o DCOR dá pra cada caso, como texto igual ao do C."""
    D, R, M, G = abre(dcor)
    import rom_tables
    v = rom_tables.Rom(D.read_vanilla(rom))
    locs = [l[0] for l in R.LOCATIONS + R.SHOP_SLOTS]
    planos, sai, tentativas = {}, [], [0]
    original = G.plan_all                            # guarda o plano da seed aceita, sem calcular duas vezes

    def plan_all(van, ids, skip=False):
        planos['ultimo'] = original(van, ids, skip)
        tentativas[0] += 1
        return planos['ultimo']
    G.plan_all = plan_all
    for k in range(de, ate):
        nome, linha, op = caso(D, R, k, random.Random(semente * 1000003 + k))
        limpo, seed = D.seed_from_name(nome)
        p = logic = None
        tentativas[0] = 0
        gira = (lambda t: R.Logic(op[2], MODOS[op[1]], OBJETIVOS[op[3]], bool(op[4]), bool(op[6]), bool(op[5]), headbutt=bool(op[7]))) if op[0] == 'S' else \
            (lambda t: D.adv_resolve(op[1], seed, t)[0])
        try:
            for t in range(20 if op[0] == 'A' and op[1]['pool_rando'] else 1):
                logic = gira(t)
                conc = lambda p: M.concrete(p, random.Random(seed ^ 0x5EED))
                p = R.generate(seed, logic, ok=lambda p: not G.missing(v, conc(p), logic.skipsomulo))
                if p is not None:
                    break
        except ValueError as e:                      # combinação que a janela do DCOR não deixa marcar
            p = None
        if p is None:
            sai.append((linha, nome, '%s|%d|NADA' % (limpo, seed)))
            continue
        ids = conc(p)
        _, sph = logic.sweep(p)
        esf = {l: i for i, e in enumerate(sph, 1) for l in e}
        precos = R.slot_prices(p, logic.go, logic.shop_value, random.Random(seed ^ 0x5409)) if logic.shopsanity else {}
        t = ['%d:%04X:%d' % (ITENS.index(p[l]), ids[l], esf[l]) for l in locs if l in p]
        g = []
        for r in sorted(planos['ultimo'][1], key=lambda r: (locs.index(r['loc']), r['area'])):
            w = r['writes']
            g.append('%d/%d:%02X.%02X.%02X.%03X.%s:%03X*%d.%d.%d.%s%s' % (
                locs.index(r['loc']), r['area'], r['type'], r['sub'], r['sid'], r['tset'], '-'.join(map(str, r['qs'])), r['vram'], r['units'], r['E'], r['slot'],
                ('M' + w.hex() + ''.join('%x' % x for x in r['remap'])) if isinstance(w, bytes) else 'P%02X' % w if w else '-', 'b' if r['boss'] else ''))
        sai.append((linha, nome, '%s|%d|%s|%s|%s|%s|%s|%s' % (
            limpo, seed, ' '.join(t), ','.join(str(locs.index(l)) for l in p), ' '.join(str(precos[l]) for l in locs if l in precos), ITENS.index(logic.start) if logic.start else -1,
            '%s %d' % (','.join(str(ITENS.index(i)) for i in sorted(logic.removed)), logic.claw), ' '.join(g))))
    return sai


def confere(dcor, rom, teste, n):
    semente = int(os.environ.get('SEMENTE') or time.time())
    nucleos = int(os.environ.get('NUCLEOS') or max(1, (os.cpu_count() or 4) - 4))
    passo = max(1, min(50, n // nucleos + 1))
    t0, casos = time.time(), []
    with cf.ProcessPoolExecutor(nucleos) as ex:
        for f in [ex.submit(do_dcor, dcor, rom, i, min(i + passo, n), semente) for i in range(0, n, passo)]:
            casos += f.result()
    t1 = time.time()
    with tempfile.TemporaryDirectory() as d:
        arq = os.path.join(d, 'casos.txt')
        open(arq, 'w', encoding='utf-8', newline='\n').write(''.join('%s\t%s\n' % (l, nome) for l, nome, _ in casos))
        r = subprocess.run([teste, rom, '--sorteio', arq], capture_output=True, text=True, encoding='utf-8')
    linhas = r.stdout.splitlines()
    t2 = time.time()
    ruins = [(i, casos[i], linhas[i] if i < len(linhas) else 'sem resposta (código %d)' % r.returncode) for i in range(len(casos)) if i >= len(linhas) or linhas[i] != casos[i][2]]
    nada = sum(c[2].endswith('NADA') for c in casos)
    for i, c, veio in ruins[:3]:
        print('  RUIM caso %d: %s  "%s"' % (i, c[0], c[1]))
        for nome, a, b in zip(('nome', 'seed', 'lugares', 'ordem', 'preços', 'crest', 'fora', 'gráficos'), c[2].split('|'), veio.split('|')):
            if a != b:
                print('    %s\n      DCOR   %s\n      recomp %s' % (nome, a[:600], b[:600]))
    print('sorteio: %d seeds, %d diferentes, %d que não fecham nos dois; DCOR %.0f s, recomp %.1f s (semente %d)' % (len(casos), len(ruins), nada, t1 - t0, t2 - t1, semente))
    sys.exit(1 if presets(dcor, teste, 400) + len(ruins) else 0)


def presets(dcor, teste, n):
    """Presets .json: os que o DCOR escreve, certos e estragados, lidos dos dois lados; e os que o recomp escreve, lidos pelo DCOR."""
    D, R, M, G = abre(dcor)
    r = random.Random(int(os.environ.get('SEMENTE') or 1))
    linha = lambda a: caso_linha(D, R, a)
    difs = ('custom', '1', '2', '3', '4', '5')
    with tempfile.TemporaryDirectory() as d:
        arqs, certos = [], []
        for k in range(n):
            a = D.adv_clean(caso(D, R, 1, r)[2][1])
            a['diff'] = r.choice(difs)
            cru = {c: v for c, v in a.items() if c != 'preset'}
            for _ in range(r.choice([0, 0, 1, 3])):              # estraga: tira, põe valor de outro tipo, número no lugar de texto, item que não existe
                c = r.choice(list(cru) or ['x'])
                cru[c] = r.choice([None, 3, 2.0, True, False, 'xyz', 'NO', 'Yes', '3', '4', [], {}, ['crests', 7, 'hp', 'nada'], {'Fang': 'early', 'Fire Crest': 3, 'x': 'late'}, ['HP', 'Skull', 'Fang', 1], -5, 250, '40'])
                if r.random() < 0.3:
                    del cru[c]
            nome = r.choice(['Corrida de sexta', 'Só poções', 'a "b" \\ c', 'x' * 30])
            j = cru if r.random() < 0.2 else {'name': nome, 'advanced': cru}
            arq = os.path.join(d, 'preset ç %d.json' % k)
            json.dump(j, open(arq, 'w', encoding='utf-8'), ensure_ascii=r.random() < 0.5, indent=r.choice([None, 2]))
            c = D.adv_clean(cru)
            arqs.append(arq)
            certos.append('%d %s|%s' % (difs.index(c['diff']), linha(c), nome if 'advanced' in j else 'preset ç %d' % k))
        ruim = os.path.join(d, 'ruim.json')
        for t in ('', '[]', '{"name": "x"', '{"advanced": 3}', 'x', '{"advanced": {"diff": }}', '{} x'):
            open(ruim + str(len(arqs)), 'w').write(t)
            arqs.append(ruim + str(len(arqs)))
            certos.append('NADA')
        lista = os.path.join(d, 'lista.txt')
        open(lista, 'w', encoding='utf-8', newline='\n').write('\n'.join(arqs) + '\n')
        s = subprocess.run([teste, 'x', '--presets', lista], capture_output=True, text=True, encoding='utf-8').stdout.splitlines()
        erros = [(a, b) for a, b in zip(certos, s + [''] * len(certos)) if a != b]
        for arq, certo in zip(arqs, certos):
            if certo == 'NADA' or not os.path.exists(arq + '.volta'):
                continue
            j = json.load(open(arq + '.volta', encoding='utf-8'))
            c = D.adv_clean(j['advanced'])
            tem = '%d %s|%s' % (difs.index(c['diff']), linha(c), j['name'])
            if tem != certo:
                erros.append((certo, 'VOLTA ' + tem))
    for a, b in erros[:4]:
        print('  RUIM preset\n    DCOR   %s\n    recomp %s' % (a, b))
    print('presets: %d arquivos, %d diferentes' % (len(certos), len(erros)))
    return len(erros)


def faz_roms(dcor, rom, pasta, de, ate, semente):
    D, R, M, G = abre(dcor)
    van = D.read_vanilla(rom)
    sai = []
    for k in range(de, ate):
        r = random.Random(semente * 7919 + k)
        for _ in range(50):
            nome, linha, op = caso(D, R, k, r)
            if os.environ.get('LOJA') and (op[0] == 'S' or op[1]['shop'] != 'yes'):          # só seeds com o Shopsanity
                continue
            seed, res = D.seed_from_name(nome)[1], None
            if op[0] == 'S':
                gira = lambda t: R.Logic(op[2], MODOS[op[1]], OBJETIVOS[op[3]], bool(op[4]), bool(op[6]), bool(op[5]), headbutt=bool(op[7]))
            else:
                gira = lambda t: D.adv_resolve(op[1], seed, t)[0]
            try:
                for t in range(20 if op[0] == 'A' and op[1]['pool_rando'] else 1):
                    logic = gira(t)
                    logic.quickswap = False          # o do recomp é outro
                    res = R.build_seed(seed, van, logic)
                    if res is not None:
                        break
            except ValueError:                       # combinação que a janela do DCOR não deixa marcar
                continue
            if res is not None:
                break
        else:
            continue
        arq = os.path.join(pasta, 'par%d.sfc' % k)
        open(arq, 'wb').write(res[0])
        sai.append('%s\t%s\t%s\n' % (linha, nome, arq))
    return sai


def par(dcor, rom, teste, n, areas):
    semente = int(os.environ.get('SEMENTE') or time.time())
    nucleos = int(os.environ.get('NUCLEOS') or max(1, (os.cpu_count() or 4) - 4))
    t0 = time.time()
    pasta = os.path.abspath('build/rando' + os.environ.get('PARTE', ''))         # PARTE: pra rodar várias ao mesmo tempo
    os.makedirs(pasta, exist_ok=True)
    grupos = [range(n)[i::nucleos] for i in range(min(nucleos, n))]

    def gira(i):                                     # cada processo começa numa área diferente
        v = areas.split(',')
        k = i * len(v) // len(grupos)
        return ','.join(v[k:] + v[:k])

    def um(i):
        arq = os.path.join(pasta, 'casos%d.txt' % i)
        with open(arq, 'w', encoding='utf-8', newline='\n') as f:
            f.writelines(l for k in grupos[i] for l in casos[k])
        return subprocess.run([teste, rom, '--quadros', os.environ.get('QUADROS', '600'), '--areas', gira(i), '--par', arq], capture_output=True, text=True, encoding='utf-8', errors='replace')
    with cf.ProcessPoolExecutor(nucleos) as ex:
        casos = list(ex.map(faz_roms, *zip(*[(dcor, rom, pasta, k, k + 1, semente) for k in range(n)])))
    with cf.ThreadPoolExecutor(nucleos) as ex:
        saidas = list(ex.map(um, range(len(grupos))))
    provas = falhas = faltas = imagens = fora = parados = sem_marca = chefes = breves = 0
    trechos, extras, juntos, ruins = Counter(), Counter(), [], {}
    for r in saidas:
        m = re.search(r'PAR provas=(\d+) falhas=(\d+)', r.stdout)
        if not m:
            print('  RUIM: o teste caiu (código %d)\n%s' % (r.returncode, r.stdout[-600:]))
            falhas += 1
            continue
        provas += int(m.group(1))
        falhas += int(m.group(2))
        for l in r.stdout.splitlines():
            if l.startswith('RUIM'):
                ruins.setdefault(re.sub(r'.*?\| (.*?): fim.*', r'\1', l), []).append(l)
            elif l.startswith('FALTAS'):
                faltas += int(l.split()[1])
            elif l.startswith('IMAGEM'):
                v = [int(x) for x in re.findall(r'=(\d+)', l)]
                breves += v[6]
                imagens, falhas, fora, parados, sem_marca, chefes = imagens + v[0] - v[5], falhas + v[1], fora + v[2], parados + v[3], sem_marca + v[4], chefes + v[5]
            elif l.startswith(('VITRINE', 'DCOR', 'COMPRA')):
                print('  ' + l)
            elif l.startswith('ROM'):
                trechos.update(l.split()[1:])
                for nome, tem in (('mapa diferente', lambda t: '8F' <= t[:2] <= '98'), ('texto da loja diferente', lambda t: '85FB00' <= t[:6] <= '85FFFF'), ('tabela do banco $81 diferente', lambda t: t[:2] == '81')):
                    dif = [t for t in l.split()[1:] if tem(t)]
                    if dif:
                        falhas += 1
                        ruins.setdefault(nome, []).append('RUIM ' + ' '.join(dif[:8]))
            elif l.startswith('EXTRAS'):
                extras.update(l.split()[1:])
            elif l.startswith(('JUNTO olha', 'PERDIDO')):
                print('  ' + l)
            elif l.startswith('JUNTO'):
                juntos.append(l)
    for nome, ls in list(ruins.items())[:15]:
        print('  RUIM em %d casos: %s\n    %s' % (len(ls), nome, ls[0]))
    for l in sorted(juntos, key=lambda l: 'igual por' in l)[:int(os.environ.get('MOSTRA', '4'))]:
        print('  ' + l)
    print('  jogadas ao lado da outra: %d de %d iguais até o fim' % (sum('igual por' in l for l in juntos), len(juntos)))
    print('  itens fora do lugar com a imagem comparada ponto a ponto: %d (%d que no DCOR ficam sem brilho; %d fora da tela), mais %d de chefe só desenhados; %d em área que o teste não alcança; %d com uma linha do fundo diferente por um quadro' % (imagens, parados, sem_marca, chefes, fora, breves))
    print('  código do DCOR na ROM (o recomp faz por gancho): %d trechos; em tabela do banco $81: %s' % (len(trechos), ' '.join(sorted(t for t in trechos if t.startswith('81'))) or 'nenhum'))
    print('  seeds com cada extra: %s' % (' '.join('%s=%d' % e for e in sorted(extras.items())) or 'nenhuma'))
    if os.environ.get('TRECHOS'):
        print('  ' + ' '.join('%s(%d)' % t for t in sorted(trechos.items())))
    difere = sum('igual por' not in l for l in juntos)
    print('rando: %d seeds, %d provas, %d falhas, %d jogadas diferentes, %d endereços sem tradução, %.0f s (semente %d)' % (sum(map(len, casos)), provas, falhas, difere, faltas, time.time() - t0, semente))
    for f in os.listdir(pasta):                      # são ROMs modificadas: não ficam guardadas
        if re.fullmatch(r'par\d+\.sfc|casos\d+\.txt', f):
            os.remove(os.path.join(pasta, f))
    sys.exit(1 if falhas or difere else 0)


if __name__ == '__main__':
    if sys.argv[1] == 'tabelas':
        tabelas(sys.argv[2], sys.argv[3])
    elif sys.argv[1] == 'par':
        par(*sys.argv[2:5], int(sys.argv[5]), sys.argv[6])
    else:
        confere(*sys.argv[2:5], int(sys.argv[5]))
