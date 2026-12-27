"""Demon's Crest recomp: comando único / single command. Uso e nomes em inglês: python recomp.py"""
import concurrent.futures as cf
import ctypes
import json
import os
import re
import shutil
import subprocess
import sys
import time

RAIZ = os.path.dirname(os.path.abspath(__file__))
os.chdir(RAIZ)
PT = ctypes.windll.kernel32.GetUserDefaultUILanguage() & 0x3FF == 0x16       # idioma do Windows; o resto do mundo vê em inglês
T = lambda pt, en: pt if PT else en
CFG = json.load(open('caminhos.json', encoding='utf-8')) if os.path.exists('caminhos.json') else {}
ROM, DECOMP, VCVARS = (CFG.get(k, '') for k in ('rom', 'decomp', 'vcvars'))
SDL = 'externo/sdl2/SDL2-2.32.10'
SDL_ZIP = 'https://github.com/libsdl-org/SDL/releases/download/release-2.32.10/SDL2-devel-2.32.10-VC.zip'
AJUDA = T("""
  python recomp.py prepara [ROM.sfc]    1ª vez: acha o Visual Studio, baixa o SDL2 e guarda os caminhos (caminhos.json)
  python recomp.py tudo [--rapido]      traduz, compila, testa e repete enquanto o teste achar código sem tradução
  python recomp.py traduz | compila     uma etapa só
  python recomp.py testa [--rapido]     traduzido x interpretado: boot, jogo sorteado e as 76 áreas, em paralelo
  python recomp.py menu                 aperta cada opção do menu e confere o efeito (escondido e mudo)
  python recomp.py lentidao             conta os quadros atrasados com a opção desligada e ligada
  python recomp.py confere [--refaz]    compara com o BizHawk, cena a cena; --refaz abre o BizHawk de novo
  python recomp.py gravacao             prova que uma partida gravada se repete byte a byte
  python recomp.py revisa [--importa]   refaz as partidas gravadas (gravar=1) e diz o que nunca tinha rodado; --importa manda pro decomp
  python recomp.py repete               refaz as partidas gravadas no modo traduzido e confere cada trecho
  python recomp.py fotos                PNG de cada área em saida/fotos
  python recomp.py janela [N]           o programa de verdade, escondido e mudo, por N quadros
  python recomp.py arte                 recorta de novo as peças do menu
  python recomp.py exporta              relê o decomp (só se as fontes de lá mudarem)
  python recomp.py joga                 abre o jogo
  python recomp.py pacote               monta em build/pacote o programa pra outras pessoas (sem ROM) e o .zip
  python recomp.py provapacote          usa o pacote como quem baixou: recusa ROM errada, monta, compara, menu e partida gravada
""", """
  python recomp.py setup [ROM.sfc]      first time: finds Visual Studio, downloads SDL2, stores the paths (caminhos.json)
  python recomp.py all [--quick]        translate, build, test and repeat while the tests find untranslated code
  python recomp.py translate | build    a single step
  python recomp.py test [--quick]       recompiled vs interpreted: boot, random play and all 76 areas, in parallel
  python recomp.py menu                 presses every menu option and checks its effect (hidden and silent)
  python recomp.py slowdown             counts late frames with the option off and on
  python recomp.py compare [--redo]     compares with BizHawk, scene by scene; --redo opens BizHawk again
  python recomp.py recording            proves that a recorded game replays byte for byte
  python recomp.py review [--import]    replays the recorded games (gravar=1) and lists code never seen before
  python recomp.py replay               replays the recorded games with the recompiled code and checks every stretch
  python recomp.py photos               one PNG per area in saida/fotos
  python recomp.py window [N]           the real program, hidden and silent, for N frames
  python recomp.py art                  cuts the menu pieces again
  python recomp.py export               reads the decompilation again (only if its sources changed)
  python recomp.py play                 opens the game
  python recomp.py package              builds the ROM-free program for other people in build/pacote, plus the .zip
  python recomp.py testpackage          uses the package as a player would: refuses wrong ROMs, builds, compares, menu and recorded game
""")
INGLES = dict(setup='prepara', all='tudo', translate='traduz', build='compila', test='testa', slowdown='lentidao', recording='gravacao', review='revisa', replay='repete', compare='confere', photos='fotos', window='janela',
              art='arte', export='exporta', play='joga', package='pacote', testpackage='provapacote', **{'--quick': '--rapido', '--redo': '--refaz', '--import': '--importa'})
N_AREAS = 76                                         # áreas de fase; dali em diante são telas de sistema, que não se abrem por porta
FALTAS = os.path.join('dados', 'faltas.txt')
TESTE = os.path.join(RAIZ, 'build', 'dc_teste.exe')
PROGRAMA = ['build/DemonsCrest.exe', 'build/SDL2.dll']   # o que o menu() e o gravacao() copiam pra testar; o provapacote troca pelos do pacote
NUCLEOS = int(os.environ.get('NUCLEOS') or max(1, (os.cpu_count() or 4) - 4))          # deixa folga pro resto do PC; a variável divide o PC entre testes ao mesmo tempo
if hasattr(sys.stdout, 'reconfigure'):
    sys.stdout.reconfigure(encoding='utf-8', errors='replace', line_buffering=True)


def roda(cmd, **k):
    r = subprocess.run(cmd, **k)
    if r.returncode:
        sys.exit(T('PAROU: %s (código %d)', 'STOPPED: %s (code %d)') % (cmd if isinstance(cmd, str) else ' '.join(map(str, cmd)), r.returncode))


def prepara(rom=''):
    """Deixa a pasta pronta em qualquer PC: só precisa do Python, do Visual Studio (C++) com ninja e da ROM."""
    import glob
    import io
    import urllib.request
    import zipfile
    c = dict(CFG)
    achadas = [rom] if rom else [c['rom']] if c.get('rom') else sorted(glob.glob('rom/*.sfc') + glob.glob('rom/*.smc'))
    if not achadas or not os.path.exists(achadas[0]):
        sys.exit(T('PAROU: ponha a ROM Demon\'s Crest (USA) na pasta rom/ ou passe o caminho dela', 'STOPPED: put the Demon\'s Crest (USA) ROM in rom/ or pass its path'))
    c['rom'] = os.path.abspath(achadas[0]).replace('\\', '/')
    if not os.path.exists(c.get('vcvars', '')):
        vw = os.path.join(os.environ.get('ProgramFiles(x86)', ''), 'Microsoft Visual Studio', 'Installer', 'vswhere.exe')
        vs = subprocess.run([vw, '-products', '*', '-requires', 'Microsoft.VisualStudio.Component.VC.Tools.x86.x64', '-property', 'installationPath'],
                            capture_output=True, text=True).stdout.splitlines() if os.path.exists(vw) else []
        vs = [v + '/VC/Auxiliary/Build/vcvars64.bat' for v in vs if os.path.exists(v + '/VC/Auxiliary/Build/vcvars64.bat')]
        if not vs:
            sys.exit(T('PAROU: instale o Visual Studio com "Desenvolvimento para desktop com C++"', 'STOPPED: install Visual Studio with "Desktop development with C++"'))
        c['vcvars'] = vs[0].replace('\\', '/')
    if not os.path.exists(SDL):
        print(T('baixando o SDL2...', 'downloading SDL2...'))
        zipfile.ZipFile(io.BytesIO(urllib.request.urlopen(SDL_ZIP).read())).extractall('externo/sdl2')
    c.pop('sdl', None)
    json.dump(c, open('caminhos.json', 'w', encoding='utf-8'), indent=1, ensure_ascii=False)
    print(T('pronto: agora rode python recomp.py tudo', 'done: now run python recomp.py all'))


def exporta():
    if not DECOMP:
        sys.exit(T('PAROU: falta "decomp" no caminhos.json', 'STOPPED: "decomp" is missing in caminhos.json'))
    roda([sys.executable, 'ferramentas/exporta_decomp.py', DECOMP])


