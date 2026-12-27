// Decompila a ROM da pessoa: 65816 -> C. É o ferramentas/traduz.py escrito em C, pro pacote não precisar de Python: mesmas regras, mesmo texto (recomp.py traducao confere).
// Os endereços vêm do rt_lista; as instruções, os operandos e os destinos saem da ROM.
#include "modulo.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { BITS_F = 7, BITS_A = 11, NAO_TEM = -1, FORA = -2 };
typedef struct { uint32_t chave, bytes, prox_ch, alvo_ch; int prox, alvo, funcao, entrada; uint8_t op; bool rotulo; } No;      // chave = endereço << 2 | M << 1 | X

// bytes do operando: b = 1, w = 2, l = 3, m/x = depende de M/X, . = nenhum
static const char tam[] = "bbbbbbbb.m..wwwl" "bbbbbbbb.w..wwwl" "wblbbbbb.m..wwwl" "bbbbbbbb.w..wwwl" ".bbbwbbb.m..wwwl" "bbbbwbbb.w..lwwl" ".bwbbbbb.m..wwwl" "bbbbbbbb.w..wwwl"
  "bbwbbbbb.m..wwwl" "bbbbbbbb.w..wwwl" "xbxbbbbb.m..wwwl" "bbbbbbbb.w..wwwl" "xbbbbbbb.m..wwwl" "bbbbbbbb.w..wwwl" "xbbbbbbb.m..wwwl" "bbbbwbbb.w..wwwl";
static No* nos;
static int n_nos;

static int acha(uint32_t chave) {
  int a = 0, b = n_nos;
  while(a < b) { int m = (a + b) / 2; if(nos[m].chave < chave) a = m + 1; else b = m; }
  return a < n_nos && nos[a].chave == chave ? a : FORA;
}
static bool desvio(int op) { return (op & 0x1F) == 0x10; }
static bool imediato(int op) { return ((op & 0x1F) == 9 && op != 0x89) || op == 0xA0 || op == 0xA2 || op == 0xC0 || op == 0xE0; }

static void le_no(No* n, const uint8_t* rom) {
  uint32_t mx = n->chave & 3, m = mx >> 1, x = mx & 1, a = n->chave >> 2, banco = a & 0xff0000;
  const uint8_t* b = rom + ((a >> 16 & 0x3f) << 15 | (a & 0x7fff));
  char t = tam[b[0]];
  int q = 1 + (t == 'b' ? 1 : t == 'w' ? 2 : t == 'l' ? 3 : t == 'm' ? 2 - (int) m : t == 'x' ? 2 - (int) x : 0);
  n->op = b[0];
  for(int k = 0; k < q; k++) n->bytes |= (uint32_t) b[k] << 8 * k;
  uint32_t arg = n->bytes >> 8, seg = banco | ((a + q) & 0xffff), mx2 = mx;
  if(n->op == 0xC2) mx2 = mx & ~(arg >> 4) & 3;
  if(n->op == 0xE2) mx2 = mx | (arg >> 4 & 3);
  n->prox = n->alvo = NAO_TEM;
#define PROX(e, v) { n->prox_ch = (e) << 2 | (v); n->prox = acha(n->prox_ch); }
#define ALVO(e) { n->alvo_ch = (e) << 2 | mx; n->alvo = acha(n->alvo_ch); }
  switch(n->op) {
    case 0x10: case 0x30: case 0x50: case 0x70: case 0x90: case 0xB0: case 0xD0: case 0xF0: ALVO(banco | ((a + 2 + (int8_t) arg) & 0xffff)) PROX(seg, mx) break;
    case 0x44: case 0x54: ALVO(a) PROX(seg, mx) break;       // MVN e MVP repetem nelas mesmas até acabar
    case 0x80: ALVO(banco | ((a + 2 + (int8_t) arg) & 0xffff)) break;
    case 0x82: ALVO(banco | ((a + 3 + arg) & 0xffff)) break;
    case 0x4C: case 0x20: ALVO(banco | arg) break;
    case 0x5C: case 0x22: ALVO(arg) break;
    case 0x60: case 0x6B: case 0x40: case 0x6C: case 0x7C: case 0xDC: case 0xFC: case 0xCB: case 0xDB: case 0xFB: case 0x00: case 0x02: case 0x28: break;       // o destino só se sabe rodando
    default: PROX(seg, mx2)
  }
}

