"""Lê o arquivo do DemonsCrest.exe --ritmo e diz quantas atualizações saíram do tempo."""
import sys
v = [tuple(map(float, l.split())) for l in open(sys.argv[1])][30:]
ms = [x[0] for x in v]
p = sorted(ms)[len(ms) // 2]
fora = [(i, x) for i, x in enumerate(v) if x[0] > 1.5 * p]
print('%d atualizações, %.2f ms cada (%.1f Hz); fora do tempo: %d (%.2f%%), a maior %.1f ms' % (len(v), p, 1000 / p, len(fora), 100 * len(fora) / len(v), max(ms)))
print('conta do jogo: normal %.1f ms, 99%% abaixo de %.1f, maior %.1f' % (sorted(x[1] for x in v)[len(v) // 2], sorted(x[1] for x in v)[len(v) * 99 // 100], max(x[1] for x in v)))
print('repetidas (0 quadros): %d; com carga acelerada: %d, somando %d quadros' % (sum(x[2] == 0 for x in v), sum(x[2] > 2 for x in v), sum(x[2] for x in v if x[2] > 2)))
print('som na fila: de %.0f a %.0f ms; secou %d vezes' % (min(x[3] for x in v) / 48, max(x[3] for x in v) / 48, sum(x[3] == 0 for x in v)))
print('piores:', ['%d: %.1f ms, conta %.1f, %d quadros' % (i, *x[:3]) for i, x in sorted(fora, key=lambda a: -a[1][0])[:6]])
