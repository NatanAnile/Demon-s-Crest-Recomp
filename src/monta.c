// Recompila o jogo na memória: copia o molde de cada instrução, embute nele o endereço, os bytes e os destinos, e liga um no outro com pulos diretos.
// As regras de tamanho e de fluxo são as mesmas do ferramentas/traduz.py; dc_teste compara o resultado com o interpretador, estado por estado.
#include "modulo.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdlib.h>
#include <string.h>

typedef struct { uint32_t end, bytes, prox_end, alvo_end, lugar; int prox, alvo; uint16_t alvo_pc; bool gancho; } Passo;       // prox e alvo: -1 = não tem; -2 = fora da lista
static uint8_t* codigo;
static uint32_t* paginas[0x40000];                   // chave >> 8 -> 256 posições; valor = lugar no código (na montagem, passo + 1); 0 = sem tradução
static void* const servicos[] = {snes_cpuBusca, snes_cpuRead, snes_cpuWrite, snes_cpuIdle, rt_gancho};     // a ordem do moldes.py
enum { N_SERVICOS = sizeof servicos / sizeof *servicos, PONTE = 16 };
void (*rt_entra)(Cpu*, Snes*, const void*);
size_t rt_tam_codigo;

static uint32_t lugar(uint32_t chave) { uint32_t* p = paginas[chave >> 8]; return p ? p[chave & 0xff] : 0; }
const void* rt_acha(uint32_t end, uint32_t mx) { uint32_t l = lugar(end << 2 | mx); return l ? codigo + l : NULL; }

// bytes do operando: b = 1, w = 2, l = 3, m/x = depende de M/X, . = nenhum
static const char tam[] = "bbbbbbbb.m..wwwl" "bbbbbbbb.w..wwwl" "wblbbbbb.m..wwwl" "bbbbbbbb.w..wwwl" ".bbbwbbb.m..wwwl" "bbbbwbbb.w..lwwl" ".bwbbbbb.m..wwwl" "bbbbbbbb.w..wwwl"
  "bbwbbbbb.m..wwwl" "bbbbbbbb.w..wwwl" "xbxbbbbb.m..wwwl" "bbbbbbbb.w..wwwl" "xbbbbbbb.m..wwwl" "bbbbbbbb.w..wwwl" "xbbbbbbb.m..wwwl" "bbbbwbbb.w..wwwl";

static int procura(uint32_t end, uint32_t mx, uint32_t* onde) { *onde = end; uint32_t l = lugar(end << 2 | mx); return l ? (int) l - 1 : -2; }

static void le_passo(Passo* p, int i, const uint8_t* rom) {
  uint32_t mx = p->end & 3, m = mx >> 1, x = mx & 1, a = p->end >> 2, banco = a & 0xff0000;
  const uint8_t* b = rom + ((a >> 16 & 0x3f) << 15 | (a & 0x7fff));
  uint8_t op = b[0];
  char t = tam[op];
  int q = 1 + (t == 'b' ? 1 : t == 'w' ? 2 : t == 'l' ? 3 : t == 'm' ? 2 - (int) m : t == 'x' ? 2 - (int) x : 0);
  for(int k = 0; k < q; k++) p->bytes |= (uint32_t) b[k] << 8 * k;
  p->prox = p->alvo = -1;
  p->gancho = rt_tem_gancho(a);
  uint32_t arg = p->bytes >> 8, seg = banco | ((a + q) & 0xffff), mx2 = mx;
  if(op == 0xC2) mx2 = mx & ~(arg >> 4);
  if(op == 0xE2) mx2 = mx | (arg >> 4 & 3);
  switch(op) {
    case 0x10: case 0x30: case 0x50: case 0x70: case 0x90: case 0xB0: case 0xD0: case 0xF0:          // desvio com condição
      p->alvo = procura(banco | ((a + 2 + (int8_t) arg) & 0xffff), mx, &p->alvo_end);
      p->alvo_pc = (uint16_t) p->alvo_end;
      p->prox = procura(seg, mx, &p->prox_end);
      break;
    case 0x44: case 0x54:                            // MVN e MVP repetem nelas mesmas até acabar
      p->alvo_pc = (uint16_t) a;
      p->alvo = i;
      p->prox = procura(seg, mx, &p->prox_end);
      break;
    case 0x80: p->prox = procura(banco | ((a + 2 + (int8_t) arg) & 0xffff), mx, &p->prox_end); break;
    case 0x82: p->prox = procura(banco | ((a + 3 + arg) & 0xffff), mx, &p->prox_end); break;
    case 0x4C: case 0x20: p->prox = procura(banco | arg, mx, &p->prox_end); break;
    case 0x5C: case 0x22: p->prox = procura(arg, mx, &p->prox_end); break;
    case 0x60: case 0x6B: case 0x40: case 0x6C: case 0x7C: case 0xDC: case 0xFC: case 0xCB: case 0xDB: case 0xFB: case 0x00: case 0x02: case 0x28: break;       // o destino só se sabe rodando
    default: p->prox = procura(seg, mx2 & 3, &p->prox_end);
  }
}

