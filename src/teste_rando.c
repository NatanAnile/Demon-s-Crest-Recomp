// Provas do randomizer contra o DCOR (ferramentas/sorteio.py monta os casos):
//   --sorteio arq   uma seed por linha ("opções<tab>nome"): escreve o resultado do sorteio
//   --par arq       uma seed por linha ("opções<tab>nome<tab>ROM do DCOR"): roda cada trecho do jogo que o randomizer muda no recomp com a seed (ganchos)
//                   e na ROM modificada do DCOR (interpretador), com a mesma RAM, e compara o que sobra; depois joga as duas do começo com os mesmos botões
#include "ganchos.h"
#include "itens_gfx.h"
#include "modulo.h"
#include "rando.h"
#include "rando_preset.h"
#include "sorteio_dados.h"
#include "teste_rando.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint8_t* rom_original;
static bool abre_original(const char* nome) {
  int tam;
  uint8_t* r = rt_le_arquivo(nome, &tam);
  if(!r || (tam & 0x7FFF) > 512) return false;
  rom_original = r + (tam & 0x7FFF);                 // cabeçalho de copiadora
  return true;
}

static bool sorteia_linha(char* linha, const char* nome, Sorteio* s, uint32_t* semente, char* limpo, int tam) { return sorteio_da_linha(rom_original, linha, nome, s, semente, limpo, tam); }

static char* proximo(char* p) {                      // corta no tab e devolve o campo seguinte
  p = strchr(p, '\t');
  if(p) *p++ = 0;
  return p;
}

int faz_sorteios(const char* rom, const char* arquivo) {
  static char linha[2048], nome[300], saida[1 << 16];
  static GfxPlano g;
  FILE* f = fopen(arquivo, "rb");
  if(!f || !abre_original(rom)) return 3;
  setvbuf(stdout, saida, _IOFBF, sizeof saida);
  while(fgets(linha, sizeof linha, f)) {
    char* t = proximo(linha);
    if(!t) continue;
    t[strcspn(t, "\r\n")] = 0;
    Sorteio s;
    uint32_t semente;
    bool deu = sorteia_linha(linha, t, &s, &semente, nome, sizeof nome);
    printf("%s|%u|", nome, semente);
    if(!deu) { puts("NADA"); continue; }
    for(int l = 0; l < s.n; l++) printf("%s%d:%04X:%d", l ? " " : "", s.item[l], s.id[l], s.esfera[l]);
    for(int l = 0; l < s.n; l++) printf("%c%d", l ? ',' : '|', s.ordem[l]);
    printf("|");
    if(s.regras.loja) printf("%d %d", s.preco[0], s.preco[1]);
    printf("|%d|", s.crest == CREST_ORIGINAL ? -1 : s.crest);
    for(int i = 0, k = 0; i < N_ITENS; i++) if(s.fora >> i & 1) printf("%s%d", k++ ? "," : "", i);
    printf(" %d|", s.garra);
    gfx_planeja(rom_original, s.id, s.n, s.regras.puloSomulo, &g);
    bool primeiro = true;
    for(int l = 0; l < s.n; l++) for(int a = 0; a < 128; a++) for(int i = 0; i < g.n; i++) {
      const GfxItem* x = &g.v[i];
      if(x->lugar != l || x->area != a) continue;
      printf("%s%d/%d:%02X.%02X.%02X.%03X.", primeiro ? "" : " ", l, a, x->tipo, x->sub, x->sprite, x->tiles);
      primeiro = false;
      for(int k = 0; k < x->quadros; k++) printf("%s%d", k ? "-" : "", x->q[k]);
      printf(":%03X*%d.%d.%d.", x->vram, x->unidades, x->entrada, x->slot);
      if(x->paleta == PAL_MESCLADA) {
        printf("M");
        for(int k = 0; k < 16; k++) printf("%02x%02x", x->cores[k] & 0xFF, x->cores[k] >> 8);
        for(int k = 0; k < 16; k++) printf("%x", x->mapa[k]);
      } else if(x->paleta >= 0) printf("P%02X", x->paleta);
      else printf("-");
      printf("%s", x->chefe ? "b" : "");
    }
    puts("");
  }
  fclose(f);
  return 0;
}

int faz_presets(const char* arquivo) {               // um arquivo por linha: lê, escreve as opções e grava de novo ao lado (.volta), pro sorteio.py ler com o DCOR
  static char linha[1200], volta[1300], op[400], nome[TAM_PRESET];
  FILE* f = fopen(arquivo, "rb");
  if(!f) return 3;
  while(fgets(linha, sizeof linha, f)) {
    SorteioAvancado a;
    int dif;
    linha[strcspn(linha, "\r\n")] = 0;
    if(!preset_le(linha, &a, &dif, nome)) { puts("NADA"); continue; }
    sorteio_escreve_avancado(&a, op, sizeof op);
    printf("%d %s|%s\n", dif, op, nome);
    snprintf(volta, sizeof volta, "%s.volta", linha);
    if(!preset_grava(volta, &a, dif, nome)) return 3;
  }
  fclose(f);
  return 0;
}

// --- recomp e DCOR lado a lado --------------------------------------------------------------------------------------------------------------------------

enum { VAGA = 0x1CB0, VOLTA = 0x80FFF0, N_FIM = 4 };
typedef struct { uint32_t ini, fim[N_FIM]; uint8_t m, x; uint16_t A, X, D; int volta; uint16_t Y; } Trecho;       // volta: 3 = acaba em RTL, 2 = em RTS (o endereço posto na pilha é o fim[0]); 4 = em RTS, ou no de quem chamou
static Snes* q[2];                                   // 0 = recomp com a seed; 1 = ROM do DCOR
static uint8_t base[0x20000];
static uint32_t rnd = 1;
static int provas, falhas;
static char seed[400];

// O código do DCOR (bancos $C0 em diante) não gasta relógio, como um gancho em C: senão a carga de uma área com item fora do lugar, que ele descomprime
// ali mesmo, acaba um quadro depois e tudo que anda em quadro par ou ímpar sai diferente
static uint8_t le_de_graca(void* m, uint32_t end) { Snes* s = m; return s->cpu->k >= 0xC0 ? snes_read(s, end) : snes_cpuRead(m, end); }
static void grava_de_graca(void* m, uint32_t end, uint8_t v) { Snes* s = m; if(s->cpu->k >= 0xC0) snes_write(s, end, v); else snes_cpuWrite(m, end, v); }
static void espera_de_graca(void* m, bool parado) { if(((Snes*) m)->cpu->k < 0xC0 || parado) snes_cpuIdle(m, parado); }

static uint32_t dado(void) { rnd ^= rnd << 13; rnd ^= rnd >> 17; rnd ^= rnd << 5; return rnd; }
static void poe(int a, int v) { q[0]->ram[a] = q[1]->ram[a] = (uint8_t) v; }
static void poe2(int a, int v) { poe(a, v); poe(a + 1, v >> 8); }
static void limpa_uma(int i) { memcpy(q[i]->ram, base, sizeof base); }
static void limpa(void) { limpa_uma(0); limpa_uma(1); }

static int corre(Snes* s, const Trecho* t) {         // devolve em qual dos fins parou, ou -1
  Cpu* c = s->cpu;
  c->e = false;
  c->i = true;
  c->d = c->c = c->z = c->n = c->v = false;
  c->nmiWanted = c->irqWanted = c->intWanted = c->waiting = c->stopped = false;
  s->nmiEnabled = false;
  c->mf = t->m;
  c->xf = t->x;
  c->a = t->A;
  c->x = t->X;
  c->y = t->Y;
  c->dp = t->D;
  c->db = 0x81;
  c->sp = 0x1F0;
  uint32_t v = t->fim[0] - 1;
  if(t->volta == 3) s->ram[c->sp--] = (uint8_t) (v >> 16);
  for(int k = t->volta == 4 ? 2 : t->volta != 0; k; k--) { s->ram[c->sp--] = (uint8_t) (v >> 8); s->ram[c->sp--] = (uint8_t) v; }
  c->k = (uint8_t) (t->ini >> 16);
  c->pc = (uint16_t) t->ini;
  for(int n = 0; n < 400000; n++) {
    uint32_t aqui = (uint32_t) c->k << 16 | c->pc;
    for(int i = 0; i < N_FIM; i++) if(t->fim[i] && aqui == t->fim[i]) return i;
    rt_passo(s);
  }
  return -1;
}

// O desenho dos itens é outro: o do DCOR vai pra VRAM pela fila de envio e pega um slot de cores; o do recomp fica à parte. Aqui não se comparam
static bool so_do_desenho(int a) { return a == 0x80 || a == 0x81 || (a >= 0x400 && a < 0x600) || (a >= 0x1A100 && a < 0x1A200) || (a >= 0x1E100 && a < 0x1EE80); }

