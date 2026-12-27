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
  python recomp.py sorteio [N]          randomizer: N seeds com opções sorteadas têm que sair iguais às do DCOR (--tabelas relê os dados dele)
  python recomp.py rando [N]            randomizer: N seeds jogadas ao lado da ROM do DCOR, trecho por trecho (a ROM fica só em build/; LOJA=1 só com o Shopsanity; --do-pacote usa o programa do pacote)
  python recomp.py insano [N]           randomizer, modo Insano: confere dados/insano.txt com a ROM, N seeds e cada lugar novo quebrado no jogo
  python recomp.py fim                  randomizer, Dark Demon por último: os dois caminhos jogados do mapa ao final 4
  python recomp.py fotos                PNG de cada área em saida/fotos
  python recomp.py janela [N]           o programa de verdade, escondido e mudo, por N quadros
  python recomp.py arte                 recorta de novo as peças do menu
  python recomp.py exporta              relê o decomp (só se as fontes de lá mudarem)
  python recomp.py joga                 abre o jogo
  python recomp.py pacote               monta em build/pacote o programa pra outras pessoas (sem ROM) e o .zip
  python recomp.py traducao             o C que o pacote faz da ROM, comparado com o do traduz.py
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
  python recomp.py seeds [N]            randomizer: N seeds with random options must match DCOR's (--tabelas reads its data again)
  python recomp.py rando [N]            randomizer: N seeds run side by side with DCOR's ROM, piece by piece (that ROM stays in build/)
  python recomp.py photos               one PNG per area in saida/fotos
  python recomp.py window [N]           the real program, hidden and silent, for N frames
  python recomp.py art                  cuts the menu pieces again
  python recomp.py export               reads the decompilation again (only if its sources changed)
  python recomp.py play                 opens the game
  python recomp.py package              builds the ROM-free program for other people in build/pacote, plus the .zip
  python recomp.py testpackage          uses the package as a player would: refuses wrong ROMs, builds, compares, menu and recorded game