def junta_faltas(arquivos):
    """Junta no dados/faltas.txt o que os testes e as partidas acharam; devolve quantas linhas eram novas."""
    # execução que saiu da ROM (jogo perdido): o que veio dali é dado lido como código, não entra
    arquivos = [a for a in arquivos if os.path.exists(a) and all(int(l[2:6], 16) >= 0x8000 for l in open(a).read().splitlines() if l)]
    tem = set(open(FALTAS).read().splitlines()) if os.path.exists(FALTAS) else set()
    antes = len(tem)
    for a in arquivos:
        if os.path.exists(a):
            tem |= {l for l in open(a).read().splitlines() if re.fullmatch(r'[0-9A-F]{6} [0-3]', l)
                    and int(l[2:6], 16) >= 0x8000 and l[:2] not in ('7E', '7F')}
    open(FALTAS, 'w', newline='\n').write(''.join(l + '\n' for l in sorted(tem)))
    return len(tem) - antes


def traduz():
    if not os.path.exists('dados/instrucoes.csv'):
        exporta()
    junta_faltas(['build/faltas.txt'])
    roda([sys.executable, 'ferramentas/traduz.py', ROM])


def libera(exe):
    """Jogo aberto trava o .exe pra gravação, mas deixa renomear: a partida continua no antigo e o novo entra no lugar."""
    velho = exe[:-4] + '_antigo.exe'
    try:
        if os.path.exists(velho):
            os.remove(velho)
        if os.path.exists(exe):
            with open(exe, 'r+b'):
                pass
    except OSError:
        if os.path.exists(exe) and not os.path.exists(velho):
            os.rename(exe, velho)


def ninja(alvo):
    libera('build/DemonsCrest.exe')
    env = dict(os.environ, VSLANG='1033')
    with open('build/compila.log', 'w', encoding='utf-8') as log:
        r = subprocess.run('call "%s" >nul && ninja -j %d %s' % (VCVARS, NUCLEOS, alvo), shell=True, stdout=log, stderr=subprocess.STDOUT, env=env, creationflags=0x4000)     # prioridade baixa: pode haver jogo aberto
    txt = open('build/compila.log', encoding='utf-8', errors='replace').read()
    if r.returncode:
        print('\n'.join([l for l in txt.splitlines() if 'error' in l.lower() or 'FAILED' in l][:15]) or txt[-2000:])
        sys.exit(T('PAROU: a compilação falhou (build/compila.log)', 'STOPPED: the build failed (build/compila.log)'))


def arte():
    """Joga até a tela de pausa e recorta as peças do menu (gerado/arte.h)."""
    os.makedirs('saida', exist_ok=True)
    roda([TESTE, ROM, '--modo', 'recomp', '--tela-de-pausa', 'saida'], stdout=subprocess.DEVNULL)
    roda([sys.executable, 'ferramentas/arte.py', 'saida', 'gerado/arte.h'])


FONTES_PACOTE = {'nucleo': ('.h', 'cpu.c'), 'src': ('.h', 'modulo.c', 'recurso.rc'), 'dados': ('instrucoes.csv', 'saida_mx.csv', 'nomes.csv', 'faltas.txt', 'ganchos.txt'), 'ferramentas': ('traduz.py', 'arte.py', 'monta.py')}


def fontes_pacote():
    return ['%s/%s' % (p, f) for p, fins in FONTES_PACOTE.items() for f in sorted(os.listdir(p)) if f.endswith(fins) and f != 'canais.h']


def versao_pacote():
    """Soma do que entra na jogo.dll: se mudar, o programa novo não aceita a dll antiga e monta de novo sozinho."""
    import zlib
    s = 0
    for f in fontes_pacote():
        s = zlib.crc32(open(f, 'rb').read(), s)
    return '0x%08Xu' % s