// A mensagem da Fire Crest mora em lugares diferentes: vale se as duas apontam pra mesma letra
static uint32_t texto_dcor;
static bool mesmo_texto(int a) {
  if(a < 0x1080 || a >= 0x1D50) return false;
  int i = (a - 0x1080) % 0x50, o = a - i;
  if(i < 0x3B || i > 0x3D || q[0]->ram[o + 0x3D] != 0xBF || q[1]->ram[o + 0x3D] != 0xC2) return false;
  int x = (q[0]->ram[o + 0x3B] | q[0]->ram[o + 0x3C] << 8) - 0xD600, y = (q[1]->ram[o + 0x3B] | q[1]->ram[o + 0x3C] << 8) - (int) (texto_dcor & 0xFFFF);
  const uint8_t *s = &q[0]->cart->rom[0x3F * 0x8000 + 0x5600], *t = &q[1]->cart->rom[0x42 * 0x8000 + (texto_dcor & 0x7FFF)];
  return x == y && x >= 0 && x < 0x80 && !strcmp((const char*) s, (const char*) t);
}

static int solto[2];                                 // faixa de RAM que esta prova não compara: ponteiro pra dado que mora em lugares diferentes
static bool ram_igual(int* onde) {                   // menos a pilha e os rascunhos de cada um
  static const int faixa[][2] = {{0, 0x100}, {0x240, 0x1E71}, {RR_DROP, RR_DROP + 6}, {RR_LOC, RR_LOC + 6}, {RR_LOJA, RR_LOJA + 2}, {RR_LOJA_FALTA, RR_LOJA_FALTA + 1}, {RR_LISTA, RR_LISTA + 16}, {RR_GUARDA, RR_GUARDA + 2}, {RR_ULTIMA, RR_ULTIMA + 2}, {0x2000, 0x17FEE}, {0x17FFE, 0x20000}};
  for(int i = 0; i < (int) (sizeof faixa / sizeof *faixa); i++)
    for(int a = faixa[i][0]; a < faixa[i][1]; a++) if(q[0]->ram[a] != q[1]->ram[a] && !so_do_desenho(a) && !(a >= solto[0] && a < solto[1]) && !mesmo_texto(a)) { *onde = a; return false; }
  return true;
}

// Mesmo trecho nas duas; "vale": quais registradores têm que bater no fim (1 A, 2 X, 4 Y, 8 Z, 16 C)
static void prova(const char* nome, const Trecho* t, int vale, bool mais_uma) {
  int f[2], onde = -1;
  for(int i = 0; i < 2; i++) { f[i] = corre(q[i], t); if(mais_uma && f[i] >= 0) rt_passo(q[i]); }
  const Cpu *a = q[0]->cpu, *b = q[1]->cpu;
  bool ok = f[0] == f[1] && f[0] >= 0 && ram_igual(&onde) && (!(vale & 1) || a->a == b->a) && (!(vale & 2) || a->x == b->x) && (!(vale & 4) || a->y == b->y) &&
    (!(vale & 8) || a->z == b->z) && (!(vale & 16) || a->c == b->c) && a->mf == b->mf && a->sp == b->sp;
  provas++;
  if(ok) return;
  if(falhas++ < 12) printf("RUIM %s | %s: fim %d x %d, parou em %02X:%04X x %02X:%04X, A %04X x %04X, X %04X x %04X, Y %04X x %04X, Z %d x %d, M %d x %d, SP %04X x %04X, RAM $%04X: %02X x %02X\n", seed, nome, f[0], f[1], a->k, a->pc, b->k, b->pc, a->a, b->a, a->x, b->x,
    a->y, b->y, a->z, b->z, a->mf, b->mf, a->sp, b->sp, onde < 0 ? 0 : onde, onde < 0 ? 0 : q[0]->ram[onde], onde < 0 ? 0 : q[1]->ram[onde]);
}

static void progresso_sorteado(void) {               // itens e lugares vencidos ao acaso, às vezes tudo
  for(int i = 0; i < 8; i++) poe(0x1E51 + i, dado() % 4 ? (int) (dado() & 0xFF) : 0xFF);
  poe(0x1E52, dado() % 4 ? q[0]->ram[0x1E52] & 0xFE : 1);
  poe2(RR_LOC, dado() % 3 ? (int) (dado() & 0xFFFF) : dado() % 2 ? 0xFFFF : 0);
  poe2(RR_FLAGS, dado() & 1);
  if(dado() % 3 == 0) { poe(0x1E51, dado() & 0x70); poe(0x1E53, dado() & 0xEF); }
}

static void provas_itens(void) {
  static const struct { const char* nome; uint32_t ini, fim, fim2; uint8_t m, sub, tipo; } v[] = {
    {"Somulo", 0x8396D2, 0x8396D9}, {"Hippogriff 1", 0x829990, 0x82999F, 0x8299AD, 0, 0, 0}, {"Hippogriff 2", 0x829990, 0x82999F, 0x8299AD, 0, 0, 2}, {"Hippogriff 3", 0x829990, 0x82999F, 0x8299AD, 0, 0, 4},
    {"Belth", 0x83E8D7, 0x83E8DE}, {"Skulla", 0xBD85AC, 0xBD85B3}, {"Skulla, 2o caminho", 0xBD8B98, 0xBD8B9F}, {"Holothurion", 0x83D7B6, 0x83D7BD}, {"Ovnunu", 0x83C6D3, 0x83C6DA},
    {"Flame Lord", 0x82CCFC, 0x82CD03}, {"Crawler", 0x82BA11, 0x82BA1A, 0, 1}, {"Arma 1", 0xBEE4E3, 0xBEE4EC, 0, 0, 0}, {"Arma 2", 0xBEE4E3, 0xBEE4EC, 0, 0, 2}, {"Arma 3", 0x82F008, 0x82F00F},
    {"Flier 1", 0x85DB9F, 0x85DBAD, 0, 0, 0}, {"Flier 2", 0x85DB9F, 0x85DBAD, 0, 0, 2}, {"Flier 1, copia", 0x85EF1E, 0x85EF2C, 0, 0, 0}, {"Flier 2, copia", 0x85EF1E, 0x85EF2C, 0, 0, 2},
    {"Grewon", 0xBE9E22, 0xBE9E39, 0, 1, 0}, {"Grewon da area 41", 0xBE9E22, 0xBE9E39, 0, 1, 2}, {"Trio", 0xBCA13D, 0xBCA144}};
  for(int i = 0; i < (int) (sizeof v / sizeof *v); i++) for(int cheio = 0; cheio < 2; cheio++) {
    limpa();
    if(cheio) for(int o = 0x1080; o < 0x1D50; o += 0x50) poe(o, 1);              // nenhuma vaga: o item não nasce
    poe(VAGA, 1);
    poe(VAGA + 3, v[i].sub);
    poe2(VAGA + 0x31, 0x123);
    poe(0x1DD8, v[i].tipo);
    poe2(RR_LOC, dado() & 0x7FFF);
    prova(v[i].nome, &(Trecho) {v[i].ini, {v[i].fim, v[i].fim2}, v[i].m, 1, 0, 0, VAGA}, v[i].fim2 ? 0 : 16, true);
  }
  for(int s = 2; s < 0x80; s += 2) {
    if(s / 2 >= q[0]->rando->potes) break;
    limpa();
    poe(VAGA, 1);
    poe2(RR_LOJA, dado());                           // com o Shopsanity, spell ou poção já achado não sai do pote
    prova("pote", &(Trecho) {0x84C4E2, {0x84C4E9}, 0, 1, 0, (uint16_t) s, VAGA}, 0, false);
  }
  for(int a = 38; a <= 40; a += 2) {
    limpa();
    poe(0x8D, a * 2);
    prova("sino", &(Trecho) {0xBEF9F0, {0xBEFA04}, 0, 0, 0, 0, VAGA}, 3, false);
  }
  for(int s = 0; s <= 0x10; s += 2) for(int k = 0; k < 2; k++) {
    limpa();
    progresso_sorteado();
    poe(RR_FLAGS, dado());
    poe(VAGA + 3, s | (int) (dado() & 0x40));
    prova("crest repetida", &(Trecho) {0x82EA22, {0x828752, 0x82EA60}, 0, 0, 0, 0, VAGA}, 0, false);
  }
  for(int s = 0; s < 0x20; s++) {
    limpa();
    poe(VAGA + 3, s);
    prova("HP pego", &(Trecho) {0x82EB20, {0x82EAC8, 0x82EAE3, 0x82EAEB, 0x82EB34}, 1, 1, 0, 0, VAGA}, 0, false);
  }
  for(int k = 0; k < 6; k++) {
    limpa();
    for(int o = 0x1080; o < 0x1D50; o += 0x50) { poe(o, dado() & 1); poe(o + 2, k & 1 && dado() % 8 == 0 ? 0x8B : 0x10); }
    poe(0x0E5C, 0x8B);
    poe(VAGA + 0x3A, k > 2 ? 0xF0 : 0);
    poe(VAGA + 2, k & 2 ? 0x48 : 0x49);
    prova("crest pega", &(Trecho) {0x82EB7C, {0x82FFF0, 0x828752}, 1, 1, 0, 0, VAGA, 2}, 0, false);
  }
}