""")
INGLES = dict(setup='prepara', all='tudo', translate='traduz', build='compila', test='testa', slowdown='lentidao', recording='gravacao', review='revisa', replay='repete', compare='confere', photos='fotos', window='janela',
              art='arte', export='exporta', play='joga', package='pacote', testpackage='provapacote', seeds='sorteio', **{'--quick': '--rapido', '--redo': '--refaz', '--import': '--importa'})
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


def compila():
    """Ninja + MSVC: só recompila o que mudou."""
    t = time.time()
    os.makedirs('build', exist_ok=True)
    sdl = SDL
    comuns = ['nucleo/' + f for f in sorted(os.listdir('nucleo')) if f.endswith('.c')] + ['src/rt.c', 'src/ganchos.c', 'src/gravacao.c', 'src/sorteio.c', 'src/itens_gfx.c', 'src/rando.c', 'src/rando_loja.c', 'src/rando_preset.c', 'gerado/ganchos_tab.c']
    jogo = ['gerado/' + f for f in sorted(os.listdir('gerado')) if f.endswith('.c') and f not in ('ganchos_tab.c', 'cabecalho.c', 'lista.c')]
    so_pacote = ['gerado/cabecalho.c', 'gerado/lista.c', 'src/traduz.c', 'src/compila.c', 'src/arte.c', 'src/montador.c']
    n = ['cflags = /nologo /O2 /Ob3 /MD /std:c11 /utf-8 /W3 /wd4244 /wd4267 /wd4146 /wd4996 /wd4018 /wd4305 /D_CRT_SECURE_NO_WARNINGS',
         'rule cc', '  command = cl $cflags $extra /c $in /Fo$out', '  description = C $in',
         'rule link', '  command = link /nologo /INCREMENTAL:NO /OUT:$out @$out.rsp $libs', '  rspfile = $out.rsp', '  rspfile_content = $in_newline']
    obj = lambda c: 'build/obj/' + re.sub(r'\W', '_', c[:-2]) + '.obj'
    # cabeçalhos declarados à mão: a saída do /showIncludes sai no idioma do Windows e o ninja não a entendia
    h = lambda d: ['%s/%s' % (d, f) for f in sorted(os.listdir(d)) if f.endswith('.h')]
    dep = {}
    for c in comuns + jogo + ['src/teste.c', 'src/teste_rando.c', 'src/teste_insano.c', 'src/teste_fim.c', 'src/menu.c', 'src/rando_tela.c', 'src/main.c'] + so_pacote:
        d = h('nucleo') + (h('src') if not c.startswith('nucleo') else []) + (['gerado/ops.h'] if c.startswith('gerado/bloco') else []) + \
            (['gerado/arte.h'] if c == 'src/menu.c' else [])
        if c.startswith('gerado') and c not in so_pacote:
            d = [x for x in d if x not in ('src/menu.h', 'src/ganchos.h', 'src/gravacao.h', 'src/modulo.h', 'src/montador.h', 'src/canais.h', 'src/sorteio.h', 'src/itens_gfx.h', 'src/sorteio_dados.h', 'src/rando.h', 'src/rando_dados.h', 'src/teste_rando.h', 'src/rando_tela.h', 'src/rando_textos.h', 'src/rando_preset.h', 'src/insano_dados.h')]
        dep[c] = d
        if c in so_pacote:
            continue
        n.append('build %s: cc %s | %s' % (obj(c), c, ' '.join(d)))
        if c == 'src/main.c':
            n.append('  extra = /I%s/include' % sdl)
    base = ' '.join(map(obj, comuns + jogo))
    n += ['rule rc', '  command = rc /nologo /fo$out $in']
    n += ['build build/obj/recurso.res: rc src/recurso.rc | dados/icone.ico src/programa.manifest']
    n += ['build build/dc_teste.exe: link %s %s' % (base, obj('src/teste.c') + ' ' + obj('src/teste_rando.c') + ' ' + obj('src/teste_insano.c') + ' ' + obj('src/teste_fim.c')),
          'build build/DemonsCrest.exe: link %s %s %s build/obj/recurso.res' % (base, obj('src/menu.c') + ' ' + obj('src/rando_tela.c'), obj('src/main.c')),
          '  libs = /SUBSYSTEM:WINDOWS /MANIFEST:NO /LIBPATH:%s/lib/x64 SDL2main.lib SDL2.lib shell32.lib user32.lib gdi32.lib comdlg32.lib' % sdl,
          'default build/dc_teste.exe build/DemonsCrest.exe', '']
    # o programa do pacote: sem nada da ROM, sem depender do Visual C++ instalado (/MT); o jogo é traduzido e compilado no PC da pessoa (src/traduz.c e src/compila.c)
    n.insert(1, 'cpacote = ' + n[0].split(' = ')[1].replace('/MD', '/MT') + ' /DDC_PACOTE')
    objp = lambda c: 'build/obj_pacote/' + re.sub(r'\W', '_', c[:-2]) + '.obj'
    for c in comuns + so_pacote + ['src/teste.c', 'src/teste_rando.c', 'src/teste_insano.c', 'src/teste_fim.c', 'src/menu.c', 'src/rando_tela.c', 'src/main.c']:
        n += ['build %s: cc %s | %s' % (objp(c), c, ' '.join(x for x in dep[c] if x != 'gerado/arte.h')), '  cflags = $cpacote',
              '  extra = ' + ('/I%s/include' % sdl if c in ('src/main.c', 'src/montador.c') else '')]
    base = ' '.join(map(objp, comuns + so_pacote[:5]))
    n += ['build build/pacote_bin/teste.exe: link %s %s build/obj/recurso.res' % (base, objp('src/teste.c') + ' ' + objp('src/teste_rando.c') + ' ' + objp('src/teste_insano.c') + ' ' + objp('src/teste_fim.c')), '  libs = /MANIFEST:NO',
          'build build/pacote_bin/DemonsCrest.exe: link %s %s build/obj/recurso.res' % (base, ' '.join(map(objp, ['src/montador.c', 'src/menu.c', 'src/rando_tela.c', 'src/main.c']))),
          '  libs = /SUBSYSTEM:WINDOWS /MANIFEST:NO /LIBPATH:%s/lib/x64 SDL2main.lib SDL2.lib shell32.lib user32.lib gdi32.lib comdlg32.lib bcrypt.lib' % sdl, '']
    open('build.ninja', 'w', encoding='utf-8', newline='\n').write('\n'.join(n))
    if not os.path.exists('gerado/arte.h'):          # a arte do menu sai do próprio jogo: precisa do dc_teste antes
        ninja('build/dc_teste.exe')
        arte()
    ninja('')
    if not os.path.exists('build/SDL2.dll'):
        shutil.copy(sdl + '/lib/x64/SDL2.dll', 'build/SDL2.dll')
    os.makedirs('build/dados', exist_ok=True)       # a letra da tela do randomizer; no pacote já vai junto
    for f in ('Roboto-Regular.ttf', 'Roboto-Bold.ttf'):
        if not os.path.exists('build/dados/' + f):
            shutil.copy('pacote/fontes/' + f, 'build/dados/')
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
        if nome.startswith('rando'):
            shutil.copytree('pacote/fontes', p + '/dados')
        if nome == 'rando_loja':
            os.makedirs(p + '/fora')
            open(p + '/fora/Só poções.json', 'w', encoding='utf-8').write('{"name": "x", "advanced": {"diff": "2", "pool": ["potion", "crests"], "density": 33, "shop": "rando", "value": "insane", "starter": "claw"}}')
            open(p + '/fora/ruim.json', 'w').write('{"advanced": ')
        if nome == 'crest':
            os.makedirs(p + '/salvos')
            shutil.copy('saida/crests/estado1.dc', p + '/salvos')
        open(p + '/config.ini', 'w', encoding='utf-8').write('; comentario\n' + base + '\n' + ini + '\ntecla_B=X\n')
        subprocess.run([os.path.join(RAIZ, p, os.path.basename(PROGRAMA[0])), '--oculta', '--roteiro', roteiro], cwd=p, env=env, timeout=170, stdout=subprocess.DEVNULL)
        log = {l.split()[0]: dict(x.split('=') for x in l.split()[1:]) for l in open(p + '/roteiro.log', encoding='utf-8')}
        cfg = open(p + '/config.ini', encoding='utf-8').read()
        log['textos'] = {f: open(p + '/spoilers/' + f, encoding='utf-8').read() for f in os.listdir(p + '/spoilers')} if os.path.isdir(p + '/spoilers') else {}
        log['presets'] = {f: json.load(open(p + '/presets/' + f, encoding='utf-8')) for f in os.listdir(p + '/presets')} if os.path.isdir(p + '/presets') else {}
        for f in [f for f in os.listdir(p) if f.startswith('rando_') and f.endswith('.bmp')]:
            shutil.move(p + '/' + f, 'saida/' + f)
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
    casos = [('opcoes', 'idioma=0', '0:3,' + baixo * 2 + ok + geral + sons + extras + baixo + ok + 'log=fim'),
             ('controles', 'idioma=0', '0:3,' + baixo * 2 + ok + aba * 2 + 'log=a,' + ok + 'log=espera,tecla=I,0:2,log=tecla,' + baixo + dir_ + ok + 'botao=x,0:2,log=botao,' + esq + ok +
              'tecla=I,0:2,log=troca,' + ok + 'tecla=F9,log=reservada,ESC,0:2,log=cancela,' + '32:2,0:2,' * 17 + ok + 'log=padrao'),
             ('mouse', 'idioma=0', '0:3,mouse=60:98,0:1,clique=60:98,0:2,log=opcoes,clique=60:42,log=tela_cheia,clique=190:57,log=menos,clique=224:57,clique=224:57,log=mais,'
              'clique=88:14,clique=224:42,clique=190:42,clique=190:42,log=volume,clique=148:14,0:1,clique=205:53,0:1,log=captura,botao=y,0:2,log=controle,clique=54:14,clique=60:87,0:2,log=fim'),
             # salvar uma vez e carregar três, salvar de novo, trocar de vaga, salvar em outra tecla e no controle, tirar do controle
             ('atalhos', 'idioma=0', '0:3,' + ok + '0:300,log=s1,tecla=F5,0:200,tecla=F7,log=c1,0:200,tecla=F7,log=c2,0:90,tecla=F7,log=c3,0:100,tecla=F5,0:200,tecla=F7,log=c4,'
              'tecla=F6,0:40,log=v0,tecla=F7,log=vazia,tecla=F6,0:1,tecla=F6,0:1,tecla=F6,0:30,tecla=F7,log=v1,F1,0:3,' + aba * 2 + baixo * 14 + ok + 'tecla=K,0:3,' + dir_ + ok + 'botao=rightstick,0:3,log=mapa,F1,0:50,'
              'log=k0,tecla=K,0:100,tecla=F7,log=k1,0:20,tecla=F5,0:30,tecla=F7,log=k2,0:20,log=p0,botao=rightstick,0:60,tecla=F7,log=p1,F1,0:3,' + aba * 2 + baixo * 14 + dir_ + ok + 'tecla=Delete,0:3,log=tirou'),
             ('rapido', 'idioma=0\nvelocidade=0', '0:3,' + ok + '0:300,' + ''.join('log=a%d,segura=Tab:120,log=b%d,F1,0:3,' % (i, i) + '1024:2,0:2,' + baixo * 2 + dir_ + 'F1,0:3,' for i in range(8))),
             # Sobre: abre pelo menu, os ícones levam aos canais (teclado e mouse), voltar cai no item Sobre
             ('sobre', 'idioma=0', '0:3,' + baixo * 3 + ok + '0:2,log=abre,foto=sobre,' + esq + ok + 'log=twitch,' + esq + ok + 'log=youtube,1:2,0:2,log=volta,' + ok + 'log=denovo,mouse=191:70,0:1,clique=191:70,0:2,log=mtwitch,'
              'clique=165:70,0:2,log=myoutube,clique=120:192,0:2,log=mvolta'),
             # L e R trocam; outra tecla em Controles; desligado não troca; versão japonesa chega no jogo
             ('crest', 'idioma=0', '0:3,' + ok + '0:300,tecla=F7,0:10,log=x0,segura=W:4,0:30,log=x1,segura=W:4,0:30,log=x2,segura=Q:4,0:30,log=x3,botao=leftshoulder,0:30,log=x4,F1,0:3,' + aba * 2 + baixo * 13 + ok +
              'tecla=K,0:3,F1,0:20,segura=W:4,0:30,log=x5,segura=K:4,0:30,log=x6,F1,0:3,1024:2,0:2,' + ok + baixo * 3 + ok + 'F1,0:20,segura=K:4,0:30,log=x7'),
             ('pausa', 'idioma=1', ate_jogo + 'log=jogo,F1,log=f1,0:90,log=f1b,F1,0:60,log=volta,ESC,0:3,log=esc,1:2,0:3,log=b,0:5,F1,0:3,' + '16:2,0:2,' * 3 + ok + 'log=pede,' + ok + '0:30,log=reinicio'),
             # randomizer pelo mouse: dificuldade 5 liga o anti-softlock, crest inicial, pular o Somulo, nome escrito, spoiler em texto, jogar, salvar, sair, jogo original, e o save traz a seed
             ('rando', 'idioma=0', '0:3,clique=60:80,0:2,log=abre,clique=590:158,0:1,log=dif5,clique=60:464,0:1,log=preso,clique=348:158,0:1,clique=540:239,0:1,clique=60:276,0:1,clique=530:464,0:1,clique=300:464,0:1,log=opcoes,'
              'clique=200:630,0:1,8:2,0:2,16:2,0:2,texto=apaga,clique=200:630,texto=live,texto= de Sextaa,texto=apaga,0:1,log=nome,clique=936:620,0:2,log=spoiler,clique=1090:620,0:2,clique=1090:620,0:2,foto=rando_spoiler,clique=1118:40,0:2,foto=rando_simples,'
              'clique=1090:620,0:60,log=joga,' + start * 40 + '0:200,log=dentro,tecla=F5,0:60,F1,0:3,' + baixo * 4 + ok + 'log=pede,' + ok + '0:5,log=inicio,' + ok + '0:60,log=original,tecla=F7,0:30,log=volta,0:60,log=anda'),
             # e só com o controle: guia Avançado, listas, travas, densidade, prioridade, Esc fecha a lista
             ('rando_adv', 'idioma=1\nrando_nome=Hand Flier Crawler Air Belth', '0:3,' + baixo + ok + '0:2,' + aba + 'log=guia,' + '32:2,0:2,' * 4 + 'log=foco,' + ok + '32:2,0:2,' + 'foto=rando_lista,' + ok + 'log=acesso,' + '32:2,0:2,' * 7 + 'log=somulo,' + ok + '32:2,0:2,' + ok + 'log=simn,'
              'clique=670:311,0:1,clique=670:424,0:1,log=remocao,clique=294:245,0:1,clique=294:340,0:1,log=trava,ESC,0:1,log=fechou,clique=730:281,0:1,log=dens,clique=1050:305,0:1,log=prio,clique=1090:620,0:60,log=joga'),
             # o que o Neitan fez em 27/12: marcou o Skip Somulo na Simples e jogou com a Avançado aberta. E o caminho de volta: o que muda na Avançado aparece na Simples
             ('rando_guias', 'idioma=0\nrando_nome=Fang Claw Potion Flamelord Pago', '0:3,' + baixo + ok + '0:2,clique=300:464,0:1,clique=60:276,0:1,clique=348:158,0:1,clique=228:80,0:2,log=avancado,foto=rando_guias,clique=294:395,0:1,clique=294:452,0:1,clique=100:80,0:2,'
              'log=simples,clique=228:80,0:2,clique=1090:610,0:60,log=joga,' + start * 40 + '0:200,log=dentro'),
             # Dark Demon: Chefes Sorteados com - e +, chefe final e Phalanx aberto na Simples; na Avançado, a remoção de 4 travada, preset, a lista do chefe final, spoiler e jogar
             ('rando_demon', 'idioma=0\nrando_nome=Fang Claw Potion Flamelord Pago', '0:3,' + baixo + ok + '0:2,clique=60:313,0:1,log=sorteados,clique=244:313,0:1,clique=244:313,0:1,log=mais,clique=202:313,0:1,log=menos,' + '128:2,0:2,' * 9 + 'log=doze,' +
              '64:2,0:2,' * 4 + 'clique=200:389,0:1,clique=300:501,0:1,log=simples,foto=rando_demon,clique=228:80,0:2,log=avancado,clique=670:311,0:1,clique=670:424,0:1,log=travada,ESC,0:1,arquivo=presets/Demon.json,clique=386:125,0:1,log=salvo,'
              'clique=294:335,0:1,clique=294:420,0:1,log=direto,clique=260:125,0:1,clique=294:182,0:1,log=voltou,clique=936:620,0:2,clique=1090:620,0:2,clique=1118:40,0:2,clique=1090:610,0:60,log=joga,' + start * 40 + '0:200,log=dentro,'
              'tecla=F5,0:60,F1,0:3,' + baixo * 4 + ok * 2 + '0:5,' + ok + '0:60,log=original,tecla=F7,0:30,log=volta'),
             # Shopsanity, Valor e presets: salva, muda (vira Custom), escolhe de volta na lista, carrega um de fora, um estragado, um com nome repetido; spoiler com as lojas; joga
             ('rando_loja', 'idioma=0\nrando_guia=1\nrando_nome=Fang Claw Potion Flamelord Pago', '0:3,' + baixo + ok + '0:2,log=abre,clique=670:401,0:1,clique=670:458,0:1,clique=670:431,0:1,clique=670:292,0:1,log=loja,arquivo=presets/Loja barata.json,'
              'clique=386:125,0:1,log=salvo,clique=670:401,0:1,clique=670:431,0:1,log=mudou,clique=260:125,0:1,foto=rando_presets,clique=294:182,0:1,log=voltou,clique=354:125,0:1,log=cancelou,arquivo=fora/ruim.json,clique=354:125,0:1,log=ruim,arquivo=fora/Só poções.json,'
              'clique=354:125,0:1,log=fora,clique=670:431,0:1,clique=670:292,0:1,arquivo=outra.json,clique=386:125,0:1,log=outra,clique=260:125,0:1,clique=294:182,0:1,log=lista,clique=936:620,0:2,clique=954:81,0:1,foto=rando_lojas,clique=1090:620,0:2,'
              'clique=1118:40,0:2,clique=1090:610,0:60,log=joga,' + start * 40 + '0:200,log=dentro'),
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
    d, cfg = r['rando']
    simples = lambda k: d[k]['rando_simples'].split('_')          # S modo dif objetivo anti pulo crest cabeçada
    exige('randomizer: o menu abre a tela', d['abre']['menu'] == '4')
    exige('randomizer: a dificuldade 5 liga e prende o anti-softlock', simples('dif5')[2] == '5' and simples('dif5')[4] == '1' and simples('preso')[4] == '1')
    exige('randomizer: opções pelo mouse (%s)' % d['opcoes']['rando_simples'], simples('opcoes') == ['S', '0', '3', '1', '1', '1', '1', '0'])
    exige('randomizer: escrever o nome (%s)' % d['nome']['rando_nome'], d['nome']['rando_nome'] == 'live_de_Sexta' and 'rando_nome=Live De Sexta' in cfg)
    txt = d['textos'].get('Live De Sexta.txt', '')
    exige('randomizer: spoiler em texto, um arquivo só', len(d['textos']) == 1 and txt.count('\n') > 130 and 'Fase 1' in txt and '-- 5 --' in txt)
    seed = 'S_0_3_1_1_1_1_0_L1_Live_De_Sexta'                # L1 = LOGICA_ATUAL, do sorteio.h
    exige('randomizer: jogar liga a seed e recomeça', d['joga']['seed'] == seed and d['joga']['menu'] == '0' and int(d['joga']['quadros']) < 120)
    exige('randomizer: começa na área 1 com a crest da seed (crests %s)' % d['dentro']['crest'], d['dentro']['area'] == '1' and int(d['dentro']['crest'], 16) & 0x15 and d['dentro']['seed'] == seed)
    exige('randomizer: menu inicial pede confirmação e desliga a seed', d['pede']['menu'] == '2' and d['inicio']['menu'] == '1' and d['inicio']['seed'] == 'nenhuma' and d['original']['menu'] == '0' and d['original']['seed'] == 'nenhuma')
    exige('randomizer: o estado salvo traz a seed de volta', d['volta']['seed'] == seed and d['volta']['crest'] == d['dentro']['crest'] and d['volta']['area'] == '1' and int(d['anda']['quadros']) > int(d['volta']['quadros']))
    d, cfg = r['rando_adv']
    av = lambda k: d[k]['rando_avancado'].split('_')              # A nivel densidade categorias objetivo crest acesso remocao hp cabecada loja valor ritmo chave sorteiaCat pulo anti prioForte inicio prio...
    exige('randomizer: guia Avançado, listas pelo controle', d['guia']['rando_guia'] == '1' and av('acesso')[6] == '1' and av('acesso')[1] == '3')
    exige('randomizer: Skip Somulo pela lista', av('simn')[15] != av('somulo')[15])
    exige('randomizer: remoção de 4 liga o anti-softlock e trava 4 crests; Esc fecha a lista', av('remocao')[7] == '4' and av('remocao')[16] == '1' and av('trava')[4] == '0' and d['fechou']['menu'] == '4')
    exige('randomizer: densidade e prioridade', av('dens')[2] == '71' and d['dens']['rando_dificuldade'] == '0' and av('prio')[19 + 4] == '1' and av('prio')[19 + 27] == '0')
    linha = next((l for l in cfg.splitlines() if l.startswith('rando_avancado=')), '').split('=')[-1].split()
    exige('randomizer: as opções avançadas ficam inteiras no config.ini', len(linha) == 49 and linha == av('joga') and 'rando_guia=1' in cfg)
    g = r['rando_guias'][0]
    ga, gs = g['avancado']['rando_avancado'].split('_'), g['simples']['rando_simples'].split('_')
    exige('randomizer: o que é marcado na Simples vale na Avançado (Somulo, objetivo)', g['avancado']['rando_guia'] == '1' and ga[15] == '1' and ga[4] == '1')
    exige('randomizer: e o da Avançado vale na Simples (Head Butt)', g['simples']['rando_guia'] == '0' and gs[7] == '1' and gs[5] == '1')
    exige('randomizer: Skip Somulo marcado na Simples, jogando pela Avançado, começa na área 1', g['joga']['seed'].startswith('A_') and g['dentro']['area'] == '1')
    exige('randomizer: joga pela guia Avançado', d['joga']['seed'].startswith('A_') and d['joga']['seed'].endswith('Hand_Flier_Crawler_Air_Belth') and d['joga']['menu'] == '0')
    d, cfg = r['rando_demon']
    sd = lambda k: (d[k]['rando_simples'].split('_') + ['0'] * 3)[:11]          # ... cabeçada fim chefes castelo
    ad = lambda k: (d[k]['rando_avancado'].split('_') + ['0'] * 3)[:52]
    exige('randomizer: Chefes Sorteados, com - e + pelo mouse e pelo controle (%s)' % [sd(k)[9] for k in ('sorteados', 'mais', 'menos', 'doze')], [sd(k)[3] for k in ('sorteados', 'mais')] == ['6', '6'] and [sd(k)[9] for k in ('sorteados', 'mais', 'menos', 'doze')] == ['6', '8', '7', '12'])
    exige('randomizer: chefe final e Phalanx aberto, iguais nas duas guias', sd('simples')[8:] == ['1', '8', '1'] and ad('avancado')[49:] == ['1', '8', '1'] and ad('avancado')[4] == '6')
    exige('randomizer: com o Dark Demon, a remoção de 4 não entra', ad('travada')[7] == '0')
    p = d['presets'].get('Demon.json', {}).get('advanced', {})
    exige('randomizer: preset com o Dark Demon, ida e volta', [p.get(k) for k in ('goal', 'final', 'boss_count', 'open_phalanx')] == ['random_bosses', 'heaven_crest', 8, 'yes'] and ad('direto')[49] == '2' and d['direto']['rando_preset'] == '' and ad('voltou') == ad('salvo'))
    txt = ''.join(d['textos'].values())
    exige('randomizer: spoiler com os 8 chefes e o chefe final', 'Chefes Sorteados' in txt and 'Dark Demon (Heaven Crest)' in txt and txt.split('\n')[5].count(',') == 7)
    exige('randomizer: joga com o Dark Demon, e o save traz tudo de volta', d['joga']['seed'].startswith('A_') and '_1_8_1_L1_' in d['joga']['seed'] and d['original']['seed'] == 'nenhuma' and d['volta']['seed'] == d['joga']['seed'] and 'rando_preset=Demon' in cfg)
    d, cfg = r['rando_loja']
    p = d['presets']
    exige('randomizer: Shopsanity e Valor pela lista, sem mudar a dificuldade', av('loja')[10] == '1' and av('loja')[11] == '0' and d['loja']['rando_dificuldade'] == d['abre']['rando_dificuldade'])
    exige('randomizer: salvar preset (%s)' % sorted(p), d['salvo']['rando_preset'] == 'Loja_barata' and p['Loja barata.json']['advanced']['shop'] == 'yes' and p['Loja barata.json']['advanced']['value'] == 'cheap')
    exige('randomizer: mexer numa opção vira Custom, e escolher o preset traz de volta', d['mudou']['rando_preset'] == '' and av('mudou')[10] == '0' and d['voltou']['rando_preset'] == 'Loja_barata' and av('voltou') == av('salvo'))
    exige('randomizer: cancelar ou abrir preset estragado não muda nada', d['cancelou']['rando_avancado'] == d['ruim']['rando_avancado'] == d['voltou']['rando_avancado'] and d['ruim']['rando_preset'] == 'Loja_barata')
    exige('randomizer: preset de fora entra na pasta', d['fora']['rando_preset'] == 'Só_poções' and av('fora')[2] == '33' and av('fora')[3] == '5' and av('fora')[5] == '4' and av('fora')[10:12] == ['2', '3'] and 'Só poções.json' in p)
    exige('randomizer: preset salvo em outra pasta também entra na lista', d['outra']['rando_preset'] == 'outra' and p['outra.json']['advanced']['value'] == 'cheap' and d['lista']['rando_preset'] == 'Loja_barata')
    txt = ''.join(d['textos'].values())
    exige('randomizer: spoiler com as lojas e os preços', '== Lojas ==' in txt and txt.count(' G.P.)') == 4 and 'Shopsanity: Sim (Valor: Barato)' in txt)
    exige('randomizer: joga com o Shopsanity', d['joga']['seed'].startswith('A_') and d['joga']['seed'].split('_')[10] == '1' and d['dentro']['menu'] == '0' and 'rando_preset=Loja barata' in cfg)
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
        open(p + '/config.ini', 'w', encoding='utf-8').write(rom + '\ngravar=1\nrando_nome=Live De Sexta\nrando_simples=S 2 3 0 1 1 1 1\n')
        sorte = lambda n: ','.join('%d:%d' % (rnd.choice((0, 64, 128)) | rnd.choice((0, 0, 1, 2, 3, 16, 32)), rnd.randint(4, 30)) for _ in range(n))
        rot = '0:3,8:2,0:60,' + '8:3,0:27,' * 40 + sorte(120) + ',tecla=F5,' + sorte(60) + ',tecla=F7,' + sorte(40) + ',tecla=F7,segura=Tab:40,' + sorte(50)
        if s % 2:                                    # muda opção no meio e reinicia pelo menu
            rot += ',F1,0:3,' + '32:2,0:2,' * 3 + '8:2,0:2,F1,' + sorte(60) + ',F1,0:3,' + '16:2,0:2,' * 3 + '8:2,0:2,8:2,0:300,' + '8:3,0:27,' * 40 + sorte(60)
        if s == 5:                                   # randomizer: joga uma seed, salva, sai pro menu inicial, joga o original e carrega o save, que traz a seed
            rot = '0:3,32:2,0:2,8:2,0:2,8:2,0:60,' + '8:3,0:27,' * 40 + sorte(120) + ',tecla=F5,' + sorte(60) + ',F1,0:3,' + '32:2,0:2,' * 4 + '8:2,0:2,8:2,0:5,8:2,0:60,' + '8:3,0:27,' * 30 + sorte(50) + ',tecla=F7,' + sorte(120)
        a = ['--roteiro', rot] if s else ['--direto', '--quadros', '3600']                 # a 0 roda no ritmo de verdade, com a carga de música acelerada
        subprocess.run([os.path.join(RAIZ, p, os.path.basename(PROGRAMA[0])), '--oculta', '--prova', '700'] + a, cwd=p, env=env, timeout=200, stdout=subprocess.DEVNULL)
        g = [f for f in os.listdir(p + '/gravacoes') if f.endswith('.dcg')][0]
        v = refaz(p + '/gravacoes/' + g)
        if s == 5 and open(p + '/gravacoes/' + g[:-3] + 'txt', encoding='utf-8').read().count('SEED S ') != 2:
            v = [('a seed não entrou e voltou', 1)]
        tam = os.path.getsize(p + '/gravacoes/' + g)
        shutil.rmtree(p)
        return s, v, tam
    ruins = 0
    with cf.ThreadPoolExecutor(6) as ex:
        for s, v, tam in ex.map(uma, range(6)):
            ig = [re.search(r'igual=(-?\d)', o).group(1) if 'igual=' in o else 'erro' for o, _ in v]
            ok = all(i == '1' for i in ig[:-1]) and ig[-1] == '-1' and len(ig) > 3
            ruins += not ok
            print('  %-5s partida %d: %d quadros, %d trechos, iguais %d de %d' % ('ok' if ok else 'RUIM', s, sum(int(re.search(r'quadros=(\d+)', o).group(1)) for o, _ in v if 'quadros=' in o), len(ig), ig.count('1'), len(ig) - 1))
    if ruins:
        sys.exit(T('PAROU: a repetição divergiu da gravação', 'STOPPED: the replay diverged from the recording'))


def sorteio():
    """O sorteio do randomizer contra o do DCOR, que é outro projeto: só se lê. A pasta dele fica no caminhos.json ("dcor")."""
    dcor = CFG.get('dcor', '')
    if not os.path.isdir(dcor):
        sys.exit(T('PAROU: ponha a pasta do DCOR em "dcor", no caminhos.json', 'STOPPED: set the DCOR folder as "dcor" in caminhos.json'))
    if '--tabelas' in sys.argv:
        return roda([sys.executable, 'ferramentas/sorteio.py', 'tabelas', dcor, ROM])
    global TESTE
    if '--do-pacote' in sys.argv:                      # as mesmas provas, com o programa que vai pra outras pessoas
        ninja('build/pacote_bin/teste.exe build/pacote_bin/DemonsCrest.exe')
        TESTE = os.path.join(RAIZ, 'build', 'pacote_bin', 'teste.exe')
    n = next((v for v in sys.argv[2:] if v.isdigit()), '')
    if sys.argv[1] != 'rando':
        return roda([sys.executable, 'ferramentas/sorteio.py', 'confere', dcor, ROM, TESTE, n or '2000'])
    r = subprocess.run([sys.executable, 'ferramentas/sorteio.py', 'par', dcor, ROM, TESTE, n or '48', lugares(range(N_AREAS))])
    pasta = 'build/rando' + os.environ.get('PARTE', '')
    f = [pasta + '/' + f for f in os.listdir(pasta) if f.endswith('.faltas')]
    if junta_faltas(f):
        print(T('há código novo sem tradução: rode tudo', 'there is new untranslated code: run all'))
    for v in f:
        if os.environ.get('OLHA'):
            print(v, open(v).read().split('\n'))
        os.remove(v)
    if r.returncode:
        sys.exit(T('PAROU: o recomp e o DCOR deram resultados diferentes (acima)', 'STOPPED: the recomp and DCOR gave different results (above)'))


rando = sorteio


def insano():
    """Modo Insano: confere dados/insano.txt com a ROM, mede o sorteio (N seeds) e quebra no jogo cada um dos lugares novos."""
    if os.path.exists('../DC_decomp/projeto/ferramentas/combo/auditoria/mapa_colisao.py'):
        roda([sys.executable, 'ferramentas/insano.py'])
    else:                                            # quem baixou do git: o src/insano_dados.h já vem conferido
        print(T('sem o decomp ao lado: pulo a conferência do dados/insano.txt com a ROM e uso a lista que já vem pronta', 'no decomp next to this folder: skipping the check of dados/insano.txt against the ROM, using the list that comes ready'))
    ninja('build/dc_teste.exe')
    n = next((v for v in sys.argv[2:] if v.isdigit()), '4000')
    os.makedirs('build/insano', exist_ok=True)
    partes = int(os.environ.get('NUCLEOS') or min(12, max(1, (os.cpu_count() or 4) - 4)))
    ps = [subprocess.Popen([TESTE, ROM, '--insano', '%d/%d' % (i, partes)], stdout=subprocess.PIPE, text=True, encoding='utf-8', errors='replace') for i in range(partes)]
    mede = subprocess.run([sys.executable, 'ferramentas/insano_mede.py', ROM, TESTE, n])
    saidas = [p.communicate()[0] for p in ps]
    ruins = [l for s in saidas for l in s.splitlines() if l.startswith('RUIM')]
    provas = sum(int(l.split('provas=')[1].split()[0]) for s in saidas for l in s.splitlines() if l.startswith('INSANO'))
    for l in ruins:
        print('  ' + l)
    if junta_faltas(['build/insano/p%d.faltas' % i for i in range(partes) if os.path.exists('build/insano/p%d.faltas' % i)]):
        print(T('há código novo sem tradução: rode tudo', 'there is new untranslated code: run all'))
    print(T('insano: %d lugares quebrados no jogo, %d sem o item', 'insane: %d spots broken in game, %d without the item') % (provas, len(ruins)))
    if ruins or mede.returncode or any(p.returncode for p in ps):
        sys.exit(T('PAROU: o modo Insano falhou', 'STOPPED: the Insane mode failed'))


def fim():
    """Dark Demon como último chefe: joga os dois caminhos com botões, do mapa-múndi ao final 4, e confere os chefes vencidos."""
    ninja('build/dc_teste.exe')
    os.makedirs('build/fim', exist_ok=True)
    env = dict(os.environ, FOTOS='build/fim')
    ps = [subprocess.Popen([TESTE, ROM, '--fim', str(m)], stdout=subprocess.PIPE, text=True, encoding='utf-8', errors='replace', env=env) for m in (0, 1, 2, 4, 5, 6)]
    saidas = [p.communicate(timeout=180)[0] for p in ps]
    ruins = [l for s in saidas for l in s.splitlines() if l.startswith('RUIM')]
    provas = sum(int(l.split('provas=')[1].split()[0]) for s in saidas for l in s.splitlines() if l.startswith('FIM provas'))
    for l in ruins:
        print('  ' + l)
    if junta_faltas([f for f in ('build/fim/p%d.faltas' % m for m in (0, 1, 2, 4, 5, 6)) if os.path.exists(f)]):
        print(T('há código novo sem tradução: rode tudo', 'there is new untranslated code: run all'))
    print(T('fim: %d provas, %d falhas (imagens em build/fim)', 'fim: %d checks, %d failures (pictures in build/fim)') % (provas, len(ruins)))
    if ruins or any(p.returncode for p in ps):
        sys.exit(T('PAROU: o Dark Demon falhou', 'STOPPED: the Dark Demon failed'))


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


CLANG = ('https://github.com/mstorsjo/llvm-mingw/releases/download/20261215/llvm-mingw-20261215-ucrt-x86_64.zip', '3a8a99a53ba23f48e8f9c41214e3170a97aeb1b0b7d9dd2eb4e2c514669a2797')


def compilador():
    """O Clang que vai no pacote e compila o jogo no PC da pessoa. Devolve a pasta dele."""
    import hashlib
    import io
    import urllib.request
    import zipfile
    if not os.path.exists('externo/clang'):
        print(T('baixando: ', 'downloading: ') + CLANG[0])
        d = urllib.request.urlopen(CLANG[0]).read()
        if hashlib.sha256(d).hexdigest() != CLANG[1]:
            sys.exit(T('PAROU: o arquivo baixado não é o esperado', 'STOPPED: the downloaded file is not the expected one'))
        zipfile.ZipFile(io.BytesIO(d)).extractall('externo/clang.novo')
        os.rename('externo/clang.novo', 'externo/clang')
    return 'externo/clang/' + os.listdir('externo/clang')[0]


def cabecalho():
    """gerado/cabecalho.c: o console e a semântica das instruções, já juntados num texto só. O programa do pacote manda isso pro compilador antes do jogo, sem precisar de arquivo."""
    import zlib
    c = compilador()
    clang = [os.path.join(RAIZ, c, 'bin', 'clang-23.exe'), '--target=x86_64-w64-mingw32', '-O2', '-std=c11', '-ffreestanding', '-fms-extensions', '-w', '-E', '-x', 'c', '-']
    inc = c + '/lib/clang/' + os.listdir(c + '/lib/clang')[0] + '/include'
    fabrica = set(subprocess.run(clang + ['-dM'], input='', capture_output=True, text=True, check=True).stdout.splitlines())
    r = subprocess.run(clang + ['-P', '-dD', '-nostdinc', '-isystem', inc, '-I.'], input='#define DC_MODULO\n#include "src/modulo.h"\n#include "gerado/ops.h"\n', capture_output=True, text=True)
    if r.returncode:
        sys.exit(T('PAROU: o cabeçalho do pacote falhou\n', 'STOPPED: the package header failed\n') + r.stderr[:2000])
    t = ('\n'.join(l for l in r.stdout.splitlines() if l.strip() and l not in fabrica and not l.startswith('#undef')) + '\n').encode('ascii')
    v = zlib.crc32(CLANG[1].encode(), zlib.crc32(t))
    for f in ('gerado/lista.c', 'gerado/ganchos_tab.c', 'src/traduz.c', 'src/compila.c'):
        v = zlib.crc32(open(f, 'rb').read(), v)
    s = '// GERADO por recomp.py pacote. Não editar.\n#include "../src/modulo.h"\nconst uint32_t rt_versao = 0x%08Xu;\nconst char rt_cabecalho[] = {\n' % v
    s += '\n'.join(','.join(map(str, t[i:i + 40])) + ',' for i in range(0, len(t), 40)) + '\n0};\n'
    if not os.path.exists('gerado/cabecalho.c') or open('gerado/cabecalho.c', encoding='utf-8').read() != s:
        open('gerado/cabecalho.c', 'w', encoding='utf-8', newline='\n').write(s)


def traducao():
    """O C que o programa do pacote faz da ROM tem que ser igual ao do ferramentas/traduz.py, letra por letra (fora os nomes, que são só enfeite)."""
    os.makedirs('build/traducao', exist_ok=True)
    roda([os.path.join(RAIZ, 'build', 'pacote_bin', 'teste.exe'), ROM, '--traduz', 'build/traducao/pacote.c'])
    le = lambda f: [re.sub(r'\b(dc_[0-9A-F]{6}_\d\d)\w*', r'\1', l) for l in open(f, encoding='utf-8').read().split('\n') if l.strip() and not l.lstrip().startswith(('//', '#'))]
    um = le('build/traducao/pacote.c')
    outro = [l for f in sorted(os.listdir('gerado')) if f.startswith('bloco') for l in le('gerado/' + f)] + le('gerado/tabela.c')
    um, outro = (''.join(x).replace(' ', '') for x in (um, outro))
    if um != outro:
        n = next(i for i, (a, b) in enumerate(zip(um, outro)) if a != b) if um[:len(outro)] != outro[:len(um)] else min(len(um), len(outro))
        sys.exit(T('PAROU: a tradução do pacote é diferente:\n  %s\n  %s', 'STOPPED: the package translation is different:\n  %s\n  %s') % (um[n - 80:n + 80], outro[n - 80:n + 80]))
    print(T('tradução do pacote: %d KB de C, igual à do traduz.py', 'package translation: %d KB of C, same as traduz.py') % (len(um) // 1024))


VERSAO = re.search(r'"ProductVersion", "([\d.]+)"', open(os.path.join(RAIZ, 'src', 'recurso.rc'), encoding='utf-8').read()).group(1)        # o número sai só dali
PACOTE = 'build/pacote_obra/DemonsCrest-Recomp'          # pasta de trabalho, só dos comandos: ninguém joga daqui
PACOTE_ZIP = 'build/pacote/DemonsCrest-Recomp-%s.zip' % VERSAO       # o que se distribui; o resto de build/pacote não é tocado
PACOTE_EXE = 'DemonsCrest-%s.exe' % VERSAO               # regra do Neitan: versão no nome do programa e do zip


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


def sem_rom(pasta):
    """Nenhum trecho da ROM pode ir no pacote: procura nos arquivos nossos qualquer bloco de 24 bytes dela (menos os repetitivos)."""
    rom = open(ROM, 'rb').read()
    blocos = {rom[i:i + 24] for i in range(0, len(rom) - 24, 24) if len(set(rom[i:i + 24])) > 9}
    for d, _, fs in os.walk(pasta):
        if os.path.basename(d) == 'compilador':          # os arquivos oficiais do LLVM
            continue
        for f in fs:
            b = open(os.path.join(d, f), 'rb').read()
            if f != 'SDL2.dll' and not f.endswith('.ttf') and any(b[i:i + 24] in blocos for i in range(len(b) - 23)):
                sys.exit(T('PAROU: há um trecho da ROM em ', 'STOPPED: there is ROM data in ') + os.path.join(d, f))


def pacote():
    """O programa pra outras pessoas: nada da ROM. No PC delas, ele traduz a ROM pra C e compila com o Clang que vai junto (ver src/modulo.h)."""
    import zipfile
    if open('src/recurso.rc', encoding='utf-8').read().count(VERSAO) < 3 or PACOTE_EXE not in open('src/recurso.rc', encoding='utf-8').read():
        sys.exit(T('PAROU: o número da versão não bate em src/recurso.rc', 'STOPPED: the version number does not match in src/recurso.rc'))
    traduz()
    cabecalho()
    compila()
    ninja('build/pacote_bin/teste.exe build/pacote_bin/DemonsCrest.exe')
    traducao()
    clang = compilador()
    limpa(os.path.dirname(PACOTE))
    copia = [('build/pacote_bin/DemonsCrest.exe', PACOTE_EXE), (SDL + '/lib/x64/SDL2.dll', ''), ('pacote/LEIA-ME.txt', ''), ('pacote/README.txt', ''), ('dados/config_padrao.ini', 'dados/')]
    copia += [('pacote/fontes/' + f, 'dados/') for f in os.listdir('pacote/fontes') if f.endswith('.ttf')]
    copia += [(clang + '/bin/' + f, 'compilador/') for f in ('ld.lld.exe', 'libLLVM-23.dll', 'libclang-cpp.dll', 'libc++.dll', 'libunwind.dll')] + [(clang + '/bin/clang-23.exe', 'compilador/clang.exe')]
    copia += [('LICENSE', 'licencas/GPL-3.0.txt'), ('nucleo/LICENSE.txt', 'licencas/LakeSnes.txt'), (SDL + '/LICENSE.txt', 'licencas/SDL2.txt'), (clang + '/LICENSE.TXT', 'licencas/LLVM-Clang.txt'), ('pacote/fontes/LICENSE-Roboto.txt', 'licencas/Roboto.txt')]
    for de, pra in copia:
        d = PACOTE + '/' + pra
        os.makedirs(os.path.dirname(d), exist_ok=True)
        shutil.copy(de, d)
    for f in ('LEIA-ME.txt', 'README.txt'):
        b = open(PACOTE + '/' + f, 'rb').read()
        open(PACOTE + '/' + f, 'wb').write(b.replace(b'{versao}', VERSAO.encode()))
    sem_rom(PACOTE)
    arqs = [os.path.join(d, f) for d, _, fs in os.walk(PACOTE) for f in fs]
    z = PACOTE_ZIP
    os.makedirs(os.path.dirname(z), exist_ok=True)
    with zipfile.ZipFile(z + '.novo', 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as zf:
        for f in arqs:
            zf.write(f, os.path.relpath(f, os.path.dirname(PACOTE)))
    os.replace(z + '.novo', z)
    print(T('pacote pronto: %s (%.1f MB; aberto, %.1f MB em %d arquivos), sem nenhum trecho da ROM', 'package ready: %s (%.1f MB; unpacked, %.1f MB in %d files), with no ROM data') % (
        z, os.path.getsize(z) / 1048576, sum(map(os.path.getsize, arqs)) / 1048576, len(arqs)))


def provapacote():
    """Como quem baixou: pasta com acento, espaço e apóstrofo, PATH só do Windows. Etapas soltas: provapacote monta | testa | menu | repete."""
    global TESTE, PROGRAMA
    p = 'build/prova pacote/João\'s Crest'
    etapas = sys.argv[2:] or ['monta', 'testa', 'menu', 'repete']
    if 'monta' in etapas:
        monta_prova(p)
    p += '/DemonsCrest-Recomp'
    TESTE = os.path.join(RAIZ, 'build', 'pacote_bin', 'teste.exe')       # o dc_teste com a mesma montagem do pacote
    PROGRAMA = [p + '/' + f for f in (PACOTE_EXE, 'SDL2.dll', 'jogo.dll', 'menu.dat')]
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
    vieram = {os.path.relpath(os.path.join(d, f), p) for d, _, fs in os.walk(p) for f in fs}
    exe = os.path.join(RAIZ, p, PACOTE_EXE)
    env = {k: v for k, v in os.environ.items() if not k.upper().startswith(('PYTHON', 'VS', 'INCLUDE', 'LIB'))}
    env.update(PATH=os.environ['SystemRoot'] + '\\System32', SDL_AUDIODRIVER='dummy')
    rom = open(ROM, 'rb').read()
    um = bytearray(rom)
    um[0x12345] ^= 1
    casos = [('um byte trocado', bytes(um), 'MODIFICADA'), ('cabeçalho de título trocado', rom[:0x7FC0] + b'X' * 21 + rom[0x7FD5:], 'NAO_ROM'), ('aumentada', rom + bytes(0x80000), 'MODIFICADA'),
             ('arquivo qualquer', b'nada disso' * 1000, 'NAO_ROM'), ('vazio', b'', 'NAO_ROM'), ('zip', b'PK\3\4' + rom, 'COMPACTADA')]
    jp = os.path.join(os.path.dirname(ROM), "Demon's Blazon - Makai Mura Monshou Hen (Japan).sfc")
    if os.path.exists(jp):
        casos.append(('japonesa', open(jp, 'rb').read(), 'OUTRA_REGIAO'))
    arq = os.path.join(RAIZ, p, '..', 'rom não é.sfc')
    erros = []

    def exige(nome, v):
        print('  %-5s %s' % ('ok' if v else 'RUIM', nome))
        if not v:
            erros.append(nome)
    import threading
    disco = []                                           # (hora, arquivo, tamanho) de cada mudança vista na pasta durante a montagem

    def vigia_pasta(para):
        visto = {}
        while not para.is_set():
            for d in (p, p + '/dados', p + '/compilador'):
                for e in os.scandir(d):
                    try:
                        k = os.stat(e.path).st_size          # o tamanho da listagem só muda quando o arquivo fecha
                    except OSError:
                        continue
                    if visto.get(e.path) != k:
                        if visto.get('pronto'):
                            disco.append((time.time(), e.name, k - (visto.get(e.path) or 0)))
                        visto[e.path] = k
            visto['pronto'] = 1
            time.sleep(0.004)
    for nome, dados, quer in casos + [('americana com cabeçalho de copiadora (.smc)', bytes(512) + rom, 'PRONTO')]:
        open(arq, 'wb').write(dados)
        t = time.time()
        para = threading.Event()
        olho = threading.Thread(target=vigia_pasta, args=(para,), daemon=True)
        if quer == 'PRONTO':
            olho.start()
            time.sleep(0.2)
        r = subprocess.run([exe, '--monta', arq], env=env, cwd=os.environ['SystemRoot'], timeout=600)
        para.set()
        deu = open(p + '/montador.log').read().strip()
        exige('%s: %s (%.1f s)' % (nome, deu, time.time() - t), deu == quer and (r.returncode == 0) == (quer == 'PRONTO') and os.path.exists(p + '/menu.dat') == (quer == 'PRONTO'))
    certo = open(p + '/menu.dat', 'rb').read()
    mexidos = sorted({n for _, n, _ in disco})
    janela = lambda s: max([sum(k for h2, _, k in disco if h <= h2 < h + s and k > 0) for h, _, _ in disco] or [0]) / 1048576
    exige('montagem devagar: só %s; no pior segundo, %.1f MB gravados' % (', '.join(mexidos), janela(1)), set(mexidos) <= {'jogo.a', 'jogo.dll', 'menu.dat', 'config.ini', 'montador.log'} and 'jogo.dll' in mexidos and janela(1) < 4)
    exige('nada sobrou da montagem; jogo.dll com %.1f MB' % (os.path.getsize(p + '/jogo.dll') / 1048576), not os.path.exists(p + '/jogo.a'))
    shutil.copy(p + '/jogo.dll', 'build/pacote_bin/jogo.dll')          # pro teste.exe
    dll = open(p + '/jogo.dll', 'rb').read()

    def entra(nome, vezes):                              # abre pelo caminho de verdade, com a tela escondida, e joga 120 quadros
        if os.path.exists(p + '/janela.log'):
            os.remove(p + '/janela.log')
        subprocess.run([exe, '--oculta', '--direto', '--quadros', '120'], env=env, timeout=600, stdout=subprocess.DEVNULL)
        log = open(p + '/janela.log').read().strip() if os.path.exists(p + '/janela.log') else 'não abriu'
        exige('%s: %s' % (nome, log), re.search(r'quadros 12\d ', log) and 'interpretadas %d,' % (8 * vezes) in log and open(p + '/menu.dat', 'rb').read() == certo)
    entra('abre direto no jogo', 1)
    open(p + '/menu.dat', 'wb').write(certo[:-1] + b'\x55')
    entra('menu.dat estragado: refaz igual e entra no jogo', 2)       # liga o console duas vezes: 8 instruções do boot em cada
    os.remove(p + '/menu.dat')
    entra('sem o menu.dat: refaz igual e entra no jogo', 2)
    ruim = bytearray(dll)
    ruim[-12] ^= 1                                       # o rodapé guarda a versão: esta parece vir de outro programa
    open(p + '/jogo.dll', 'wb').write(ruim)
    entra('jogo.dll de outra versão: compila de novo pela tela e entra no jogo', 2)
    exige('duas montagens dão a mesma jogo.dll, byte a byte', open(p + '/jogo.dll', 'rb').read() == dll)
    # a regra: o que se repete fica na memória. 10 s de F5 e F7 sem parar, mudando opção junto, têm que tocar cada arquivo uma vez só
    alvos, vezes, visto, fim = [p + '/config.ini', p + '/salvos/estado1.dc'], {}, {}, threading.Event()

    def olha():
        while not fim.is_set():
            for a in alvos:
                try:
                    s = os.stat(a)
                    k = (s.st_ino, s.st_mtime_ns)
                except OSError:
                    k = None
                if a in visto and visto[a] != k:
                    vezes[a] = vezes.get(a, 0) + 1
                visto[a] = k
            time.sleep(0.001)
    vigia = threading.Thread(target=olha, daemon=True)
    vigia.start()
    time.sleep(0.1)
    subprocess.run([exe, '--oculta', '--direto', '--spam', '--quadros', '600'], env=env, timeout=100, stdout=subprocess.DEVNULL)
    time.sleep(0.1)
    fim.set()
    vigia.join()
    temporarios = [f for d, _, fs in os.walk(p) for f in fs if f.endswith('.novo')]
    exige('10 s salvando, carregando e mudando opção sem parar: disco tocado %s' % {os.path.basename(a): n for a, n in vezes.items()}, set(vezes) == set(alvos) and max(vezes.values()) <= 2 and not temporarios)
    subprocess.run([exe, '--oculta', '--vaga', '1', '--quadros', '60'], env=env, timeout=100, stdout=subprocess.DEVNULL)
    exige('o estado salvo continua lá na abertura seguinte (%d KB)' % (os.path.getsize(p + '/salvos/estado1.dc') // 1024), os.path.getsize(p + '/salvos/estado1.dc') > 200000)
    novos = {os.path.relpath(os.path.join(d, f), p) for d, _, fs in os.walk(p) for f in fs} - vieram
    exige('só cria: ' + ', '.join(sorted(novos)), novos <= {'config.ini', 'menu.dat', 'jogo.dll', 'montador.log', 'janela.log', 'faltas.txt', os.path.join('salvos', 'estado1.dc')})
    shutil.rmtree(p + '/salvos')                     # do teste de spam: senão a limpa() guardaria como se alguém tivesse jogado aqui
    if erros:
        sys.exit(T('PAROU: o pacote falhou', 'STOPPED: the package failed'))


if __name__ == '__main__':
    a = [INGLES.get(v, v) for v in sys.argv[1:]] or ['ajuda']
    sys.argv[1:] = a
    rapido = '--rapido' in a
    if a[0] == 'prepara':
        prepara(a[1] if len(a) > 1 else '')
    elif a[0] not in ('tudo', 'testa', 'janela', 'joga', 'exporta', 'traduz', 'compila', 'fotos', 'confere', 'arte', 'menu', 'lentidao', 'gravacao', 'revisa', 'repete', 'pacote', 'provapacote', 'traducao', 'sorteio', 'rando', 'insano', 'fim'):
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