def compila():
    """Ninja + MSVC: só recompila o que mudou."""
    t = time.time()
    os.makedirs('build', exist_ok=True)
    sdl = SDL
    comuns = ['nucleo/' + f for f in sorted(os.listdir('nucleo')) if f.endswith('.c')] + ['src/rt.c', 'src/ganchos.c', 'src/gravacao.c', 'gerado/ganchos_tab.c']
    jogo = ['gerado/' + f for f in sorted(os.listdir('gerado')) if f.endswith('.c') and f != 'ganchos_tab.c']
    n = ['cflags = /nologo /O2 /Ob3 /MD /std:c11 /utf-8 /W3 /wd4244 /wd4267 /wd4146 /wd4996 /wd4018 /wd4305 /D_CRT_SECURE_NO_WARNINGS',
         'rule cc', '  command = cl $cflags $extra /c $in /Fo$out', '  description = C $in',
         'rule link', '  command = link /nologo /INCREMENTAL:NO /OUT:$out @$out.rsp $libs', '  rspfile = $out.rsp', '  rspfile_content = $in_newline']
    obj = lambda c: 'build/obj/' + re.sub(r'\W', '_', c[:-2]) + '.obj'
    # cabeçalhos declarados à mão: a saída do /showIncludes sai no idioma do Windows e o ninja não a entendia
    h = lambda d: ['%s/%s' % (d, f) for f in sorted(os.listdir(d)) if f.endswith('.h')]
    dep = {}
    for c in comuns + jogo + ['src/teste.c', 'src/menu.c', 'src/main.c', 'src/carrega.c', 'src/montador.c']:
        d = h('nucleo') + (h('src') if not c.startswith('nucleo') else []) + (['gerado/ops.h'] if c.startswith('gerado/bloco') else []) + \
            (['gerado/arte.h'] if c == 'src/menu.c' else [])
        if c.startswith('gerado'):
            d = [x for x in d if x not in ('src/menu.h', 'src/ganchos.h', 'src/gravacao.h', 'src/modulo.h', 'src/montador.h', 'src/canais.h')]
        dep[c] = d
        if c in ('src/carrega.c', 'src/montador.c'):
            continue
        n.append('build %s: cc %s | %s' % (obj(c), c, ' '.join(d)))
        if c == 'src/main.c':
            n.append('  extra = /I%s/include' % sdl)
    base = ' '.join(map(obj, comuns + jogo))
    n += ['rule rc', '  command = rc /nologo /dPECA=$peca /fo$out $in']
    for k, r in enumerate(('recurso', 'captura', 'modulo')):
        n += ['build build/obj/%s.res: rc src/recurso.rc | dados/icone.ico src/programa.manifest' % r, '  peca = %d' % k]
    n += ['build build/dc_teste.exe: link %s %s' % (base, obj('src/teste.c')),
          'build build/DemonsCrest.exe: link %s %s %s build/obj/recurso.res' % (base, obj('src/menu.c'), obj('src/main.c')),
          '  libs = /SUBSYSTEM:WINDOWS /MANIFEST:NO /LIBPATH:%s/lib/x64 SDL2main.lib SDL2.lib shell32.lib' % sdl,
          'default build/dc_teste.exe build/DemonsCrest.exe', '']
    # o programa do pacote: sem nada da ROM, sem depender do Visual C++ instalado (/MT); o jogo entra depois, pela jogo.dll
    n.insert(1, 'cpacote = ' + n[0].split(' = ')[1].replace('/MD', '/MT') + ' /DDC_CARREGA')
    objp = lambda c: 'build/obj_pacote/' + re.sub(r'\W', '_', c[:-2]) + '.obj'
    for c in comuns + ['src/carrega.c', 'src/montador.c', 'src/teste.c', 'src/menu.c', 'src/main.c']:
        n += ['build %s: cc %s | %s' % (objp(c), c, ' '.join(x for x in dep[c] if x != 'gerado/arte.h')), '  cflags = $cpacote',
              '  extra = ' + ('/I%s/include' % sdl if c in ('src/main.c', 'src/montador.c') else '/DDC_VERSAO=%s' % versao_pacote() if c == 'src/carrega.c' else '')]
    base = ' '.join(map(objp, comuns + ['src/carrega.c']))
    n += ['build build/pacote_bin/captura.exe: link %s %s build/obj/captura.res' % (base, objp('src/teste.c')), '  libs = /MANIFEST:NO',
          'build build/pacote_bin/DemonsCrest.exe: link %s %s build/obj/recurso.res' % (base, ' '.join(map(objp, ['src/montador.c', 'src/menu.c', 'src/main.c']))),
          '  libs = /SUBSYSTEM:WINDOWS /MANIFEST:NO /LIBPATH:%s/lib/x64 SDL2main.lib SDL2.lib shell32.lib user32.lib gdi32.lib comdlg32.lib' % sdl, '']
    open('build.ninja', 'w', encoding='utf-8', newline='\n').write('\n'.join(n))
    if not os.path.exists('gerado/arte.h'):          # a arte do menu sai do próprio jogo: precisa do dc_teste antes
        ninja('build/dc_teste.exe')
        arte()
    ninja('')
    if not os.path.exists('build/SDL2.dll'):
        shutil.copy(sdl + '/lib/x64/SDL2.dll', 'build/SDL2.dll')
    if not os.path.exists('build/config.ini'):
        open('build/config.ini', 'w', encoding='utf-8').write(open('dados/config_padrao.ini', encoding='utf-8').read().replace('@ROM@', ROM))
    print(T('compilado em %.0f s: build/DemonsCrest.exe (%d KB)', 'built in %.0f s: build/DemonsCrest.exe (%d KB)') % (time.time() - t, os.path.getsize('build/DemonsCrest.exe') // 1024))


def lugares(areas):
    """area:entrada:transição de cada uma, pela porta que leva a ela (portas_ptrs, $81:981A), como no valida.py do decomp."""
    rom = open(ROM, 'rb').read()
    o = lambda a: 0x8000 | (a & 0x7FFF)
    porta = {0: (0, 0)}
    for de in range(64):
        p = o(rom[o(0x981A + de * 2)] | rom[o(0x981B + de * 2)] << 8)
        for i in range(rom[p]):
            e = rom[p + 1 + i * 10:p + 11 + i * 10]
            if e[0] != 46 or e[1] == 0:              # a área 23 tem 6 entradas: vale a 0
                porta.setdefault(e[0] // 2, (e[1], e[9]))
    for k in range(13):                              # sem porta, mas é ponto do mapa-múndi
        porta.setdefault(rom[o(0xE134) + k] // 2, (0, rom[o(0xE1C5) + k]))
    return ','.join('%d:%d:%d' % (a, *porta.get(a, (0, 4))) for a in areas)


def testa(rapido=False):
    """Devolve (diferenças, endereços novos)."""
    q = 200 if rapido else 700
    tarefas = [(T('título e demonstrações', 'title and demos'), ['--quadros', '3000' if rapido else '9000'])]
    tarefas += [(T('título sem lentidão', 'title, no slowdown'), ['--quadros', '3000' if rapido else '9000', '--sem-lentidao', '1'])]
    tarefas += [(T('jogo novo, sorteio %d', 'new game, random %d') % s, ['--quadros', '2500' if rapido else '7000', '--semente', str(s)]) for s in range(1, 4 if rapido else 9)]
    itens = (T('tudo', 'all items'), T('nada', 'no items'), 'crests')
    for k in range(1 if rapido else 3):              # três sorteios, cada um com um conjunto de itens
        for i in range(8):
            g = list(range(i, N_AREAS, 8))
            tarefas.append((T('áreas %d+8n, %s', 'areas %d+8n, %s') % (i, itens[k]), ['--quadros', str(q), '--semente', str(20 + i + 8 * k), '--itens', str(k), '--sem-lentidao', str((i + k) % 2), '--areas', lugares(g)]))
    os.makedirs('build/faltas', exist_ok=True)
    for f in os.listdir('build/faltas'):
        os.remove('build/faltas/' + f)

    def uma(i):
        nome, args = tarefas[i]
        r = subprocess.run([TESTE, ROM, '--modo', 'compara', '--faltas', 'build/faltas/%d.txt' % i] + args,
                           capture_output=True, text=True, encoding='utf-8', errors='replace')
        return nome, r.returncode, r.stdout.strip()

    t, ruins, quadros, interp = time.time(), 0, 0, 0
    with cf.ThreadPoolExecutor(NUCLEOS) as ex:
        for nome, cod, txt in ex.map(uma, range(len(tarefas))):
            ult = txt.splitlines()[-1] if txt else ''
            m = re.search(r'quadros=(\d+) areas=\S+ interpretadas=(\d+)', ult)
            if m:
                quadros += int(m.group(1))
                interp += int(m.group(2))
            if cod not in (0, 2):
                ruins += 1
            print('  %-7s %-26s %s' % ({0: 'ok', 2: T('falta', 'missing')}.get(cod, T('RUIM', 'BAD')), nome, ult if cod in (0, 2) else (txt[-900:] or T('saiu com código %d', 'exit code %d') % cod)))
    novas = junta_faltas(['build/faltas/' + f for f in os.listdir('build/faltas')])
    res = dict(quadros=quadros, diferentes=ruins, instrucoes_interpretadas=interp, enderecos_novos=novas, segundos=round(time.time() - t))
    json.dump(res, open('build/teste.json', 'w'), indent=1)
    print(T('teste: ', 'test: ') + ', '.join('%s %s' % i for i in res.items()))
    return ruins, novas


def tudo(rapido=False):
    for volta in range(1, 9):
        print(T('--- volta %d', '--- round %d') % volta)
        traduz()
        compila()
        ruins, novas = testa(rapido)
        if ruins:
            sys.exit(T('PAROU: o traduzido e o interpretado deram estados diferentes (acima)', 'STOPPED: recompiled and interpreted states differ (above)'))
        if not novas:
            print(T('pronto: tudo igual e nada sem tradução', 'done: everything matches and nothing is untranslated'))
            return
    sys.exit(T('PAROU: ainda aparece código novo depois de 8 voltas', 'STOPPED: new code still shows up after 8 rounds'))


def fotos():
    from PIL import Image
    p = 'saida/fotos'
    os.makedirs(p, exist_ok=True)
    roda([TESTE, ROM, '--modo', 'recomp', '--quadros', '60', '--areas', lugares(range(N_AREAS)), '--fotos', p])
    bmps = sorted(f for f in os.listdir(p) if f.endswith('.bmp'))
    folha = Image.new('RGB', (12 * 172, -(-len(bmps) // 12) * 152))
    for i, f in enumerate(bmps):
        im = Image.open(p + '/' + f).convert('RGB').crop((0, 16, 512, 464)).resize((256, 224))
        im.save(p + '/' + f[:-4] + '.png')
        folha.paste(im.resize((170, 149)), (i % 12 * 172, i // 12 * 152))
        os.remove(p + '/' + f)
    folha.save('saida/folha.png')
    print('fotos em saida/fotos e todas juntas em saida/folha.png')


def confere(quadros=12000):
    """Mesmas cenas no BizHawk (emulador independente) e no recomp, sem apertar nada: imagem e WRAM lado a lado."""
    from PIL import Image, ImageChops
    bh = CFG.get('bizhawk') or sys.exit(T('PAROU: falta "bizhawk" no caminhos.json', 'STOPPED: "bizhawk" is missing in caminhos.json'))
    for p in ('saida/bizhawk', 'saida/recomp'):
        os.makedirs(p, exist_ok=True)
    if not os.path.exists('saida/bizhawk/cenas.txt') or '--refaz' in sys.argv:      # a referência só se grava uma vez
        cfg = json.loads(open(bh + '/config.ini', encoding='utf-8-sig').read())
        cfg.update(SoundEnabled=False, FrameSkip=0, AcceptBackgroundInput=False)
        # neste PC o BizHawk só consegue gravar dentro da pasta do decomp: usa a tmp do validador e traz pra cá
        tmp = DECOMP + '/projeto/ferramentas/combo/dados/validacao/tmp/recomp_cenas'
        os.makedirs(tmp, exist_ok=True)
        ini = os.path.join(RAIZ, 'build', 'bizhawk.ini')
        json.dump(cfg, open(ini, 'w', encoding='utf-8'))
        r = subprocess.run([os.path.normpath(bh + '/EmuHawk.exe'), '--config=' + ini, '--lua=' + os.path.join(RAIZ, 'ferramentas', 'bizhawk_cenas.lua'), os.path.normpath(ROM)], timeout=300,
                       env=dict(os.environ, DC_PASTA=tmp, DC_QUADROS=str(quadros), DC_ERRO=tmp + '/erro.txt'), capture_output=True, text=True, errors='replace')
        for f in os.listdir(tmp):
            shutil.move(tmp + '/' + f, 'saida/bizhawk/' + f)
        os.rmdir(tmp)
        if not os.path.exists('saida/bizhawk/cenas.txt') or os.path.exists('saida/bizhawk/erro.txt'):
            e = 'saida/bizhawk/erro.txt'
            sys.exit('PAROU: o BizHawk não gravou (código %s): %s' % (r.returncode, open(e, errors='replace').read() if os.path.exists(e) else 'sem mensagem'))
    roda([TESTE, ROM, '--modo', 'recomp', '--quadros', str(quadros), '--cenas', 'saida/recomp'], stdout=subprocess.DEVNULL)
    le = lambda p: [l.split() for l in open('saida/%s/cenas.txt' % p)]
    a, b = le('bizhawk'), le('recomp')
    print('cenas: %d no BizHawk, %d no recomp; ordem %s' % (len(a), len(b), 'igual' if [x[2] for x in a] == [x[2] for x in b] else 'DIFERENTE'))
    for x, y in zip(a, b):
        n = '%03d' % int(x[0])
        i = Image.open('saida/bizhawk/%s.png' % n).convert('RGB')
        j = Image.open('saida/recomp/%s.bmp' % n).convert('RGB').crop((0, 16, 512, 464)).resize((256, 224), Image.NEAREST)
        if i.size != (256, 224):
            i = i.resize((256, 224), Image.NEAREST)
        q = lambda im: im.point(lambda v: v >> 3)
        b3 = ImageChops.difference(q(i), q(j)).tobytes()
        maior = [max(b3[k:k + 3]) for k in range(0, len(b3), 3)]
        um, dif = sum(v == 1 for v in maior), sum(v > 1 for v in maior)      # 1 nível em 31 = arredondamento do brilho
        ra, rb = open('saida/bizhawk/%s.ram' % n, 'rb').read(), open('saida/recomp/%s.ram' % n, 'rb').read()
        ram = [k for k in range(len(ra)) if ra[k] != rb[k] and not (rb[k] == 0 and ra[k] in ((0x3D, 0xC2) if k & 1 else (0x50, 0xAF)))]      # tira o que nunca foi escrito
        folha = Image.new('RGB', (520, 224))
        folha.paste(i, (0, 0))
        folha.paste(j, (264, 0))
        folha.save('saida/par_%s.png' % n)
        print('  cena %s (%s): quadro %s x %s; pixels errados %.2f%% (arredondados %.2f%%); RAM usada diferente %d bytes %s' % (
            n, x[2], x[1], y[1], dif / 573.44, um / 573.44, len(ram), ' '.join('%05X' % (0x7E0000 + k) for k in ram[:8])))


def menu():
    """Aperta cada opção do menu no programa de verdade (escondido e mudo) e confere o efeito, não só o texto."""
    exe, env = os.path.join(RAIZ, 'build', 'DemonsCrest.exe'), dict(os.environ, SDL_AUDIODRIVER='dummy')
    base = '\n'.join(l for l in open('build/config.ini', encoding='utf-8').read().splitlines() if l.startswith('rom='))

    def uma(caso):
        nome, ini, roteiro = caso
        p = os.path.join('build', 'menu_' + nome)                       # cada caso na sua pasta: rodam ao mesmo tempo
        shutil.rmtree(p, ignore_errors=True)
        os.makedirs(p)
        for f in PROGRAMA:
            shutil.copy(f, p)
        if nome == 'crest':
            os.makedirs(p + '/salvos')
            shutil.copy('saida/crests/estado1.dc', p + '/salvos')
        open(p + '/config.ini', 'w', encoding='utf-8').write('; comentario\n' + base + '\n' + ini + '\ntecla_B=X\n')
        subprocess.run([os.path.join(RAIZ, p, 'DemonsCrest.exe'), '--oculta', '--roteiro', roteiro], cwd=p, env=env, timeout=170, stdout=subprocess.DEVNULL)
        log = {l.split()[0]: dict(x.split('=') for x in l.split()[1:]) for l in open(p + '/roteiro.log', encoding='utf-8')}
        cfg = open(p + '/config.ini', encoding='utf-8').read()
        shutil.rmtree(p)
        return log, cfg

    baixo, ok, start = '32:2,0:2,', '8:2,0:2,', '8:3,0:27,'
    ate_jogo = '0:3,' + ok + '0:60,' + start * 40 + '0:200,'                     # do menu até a primeira luta, só com Start
    pulos = 'log=x,0:240,log=parado,' + '1:6,0:34,2:4,0:36,' * 4 + 'log=acao,'
    os.makedirs('saida/crests', exist_ok=True)       # ponto guardado com todas as crests, pro caso do Quick Swap
    roda([TESTE, ROM, '--modo', 'recomp', '--crests', 'saida/crests'], stdout=subprocess.DEVNULL)
    # GERAL: tela cheia, tamanho, idioma, voltar. SOM: volume, música, efeitos, voltar. CONTROLES: 12 botões, 2 de crest, 4 atalhos, padrão, voltar.
    # EXTRAS: quick swap, lentidão, avanço rápido, versão, voltar
    dir_, esq, aba = '128:2,0:2,', '64:2,0:2,', '2048:2,0:2,'
    geral = 'log=a,' + ok + 'log=tela_cheia,' + baixo + dir_ + 'log=escala,' + baixo + ok + 'log=idioma,'
    extras = aba * 2 + ok + 'log=quick_swap,' + baixo + ok + 'log=sem_lentidao,' + baixo + dir_ + 'log=velocidade,' + baixo + ok + 'log=versao,'
    sons = aba + esq + 'log=volume,' + baixo + ok + 'log=musica,' + baixo + ok + 'log=efeitos,'
    casos = [('opcoes', 'idioma=0', '0:3,' + baixo + ok + geral + sons + extras + baixo + ok + 'log=fim'),
             ('controles', 'idioma=0', '0:3,' + baixo + ok + aba * 2 + 'log=a,' + ok + 'log=espera,tecla=I,0:2,log=tecla,' + baixo + dir_ + ok + 'botao=x,0:2,log=botao,' + esq + ok +
              'tecla=I,0:2,log=troca,' + ok + 'tecla=F9,log=reservada,ESC,0:2,log=cancela,' + '32:2,0:2,' * 17 + ok + 'log=padrao'),
             ('mouse', 'idioma=0', '0:3,mouse=60:98,0:1,clique=60:98,0:2,log=opcoes,clique=60:42,log=tela_cheia,clique=190:57,log=menos,clique=224:57,clique=224:57,log=mais,'
              'clique=88:14,clique=224:42,clique=190:42,clique=190:42,log=volume,clique=148:14,0:1,clique=205:53,0:1,log=captura,botao=y,0:2,log=controle,clique=54:14,clique=60:87,0:2,log=fim'),
             # salvar uma vez e carregar três, salvar de novo, trocar de vaga, salvar em outra tecla e no controle, tirar do controle
             ('atalhos', 'idioma=0', '0:3,' + ok + '0:300,log=s1,tecla=F5,0:200,tecla=F7,log=c1,0:200,tecla=F7,log=c2,0:90,tecla=F7,log=c3,0:100,tecla=F5,0:200,tecla=F7,log=c4,'
              'tecla=F6,0:40,log=v0,tecla=F7,log=vazia,tecla=F6,0:1,tecla=F6,0:1,tecla=F6,0:30,tecla=F7,log=v1,F1,0:3,' + aba * 2 + baixo * 14 + ok + 'tecla=K,0:3,' + dir_ + ok + 'botao=rightstick,0:3,log=mapa,F1,0:50,'
              'log=k0,tecla=K,0:100,tecla=F7,log=k1,0:20,tecla=F5,0:30,tecla=F7,log=k2,0:20,log=p0,botao=rightstick,0:60,tecla=F7,log=p1,F1,0:3,' + aba * 2 + baixo * 14 + dir_ + ok + 'tecla=Delete,0:3,log=tirou'),
             ('rapido', 'idioma=0\nvelocidade=0', '0:3,' + ok + '0:300,' + ''.join('log=a%d,segura=Tab:120,log=b%d,F1,0:3,' % (i, i) + '1024:2,0:2,' + baixo * 2 + dir_ + 'F1,0:3,' for i in range(8))),
             # Sobre: abre pelo menu, os ícones levam aos canais (teclado e mouse), voltar cai no item Sobre
             ('sobre', 'idioma=0', '0:3,' + baixo * 2 + ok + '0:2,log=abre,foto=sobre,' + esq + ok + 'log=twitch,' + esq + ok + 'log=youtube,1:2,0:2,log=volta,' + ok + 'log=denovo,mouse=191:70,0:1,clique=191:70,0:2,log=mtwitch,'
              'clique=165:70,0:2,log=myoutube,clique=120:192,0:2,log=mvolta'),
             # L e R trocam; outra tecla em Controles; desligado não troca; versão japonesa chega no jogo
             ('crest', 'idioma=0', '0:3,' + ok + '0:300,tecla=F7,0:10,log=x0,segura=W:4,0:30,log=x1,segura=W:4,0:30,log=x2,segura=Q:4,0:30,log=x3,botao=leftshoulder,0:30,log=x4,F1,0:3,' + aba * 2 + baixo * 13 + ok +
              'tecla=K,0:3,F1,0:20,segura=W:4,0:30,log=x5,segura=K:4,0:30,log=x6,F1,0:3,1024:2,0:2,' + ok + baixo * 3 + ok + 'F1,0:20,segura=K:4,0:30,log=x7'),
             ('pausa', 'idioma=1', ate_jogo + 'log=jogo,F1,log=f1,0:90,log=f1b,F1,0:60,log=volta,ESC,0:3,log=esc,1:2,0:3,log=b,0:5,F1,0:3,' + '16:2,0:2,' * 3 + ok + 'log=pede,' + ok + '0:30,log=reinicio'),
             ('tudo', 'musica=1\nefeitos=1', ate_jogo + pulos), ('sem_musica', 'musica=0\nefeitos=1', ate_jogo + pulos),
             ('sem_efeitos', 'musica=1\nefeitos=0', ate_jogo + pulos), ('mudo', 'musica=0\nefeitos=0', ate_jogo + pulos)]
    with cf.ThreadPoolExecutor(min(10, NUCLEOS)) as ex:
        r = dict(zip([c[0] for c in casos], ex.map(uma, casos)))
    erros = []

    def exige(nome, v):
        print('  %-5s %s' % ('ok' if v else 'RUIM', nome))
        if not v:
            erros.append(nome)
    o, cfg = r['opcoes']
    for k in ('tela_cheia', 'escala', 'sem_lentidao', 'velocidade', 'idioma', 'volume', 'musica', 'efeitos', 'quick_swap', 'versao'):
        exige('opção %s muda (%s -> %s)' % (k, o['a'][k], o[k][k]), o['a'][k] != o[k][k])
    exige('as escolhas ficam no config.ini, sem perder o resto', all(x in cfg for x in ('tela_cheia=1', 'escala=4', 'volume=90', 'musica=0', 'efeitos=0',
                                                                                        'sem_lentidao=0', 'idioma=1', 'quick_swap=0', 'versao=1', '; comentario', 'tecla_B=X', 'rom=')))
    exige('voltar leva ao menu inicial', o['fim']['menu'] == '1')
    c, cfg = r['controles']
    exige('remapear tecla (Cima: %s -> %s)' % (c['a']['tecla_Cima'], c['tecla']['tecla_Cima']), c['espera']['captura'] == '1' and c['tecla']['tecla_Cima'] == 'I' and c['tecla']['captura'] == '0')
    exige('remapear controle, trocando com quem já usava', c['botao']['controle_Baixo'] == 'x' and c['botao']['controle_X'] == 'dpdown')
    exige('tecla repetida troca com o dono', c['troca']['tecla_Baixo'] == 'I' and c['troca']['tecla_Cima'] == 'Down')
    exige('tecla do programa é recusada e Esc cancela', c['reservada']['captura'] == '1' and c['cancela']['captura'] == '0' and c['cancela']['menu'] == '2' and c['cancela']['tecla_Baixo'] == 'I')
    exige('restaurar padrão', all(c['padrao'][k] == c['a'][k] for k in c['a'] if k.startswith(('tecla_', 'controle_'))) and 'controle_X=x' in cfg)
    a, cfg = r['atalhos']
    q = lambda k: int(a[k]['quadros'])
    exige('salvar uma vez e carregar três; salvar de novo e carregar o novo', q('c1') == q('c2') == q('c3') and abs(q('c1') - q('s1')) <= 2 and 95 <= q('c4') - q('c3') <= 105)
    exige('vaga vazia não mexe no jogo; dar a volta nas 4 traz a primeira', 0 <= q('vazia') - q('v0') <= 2 and q('v1') == q('c4'))
    exige('salvar em outra tecla e no controle', a['mapa']['tecla_Salvar'] == 'K' and a['mapa']['controle_Salvar'] == 'rightstick' and abs(q('k1') - q('k0')) <= 2 and q('k2') == q('k1') and abs(q('p1') - q('p0')) <= 2)
    exige('DEL tira o atalho do controle', a['tirou']['controle_Salvar'] == 'nenhum' and a['tirou']['tecla_Salvar'] == 'K' and 'tecla_Salvar=K' in cfg)
    x = r['crest'][0]
    arma = [int(x['x%d' % i]['arma']) for i in range(8)]
    exige('Quick Swap: R avança, L volta, no teclado e no controle (%s)' % arma[:5], arma[:5] == [0, 2, 4, 2, 0])
    exige('Quick Swap em outra tecla: a antiga para e a nova troca', arma[5] == 0 and arma[6] == 2 and x['x6']['tecla_R'] == 'W')
    exige('Quick Swap desligado não troca', arma[7] == 2 and x['x7']['quick_swap'] == '0')
    exige('versão japonesa chega no jogo', x['x0']['japones'] == '0' and x['x7']['japones'] == '1')
    v = r['rapido'][0]
    vel = [(int(v['b%d' % i]['quadros']) - int(v['a%d' % i]['quadros'])) / 120 for i in range(8)]
    exige('8 velocidades do avanço rápido: ' + ', '.join('%.1fX' % x for x in vel), all(abs(x - y) < 0.1 for x, y in zip(vel, (1.5, 2, 3, 4, 5, 6, 8, 60))))
    s = r['sobre'][0]
    exige('Sobre: abre, YouTube e Twitch pelo teclado e pelo mouse, e volta ao menu', [s[k]['menu'] for k in ('abre', 'volta', 'denovo', 'mvolta')] == ['3', '1', '3', '1'] and s['abre']['canal'] == 'nenhum'
          and all(s[k]['canal'] == 'https://www.youtube.com/@NatanAnile' for k in ('youtube', 'myoutube')) and all(s[k]['canal'] == 'https://www.twitch.tv/natan_anile' for k in ('twitch', 'mtwitch')))
    m = r['mouse'][0]
    exige('mouse: escolhe, abre opções e liga a tela cheia', m['opcoes']['menu'] == '2' and m['tela_cheia']['tela_cheia'] == '1')
    exige('mouse: setas de menos e mais', (m['menos']['escala'], m['mais']['escala'], m['volume']['volume']) == ('2', '4', '80'))
    exige('mouse: aba, captura no controle e voltar', m['captura']['captura'] == '2' and m['controle']['controle_Cima'] == 'y' and m['fim']['menu'] == '1')
    p = r['pausa'][0]
    q = lambda k: int(p[k]['quadros'])
    exige('F1 abre as opções, para o jogo e o som na hora', p['f1']['menu'] == '2' and p['f1']['som'] == '0' and q('f1') - q('jogo') <= 1 and q('f1b') == q('f1'))
    exige('F1 de novo volta ao jogo de onde parou', p['volta']['menu'] == '0' and p['volta']['som'] == '1' and 55 <= q('volta') - q('f1b') <= 65)
    exige('Esc abre e o botão B fecha', p['esc']['menu'] == '2' and p['b']['menu'] == '0')
    exige('reiniciar pede confirmação e recomeça', p['pede']['menu'] == '2' and p['reinicio']['menu'] == '0' and q('reinicio') < 60)
    s = {k: (int(v[0]['parado']['pico']), int(v[0]['acao']['pico'])) for k, v in r.items() if 'parado' in v[0]}
    print('  pico do som (parado, em ação):', s)
    exige('sem música: os efeitos continuam', s['sem_musica'][1] > 500)          # ali há um chefe rugindo: não é silêncio nem parado
    exige('sem efeitos: a música continua', s['sem_efeitos'][0] > 500)
    exige('sem os dois: silêncio', s['mudo'] == (0, 0))
    if erros:
        sys.exit('PAROU: menu com %d problema(s)' % len(erros))


def refaz(arq, vistas=None):
    """Repete uma gravação, um trecho por processo. Devolve [(saída, código)] por trecho; vistas = pasta pras instruções que rodaram."""
    def uma(k):
        ex = ['--vistas', '%s/%d.txt' % (vistas, k)] if vistas else []
        x = subprocess.run([TESTE, ROM, '--refaz', arq, '--trecho', str(k)] + ex, capture_output=True, text=True, encoding='utf-8', errors='replace', creationflags=0x4000)
        return next((l for l in x.stdout.splitlines() if l.startswith('REFEITO')), x.stdout[-300:]), x.returncode
    n = int(re.search(r'trechos=(\d+)', subprocess.run([TESTE, ROM, '--refaz', arq, '--trecho', '-1'], capture_output=True, text=True, encoding='utf-8').stdout).group(1))
    with cf.ThreadPoolExecutor(NUCLEOS) as ex:
        return list(ex.map(uma, range(n)))


def revisa(pasta='build/gravacoes'):
    """Refaz as gravações novas e diz o que elas têm de inédito pro decomp. --importa manda pro decomp (depois: dc.py validar importar e dc.py ciclo)."""
    os.makedirs('saida/partidas', exist_ok=True)
    combo = DECOMP + '/projeto/ferramentas/combo/dados/'
    tem = {l for f in ('dc_exec.txt', 'dc_exec_extra.txt') for l in open(combo + f, encoding='utf-8').read().splitlines() if l.startswith('X')}
    ends = {l.split()[1] for l in tem}
    pend = subprocess.run([sys.executable, DECOMP + '/scripts/dc.py', 'semuso', '--pendentes'], capture_output=True, text=True, encoding='utf-8', env=dict(os.environ, PYTHONIOENCODING='utf-8')).stdout
    pend = {m.group(1) + m.group(2): m.group(3).strip() for m in re.finditer(r'^([0-9A-F]{2}):([0-9A-F]{4}) (.*)$', pend, re.M)}
    for g in sorted(f for f in os.listdir(pasta) if f.endswith('.dcg')) if os.path.isdir(pasta) else []:
        nome = g[:-4]
        sai = 'saida/partidas/sessao_recomp_%s.txt' % nome
        txt = pasta + '/' + nome + '.txt'
        aberta = os.path.exists(txt) and not open(txt, encoding='utf-8', errors='replace').read().rstrip().endswith(' FIM')     # ainda jogando: refaz de novo na próxima
        if aberta or not os.path.exists(sai):
            v = 'build/vistas_' + nome
            shutil.rmtree(v, ignore_errors=True)
            os.makedirs(v)
            res = refaz(pasta + '/' + g, v)
            viu = set()
            for k, (o, _) in enumerate(res):         # trecho que divergiu não entra: o que rodou ali não é o que a pessoa jogou
                if 'igual=1' in o or 'igual=-1' in o:
                    viu |= {l for l in open('%s/%d.txt' % (v, k)).read().splitlines() if int(l[4:8], 16) >= 0x8000 and l[2:4] not in ('7E', '7F')}
            shutil.rmtree(v)
            q = sum(int(m.group(1)) for m in (re.search(r'quadros=(\d+)', o) for o, _ in res) if m)
            print('%s: %.0f min de jogo, %d trechos, divergentes %d' % (nome, q / 3606, len(res), sum('igual=0' in o for o, _ in res)))
            open(sai, 'w', newline='\n').write(''.join(l + '\n' for l in sorted(viu)))
        viu = set(open(sai).read().splitlines())
        ent = {int(x, 16) for x in re.findall(r'\{0x([0-9A-F]+),\d+,\d+\}', open('gerado/tabela.c').read())}
        sem = ['%s %d' % (l[2:8], int(l[9:], 16) >> 4) for l in viu if (int(l[2:8], 16) << 2 | int(l[9:], 16) >> 4) not in ent]      # P & $30 >> 4 = M << 1 | X
        if sem:                                      # rodou no interpretador: a próxima compilação traduz
            open('build/faltas_revisa.txt', 'w').write('\n'.join(sem) + '\n')
            junta_faltas(['build/faltas_revisa.txt'])
            os.remove('build/faltas_revisa.txt')
            print('%s: %d variantes ainda sem tradução foram anotadas: rodar recomp.py traduz e compila' % (nome, len(sem)))
        novos = {l.split()[1] for l in viu} - ends
        ach = sorted(e for e in pend if e in novos)
        print('%s: %d instruções rodaram; %d endereços inéditos; %d das %d entradas pendentes do decomp' % (nome, len(viu), len(novos), len(ach), len(pend)))
        for e in ach:
            print('   %s:%s %s' % (e[:2], e[2:], pend[e][:120]))
        if os.path.exists(txt):
            ls = open(txt, encoding='utf-8', errors='replace').read().splitlines()
            conta = lambda p: [l for l in ls if ' %s' % p in l]
            print('   engasgos %d, cargas de música %d, marcas %d, quedas %d' % tuple(len(conta(p)) for p in ('ENGASGO', 'CARGA', 'MARCA', 'CAIU')))
            for l in conta('MARCA') + conta('CAIU') + conta('ENGASGO')[:15]:
                print('     ' + l)
        if '--importa' in sys.argv:
            shutil.copy(sai, combo + 'validacao/')


def repete(pasta='partidas'):
    """Refaz as partidas gravadas no modo TRADUZIDO: todo trecho tem que bater e nada pode cair no interpretador."""
    for g in sorted(f for f in os.listdir(pasta) if f.endswith('.dcg')):
        res = [o for o, _ in refaz(pasta + '/' + g)]
        n = lambda c: [int(re.search(c + r'=(-?\d+)', o).group(1)) for o in res]
        print('%s: %d quadros, %d trechos, divergentes %d, instruções interpretadas %d (8 do boot)' % (g[:-4], sum(n('quadros')), len(res), n('igual').count(0), sum(n('interpretadas'))))


def gravacao():
    """Prova da gravação: partidas sorteadas na 1ª luta de chefe, com estado salvo, reinício e opções mudando; a repetição tem que bater byte a byte."""
    import random
    env = dict(os.environ, SDL_AUDIODRIVER='dummy')
    rom = '\n'.join(l for l in open('build/config.ini', encoding='utf-8').read().splitlines() if l.startswith('rom='))

    def uma(s):
        rnd = random.Random(s)
        p = 'build/grav_%d' % s
        shutil.rmtree(p, ignore_errors=True)
        os.makedirs(p)
        for f in PROGRAMA:
            shutil.copy(f, p)
        open(p + '/config.ini', 'w', encoding='utf-8').write(rom + '\ngravar=1\n')
        sorte = lambda n: ','.join('%d:%d' % (rnd.choice((0, 64, 128)) | rnd.choice((0, 0, 1, 2, 3, 16, 32)), rnd.randint(4, 30)) for _ in range(n))
        rot = '0:3,8:2,0:60,' + '8:3,0:27,' * 40 + sorte(120) + ',tecla=F5,' + sorte(60) + ',tecla=F7,' + sorte(40) + ',tecla=F7,segura=Tab:40,' + sorte(50)
        if s % 2:                                    # muda opção no meio e reinicia pelo menu
            rot += ',F1,0:3,' + '32:2,0:2,' * 3 + '8:2,0:2,F1,' + sorte(60) + ',F1,0:3,' + '16:2,0:2,' * 3 + '8:2,0:2,8:2,0:300,' + '8:3,0:27,' * 40 + sorte(60)
        a = ['--roteiro', rot] if s else ['--direto', '--quadros', '3600']                 # a 0 roda no ritmo de verdade, com a carga de música acelerada
        subprocess.run([os.path.join(RAIZ, p, 'DemonsCrest.exe'), '--oculta', '--prova', '700'] + a, cwd=p, env=env, timeout=200, stdout=subprocess.DEVNULL)
        g = [f for f in os.listdir(p + '/gravacoes') if f.endswith('.dcg')][0]
        v = refaz(p + '/gravacoes/' + g)
        tam = os.path.getsize(p + '/gravacoes/' + g)
        shutil.rmtree(p)
        return s, v, tam
    ruins = 0
    with cf.ThreadPoolExecutor(5) as ex:
        for s, v, tam in ex.map(uma, range(5)):
            ig = [re.search(r'igual=(-?\d)', o).group(1) if 'igual=' in o else 'erro' for o, _ in v]
            ok = all(i == '1' for i in ig[:-1]) and ig[-1] == '-1' and len(ig) > 3
            ruins += not ok
            print('  %-5s partida %d: %d quadros, %d trechos, iguais %d de %d' % ('ok' if ok else 'RUIM', s, sum(int(re.search(r'quadros=(\d+)', o).group(1)) for o, _ in v if 'quadros=' in o), len(ig), ig.count('1'), len(ig) - 1))
    if ruins:
        sys.exit(T('PAROU: a repetição divergiu da gravação', 'STOPPED: the replay diverged from the recording'))


def lentidao():
    """Quadros atrasados por área, com a opção desligada e ligada."""
    def uma(a):
        lig, i = a
        s = subprocess.run([TESTE, ROM, '--modo', 'recomp', '--quadros', '900', '--semente', str(60 + i), '--sem-lentidao', str(lig), '--areas', lugares(range(i, N_AREAS, 6))],
                           capture_output=True, text=True, encoding='utf-8', errors='replace').stdout
        return lig, [tuple(map(int, l.split()[1:])) for l in s.splitlines() if l.startswith('ATRASO')]
    t = {0: {}, 1: {}}
    with cf.ThreadPoolExecutor(NUCLEOS) as ex:
        for lig, v in ex.map(uma, [(l, i) for l in (0, 1) for i in range(6)]):
            t[lig].update({a: (n, q) for a, n, q in v})
    for lig in (0, 1):
        print('  remover lentidão %s: %d quadros atrasados de %d' % (('desligado', 'ligado')[lig], sum(n for n, _ in t[lig].values()), sum(q for _, q in t[lig].values())))
    print('  piores: ' + ', '.join('área %d %.1f%% -> %.1f%%' % (a, 100 * t[0][a][0] / t[0][a][1], 100 * t[1][a][0] / t[1][a][1]) for a in sorted(t[0], key=lambda a: -t[0][a][0])[:8]))


def janela(n=600):
    if os.path.exists('build/janela.log'):
        os.remove('build/janela.log')
    roda([os.path.join(RAIZ, 'build', 'DemonsCrest.exe'), '--oculta', '--direto', '--quadros', str(n)], cwd='build', timeout=60 + n / 30, env=dict(os.environ, SDL_AUDIODRIVER='dummy'))
    print(open('build/janela.log').read().strip())


# ferramentas de terceiros que vão no pacote: endereço fixo e SHA-256 conferido
BAIXA = {'clang': ('https://github.com/mstorsjo/llvm-mingw/releases/download/20261215/llvm-mingw-20261215-ucrt-x86_64.zip', '3a8a99a53ba23f48e8f9c41214e3170a97aeb1b0b7d9dd2eb4e2c514669a2797'),
         'python': ('https://www.python.org/ftp/python/3.13.11/python-3.13.11-embed-amd64.zip', '1ec066fb61ba5e8c73e29e048cd07c26850f74585e3a116005135b31b8004890')}
PACOTE = 'build/pacote_obra/DemonsCrest-Recomp'          # pasta de trabalho, só dos comandos: ninguém joga daqui
PACOTE_ZIP = 'build/pacote/DemonsCrest-Recomp.zip'       # o que se distribui; o resto de build/pacote não é tocado


def limpa(p):
    """Apaga uma pasta de trabalho. Se alguém jogou nela (estado salvo ou partida gravada), guarda de lado em vez de apagar; se está em uso, para sem mexer."""
    if not os.path.exists(p):
        return
    jogou = any(f.endswith(('.dc', '.dcg')) for _, _, fs in os.walk(p) for f in fs)
    lado = 'build/guardado_%s_%s' % (os.path.basename(p).replace(' ', '_'), time.strftime('%Y%m%d_%H%M%S'))
    try:
        os.rename(p, lado)                               # com um programa aberto lá dentro, o Windows recusa: nada se perde
    except OSError:
        sys.exit(T('PAROU: há um programa aberto em %s; feche e rode de novo', 'STOPPED: a program is open in %s; close it and run again') % p)
    if jogou:
        print(T('havia jogo salvo em %s: guardei em %s', 'there were saved games in %s: kept in %s') % (p, lado))
    else:
        shutil.rmtree(lado)


def baixa(nome):
    import hashlib
    import io
    import urllib.request
    import zipfile
    url, sha = BAIXA[nome]
    p = 'externo/' + nome
    if not os.path.exists(p):
        print(T('baixando: ', 'downloading: ') + url)
        d = urllib.request.urlopen(url).read()
        if hashlib.sha256(d).hexdigest() != sha:
            sys.exit(T('PAROU: o arquivo baixado não é o esperado: ', 'STOPPED: the downloaded file is not the expected one: ') + url)
        zipfile.ZipFile(io.BytesIO(d)).extractall(p + '.novo')
        os.rename(p + '.novo', p)
    dentro = os.listdir(p)
    return p + '/' + dentro[0] if len(dentro) == 1 else p


def sem_rom(pasta):
    """Nenhum trecho da ROM pode ir no pacote: procura nos arquivos nossos qualquer bloco de 24 bytes dela (menos os repetitivos)."""
    rom = open(ROM, 'rb').read()
    blocos = {rom[i:i + 24] for i in range(0, len(rom) - 24, 24) if len(set(rom[i:i + 24])) > 9}
    for d, _, fs in os.walk(pasta):
        if os.path.relpath(d, pasta).replace('\\', '/').startswith(('sistema/clang', 'sistema/python', 'sistema/fontes')):
            continue
        for f in fs:
            b = open(os.path.join(d, f), 'rb').read()
            if f != 'SDL2.dll' and not f.endswith('.ttf') and any(b[i:i + 24] in blocos for i in range(len(b) - 23)):
                sys.exit(T('PAROU: há um trecho da ROM em ', 'STOPPED: there is ROM data in ') + os.path.join(d, f))


def pacote():
    import zipfile
    traduz()
    compila()
    ninja('build/pacote_bin/captura.exe build/pacote_bin/DemonsCrest.exe build/obj/modulo.res')
    clang, py = baixa('clang'), baixa('python')
    limpa(os.path.dirname(PACOTE))
    s = PACOTE + '/sistema/'
    copia = [('build/pacote_bin/DemonsCrest.exe', ''), (SDL + '/lib/x64/SDL2.dll', ''), ('pacote/LEIA-ME.txt', ''), ('pacote/README.txt', ''), ('build/pacote_bin/captura.exe', 'sistema/'), ('dados/config_padrao.ini', 'sistema/'), ('build/obj/modulo.res', 'sistema/fonte/src/')]
    copia += [(f, 'sistema/fonte/' + os.path.dirname(f) + '/') for f in fontes_pacote()]
    copia += [('pacote/fontes/' + f, 'sistema/fontes/') for f in os.listdir('pacote/fontes') if f.endswith('.ttf')]
    copia += [(clang + '/bin/' + f, 'sistema/clang/bin/') for f in ('ld.lld.exe', 'libLLVM-23.dll', 'libclang-cpp.dll', 'libc++.dll', 'libunwind.dll')] + [(clang + '/bin/clang-23.exe', 'sistema/clang/bin/clang.exe')]
    inc = clang + '/lib/clang/' + os.listdir(clang + '/lib/clang')[0] + '/include/'
    copia += [(inc + f, 'sistema/clang/include/') for f in os.listdir(inc) if f in ('stdint.h', 'stdbool.h', 'stddef.h') or f.startswith('__stddef')]
    copia += [(py + '/' + f, 'sistema/python/') for f in ('python.exe', 'python313.dll', 'python313.zip', 'python313._pth', 'vcruntime140.dll', 'select.pyd', '_socket.pyd')]
    copia += [('LICENSE', 'licencas/GPL-3.0.txt'), ('nucleo/LICENSE.txt', 'licencas/LakeSnes.txt'), (SDL + '/LICENSE.txt', 'licencas/SDL2.txt'), (clang + '/LICENSE.TXT', 'licencas/LLVM-Clang.txt'), (py + '/LICENSE.txt', 'licencas/Python.txt'), ('pacote/fontes/LICENSE-Roboto.txt', 'licencas/Roboto.txt')]
    for de, pra in copia:
        d = PACOTE + '/' + pra
        os.makedirs(os.path.dirname(d), exist_ok=True)
        shutil.copy(de, d)
    open(s + 'versao.txt', 'w').write(versao_pacote())
    sem_rom(PACOTE)
    arqs = [os.path.join(d, f) for d, _, fs in os.walk(PACOTE) for f in fs]
    z = PACOTE_ZIP
    os.makedirs(os.path.dirname(z), exist_ok=True)
    with zipfile.ZipFile(z + '.novo', 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as zf:
        for f in arqs:
            zf.write(f, os.path.relpath(f, os.path.dirname(PACOTE)))
    os.replace(z + '.novo', z)
    print(T('pacote pronto: %s (%.0f MB; aberto, %.0f MB em %d arquivos), sem nenhum trecho da ROM', 'package ready: %s (%.0f MB; unpacked, %.0f MB in %d files), with no ROM data') % (
        z, os.path.getsize(z) / 1048576, sum(map(os.path.getsize, arqs)) / 1048576, len(arqs)))


def provapacote():
    """Como quem baixou: pasta com acento, espaço e apóstrofo, sem Python nem compilador no PATH. Etapas soltas: provapacote monta | testa | menu | repete."""
    global TESTE, PROGRAMA
    p = 'build/prova pacote/João\'s Crest'
    etapas = sys.argv[2:] or ['monta', 'testa', 'menu', 'repete']
    if 'monta' in etapas:
        monta_prova(p)
    p += '/DemonsCrest-Recomp'
    TESTE = os.path.join(RAIZ, p, 'sistema', 'captura.exe')
    os.environ['DC_JOGO'] = os.path.join(RAIZ, p, 'jogo.dll')
    PROGRAMA = [p + '/' + f for f in ('DemonsCrest.exe', 'SDL2.dll', 'jogo.dll')]
    for passo in (testa, menu, repete):
        if passo.__name__ in etapas:
            r = passo()
            if passo is testa and r[0]:
                sys.exit(T('PAROU: diferenças no pacote', 'STOPPED: differences in the package'))


def monta_prova(p):
    import zipfile
    limpa('build/prova pacote')
    os.makedirs(p)
    zipfile.ZipFile(PACOTE_ZIP).extractall(p)
    p += '/DemonsCrest-Recomp'
    exe = os.path.join(RAIZ, p, 'DemonsCrest.exe')
    env = {k: v for k, v in os.environ.items() if not k.upper().startswith(('PYTHON', 'VS', 'INCLUDE', 'LIB'))}
    env['PATH'] = os.environ['SystemRoot'] + '\\System32'
    rom = open(ROM, 'rb').read()
    um = bytearray(rom)
    um[0x12345] ^= 1
    casos = [('um byte trocado', bytes(um), 'MODIFICADA'), ('cabeçalho de título trocado', rom[:0x7FC0] + b'X' * 21 + rom[0x7FD5:], 'NAO_ROM'), ('aumentada', rom + bytes(0x80000), 'MODIFICADA'),
             ('arquivo qualquer', b'nada disso' * 1000, 'NAO_ROM'), ('vazio', b'', 'NAO_ROM'), ('zip', b'PK\3\4' + rom, 'COMPACTADA')]
    jp = os.path.join(os.path.dirname(ROM), "Demon's Blazon - Makai Mura Monshou Hen (Japan).sfc")
    if os.path.exists(jp):
        casos.append(('japonesa', open(jp, 'rb').read(), 'OUTRA_REGIAO'))
    erros = 0

    def tenta(nome, dados, quer):
        nonlocal erros
        arq = os.path.join(RAIZ, p, '..', 'rom não é.sfc')
        open(arq, 'wb').write(dados)
        t = time.time()
        r = subprocess.run([exe, '--monta', arq], env=env, cwd=os.environ['SystemRoot'], timeout=900)
        deu = open(p + '/montador.log').read().strip()
        ok = deu == quer and (r.returncode == 0) == (quer == 'PRONTO') and os.path.exists(p + '/jogo.dll') == (quer == 'PRONTO')
        erros += not ok
        print('  %-5s %s: %s (%.0f s)' % ('ok' if ok else 'RUIM', nome, deu, time.time() - t))
    for c in casos:
        tenta(*c)
    tenta('americana com cabeçalho de copiadora (.smc)', bytes(512) + rom, 'PRONTO')
    sobra = [x for x in ('sistema/obra', 'sistema/fonte/gerado') if os.path.exists(p + '/' + x)]
    if erros or sobra:
        sys.exit(T('PAROU: o pacote falhou na montagem ', 'STOPPED: the package failed to build ') + str(sobra))
    # versão nova do programa por cima da antiga: a jogo.dll velha não serve, ele monta sozinho e segue direto pro jogo
    v = open(p + '/sistema/versao.txt').read()
    os.replace(p + '/jogo.dll', p + '/jogo_certa.dll')
    open(p + '/sistema/versao.txt', 'w').write('0x1u')
    subprocess.run([exe, '--monta', os.path.join(RAIZ, p, '..', 'rom não é.sfc')], env=env)                # sai uma dll de outra versão: tem que ser recusada
    outra = open(p + '/montador.log').read().strip()
    open(p + '/sistema/versao.txt', 'w').write(v)
    subprocess.run([exe, '--oculta', '--direto', '--quadros', '600'], env=dict(env, SDL_AUDIODRIVER='dummy'), timeout=300)
    log = open(p + '/janela.log').read().strip() if os.path.exists(p + '/janela.log') else 'não abriu'
    print('  %-5s dll de outra versão recusada (%s); montou de novo pela tela e entrou no jogo: %s' % ('ok' if outra == 'MONTAGEM' and 'quadros 600' in log else 'RUIM', outra, log))
    igual = open(p + '/jogo.dll', 'rb').read() == open(p + '/jogo_certa.dll', 'rb').read()
    print('  %s duas montagens dão a mesma jogo.dll, byte a byte' % ('ok   ' if igual else 'nota: NÃO'))
    os.remove(p + '/jogo_certa.dll')
    if outra != 'MONTAGEM' or 'quadros 600' not in log:
        sys.exit(T('PAROU: a troca de versão falhou', 'STOPPED: the version change failed'))
    print('  ok    nada sobrou da montagem; jogo.dll com %d KB' % (os.path.getsize(p + '/jogo.dll') // 1024))


if __name__ == '__main__':
    a = [INGLES.get(v, v) for v in sys.argv[1:]] or ['ajuda']
    sys.argv[1:] = a
    rapido = '--rapido' in a
    if a[0] == 'prepara':
        prepara(a[1] if len(a) > 1 else '')
    elif a[0] not in ('tudo', 'testa', 'janela', 'joga', 'exporta', 'traduz', 'compila', 'fotos', 'confere', 'arte', 'menu', 'lentidao', 'gravacao', 'revisa', 'repete', 'pacote', 'provapacote'):
        print(AJUDA)
    elif not CFG:
        sys.exit(T('PAROU: rode primeiro python recomp.py prepara', 'STOPPED: run python recomp.py setup first'))
    elif a[0] == 'tudo':
        tudo(rapido)
    elif a[0] == 'testa':
        sys.exit(1 if testa(rapido)[0] else 0)
    elif a[0] == 'janela':
        janela(int(a[1]) if len(a) > 1 else 600)
    elif a[0] == 'joga':
        subprocess.Popen([os.path.join(RAIZ, 'build', 'DemonsCrest.exe')], cwd='build')
    else:
        globals()[a[0]]()