static uint32_t gasto;                               // quanto do código já foi escrito
static uint32_t copia(int molde, const uint32_t v[Q_SERVICOS]) {     // devolve onde ficou; os destinos em v são lugares no código
  const RtMolde* m = &rt_moldes[molde];
  uint32_t l = gasto;
  memcpy(codigo + l, rt_molde_codigo + m->ini, m->tam);
  for(const RtBuraco *b = &rt_buracos[m->buraco], *f = b + m->n; b < f; b++) {
    uint32_t alvo = b->quem >= Q_SERVICOS ? (uint32_t) (b->quem - Q_SERVICOS) * PONTE : v[b->quem];
    if(b->distancia) alvo -= l + b->pos + 4;
    memcpy(codigo + l + b->pos, &alvo, 4);
  }
  gasto += m->tam;
  return l;
}

bool rt_monta(const uint8_t* rom) {
  if(codigo) return true;
  int n = 0;
  for(const uint8_t* l = rt_lista; *l; l++) n += !(*l & 0x80);
  Passo* passos = calloc(n, sizeof *passos);
  if(!passos) return false;
  uint32_t chave = 0;
  const uint8_t* l = rt_lista;
  for(int i = 0; i < n; i++) {
    uint32_t d = 0;
    int s = 0;
    do { d |= (uint32_t) (*l & 0x7f) << s; s += 7; } while(*l++ & 0x80);
    chave += d;
    if(!paginas[chave >> 8]) paginas[chave >> 8] = calloc(256, sizeof(uint32_t));
    paginas[chave >> 8][chave & 0xff] = i + 1;
    passos[i].end = chave;
  }
  // 1ª passada: o que cada instrução é e onde o código dela vai ficar
  uint32_t total = N_SERVICOS * PONTE + rt_moldes[M_ENTRA].tam;
  for(int i = 0; i < n; i++) {
    Passo* p = &passos[i];
    le_passo(p, i, rom);
    p->lugar = total;
    total += rt_moldes[M_INSTRUCAO + (p->bytes & 0xff) * 4 + (p->end & 3)].tam + (p->gancho ? rt_moldes[M_GANCHO].tam : 0) + ((p->prox == -2) + (p->alvo == -2)) * rt_moldes[M_SAI].tam;
  }
  codigo = VirtualAlloc(NULL, total, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
  if(!codigo) { free(passos); return false; }
  // 2ª passada: escreve. No começo ficam as pontes pros serviços do console, que moram no programa, longe demais pra um pulo de 32 bits
  for(int k = 0; k < N_SERVICOS; k++) {
    static const uint8_t pula[] = {0xFF, 0x25, 0, 0, 0, 0};            // jmp [o endereço logo adiante]
    memcpy(codigo + k * PONTE, pula, 6);
    memcpy(codigo + k * PONTE + 6, &servicos[k], 8);
  }
  gasto = N_SERVICOS * PONTE;
  uint32_t v[Q_SERVICOS] = {0}, entra = copia(M_ENTRA, v);
  for(int i = 0; i < n; i++) {
    Passo* p = &passos[i];
    uint32_t mx = p->end & 3, a = p->end >> 2;
    int molde = M_INSTRUCAO + (p->bytes & 0xff) * 4 + mx;
    v[Q_END] = a;
    if(p->gancho) { v[Q_PROX] = gasto + rt_moldes[M_GANCHO].tam; copia(M_GANCHO, v); }
    uint32_t fora = gasto + rt_moldes[molde].tam;    // destino sem tradução: um trechinho logo depois, que põe o PC e volta pro laço de rt.c
    v[Q_BYTES] = p->bytes;
    v[Q_ALVO_PC] = p->alvo_pc;
    v[Q_PROX] = p->prox == -2 ? fora : p->prox >= 0 ? passos[p->prox].lugar : 0;
    v[Q_ALVO] = p->alvo == -2 ? fora + (p->prox == -2) * rt_moldes[M_SAI].tam : p->alvo >= 0 ? passos[p->alvo].lugar : 0;
    copia(molde, v);
    if(p->prox == -2) { v[Q_END] = p->prox_end; copia(M_SAI, v); }
    if(p->alvo == -2) { v[Q_END] = p->alvo_end; copia(M_SAI, v); }
    paginas[p->end >> 8][p->end & 0xff] = p->lugar;
  }
  free(passos);
  DWORD antes;                                       // pronto: dali em diante só se lê e executa, nunca se escreve
  if(gasto != total || !VirtualProtect(codigo, total, PAGE_EXECUTE_READ, &antes)) { VirtualFree(codigo, 0, MEM_RELEASE); codigo = NULL; memset(paginas, 0, sizeof paginas); return false; }
  FlushInstructionCache(GetCurrentProcess(), codigo, total);
  rt_entra = (void (*)(Cpu*, Snes*, const void*)) (void*) (codigo + entra);
  rt_tam_codigo = total;
  return true;
}