static void provas_desenho(void) {                   // cada item fora do lugar, em cada área onde pode nascer: a entrada de sprite e os ponteiros de quadro e de animação
  static const uint8_t fila[4] = {0, 0x48, 0xD8, 0xE0};
  const Rando* g = q[0]->rando;
  for(int a = 0; a < 116; a++) for(int i = 0; i <= g->n_gfx[a]; i++) for(int k = 0; k < 2; k++) {
    const GfxPronto* p = i < g->n_gfx[a] ? &g->gfx[g->gfx_da_area[a][i]] : &g->gfx[0];                 // o último não é desta área: segue o do jogo
    if(!p->tipo) continue;
    uint32_t ini = p->tipo == 0x2E ? 0x82E086 : p->tipo == 0x2D ? 0x82E09B : 0x82EA0F, fim = p->tipo == 0x48 ? 0x82EA17 : 0x82E0A0;
    bool curto = p->tipo != 0x48;
    limpa();
    for(int c = 0x400; c < 0x500; c++) poe(c, dado());
    poe(0x80, 0);
    poe(0x81, fila[(i + a + k) % 4]);
    poe(0x8D, a * 2);
    poe(VAGA, 1);
    poe(VAGA + 2, p->tipo);
    poe(VAGA + 3, p->sub | (int) (dado() & 0x40));
    Trecho nasce = {ini, {fim}, curto, curto, 0, 0, VAGA};
    prova("desenho do item", &nasce, 0, false);
    if(k) { poe(0x81, 0); prova("desenho do item, 2a vez", &nasce, 0, false); }
    poe(0x80, 0);
    if(dado() % 6 == 0) poe(0x8D, a * 2 + 2);        // saiu da área com o item na tela: não devolve
    prova("item some", &(Trecho) {0x828752, {0x82FFF0}, 1, 1, 0, 0, VAGA, 2}, 0, false);
  }
  for(int k = 0; k < 40; k++) {
    limpa();
    poe(0x8D, k % 5 ? (int) (dado() % 76) * 2 : 0x26);
    poe(0xB2, dado());
    poe(0xB3, k % 3 ? (int) (dado() & 0xFF) : (int) (dado() & 0xC0));
    poe(0x0E5B, dado());
    if(k % 4) prova("caixa abre", &(Trecho) {0xBEDC77, {0xBEDC9C}, 1, 0}, 0, false);
    prova("caixa fecha", &(Trecho) {0xBEDE92, {0xBEDE9B}, 1, 0}, 0, false);
  }
}

static void provas_progresso(void) {
  for(int a = 0; a < 76; a++) for(int k = 0; k < 2; k++) {
    limpa();
    progresso_sorteado();
    poe(0x8D, a * 2);
    poe2(0x0EAA, 0);
    prova("portao de chefe", &(Trecho) {0x80A45F, {0x80A493}, 1, 1}, 0, false);
  }
  for(int k = 0; k < 40; k++) {
    limpa();
    progresso_sorteado();
    prova("mapa-mundi", &(Trecho) {0x85A1EE, {VOLTA}, 1, 1, .volta = 3}, 4, false);
  }
  static const uint32_t testes[] = {0xBE8326, 0xBE8333, 0xBE8340, 0xBE8350, 0xBE8360, 0xBE83E4, 0xBE83F1, 0xBE83FE, 0xBE840B, 0xBE841B, 0xBE842B, 0xBE843B, 0xBE844B, 0xBE845B, 0x8489F7, 0x848A18, 0x848564, 0x849902, 0xBEE3E1};
  for(int i = 0; i < (int) (sizeof testes / sizeof *testes); i++) for(int k = 0; k < 6; k++) {
    limpa();
    progresso_sorteado();
    if(k > 3) poe2(RR_LOC, k == 4 ? 0xFFFF : 0);
    poe(VAGA + 3, (k % 3) * 2);
    char nome[40];
    snprintf(nome, sizeof nome, "teste de progresso %06X", testes[i]);
    prova(nome, &(Trecho) {testes[i], {testes[i] + 5}, 1, 1, 0, 0, VAGA}, 9, false);
  }
  for(int k = 0; k < 8; k++) {
    limpa();
    progresso_sorteado();
    prova("Trio vencido", &(Trecho) {0xBCAAEC, {0xBCAAF2}, 0, 1}, 9, false);
    poe2(0x0EAA, 0);
    prova("arena do Crawler", &(Trecho) {0x84996F, {0x84997F}, 0, 1}, 0, false);
  }
  for(int k = 0; k < 4; k++) {
    limpa();
    progresso_sorteado();
    poe2(RR_FLAGS, k * 5);
    poe2(RR_LOJA, dado());
    prova("jogo novo", &(Trecho) {0x848906, {0x84890B}, 1, 1}, 0, false);
    progresso_sorteado();
    prova("senha", &(Trecho) {0x84C17F, {0x84C185}, 1, 1, 0x0A}, 0, false);
    poe2(RR_DROP, dado());
    poe2(RR_DROP_TEMPO, 7);
    prova("carga de area", &(Trecho) {0x828B4D, {0x828B51}, 0, 0}, 0, false);
    prova("vida do Somulo", &(Trecho) {0x838A3C, {0x838A40}, 1, 1, 0, 0, VAGA}, 0, false);
  }
}

static const uint8_t forma_da[10] = {0, 0, 0, 0, 0, 6, 4, 2, 8, 0x0A};
static int crest_sorteada(void) {                    // Firebrand com uma crest ao acaso: forma, arma e poderes como o jogo grava
  int a = dado() % 3 ? (int) (dado() % 10) : 0;
  poe(0x1054, a * 2);
  poe(0x1038, a);
  poe(0x1002, forma_da[a]);
  poe(0x1003, q[1]->cart->rom[0x8000 + 0x32EB + forma_da[a] / 2]);
  return a;
}

static bool mesma_fila(void) {                       // a fila de envio à VRAM: mesmos destinos, e o que está na origem é igual
  if(q[0]->ram[0x81] != q[1]->ram[0x81]) return false;
  for(int i = 0; i < q[0]->ram[0x81]; i += 8) {
    const uint8_t *a = q[0]->ram + 0x500 + i, *b = q[1]->ram + 0x500 + i;
    if(memcmp(a, b, 5)) return false;
    for(int k = 0; k < (a[3] | a[4] << 8); k++) if(snes_read(q[0], (uint32_t) (a[5] | a[6] << 8 | a[7] << 16) + k) != snes_read(q[1], (uint32_t) (b[5] | b[6] << 8 | b[7] << 16) + k)) return false;
  }
  return true;
}

static void provas_fire(void) {                      // crest inicial e Fire Crest. Também nas seeds sem isso: aí as duas são o jogo original
  for(int k = 0; k < 24; k++) {
    limpa();
    progresso_sorteado();
    crest_sorteada();
    poe2(RR_GUARDA, dado() % 2 ? forma_da[k % 10] | (k % 10 * 2 | 0x80) << 8 : 0);
    poe2(RR_ULTIMA, forma_da[k % 9 + 1] | (k % 9 + 1) * 2 << 8);
    static uint8_t guardada[0x2000];
    memcpy(guardada, q[0]->ram, sizeof guardada);
#define DE_NOVO for(int i = 0; i < 2; i++) { limpa_uma(i); memcpy(q[i]->ram, guardada, sizeof guardada); }
    prova("tiro", &(Trecho) {0x80F222, {VOLTA}, k & 1, k >> 1 & 1, (uint16_t) (0x100 | (k % 3 ? 0x40 : 0x42 + k % 7 * 2)), 0, 0x1000, 2}, 16, false);
    DE_NOVO
    prova("menu: tem o item", &(Trecho) {0x84938A, {0x84938F, 0x8493BB, 0x8493B9}, 0, 0, (uint16_t) (k % 3 ? 0 : k)}, 0, false);
    DE_NOVO
    poe(0x81, k % 4 * 8);
    prova("menu: icones", &(Trecho) {0x848FEF, {0x848FF4}, 1, 1}, 0, false);
    provas++;
    if(!mesma_fila() && falhas++ < 12) printf("RUIM %s | menu: icones, fila de envio: fim diferente\n", seed);
    DE_NOVO
    prova("vai pro mapa", &(Trecho) {0x80BB44, {0x80BB48}, 1, 1}, 0, false);
    prova("volta do mapa", &(Trecho) {0x85B10A, {0x85B110}, 1, 1}, 0, false);
    DE_NOVO
    prova("volta do mapa depois da morte", &(Trecho) {0x85B10A, {0x85B110}, 1, 1}, 0, false);
    DE_NOVO
    prova("entrada subindo", &(Trecho) {0x80EE27, {0x80EE2C}, 1, 1, 0, 0, 0x1000}, 0, false);
    DE_NOVO
    prova("entrada caindo", &(Trecho) {0x80EE55, {0x80EE5A}, 1, 1, 0, 0, 0x1000}, 0, false);
    DE_NOVO
    prova("jogo novo: crest inicial", &(Trecho) {0x8488E8, {0x8488EE}, 1, 1}, 0, false);
    DE_NOVO
    int sub = k % 3 ? k % 9 * 2 : 0x10;
    if(sub == 0x10 && !q[0]->rando->fireItem) continue;                          // esse subtipo só existe com a crest inicial
    poe(VAGA, 1);
    poe(VAGA + 2, 0x48);
    poe(VAGA + 3, sub);
    prova("crest: sprite", &(Trecho) {0x82EA02, {0x82EA0E}, 0, 0, 0, 0, VAGA}, 3, false);
    prova("crest: animacao", &(Trecho) {0x82EA17, {0x82EA1D}, 0, 0, 0, (uint16_t) sub, VAGA}, 1, false);
    prova("crest: coleta", &(Trecho) {0x82EA9E, {0x82EAC8}, 0, 0, 0, 0, VAGA}, 0, false);
  }
}