static bool faltou;
static void poe(Texto* t, const char* f, ...) {
  if(t->n + 400 > t->cabe) {
    char* p = realloc(t->p, t->cabe * 2 + 65536);
    if(!p) { faltou = true; return; }
    t->p = p;
    t->cabe = t->cabe * 2 + 65536;
  }
  va_list v;
  va_start(v, f);
  t->n += vsnprintf(t->p + t->n, 400, f, v);
  va_end(v);
}
#define ROT(ch) (ch) >> 2, (ch) >> 1 & 1, (ch) & 1
static void vai(Texto* t, int f, int no, uint32_t ch, const char* folga) {
  if(no >= 0 && nos[no].funcao == f) poe(t, "%sgoto L_%06X_%d%d;\n", folga, ROT(ch));
  else poe(t, "%sSAI(0x%06X)\n", folga, ch >> 2);
}

static void escreve_funcao(Texto* t, const int* ordem, int f, int ini, int fim) {
  poe(t, "void dc_%06X_%d%d(Cpu* cpu, Snes* snes, int entrada) {\n  uint16_t pc;\n  switch(entrada) {\n", ROT(nos[ordem[ini]].chave));
  for(int j = ini; j < fim; j++) {
    const No* n = &nos[ordem[j]];
    uint32_t a = n->chave >> 2;
    if(n->rotulo) poe(t, "    case %d: L_%06X_%d%d:;\n", j - ini, ROT(n->chave));
    else poe(t, "    case %d:\n", j - ini);
    if(rt_tem_gancho(a)) poe(t, "    GANCHO(0x%06X)\n", a);
    poe(t, "    OP(%02X, %d, %d, 0x%06X, 0x%X, %d)\n", n->op, n->chave >> 1 & 1, n->chave & 1, a, n->bytes, imediato(n->op));
    if(desvio(n->op) || n->op == 0x44 || n->op == 0x54) {
      poe(t, "    if(pc == 0x%04X) { CONFERE(0x%06X) ", n->alvo_ch >> 2 & 0xffff, n->alvo_ch >> 2);
      vai(t, f, n->alvo, n->alvo_ch, "");
      t->n--;                                        // sem a quebra de linha
      poe(t, " }\n");
    } else if(n->alvo != NAO_TEM) {
      poe(t, n->op == 0x5C || n->op == 0x22 ? "    CONFERE_K(0x%06X)\n" : "    CONFERE(0x%06X)\n", n->alvo_ch >> 2);
      vai(t, f, n->alvo, n->alvo_ch, "    ");
      continue;
    }
    if(n->op == 0x28) {                              // PLP pode seguir em qualquer variante
      uint32_t s = (a & 0xff0000) | ((a + 1) & 0xffff);
      poe(t, "    CONFERE(0x%06X)\n", s);
      for(uint32_t v = 0; v < 4; v++) {
        int d = acha(s << 2 | v);
        if(d >= 0 && nos[d].funcao == f) poe(t, "    if(cpu->mf == %d && cpu->xf == %d) goto L_%06X_%d%d;\n", v >> 1, v & 1, ROT(s << 2 | v));
      }
      poe(t, "    SAI(0x%06X)\n", s);
    } else if(n->prox == NAO_TEM) poe(t, "    VOLTA\n");
    else {
      poe(t, "    CONFERE(0x%06X)\n", n->prox_ch >> 2);
      if(j + 1 >= fim || n->prox != ordem[j + 1]) vai(t, f, n->prox, n->prox_ch, "    ");
    }
  }
  poe(t, "  }\n}\n\n");
}

