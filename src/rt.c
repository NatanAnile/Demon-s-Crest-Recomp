#include "modulo.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef DC_PACOTE                                     // no pacote, o jogo traduzido vem da jogo.dll, compilada no PC da pessoa
#define rt_funcoes (rt_modulo->funcoes)
#define rt_entradas (rt_modulo->entradas)
#define rt_n_entradas (rt_modulo->n_entradas)
#endif
static uint32_t* paginas[0x40000];                   // (endereço << 2 | MX) >> 8 -> 256 entradas; valor = função << 16 | entrada, + 1
static uint8_t talvez[0x10000];                      // filtro pelos 16 bits de baixo: o interpretador pergunta a cada instrução
static uint8_t* faltas;                              // por endereço, um bit por variante M/X
uint64_t rt_n_interpretadas;
uint8_t* rt_vistas;

void rt_inicia(void) {
  static bool ligado;
  if(!faltas) {
    faltas = calloc(1 << 24, 1);
    for(const RtGancho* g = rt_ganchos; g->f; g++) talvez[g->end & 0xFFFF] = 1;
  }
#ifdef DC_PACOTE
  if(!rt_abre_modulo(getenv("DC_JOGO"))) return;     // ainda não compilado; DC_JOGO = outra jogo.dll, pros testes
#endif
  if(ligado) return;
  ligado = true;
  for(int i = 0; i < rt_n_entradas; i++) {
    const RtEntrada* e = &rt_entradas[i];
    uint32_t** p = &paginas[e->chave >> 8];
    if(!*p) *p = calloc(256, sizeof(uint32_t));
    (*p)[e->chave & 0xff] = ((uint32_t) e->funcao << 16 | e->entrada) + 1;
  }
}

bool rt_tem_gancho(uint32_t end) { for(const RtGancho* g = rt_ganchos; talvez[end & 0xFFFF] && g->f; g++) if(g->end == end) return true; return false; }

bool rt_gancho(Snes* snes, uint32_t end) {
  if(!talvez[end & 0xFFFF] || (snes->romDeFora && end != 0x80B876 && end != 0x80BB7F)) return false;
  for(const RtGancho* g = rt_ganchos; g->f; g++) if(g->end == end) return g->f(snes);
  return false;
}

bool rt_carregandoSom(const Snes* snes) {             // 80:BB82-BC69, som_envia_amostras até som_escrita_spc
  return snes->cpu->k == 0x80 && snes->cpu->pc >= 0xBB82 && snes->cpu->pc < 0xBC6A && snes_jogoOcupado(snes);
}

void rt_passo(Snes* snes) {
  Cpu* cpu = snes->cpu;
  snes->pare = false;
  if(cpu->resetWanted || cpu->stopped || cpu->waiting || cpu->intWanted) {
    cpu_runOpcode(cpu);
    return;
  }
  uint32_t end = (uint32_t) cpu->k << 16 | cpu->pc;
  uint32_t mx = cpu->mf << 1 | (uint32_t) cpu->xf;
  if(!snes->interpretador && !cpu->e) {
    uint32_t chave = end << 2 | mx;
    uint32_t* p = paginas[chave >> 8];
    uint32_t v = p ? p[chave & 0xff] : 0;
    if(v) {
      v--;
      rt_funcoes[v >> 16](cpu, snes, v & 0xffff);
      return;
    }
  }
  if(rt_gancho(snes, end)) return;                   // antes de anotar a falta: o gancho pode ter passado sem rodar a instrução
  if(!snes->interpretador && !cpu->e) faltas[end] |= 1 << mx;
  if(!snes->interpretador) rt_n_interpretadas++;
  else if(rt_vistas) rt_vistas[end] |= 1 << (cpu->mf << 1 | (int) cpu->xf);
  cpu_runOpcode(cpu);
}

void rt_quadro(Snes* snes) {                         // o mesmo critério do snes_runFrame
  while(snes->inVblank) rt_passo(snes);
  uint32_t quadro = snes->frames;
  while(!snes->inVblank && quadro == snes->frames) rt_passo(snes);
  snes_fimQuadro(snes);
}

int rt_grava_faltas(const char* arquivo) {
  int novas = 0;
  unsigned end, mx;
  FILE* f = fopen(arquivo, "r");
  if(f) {
    while(fscanf(f, "%x %u", &end, &mx) == 2) faltas[end & 0xffffff] &= ~(1 << (mx & 3));
    fclose(f);
  }
  for(int a = 0; a < 1 << 24; a++) if(faltas[a]) novas++;
  if(!novas) return 0;
  f = fopen(arquivo, "a");
  if(!f) return novas;
  for(int a = 0; a < 1 << 24; a++)
    for(int v = 0; v < 4; v++) if(faltas[a] & 1 << v) fprintf(f, "%06X %d\n", a, v);
  fclose(f);
  return novas;
}

uint8_t* rt_le_arquivo(const char* nome, int* tam) {
  FILE* f = fopen(nome, "rb");
  if(!f) return NULL;
  fseek(f, 0, SEEK_END);
  *tam = ftell(f);
  fseek(f, 0, SEEK_SET);
  uint8_t* d = malloc(*tam ? *tam : 1);
  bool ok = fread(d, 1, *tam, f) == (size_t) *tam;
  fclose(f);
  if(!ok) { free(d); return NULL; }
  return d;
}

static bool le_rom(Snes* snes, const char* nome) {    // snes NULL = só confere
  int tam = 0;
  uint8_t* d = rt_le_arquivo(nome, &tam);
  if(!d) return false;
  int pula = tam % 0x8000 == 512 ? 512 : 0;
  uint32_t crc = ~0u;
  for(int i = pula; i < tam; i++) {
    crc ^= d[i];
    for(int b = 0; b < 8; b++) crc = crc >> 1 ^ (0xEDB88320u & (0u - (crc & 1)));
  }
  bool ok = ~crc == RT_CRC_ROM && (!snes || snes_loadRom(snes, d + pula, tam - pula));
#ifdef DC_PACOTE
  if(ok && snes) ok = rt_modulo != NULL;              // sem a jogo.dll não há jogo: nunca rodar tudo interpretado sem avisar
#endif
  free(d);
  return ok;
}

bool rt_confere_rom(const char* nome) { return le_rom(NULL, nome); }

bool rt_carrega_rom(Snes* snes, const char* nome) {
  bool ok = le_rom(snes, nome);
  snes_setPixelFormat(snes, pixelFormatXRGB);        // bytes B, G, R, X: o que o BMP e o SDL (XRGB8888) esperam
  return ok;
}