// Quick Swap com a Fire Crest como item. É só do recomp (o do DCOR vai desligado), então a resposta certa é calculada aqui
static void provas_quick_swap(void) {
  for(int k = 0; k < 60; k++) {
    limpa();
    int tem = (int) (dado() & 0xFF), fire = (int) (dado() & 1), a = (int) (dado() % 9), passo = k & 1 ? 1 : 9;
    if(a) tem |= 1 << (a - 1); else fire = 1;        // está com uma que ele tem
    poe(0x1E51, tem);
    poe(0x1E52, 0);
    poe2(RR_FLAGS, fire);
    poe2(RR_GUARDA, 0);
    poe2(0x1061, 0x0400);
    poe(0x1000, 1);
    poe(0x1005, 2);
    poe(0x1054, a * 2);
    poe(0x1002, forma_da[a]);
    poe(0x09EA, 0); poe(0x0EA8, 0); poe(0x1042, 0); poe(0x50, 0); poe(0xFF, 0); poe(0x0E5C, 0); poe(0x91, 0);
    int todas = (fire || !q[0]->rando->fireItem) | tem << 1, certa = a;
    do certa = (certa + passo) % 10; while(!(todas >> certa & 1));
    q[0]->input1->currentState = (uint16_t) (k & 1 ? 1 << 13 : 1 << 12);
    int f = corre(q[0], &(Trecho) {0x8286A7, {VOLTA}, 0, 0, .volta = 3});
    q[0]->input1->currentState = 0;
    provas++;
    if((f || q[0]->ram[0x1054] != certa * 2 || q[0]->ram[0x1002] != forma_da[certa] || q[0]->ram[0x1F9B]) && falhas++ < 12)
      printf("RUIM %s | quick swap: fim %d, de %d com %03X foi pra %d, o certo era %d\n", seed, f, a, todas, q[0]->ram[0x1054] / 2, certa);
  }
}

static void provas_cabecada(void) {
  static const struct { const char* nome; uint32_t ini; } v[] = {{"no chao", 0x80F181}, {"no ar", 0x80F1BE}, {"voando", 0x80F1CD}, {"na agua", 0x80E7FD}};
  static uint8_t guardada[0x2000];
  for(int k = 0; k < (q[0]->rando->s.regras.cabecada ? 240 : 20); k++) {
    limpa();
    int a = crest_sorteada(), forma = forma_da[a];
    poe(0x1000, 1);
    poe(0x1066, dado() % 3 ? 0x2A : 0x28 + (int) (dado() % 5) * 2);
    poe(0x91, dado() & 0x0F);
    poe(0x105E, dado() % 5 != 0);
    poe(0x1045, dado() & 1);
    memcpy(guardada, q[0]->ram, sizeof guardada);
    for(int i = 0; i < 4; i++) {
      DE_NOVO
      char nome[40];
      snprintf(nome, sizeof nome, "cabecada %s", v[i].nome);
      prova(nome, &(Trecho) {v[i].ini, {VOLTA}, 1, 1, 0, 0, 0x1000, 4}, 0, false);
    }
    DE_NOVO
    static const uint8_t anim[6] = {0x10, 0x16, 0x10, 0x00, 0x12, 0x14};
    uint8_t nova = forma == 2 || forma == 4 || forma == 6 ? q[0]->rando->animaCabecada[forma / 2 - 1] : 0x10;
    poe(0x100D, dado() % 2 && nova ? nova : anim[dado() % 6]);
    poe(0x100E, dado() % 6 ? 0x0E : 0x0D);
    poe(0x100F, dado() % 6 ? 4 : 2);
    prova("objeto: golpe da cabecada", &(Trecho) {0x809FD4, {VOLTA}, 1, 1, 0, 0, VAGA, 3}, 16, false);
    poe(VAGA, 1);
    prova("objeto cabeceado", &(Trecho) {0x809FC5, {VOLTA}, 1, 1, 0, 0, VAGA, 3}, 16, false);
    prova("estatua cabeceada", &(Trecho) {0x809FFA, {VOLTA}, 1, 1, 0, 0, VAGA, 3}, 16, false);
  }
  for(int s = 0x60; s < 0x70; s++) {
    limpa();
    poe2(0x04, 0x4000);
    poe2(0x10, 0);
    solto[0] = 0x10; solto[1] = 0x14;                // onde ele leu; o que copiou é comparado inteiro
    prova("animacoes do sprite", &(Trecho) {0x80DA80, {VOLTA}, 0, 0, 0, (uint16_t) (s * 2), 0, 2}, 0, false);
    solto[0] = solto[1] = 0;
  }
  for(int y = 0; y < 3; y++) for(int passo = 0; passo < 10 && q[0]->rando->s.regras.cabecada; passo += 2) {
    limpa();
    poe(0x1000, 1);
    poe(0x100F, passo);
    poe(0x1008, 0);
    Trecho t = {0x80F88D, {VOLTA}, 1, 1, 0, 0, 0x1000, 3};
    t.Y = (uint16_t) (0xF0 + y * 2);
    prova("graficos da cabecada", &t, 0, false);
    provas++;
    if(!mesma_fila() && falhas++ < 12) printf("RUIM %s | graficos da cabecada, fila de envio: fim diferente\n", seed);
  }
}

static void prova_loja(const char* nome, const Trecho* t, int vale) {
  prova(nome, t, vale, false);
  provas++;
  if(q[0]->ram[RR_LOJA_PASSO] && falhas++ < 12) printf("RUIM %s | %s: a compra ficou no meio: fim, passo %d\n", seed, nome, q[0]->ram[RR_LOJA_PASSO]);
}

static void loja_sorteada(void) {                    // dinheiro, vellums, frascos e spells ao acaso
  static const int dins[8] = {0, 1, 9, 299, 300, 999, 9998, 9999};
  poe2(0x1063, dado() % 2 ? dins[dado() % 8] : (int) (dado() % 10000));
  poe2(RR_LOJA, dado() % 5 ? (int) (dado() & 0xFFF) : 0);
  poe2(0x1E52, dado() % 4 ? (int) (dado() & 0x7FE) : dado() % 2 ? 0x7FE : 0);
  for(int i = 0; i < 10; i++) poe(0x1E30 + i, dado() % 2 ? (int) (1 + dado() % 10) * 2 : 0);
  poe(0x1DFF, dado() % 2 ? 4 : (int) (dado() % 6));
  poe(VAGA, 1);
  poe(VAGA + 3, (dado() % 2 ? (int) (dado() % 3) : 0) | (dado() & 1 ? 0x10 : 0));
  poe(VAGA + 0x46, dado() & 0x1F);
  poe2(VAGA + 0x31, dado() & 0xFFF);
  poe2(VAGA + 0x34, dado() & 0xFFF);
  poe2(0x1031, dado() & 0xFFF);
  poe2(0x1034, dado() & 0xFFF);
  poe(RR_LOJA_FALTA, dado() & 1);
}

