"""Monta a jogo.dll a partir da ROM da pessoa. É o que o programa do pacote chama, com o Python e o Clang que vão junto.

  python monta.py ROM saida.dll [--so-confere]

Fala com a tela por linhas: "P milésimos etapa", "ERRO código detalhe" e "PRONTO". O detalhe técnico fica em sistema/monta.log.
"""
import concurrent.futures as cf
import hashlib
import os
import shutil
import subprocess
import sys
import time
import traceback

FONTE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SISTEMA = os.path.dirname(FONTE)
SHA = '18d40a807d5f88c5b6a1ad849eec7e0f189225d9a1586037c850f6680b5844de'      # Demon's Crest (USA), 2 MB, sem cabeçalho
CLANG, LLD = (os.path.join(SISTEMA, 'clang', 'bin', n) for n in ('clang.exe', 'ld.lld.exe'))
SEM_JANELA = 0x08000000 | 0x4000                                              # sem console; prioridade baixa: o PC continua usável
OPCOES = ['--target=x86_64-w64-mingw32', '-c', '-O2', '-std=c11', '-ffreestanding', '-nostdinc', '-isystem', os.path.join(SISTEMA, 'clang', 'include'),
          '-fms-extensions', '-fvisibility=hidden', '-fno-strict-aliasing', '-fwrapv', '-mno-stack-arg-probe', '-w', '-DDC_MODULO']


class Parou(Exception):
    pass


def diz(*a):
    print(*a, flush=True)


def confere(caminho):
    """Só a americana original passa. Diz o motivo da recusa, pra pessoa saber o que procurar."""
    try:
        if os.path.getsize(caminho) > 64 << 20:
            raise Parou('NAO_ROM')
        d = open(caminho, 'rb').read()
    except OSError as e:
        raise Parou('NAO_ABRIU', e)
    if len(d) % 0x8000 == 512:                                                # cabeçalho de copiadora (.smc): não faz parte do jogo
        d = d[512:]
    if hashlib.sha256(d).hexdigest() == SHA:
        return
    if d[:4] in (b'PK\3\4', b'Rar!', b'7z\xbc\xaf'):
        raise Parou('COMPACTADA')
    titulo, regiao = d[0x7FC0:0x7FD5].upper(), d[0x7FD9:0x7FDA]
    if titulo.startswith(b"DEMON'S BLAZON") or (titulo.startswith(b"DEMON'S CREST") and regiao != b'\x01'):
        raise Parou('OUTRA_REGIAO')
    raise Parou('MODIFICADA' if titulo.startswith(b"DEMON'S CREST") else 'NAO_ROM')


def roda(cmd):
    r = subprocess.run(cmd, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, creationflags=SEM_JANELA, cwd=FONTE)
    if r.returncode:
        raise Parou('MONTAGEM', '%s: codigo %d\n%s' % (os.path.basename(cmd[0]), r.returncode, r.stdout.decode('utf-8', 'replace')[-3000:]))
    return r.stdout.decode('utf-8', 'replace')


def monta(rom, sai):
    sys.path.insert(0, os.path.join(FONTE, 'ferramentas'))
    import arte
    import traduz
    gerado, obra = os.path.join(FONTE, 'gerado'), os.path.join(SISTEMA, 'obra')
    captura = os.path.join(SISTEMA, 'captura.exe')
    for p in (gerado, obra):                                                  # sobra de uma montagem interrompida
        shutil.rmtree(p, ignore_errors=True)
    os.makedirs(obra)
    try:
        diz('P 20 TRADUZ')
        sys.argv[1:] = [rom]
        fala, sys.stdout = sys.stdout, open(os.devnull, 'w')
        try:
            traduz.main()
        finally:
            sys.stdout = fala
        diz('P 60 COMPILA')
        versao = '-DDC_VERSAO=' + open(os.path.join(SISTEMA, 'versao.txt')).read().strip()
        fontes = sorted((f for f in os.listdir(gerado) if f.endswith('.c') and f != 'ganchos_tab.c'), key=lambda f: -os.path.getsize(os.path.join(gerado, f)))
        obj = lambda f: os.path.join(obra, f[:-2] + '.o')

        def compila(f, pasta='gerado'):
            roda([CLANG, *OPCOES, versao, os.path.join(pasta, f), '-o', obj(f)])

        def menu():                                                           # joga sozinho até a tela de pausa e recorta as peças do menu
            roda([captura, rom, '--modo', 'interp', '--tela-de-pausa', obra])
            fala, sys.stdout = sys.stdout, sys.stderr
            try:
                arte.main(obra, os.path.join(gerado, 'arte.h'))
            finally:
                sys.stdout = fala
            compila('modulo.c', 'src')

        with cf.ThreadPoolExecutor(max(2, os.cpu_count() or 2)) as ex:
            tarefas = [ex.submit(menu)] + [ex.submit(compila, f) for f in fontes]
            try:
                for n, t in enumerate(cf.as_completed(tarefas), 1):
                    t.result()
                    diz('P %d COMPILA' % (60 + 840 * n // len(tarefas)))
            except BaseException:
                ex.shutdown(wait=True, cancel_futures=True)
                raise
        diz('P 910 LIGA')
        lista, dll = os.path.join(obra, 'objetos.txt'), os.path.join(obra, 'jogo.dll')
        open(lista, 'w', encoding='utf-8').write('\n'.join('"%s"' % obj(f).replace('\\', '/') for f in fontes + ['modulo.c']) + '\n"%s"' % os.path.join(FONTE, 'src', 'modulo.res').replace('\\', '/'))
        roda([LLD, '-m', 'i386pep', '-shared', '-s', '--no-insert-timestamp', '--entry=entrada', '-o', dll, '@' + lista])
        diz('P 930 CONFERE')                                                  # traduzido x interpretado: a montagem só vale se os dois derem o mesmo jogo
        r = subprocess.run([captura, rom, '--modo', 'compara', '--quadros', '900'], stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                           creationflags=SEM_JANELA, cwd=obra, env=dict(os.environ, DC_JOGO=dll))
        if r.returncode not in (0, 2):
            raise Parou('MONTAGEM', 'conferencia: codigo %d\n%s' % (r.returncode, r.stdout.decode('utf-8', 'replace')[-3000:]))
        os.replace(dll, sai)
    finally:
        for p in (gerado, obra):
            shutil.rmtree(p, ignore_errors=True)


def main():
    sys.stdout.reconfigure(encoding='utf-8')
    log = os.path.join(SISTEMA, 'monta.log')
    try:
        sys.stderr = open(log, 'w', encoding='utf-8', buffering=1)
    except OSError as e:
        diz('ERRO SEM_ESCRITA', e)
        return 1
    t = time.time()
    try:
        diz('P 5 ROM')
        confere(sys.argv[1])
        if '--so-confere' not in sys.argv:
            if shutil.disk_usage(SISTEMA).free < 300 << 20:
                raise Parou('SEM_ESPACO')
            monta(sys.argv[1], sys.argv[2])
        sys.stderr.write('pronto em %.0f s\n' % (time.time() - t))
        diz('P 1000 PRONTO')
        diz('PRONTO')
        return 0
    except Parou as e:
        sys.stderr.write(' '.join(map(str, e.args)) + '\n')
        diz('ERRO', e.args[0])
    except PermissionError:
        traceback.print_exc()
        diz('ERRO SEM_ESCRITA')
    except Exception:
        traceback.print_exc()
        diz('ERRO MONTAGEM')
    return 1


if __name__ == '__main__':
    sys.exit(main())