Texto* traduz_rom(const uint8_t* rom, int lotes) {
  Texto* saida = calloc(lotes, sizeof *saida);
  faltou = !saida;
  n_nos = 0;
  for(const uint8_t* l = rt_lista; *l; l++) n_nos += !(*l & 0x80);
  nos = calloc(n_nos, sizeof *nos);
  int *ordem = malloc(n_nos * sizeof(int)), *inicio = malloc((n_nos + 1) * sizeof(int)), n = 0, nf = 0;
  if(faltou || !nos || !ordem || !inicio) { free(saida); saida = NULL; goto fim; }
  uint32_t chave = 0;
  const uint8_t* l = rt_lista;
  for(int i = 0; i < n_nos; i++) {
    uint32_t d = 0;
    int s = 0;
    do { d |= (uint32_t) (*l & 0x7f) << s; s += 7; } while(*l++ & 0x80);
    nos[i].chave = chave += d;
    nos[i].funcao = NAO_TEM;
  }
  for(int i = 0; i < n_nos; i++) le_no(&nos[i], rom);
  // trechos em linha reta, agrupados em funções de 128 bytes de ROM
  uint32_t folha = ~0u;
  for(int i = 0; i < n_nos; i++) {
    if(nos[i].funcao != NAO_TEM) continue;
    uint32_t p = nos[i].chave >> 2 >> BITS_F;
    if(p != folha) { inicio[nf++] = n; folha = p; }
    for(int k = i; k >= 0 && nos[k].funcao == NAO_TEM && nos[k].chave >> 2 >> BITS_F == p; k = nos[k].prox) {
      nos[k].funcao = nf - 1;
      nos[k].entrada = n - inicio[nf - 1];
      ordem[n++] = k;
    }
  }
  inicio[nf] = n;
  for(int i = 0; i < n_nos; i++) {                   // quem é alvo de um goto, dentro da mesma função
    const No* k = &nos[i];
    if(k->prox >= 0 && nos[k->prox].funcao == k->funcao) nos[k->prox].rotulo = true;
    if(k->alvo >= 0 && nos[k->alvo].funcao == k->funcao) nos[k->alvo].rotulo = true;
    if(k->op == 0x28) for(uint32_t v = 0, s = ((k->chave >> 2 & 0xff0000) | ((k->chave >> 2) + 1 & 0xffff)) << 2; v < 4; v++) {
      int d = acha(s | v);
      if(d >= 0 && nos[d].funcao == k->funcao) nos[d].rotulo = true;
    }
  }
  // cada bloco de 2 KB de ROM vai inteiro pro lote mais vazio; a tabela, pro último
  int lote = 0;
  uint32_t bloco = ~0u;
  for(int f = 0; f < nf; f++) {
    uint32_t b = nos[ordem[inicio[f]]].chave >> 2 >> BITS_A;
    if(b != bloco) { bloco = b; lote = 0; for(int i = 1; i < lotes; i++) if(saida[i].n < saida[lote].n) lote = i; }
    escreve_funcao(&saida[lote], ordem, f, inicio[f], inicio[f + 1]);
  }
  Texto* t = &saida[lotes - 1];
  for(int f = 0; f < nf; f++) poe(t, "void dc_%06X_%d%d(Cpu*, Snes*, int);\n", ROT(nos[ordem[inicio[f]]].chave));
  poe(t, "\nconst RtFuncao rt_funcoes[] = {\n");
  for(int f = 0; f < nf; f++) poe(t, "  dc_%06X_%d%d,\n", ROT(nos[ordem[inicio[f]]].chave));
  poe(t, "};\n\nconst RtEntrada rt_entradas[] = {\n");
  for(int i = 0; i < n_nos; i++) poe(t, "{0x%X,%d,%d},%s", nos[i].chave, nos[i].funcao, nos[i].entrada, i % 8 == 7 ? "\n" : "");
  poe(t, "{0,0,0}};\nconst int rt_n_entradas = %d;\n", n_nos);
  if(faltou) { for(int i = 0; i < lotes; i++) free(saida[i].p); free(saida); saida = NULL; }
fim:
  free(nos);
  free(ordem);
  free(inicio);
  nos = NULL;
  return saida;
}