static void provas_loja(void) {                      // Shopsanity. Também nas seeds sem ele: aí as duas são o jogo original
  bool tem = q[0]->rando->s.regras.loja;
  for(int s = 0; s < 0x40; s++) for(int k = 0; k < 3; k++) {
    if(s >= (tem ? 0x2A : 0x20) && s != 0x3F) continue;
    limpa();
    loja_sorteada();
    poe2(0x1E56, dado() & 0x3FF);
    poe(VAGA + 2, 0x2D);
    poe(VAGA + 3, s | (int) (dado() & 0x40));
    if(tem || s < 0x20) prova_loja("vellum, pocao ou spell nasce", &(Trecho) {0x82E08B, {0x82E099, 0x82E0C3}, 0, 0, 0, 0, VAGA}, 2);
    if(s < 0x2A) prova_loja("vellum, pocao ou spell pego", &(Trecho) {0x82E109, {0x828752}, 1, 1, 0, 0, VAGA}, 0);
  }
  for(int k = 0; k < (tem ? 120 : 12); k++) {
    limpa();
    loja_sorteada();
    poe(VAGA + 3, k % 3 * 2);
    prova_loja("dinheiro: teto", &(Trecho) {0x82C9D5, {0x82C9EB}, 1, 1, 0x14, 0, VAGA}, 1);
    prova_loja("dinheiro: teto, minigame", &(Trecho) {0x84CFB7, {0x84CFD1}, 1, 1, 0, 0, VAGA}, 1);
    limpa();
    loja_sorteada();
    poe(0x81, k % 8 * 8);
    poe2(0x8A, k * 6);
    prova_loja("dinheiro: menu", &(Trecho) {0x8493BE, {0x849468}, 0, 0}, 0);
    provas++;
    if(!mesma_fila() && falhas++ < 12) printf("RUIM %s | dinheiro: menu, fila de envio: fim diferente\n", seed);
    poe(VAGA + 0x44, 1);
    prova_loja("dinheiro: loja", &(Trecho) {0xBCAA01, {0xBCAA90}, 1, 1, 0, 0, VAGA}, 0);
    limpa();
    loja_sorteada();
    poe(0, 5);
    prova_loja("loja de spells: entrada", &(Trecho) {0xBC9D60, {0xBC9D7D, 0xBC9D84}, 1, 1, 0, 0, VAGA}, 0);
    poe(0, 5);
    prova_loja("loja de pocoes: entrada", &(Trecho) {0xBC9E74, {0xBC9E8A, 0xBC9E91}, 1, 1, 0, 0, VAGA}, 0);
    for(int p = 0; p < 2; p++) {
      limpa();
      loja_sorteada();
      prova_loja("loja: qual item", &(Trecho) {p ? 0xBCAA9C : 0xBCAA94, {0xBCAA98, 0xBCAAA0}, 1, 1, 0, (uint16_t) (k % 18), VAGA}, 2);
      limpa();
      loja_sorteada();
      uint16_t x = (uint16_t) (dado() % 2 ? 5 : dado() % 6);
      prova_loja(p ? "loja de pocoes: escolha" : "loja de spells: escolha", &(Trecho) {p ? 0xBCA656 : 0xBCA56B, {0xBCFFF0}, 1, 1, 0, x, VAGA, 2}, 0);
      limpa();
      loja_sorteada();
      if(k % 7 == 0) for(int o = 0x1080; o < 0x1D50; o += 0x50) poe(o, 1);        // nenhuma vaga pro item comprado
      prova_loja(p ? "loja de pocoes: compra" : "loja de spells: compra", &(Trecho) {p ? 0xBCA69F : 0xBCA5C0, {0xBCFFF0}, 1, 1, 0, 0, VAGA, 2}, 0);
    }
    limpa();
    poe(0x8D, (k & 1 ? 49 : k & 2 ? 55 : 48) * 2);
    poe(VAGA, 1);
    poe(VAGA + 2, 0x48);
    poe(VAGA + 3, k % 8 * 2);
    prova_loja("crest pega na loja", &(Trecho) {0x82EA9E, {0x82EAC8}, 0, 0, 0, 0, VAGA}, 0);
  }
}

static void provas_vigia(void) {                     // o fim do laço de objetos: drop do chefe, Select e o item do Somulo
  for(int k = 0; k < 200; k++) {
    limpa();
    progresso_sorteado();
    static const uint8_t estados[8] = {2, 4, 6, 0x14, 0x0C, 0, 2, 2};
    int obj = 0x1080 + (int) (dado() % 40) * 0x50;
    for(int o = 0x1080; o < 0x1D50; o += 0x50) { poe(o, dado() & 1); poe(o + 2, dado() % 60 == 0 ? 0x8B : 0x57); poe(o + 3, 0); }
    poe(obj, dado() % 3);
    poe2(obj + 2, 0x0A48 | (dado() & 1 ? 0x4000 : 0));
    poe2(RR_DROP, dado() % 5 ? obj : 0);
    poe2(RR_DROP_ID, dado() % 4 ? 0x0A48 : 0x0849);
    poe2(RR_DROP_TEMPO, 36 + (int) (dado() % 5));
    poe(0x8D, (int) (dado() % 64) * 2);
    poe(0x1000, dado() % 6 != 0);
    poe(0x1005, estados[dado() % 8]);
    poe(0x103C, dado() % 5 == 0);
    poe2(0x1061, dado() & 0x14C0);                    // a fração da vida anda de $40 em $40: com outra, a barra do jogo dá 65 mil voltas
    poe(0x91, dado() & 0x20);
    int antes = dado() % 3 == 0 ? 0x20 : 0;
    q[0]->ram[RR_SELECT] = q[1]->ram[0x1F9A] = (uint8_t) antes;                 // cada um guarda o Select anterior no seu canto
    q[0]->ram[0x1F9A] = q[0]->ram[0x1F9B] = 0;
    q[0]->input1->currentState = 0;
    poe(0x94, 0);
    poe2(RR_FLAGS, (dado() % 2 ? 4 : 0) | (dado() & 1));
    crest_sorteada();
    int guarda = (int) (dado() % 9);                 // a crest de antes do mapa, ainda por devolver
    poe2(RR_GUARDA, dado() % 3 ? 0 : forma_da[guarda] | (guarda * 2 | 0x80) << 8);
    poe2(RR_SOMULO, 57 + (int) (dado() % 4));
    if(k % 3 == 0) poe(0x8D, 2);
    prova("fim do laco de objetos", &(Trecho) {0x8286A7, {VOLTA, 0x80BB58}, 0, 0, .volta = 3}, 0, false);
  }
}

static void compara_roms(void) {                     // as tabelas trocadas têm que ficar iguais; o que é código do DCOR sai na lista, pro sorteio.py conferir
  const uint8_t *a = q[0]->cart->rom, *b = q[1]->cart->rom;
  printf("ROM");
  for(int i = 0; i < 0x200000; i++) if(a[i] != b[i]) {
    printf(" %06X", 0x808000 | (i >> 15) << 16 | (i & 0x7FFF));
    int fim = i;
    for(int k = i; k < 0x200000 && k < fim + 24; k++) if(a[k] != b[k]) fim = k;
    printf("+%d", fim - i + 1);
    i = fim;
  }
  puts("");
}

// As duas jogam com os mesmos botões: do começo, e depois em algumas áreas, entrando pela porta. O que o jogo sabe (área, objetos, itens, lugares) tem que
// ser igual em todo quadro. O código do DCOR gasta uns ciclos a mais, e uma carga pode acabar até 3 quadros depois: escorregou, espera a outra.
static Troca troca[2];
static bool sem_itens;                               // desde a última volta ao começo, só áreas sem item fora do lugar: aí a VRAM dos sprites e as cores também têm que ser iguais
static bool mesmo_jogo(int* onde) {
  static const int faixa[][2] = {{0x8D, 0x8E}, {0x1000, 0x1D50}, {0x1E30, 0x1E3A}, {0x1E50, 0x1E59}, {RR_LOC, RR_LOC + 2}, {RR_LOJA, RR_LOJA + 2}, {0x960, 0x9A0}, {RG_CAIXA, RG_CAIXA + 1}, {0x300, 0x500}, {0x1A100, 0x1A200}};
  const uint8_t *a = q[0]->ram, *b = q[1]->ram;
  if(a[0x8D] / 2 < 116 && q[0]->rando->n_gfx[a[0x8D] / 2]) sem_itens = false;
  for(int f = 0; f < (sem_itens ? 10 : 8); f++) for(int i = faixa[f][0]; i < faixa[f][1]; i++) if(a[i] != b[i]) {
    int o = i >= 0x1080 && i < 0x1D50 ? i - (i - 0x1080) % 0x50 : 0;
    if(o && (i == o + 0x16 || i == o + 0x17) && a[o + 8] > 0x1E - 2 * GFX_POR_AREA && a[o + 8] <= 0x1E) continue;           // onde está o quadro do item: com o brilho, os quadros têm outro tamanho
    if(mesmo_texto(i)) continue;
    *onde = i;
    return false;
  }
  if(!sem_itens) return true;
  const Ppu *c = q[0]->ppu, *d = q[1]->ppu;          // e o que está na tela: tiles dos sprites e cores
  for(int i = 0x6000; i < 0x8000; i++) if(c->vram[i] != d->vram[i]) { *onde = 0x100000 + i; return false; }
  for(int i = 0; i < 0x100; i++) if(c->cgram[i] != d->cgram[i]) { *onde = 0x200000 + i; return false; }
  return true;
}

static int escorregou;
static char rastro[2][64][40];
static int n_rastro;
static bool um_quadro(int b) {
  static uint8_t *est[2];
  static bool apagada;                               // carregando, cada uma está num ponto diferente do quadro: solta os botões e compara com a tela acesa nas duas
  int onde, tam[2];
  if(apagada) b = 0;
  for(int i = 0; i < 2; i++) { q[i]->input1->currentState = (uint16_t) b; rt_quadro(q[i]); }
  for(int i = 0; i < 2; i++) snprintf(rastro[i][n_rastro % 64], 40, "%02X/%02X/%02X/%02X%02X", q[i]->ram[0x8D], q[i]->ram[0x1000], q[i]->ram[0x1005], q[i]->ram[0x9EA], q[i]->ram[0xA0]);
  n_rastro++;
  if((q[0]->ram[0xA0] & 15) != 15 || (q[1]->ram[0xA0] & 15) != 15) { apagada = true; return true; }
  if(mesmo_jogo(&onde)) { apagada = false; return true; }
  int achado = onde;
  for(int i = 0; i < 2; i++) { if(!est[i]) est[i] = malloc(1 << 20); tam[i] = snes_saveState(q[i], est[i]); }
  for(int i = 1; i >= 0; i--) {
    for(int k = 0; k < (apagada ? 12 : 3); k++) { rt_quadro(q[i]); if(mesmo_jogo(&onde)) { escorregou++; apagada = false; return true; } }
    snes_loadState(q[i], est[i], tam[i]);
  }
  if(getenv("OLHA")) for(int i = 0; i < 2; i++) {
    printf("JUNTO olha %c botoes %03X modo %02X evento %02X:", "RD"[i], b, q[i]->ram[0xF9], q[i]->ram[0x9F8]);
    for(int k = 0x1000; k < 0x1070; k++) printf(" %02X", q[i]->ram[k]);
    puts("");
    printf("JUNTO olha rastro");
    for(int k = 50; k > 0; k--) printf(" %s", rastro[i][(n_rastro - k) & 63]);
    puts("");
  }
  if(achado >= 0x100000) {
    bool cor = achado >= 0x200000;
    int i = achado & 0xFFFF;
    printf("JUNTO %s: diferente na area %d x %d, %s %04X: %04X x %04X\n", seed, q[0]->ram[0x8D] / 2, q[1]->ram[0x8D] / 2, cor ? "cor" : "VRAM", i, cor ? q[0]->ppu->cgram[i] : q[0]->ppu->vram[i], cor ? q[1]->ppu->cgram[i] : q[1]->ppu->vram[i]);
    return false;
  }
  printf("JUNTO %s: diferente na area %d x %d, $%04X: %02X x %02X (objeto %02X%02X)\n", seed, q[0]->ram[0x8D] / 2, q[1]->ram[0x8D] / 2, achado, q[0]->ram[achado], q[1]->ram[achado],
    achado >= 0x1080 && achado < 0x1D50 ? q[0]->ram[achado - (achado - 0x1080) % 0x50 + 3] : 0, achado >= 0x1080 && achado < 0x1D50 ? q[0]->ram[achado - (achado - 0x1080) % 0x50 + 2] : 0);
  return false;
}

static int botoes(void) {
  static int b, resta;
  if(resta-- > 0) return b;
  uint32_t r = dado();
  resta = 4 + r % 30;
  b = (r >> 8 & 7) < 4 ? 128 : (r >> 8 & 7) < 6 ? 64 : 0;
  return b |= (r >> 11 & 1) | (r >> 12 & 1) << 1 | ((r >> 13 & 3) == 0) << 8 | ((r >> 15 & 7) == 0) << 4 | ((r >> 18 & 7) == 0) << 5;
}

static bool em_controle(void) { return q[0]->ram[0x9EA] == 0 && q[0]->ram[0x1000]; }

static uint8_t *ini[2];                              // o começo de um jogo novo, pra voltar a ele antes de cada área
static int tam[2];
static void vai_pra(int a, int e, int t) {
  sem_itens = true;
  for(int i = 0; i < 2; i++) { snes_loadState(q[i], ini[i], tam[i]); troca[i] = (Troca) {1, (uint8_t) a, (uint8_t) e, (uint8_t) t}; }
}

static uint8_t imagem[2][512 * 480 * 4];
static void fotografa(const char* pasta, const char* nome, int i) {
  const uint8_t* px = imagem[i];
  char arq[600];
  snprintf(arq, sizeof arq, "%s/%s_%c.bmp", pasta, nome, "RD"[i]);
  FILE* f = fopen(arq, "wb");
  if(!f) return;
  uint32_t c[13] = {54 + sizeof imagem[0], 0, 54, 40, 512, (uint32_t) -480, 1 | 32 << 16, 0, sizeof imagem[0], 0, 0, 0, 0};
  fwrite("BM", 1, 2, f);
  fwrite(c, 4, 13, f);
  fwrite(px, 1, sizeof imagem[0], f);
  fclose(f);
}

static GfxPlano plano_dcor;
static int linhas_diferentes(void) {                 // ponto a ponto, menos em volta de item que o DCOR desenha sem o brilho
  const uint8_t* r = q[0]->ram;
  int n = 0;
  for(int l = 0; l < 480; l++) for(int c = 0; c < 512; c++) {
    if(!memcmp(&imagem[0][(l * 512 + c) * 4], &imagem[1][(l * 512 + c) * 4], 3)) continue;
    bool pode = false;
    for(int o = 0x1080; o < 0x1D50 && !pode; o += 0x50) {
      int k = (0x1E - r[o + 8]) / 2, qual = r[o] && r[o + 8] <= 0x1E && k < GFX_POR_AREA ? r[RG_DONO + k] - 1 : -1;
      pode = qual >= 0 && plano_dcor.v[qual].unidades < q[0]->rando->gfx[qual].unidades && abs(c / 2 - r[o + 0x10]) < 24 && abs(l / 2 - 8 - r[o + 0x12]) < 24;
    }
    if(!pode) { n++; break; }
  }
  return n;
}

static bool dcor_desenhou(int qual) {                // o item está mesmo na VRAM do DCOR, com as cores certas? Há área em que outro gráfico entra por cima
  const GfxItem* g = &plano_dcor.v[qual];
  const SpriteProprio* s = &q[0]->rando->proprio[qual];
  const Ppu* p = q[1]->ppu;
  static const uint8_t canto[4] = {0, 1, 16, 17};
  if(g->unidades < q[0]->rando->gfx[qual].unidades) return true;                 // sem o brilho: outro arranjo, que a comparação já desconta
  for(int t = 0; t < 4 * q[0]->rando->gfx[qual].unidades; t++) {
    int n = t / 4 * 2 + canto[t % 4];
    const uint8_t* a = s->tiles[n];
    const uint16_t* b = &p->vram[0x6000 + (g->vram + n) * 16];
    for(int j = 0; j < 64; j++) {
      int l = j / 8, m = 7 - j % 8;
      int c = (a[2 * l] >> m & 1) | (a[2 * l + 1] >> m & 1) << 1 | (a[16 + 2 * l] >> m & 1) << 2 | (a[17 + 2 * l] >> m & 1) << 3;
      int d = (b[l] >> m & 1) | (b[l] >> (8 + m) & 1) << 1 | (b[8 + l] >> m & 1) << 2 | (b[8 + l] >> (8 + m) & 1) << 3;
      if(!c != !d || (c && (s->cores[c] & 0x7FFF) != (p->cgram[0x80 + g->slot * 16 + d] & 0x7FFF))) return false;
    }
  }
  return true;
}

// Vitrine: põe cada item fora do lugar na área dele, perto do Firebrand, e a imagem das duas tem que ser a mesma, ponto a ponto; quando o DCOR não achou
// lugar pro desenho inteiro (sem o brilho), menos no item. Item de chefe não se compara com a imagem do DCOR: lá ele só tem lugar na VRAM depois da luta.
// VITRINE = quantos por seed; FOTOS = pasta onde guardar as imagens
static void vitrine(const char* areas) {
  static int vez;
  const Rando* g = q[0]->rando;
  const char *pasta = getenv("FOTOS"), *v = getenv("VITRINE");
  int quantos = v ? atoi(v) : 5, vistos = 0, sumiu = 0, total = 0, difere = 0, sumidos = 0, parados = 0, chefes = 0, breves = 0;
  while(total < MAX_LUGARES * 3 && g->gfx[total].tipo) total++;
  for(int k = 0; k < quantos && k < total; k++) {
    int qual = vez++ * (total % 7 ? 7 : 5) % total;
    const GfxPronto* p = &g->gfx[qual];
    bool inteiro = plano_dcor.v[qual].unidades >= p->unidades;
    int a = -1, e = 0, t = 4, o = 0x1080;
    for(const char* s = areas; s && a != p->area; s = strchr(s, ',')) { s += *s == ','; sscanf(s, "%d:%d:%d", &a, &e, &t); }
    if(a != p->area) continue;
    vai_pra(a, e, t);
    for(int i = 0; i < 9; i++) poe(0x1E50 + i, i == 0 ? 20 : 0);
    bool la = false;
    for(int i = 0; i < 1500 && !la; i++) {
      poe(0x1062, 20);
      if(!um_quadro(0)) return;
      la = troca[0].fase == 3 && q[0]->ram[0x8D] / 2 == a && em_controle() && (q[0]->ram[0xA0] & 15) == 15 && (q[1]->ram[0xA0] & 15) == 15;         // as duas: o DCOR pode acabar a carga depois
    }
    poe2(RR_LOJA, 0);                                // com o Skip Somulo, o item dele já pode ter sido pego aqui: spell já achado some ao nascer, e a vitrine ficaria vazia
    while(o < 0x1D50 && q[0]->ram[o]) o += 0x50;
    if(!la || o >= 0x1D50) { sumiu++; continue; }
    for(int i = 0; i < 0x50; i++) poe(o + i, 0);
    poe(o, 1);
    poe(o + 2, p->tipo);
    poe(o + 3, p->sub);
    poe2(o + 0x31, (q[0]->ram[0x1031] | q[0]->ram[0x1032] << 8) + (q[0]->ram[0x1010] < 128 ? 40 : -40));
    poe2(o + 0x34, (q[0]->ram[0x1034] | q[0]->ram[0x1035] << 8) - 24);
    bool desenhou = false;
    for(int i = 0; i < 24; i++) {
      for(int j = 0; j < 2; j++) q[j]->semImagem = i < 22;
      poe(0x1062, 20);
      if(!um_quadro(0)) return;
      desenhou |= q[0]->ram[o] && q[0]->ram[o + 2] == p->tipo && q[0]->ram[o + 8] == p->entrada;
    }
    if(!desenhou) { printf("VITRINE %s: item %02X%02X sem a entrada dele na area %d; achados na loja: recomp %04X, DCOR %04X; vivo no DCOR: %d; Somulo entregou: %d\n", seed, p->sub, p->tipo, a, q[0]->ram[RR_LOJA] | q[0]->ram[RR_LOJA + 1] << 8, q[1]->ram[RR_LOJA] | q[1]->ram[RR_LOJA + 1] << 8, q[1]->ram[o] && q[1]->ram[o + 2] == p->tipo, !(q[0]->ram[RR_FLAGS] & 4)); difere++; }
    vistos++;
    for(int i = 0; i < 2; i++) snes_setPixels(q[i], imagem[i]);
    // A ondulação do fundo (área 15) é uma tabela que o jogo reescreve com a tela já sendo desenhada: conforme o tempo, uma linha sai com a rolagem do quadro
    // anterior. Até 2 linhas (4 aqui, que a imagem é dobrada) passam, se nos quadros seguintes a imagem ficar igual
    int linhas = linhas_diferentes();
    bool breve = false;
    if(linhas && linhas <= 4) for(int i = 0; i < 3 && !breve; i++) {
      for(int j = 0; j < 2; j++) q[j]->semImagem = false;
      if(!um_quadro(0)) return;
      for(int j = 0; j < 2; j++) snes_setPixels(q[j], imagem[j]);
      breve = !linhas_diferentes();
    }
    if(breve) { linhas = 0; breves++; }
    int marcados = 0;
    for(int i = 0; i < 128; i++) marcados += q[0]->ram[RG_TELA + i] == qual + 1;
    if(q[0]->ram[o] && q[0]->ram[o + 1] == 0 && !marcados) sumidos++;
    parados += !inteiro;
    chefes += plano_dcor.v[qual].chefe;
    if(!plano_dcor.v[qual].chefe && !dcor_desenhou(qual)) printf("DCOR %s: %s, area %d: item %02X%02X sai com outro desenho no DCOR\n", seed, lugares[plano_dcor.v[qual].lugar].nome, a, p->sub, p->tipo);
    else if(!plano_dcor.v[qual].chefe && linhas) { difere++; printf("VITRINE %s: imagem diferente na area %d, item %02X%02X, %d linhas\n", seed, a, p->sub, p->tipo, linhas); }
    if(pasta) {
      char nome[80];
      snprintf(nome, sizeof nome, "%08X_%02d_%02X%02X_e%02X_%s_%s", sorteio_semente(seed, NULL, 0), a, p->sub, p->tipo, p->entrada, plano_dcor.v[qual].paleta == PAL_NENHUMA ? "ja" : "cores", inteiro ? "igual" : "DCORsemBrilho");
      for(int i = 0; i < 2; i++) fotografa(pasta, nome, i);
    }
    for(int i = 0; i < 2; i++) q[i]->semImagem = true;
    for(int i = 0; i < 90; i++) { poe(0x1062, 20); if(!um_quadro(i < 40 ? 64 : 128)) return; }         // e anda por cima: pega o item, abre e fecha a caixa, as cores voltam
  }
  printf("IMAGEM vistos=%d difere=%d fora=%d semBrilho=%d semMarca=%d deChefe=%d breve=%d\n", vistos, difere, sumiu, parados, sumidos, chefes, breves);
}

// Compra nas duas lojas do mapa, como a pessoa faz: anda até o balcão, escolhe um item que não achou, compra o sorteado, tenta de novo (esgotado), leva um que
// já achou e sai. Tudo ao lado da ROM do DCOR; a imagem é comparada a cada tela parada
static void compras(const char* areas) {
  enum { ESGOTADO = 4, SAI = 5 };
  static const int linhas[6] = {0, 4, 4, 1, 2, SAI};        // item trancado, o sorteado, o sorteado de novo, um achado, outro sem vellum vazio, EXIT
  const char* pasta = getenv("FOTOS");
  for(int k = 0; k < 2; k++) {
    int area = k ? 55 : 49, a = -1, e = 0, t = 4, vez = 0, telas = 0, difere = 0, antes = 5000;
    for(const char* s = areas; s && a != area; s = strchr(s, ',')) { s += *s == ','; sscanf(s, "%d:%d:%d", &a, &e, &t); }
    if(a != area) return;
    vai_pra(a, e, t);
    const uint8_t* b81 = q[0]->cart->rom + 0x8000;   // banco $81. Achados: o 2o e o 3o da lista desta loja
    int achados = 0;
    for(int i = 1; i < 3; i++) achados |= 1 << (b81[(k ? 0x6692 : 0x668D) + b81[(k ? 0x66C7 : 0x66B5) + i]] / 2 - 1);
    poe2(RR_LOJA, achados);
    poe2(0x1E52, 0x0042);                            // um vellum e um frasco, vazios
    for(int i = 0; i < 10; i++) poe(0x1E30 + i, 0);
    poe2(0x1063, antes);
    bool la = false, fim = false, comprou = false;
    for(int i = 0; i < 6000 && !fim; i++) {
      const uint8_t* r = q[0]->ram;
      if(!la) la = troca[0].fase == 3 && r[0x8D] / 2 == a && em_controle() && (r[0xA0] & 15) == 15 && (q[1]->ram[0xA0] & 15) == 15;
      if(la && r[0x8D] / 2 != a) { fim = true; break; }
      bool lista = r[0x1E05] == 8 || r[0x1E05] == 0x0A, escolhendo = lista && r[0x1E01] == 2;
      int b = !la ? 0 : r[0x1E05] ? 0 : 128;         // sem conversa, anda pro balcão (e, depois do EXIT, ele sai sozinho)
      if(la && r[0x1E05] && i % 24 < 3) b = escolhendo && r[0x1DFF] != linhas[vez] ? 32 : 2;
      if(la && r[0x1E05] && i % 24 == 23) {          // parou: olha a imagem das duas
        for(int j = 0; j < 2; j++) q[j]->semImagem = false;
        if(!um_quadro(0)) return;
        for(int j = 0; j < 2; j++) { snes_setPixels(q[j], imagem[j]); q[j]->semImagem = true; }
        int n = linhas_diferentes();
        telas++;
        if(n) { difere++; printf("RUIM %s | loja da area %d: imagem diferente em %d linhas: fim\n", seed, a, n); falhas++; }
        if(pasta && telas < 200 && (n || telas % 3 == 1)) {
          char nome[80];
          snprintf(nome, sizeof nome, "%08X_loja%d_%03d_v%d", sorteio_semente(seed, NULL, 0), a, telas, vez);
          for(int j = 0; j < 2; j++) fotografa(pasta, nome, j);
        }
        continue;
      }
      bool apertou = escolhendo && b == 2 && i % 24 == 0;
      if(!um_quadro(b)) return;
      if(apertou && vez < 5) vez++;
      if(!comprou && q[0]->ram[RR_LOJA + 1] & (k ? 8 : 4)) { comprou = true; provas++; if((q[0]->ram[0x1063] | q[0]->ram[0x1064] << 8) != antes - q[0]->rando->s.preco[k]) { falhas++; printf("RUIM %s | loja da area %d: preço: fim\n", seed, a); } }
    }
    provas++;
    if(!fim || !comprou || !telas) { falhas++; printf("RUIM %s | loja da area %d: compra nao chegou ao fim: fim %d, comprou %d, telas %d, passo %d\n", seed, a, fim, comprou, telas, vez); }
    printf("COMPRA %s: area %d, %s por %d, telas %d, diferentes %d, vellums %02X, frascos %02X, dinheiro %d\n", seed, a, sorteio_item(q[0]->rando->s.item[N_LUGARES + k], false), q[0]->rando->s.preco[k], telas, difere,
      q[0]->ram[0x1E30], q[0]->ram[0x1E35], q[0]->ram[0x1063] | q[0]->ram[0x1064] << 8);
  }
}

static int r_crest(void) { int c = q[0]->rando->s.crest; return c == I_BUSTER ? 1 : c == I_CLAW ? 4 : c == I_EARTH ? 0x10 : 0; }

static void joga_junto(int quadros, const char* areas, int quantas) {
  static int prox;
  int n = 0, entrou = 0, itens = 0, saidas = 0;
  escorregou = 0;
  for(int i = 0; i < 2; i++) { snes_reset(q[i], true); q[i]->semLentidao = true; q[i]->extra = &troca[i]; troca[i].fase = 0; }
  q[0]->interpretador = false;
  for(int m = 0; m < 6000 && !(em_controle() && m > 900); m++) { q[0]->input1->currentState = m % 30 < 3 ? 8 : 0; rt_quadro(q[0]); }        // título e jogo novo só na do recomp
  static uint8_t est[1 << 20];
  uint32_t tam4 = q[1]->cart->romSize;               // a outra parte do mesmo ponto; o estado confere o tamanho da ROM, e a do DCOR tem 4 MB
  q[1]->cart->romSize = q[0]->cart->romSize;
  bool foi_estado = snes_loadState(q[1], est, snes_saveState(q[0], est));
  q[1]->cart->romSize = tam4;
  if(!foi_estado) { printf("JUNTO %s: diferente, o estado nao passou\n", seed); return; }
  for(int k = 0; k < quadros; k++, n++) { poe(0x1062, 4); if(!um_quadro(botoes())) return; }
  for(int i = 0; i < 2; i++) { if(!ini[i]) ini[i] = malloc(1 << 20); tam[i] = snes_saveState(q[i], ini[i]); }
  int total = 0;
  for(const char* p = areas; *p; p++) total += *p == ',';
  total++;
  for(int k = 0; k < quantas; k++) {
    const char* p = areas;
    for(int i = prox++ % total; i; i--) p = strchr(p, ',') + 1;
    int a = 0, e = 0, t = 4;
    sscanf(p, "%d:%d:%d", &a, &e, &t);
    vai_pra(a, e, t);
    static const int tudo[][2] = {{0x1E51, 0xFF}, {0x1E52, 0xFE}, {0x1E53, 0xFF}, {0x1E50, 20}, {0x1E54, 0}, {0x1E55, 0}, {0x1E56, 0}, {0x1E57, 0}, {0x1E58, 0}};
    for(int i = 0; i < 9; i++) poe(tudo[i][0], tudo[i][1]);
    poe2(RR_LOC, 0);
    if(k & 1) { poe(0x1E51, 0); poe(0x1E53, 0); }    // e sem nada, pros itens nascerem de verdade
    poe(RR_FLAGS, k & 1 ? 0 : 1);
    if(k & 1 && r_crest()) poe(0x1E51, r_crest());   // com crest inicial, ele tem pelo menos essa
    poe(0x1066, k & 2 ? 0x2A : 0);                   // Skull equipada
    if(k % 4 == 2 && q[0]->rando->fireItem) { int g = 5 + (int) (dado() % 3); poe2(RR_GUARDA, forma_da[g] | (g * 2 | 0x80) << 8); }         // chega com uma gárgula
    bool chegou = false;
    uint64_t perdidas = rt_n_interpretadas;
    int quando = -1;
    uint8_t foi[42] = {0};
    for(int i = 0, falta = quadros / 2; falta && i < 1500; i++, n++) {           // conta só depois de chegar
      poe(0x1062, 20);
      if(!um_quadro(chegou ? botoes() : 0)) return;
      if(rt_n_interpretadas != perdidas && quando < 0) { quando = i; printf("PERDIDO %s: area pedida %d, esta em %d, quadro %d, faltavam %d, itens %02X %02X, pc %02X:%04X x %02X:%04X\n", seed, a, q[0]->ram[0x8D] / 2, i, falta, q[0]->ram[0x1E51], q[0]->ram[0x1E53], q[0]->cpu->k, q[0]->cpu->pc, q[1]->cpu->k, q[1]->cpu->pc); }
      bool la = troca[0].fase == 3 && q[0]->ram[0x8D] / 2 == a && em_controle();
      if(la && !chegou) { chegou = true; entrou++; }
      if(chegou) falta--;
      if(chegou && falta == quadros / 4 && rando_loc(a) && q[0]->ram[0x8D] / 2 == a) {           // um drop de chefe de mentira, que acabou de sumir: a área tem que acabar igual nas duas
        poe2(RR_DROP, 0x1D00);
        poe2(RR_DROP_ID, 0x0A48);
        poe2(RR_DROP_TEMPO, 0);
        poe(0x1D00, 0);
        saidas++;
      }
      for(int v = 0; v < 42; v++) { int o = 0x1080 + v * 0x50, t2 = q[0]->ram[o + 2]; if(q[0]->ram[o] && (t2 == 0x2D || t2 == 0x2E || t2 == 0x48 || t2 == 0x49 || t2 == 0x57)) foi[v] = 1; }
    }
    for(int v = 0; v < 42; v++) itens += foi[v];
  }
  vitrine(areas);
  if(q[0]->rando->s.regras.loja) compras(areas);
  printf("JUNTO %s: igual por %d quadros, %d areas, %d itens e potes vistos, %d saidas de chefe, escorregou %d\n", seed, n, entrou, itens, saidas, escorregou);
}

int faz_pares(const char* rom, const char* arquivo, int quadros, const char* areas) {
  static char linha[4096];
  static Rando r;
  FILE* f = fopen(arquivo, "rb");
  if(!f || !abre_original(rom)) return 3;
  while(fgets(linha, sizeof linha, f)) {
    char *nome = proximo(linha), *dcor = nome ? proximo(nome) : NULL;
    if(!dcor) continue;
    dcor[strcspn(dcor, "\r\n")] = 0;
    Sorteio s;
    uint32_t semente;
    int tam;
    snprintf(seed, sizeof seed, "%s [%.40s]", nome, linha);
    if(!sorteia_linha(linha, nome, &s, &semente, NULL, 0) || !rando_monta(&r, rom_original, &s)) { printf("RUIM %s: nao montou\n", seed); falhas++; continue; }
    uint8_t* d = rt_le_arquivo(dcor, &tam);
    for(int i = 0; i < 2; i++) q[i] = snes_init();
    if(!d || !rt_carrega_rom(q[0], rom) || !snes_loadRom(q[1], d, tam)) { printf("RUIM %s: ROM nao abriu\n", seed); return 3; }
    free(d);
    q[1]->romDeFora = true;
    q[1]->cpu->read = le_de_graca;
    q[1]->cpu->write = grava_de_graca;
    q[1]->cpu->idle = espera_de_graca;
    snes_setPixelFormat(q[1], pixelFormatXRGB);      // o mesmo da outra, pra comparar as imagens
    q[0]->interpretador = q[1]->interpretador = true;
    rando_liga(q[0], &r);
    gfx_planeja(rom_original, s.id, s.n, s.regras.puloSomulo, &plano_dcor);
    rnd = semente | 1;
    for(int i = 0; i < 2; i++) { q[i]->semImagem = true; snes_reset(q[i], true); }
    for(int n = 0; n < 1300; n++) { q[0]->input1->currentState = n % 30 < 3 ? 8 : 0; rt_quadro(q[0]); if(n < 60) rt_quadro(q[1]); }
    memcpy(base, q[0]->ram, sizeof base);
    for(int a = 0x1080; a < 0x1D50; a++) base[a] = 0;
    memset(base + 0x1E71, 0, 0x2000 - 0x1E71);
    compara_roms();
    printf("EXTRAS%s%s%s%s%s\n", s.regras.loja ? " loja" : "", r.fireItem ? s.crest == I_EARTH ? " crestEarth" : s.crest == I_CLAW ? " crestClaw" : " crestBuster" : "", s.regras.cabecada ? " cabecada" : "", s.regras.antiSoftlock ? " antiSoftlock" : "", s.garra ? " garra" : "");
    texto_dcor = 0;
    for(uint32_t p = 0x42 * 0x8000; p < 0x43 * 0x8000 && !texto_dcor; p++) if(!memcmp(&q[1]->cart->rom[p], "YOU GOT \"FIRE", 13)) texto_dcor = 0xC28000 | (p & 0x7FFF);
    provas_itens();
    provas_desenho();
    provas_progresso();
    provas_vigia();
    provas_fire();
    provas_cabecada();
    provas_quick_swap();
    provas_loja();
    if(quadros) joga_junto(quadros, areas, 8);
    for(int i = 0; i < 2; i++) snes_free(q[i]);
  }
  fclose(f);
  char faltas[600];
  snprintf(faltas, sizeof faltas, "%s.faltas", arquivo);
  printf("FALTAS %d\n", rt_grava_faltas(faltas));       // código do jogo que só o randomizer alcança e ainda não foi traduzido (o recomp.py junta no faltas.txt)
  printf("PAR provas=%d falhas=%d\n", provas, falhas);
  return falhas > 0;
}
