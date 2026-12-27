// Teste sem janela: roda o jogo traduzido e o interpretado lado a lado e compara o estado inteiro a cada quadro.
//   dc_teste ROM --modo compara|recomp|interp [--quadros N] [--semente S] [--areas 0:0:0,5:0:4 (área:entrada:transição)] [--itens 0 tudo|1 nada|2 crests]
//            [--sem-lentidao 1] [--versao 1 (japonesa)] [--faltas arq] [--fotos pasta] [--foto-cada N]
// Sem --areas: do boot, com botões sorteados (semente 0 = nenhum botão: título e demonstrações).
// Com --areas: entra em cada área com o conjunto de itens pedido e joga N quadros de botões sorteados.
// Saída: 0 = igual e nada interpretado; 1 = diferença; 2 = só faltou tradução; 3 = erro de uso.
#include "ganchos.h"
#include "gravacao.h"
#include "modulo.h"
#include "teste_rando.h"
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

enum { B = 1, Y = 2, SELECT = 4, START = 8, CIMA = 16, BAIXO = 32, ESQ = 64, DIR = 128, A = 256, X = 512, L = 1024, R = 2048 };

static Snes* m[2];                                   // [0] é o principal; [1] só existe no modo compara
static Troca troca[2];
static int n_maq = 1, total, iguais = 1, atrasos;   // atraso = o NMI chega com o jogo ainda fazendo as contas (sem contar o envio de música)
static uint8_t *est[2];
static uint32_t rnd = 1;
static const char* fotos;
static int foto_cada;
static char rotulo[64] = "boot";

static uint32_t sorteia(void) { rnd ^= rnd << 13; rnd ^= rnd >> 17; rnd ^= rnd << 5; return rnd; }
static uint8_t rb(int a) { return m[0]->ram[a]; }
static void wb(int a, uint8_t v) { for(int i = 0; i < n_maq; i++) m[i]->ram[a] = v; }

static void foto(const char* nome) {
  static uint8_t px[512 * 480 * 4];
  char arq[512];
  snes_setPixels(m[0], px);
  snprintf(arq, sizeof arq, "%s/%s.bmp", fotos, nome);
  FILE* f = fopen(arq, "wb");
  if(!f) return;
  uint32_t c[13] = {54 + sizeof px, 0, 54, 40, 512, (uint32_t) -480, 1 | 32 << 16, 0, sizeof px, 0, 0, 0, 0};
  fwrite("BM", 1, 2, f);
  fwrite(c, 4, 13, f);
  fwrite(px, 1, sizeof px, f);
  fclose(f);
}

static bool compara(void) {
  // todo quadro: registradores, tempo, RAM, VRAM e a imagem; a cada 60, o estado salvo inteiro (com o chip de som)
  Snes *u = m[0], *w = m[1];
  if(total % 60 && u->cycles == w->cycles && !memcmp(&u->cpu->a, &w->cpu->a, sizeof(Cpu) - offsetof(Cpu, a)) && !memcmp(u->ram, w->ram, sizeof u->ram)
    && !memcmp(u->ppu->vram, w->ppu->vram, sizeof u->ppu->vram) && !memcmp(u->ppu->pixelBuffer, w->ppu->pixelBuffer, sizeof u->ppu->pixelBuffer)) return true;
  int t0 = snes_saveState(m[0], est[0]), t1 = snes_saveState(m[1], est[1]);
  if(t0 == t1 && !memcmp(est[0], est[1], t0) && !memcmp(m[0]->ppu->pixelBuffer, m[1]->ppu->pixelBuffer, sizeof m[0]->ppu->pixelBuffer)) return true;
  Cpu *a = m[0]->cpu, *b = m[1]->cpu;
  printf("DIFERENTE em %s, quadro %d\n  traduzido   %02X:%04X A%04X X%04X Y%04X S%04X D%04X B%02X ciclos %llu\n  interpretado %02X:%04X A%04X X%04X Y%04X S%04X D%04X B%02X ciclos %llu\n",
    rotulo, total, a->k, a->pc, a->a, a->x, a->y, a->sp, a->dp, a->db, m[0]->cycles, b->k, b->pc, b->a, b->x, b->y, b->sp, b->dp, b->db, m[1]->cycles);
  int n = 0;
  for(int i = 0; i < 0x20000 && n < 12; i++)
    if(m[0]->ram[i] != m[1]->ram[i]) { printf("  $%05X: %02X x %02X\n", 0x7E0000 + i, m[0]->ram[i], m[1]->ram[i]); n++; }
  return false;
}

static const char* cenas;                            // --cenas pasta: par do ferramentas/bizhawk_cenas.lua
static void anota_cena(void) {
  static int antes = -1, falta, n;
  static FILE* log;
  char nome[600];
  if(!log) { snprintf(nome, sizeof nome, "%s/cenas.txt", cenas); log = fopen(nome, "w"); if(!log) return; }
  int k = rb(0x8D) << 8 | rb(0xF9);
  if(k != antes) { antes = k; falta = 90; }
  if(!falta || --falta) return;
  fprintf(log, "%d %d %04X\n", ++n, total, k);
  fflush(log);
  fotos = cenas;
  snprintf(nome, sizeof nome, "%03d", n);
  foto(nome);
  fotos = NULL;
  snprintf(nome, sizeof nome, "%s/%03d.ram", cenas, n);
  FILE* f = fopen(nome, "wb");
  if(f) { fwrite(m[0]->ram, 1, sizeof m[0]->ram, f); fclose(f); }
}

static bool quadro(int botoes) {
  for(int i = 0; i < n_maq; i++) {
    m[i]->input1->currentState = (uint16_t) botoes;
    m[i]->semImagem = n_maq == 2 && total % 8 != 7;  // a imagem sai do estado da PPU, que é comparado sempre; desenhar 1 em 8 basta
    rt_quadro(m[i]);
  }
  total++;
  atrasos += m[0]->nmiEnabled && snes_jogoOcupado(m[0]) && !rt_carregandoSom(m[0]);
  if(cenas) anota_cena();
  if(fotos && foto_cada && total % foto_cada == 0) {
    char nome[96];
    snprintf(nome, sizeof nome, "%s_%06d", rotulo, total);
    foto(nome);
  }
  if(n_maq == 2 && iguais) iguais = compara();
  return iguais;
}

static int botoes_sorteados(void) {                  // segura cada combinação de 4 a 35 quadros
  static int resta, b;
  if(resta-- > 0) return b;
  resta = 4 + sorteia() % 32;
  uint32_t r = sorteia();
  b = (r & 7) < 3 ? DIR : (r & 7) < 5 ? ESQ : 0;
  if((r >> 3 & 7) == 0) b |= CIMA;
  if((r >> 3 & 7) == 1) b |= BAIXO;
  if(r >> 6 & 1) b |= B;
  if((r >> 7 & 3) == 0) b |= Y;
  if((r >> 9 & 7) == 0) b |= A;
  if((r >> 12 & 7) == 0) b |= X;
  if((r >> 15 & 15) == 0) b |= L;
  if((r >> 19 & 15) == 0) b |= R;
  if((r >> 28) < 2) b |= 4096 << (r >> 28);          // Quick Swap
  if((r >> 23 & 31) == 0) { b = START; resta = 3; }
  return b;
}

static bool no_controle(void) { return rb(0x9EA) == 0 && rb(0x1000) != 0; }

static bool entra(int area, int entrada, int transicao, int conjunto, uint8_t* salvo, int tam) {
  for(int i = 0; i < n_maq; i++) {
    if(!snes_loadState(m[i], salvo, tam)) return false;
    troca[i] = (Troca) {1, (uint8_t) area, (uint8_t) entrada, (uint8_t) transicao};
  }
  static const int itens[][2] = {{0x1E51, 0xFF}, {0x1E52, 0xFF}, {0x1E53, 0xFF}, {0x1E50, 20}, {0x1062, 20}, {0x1E54, 0xFF}, {0x1E55, 0xFF}, {0x1E56, 0xFF},
    {0x1E57, 3}, {0x1E58, 0}, {0x1E000, 2}, {0x1E001, 2}, {0x1E002, 0x40}};
  for(int i = 0; i < (int) (sizeof itens / sizeof *itens); i++) 
    wb(itens[i][0], (uint8_t) (conjunto == 0 || itens[i][1] == 20 || (conjunto == 2 && i < 2) ? itens[i][1] : 0));
  int claros = 0;
  for(int n = 0; n < 1500; n++) {
    wb(0x1062, 20);
    if(!quadro(0)) return false;
    bool pronto = troca[0].fase == 3 && rb(0x8D) / 2 == area && (rb(0xA0) & 0x8F) == 15 && (no_controle() || n > 700);
    claros = pronto ? claros + 1 : 0;
    if(claros == 12) return true;
  }
  return false;
}

// --crests pasta: com todos os itens, troca de crest pelo Quick Swap (as 10 pra frente e as 10 pra trás) e fotografa cada uma, parada e atirando.
static int mostra_crests(const char* pasta, int area) {
  while(!no_controle() && total < 6000) quadro(total % 30 < 3 ? START : 0);
  uint8_t* salvo = malloc(1 << 20);
  int tam = snes_saveState(m[0], salvo);
  if(!entra(area, 0, 4, 0, salvo, tam)) return 1;
  for(int i = 0; i < 120; i++) quadro(0);
  char arq[600];
  snprintf(arq, sizeof arq, "%s/estado1.dc", pasta);  // o mesmo ponto, pro teste do menu carregar no programa de verdade
  tam = snes_saveState(m[0], salvo);
  FILE* f = fopen(arq, "wb");
  if(f) { fwrite(salvo, 1, tam, f); fclose(f); }
  fotos = pasta;
  for(int k = 0; k <= 20; k++) {
    char nome[40];
    if(k) for(int i = 0; i < 6; i++) quadro(i < 3 ? k <= 10 ? 8192 : 4096 : 0);
    int a = rb(0x1054);
    for(int i = 0; i < 40; i++) quadro(0);
    snprintf(nome, sizeof nome, "crest_%02d_%02X", k, a);
    foto(nome);
    for(int i = 0; i < 8; i++) quadro(i < 3 ? Y : 0);
    strcat(nome, "_tiro");
    foto(nome);
    printf("CREST %d arma=%02X indice=%02X forma=%02X poderes=%02X estado=%02X passo=%d\n", k, a, rb(0x1038), rb(0x1002), rb(0x1003), rb(0x1005), rb(0x1F9B));
    for(int i = 0; i < 60; i++) quadro(0);
  }
  return !iguais;
}

// --senha HEX --salva arq: digita a senha (16 valores, ver valida.py do decomp) na tela CONTINUE, como um jogador, e guarda o estado no mapa-múndi.
static void aperta(int b) { for(int i = 0; i < 7; i++) quadro(i < 3 ? b : 0); }
static bool espera(int area, int modo, int seguidos) {
  for(int n = 0, claros = 0; n < 3000; n++) {
    quadro(0);
    claros = (area < 0 || rb(0x8D) / 2 == area) && rb(0xF9) == modo && (rb(0xA0) & 0x8F) == 15 ? claros + 1 : 0;
    if(claros == seguidos) return true;
  }
  return false;
}
static int digita_senha(const char* senha, const char* arq) {
  while(!(rb(0x8D) / 2 == 80 && rb(0x1DFA)) && total < 4000) quadro(total % 40 < 3 ? START : 0);
  for(int i = 0; i < 30; i++) quadro(0);
  for(int i = 0; i < 4 && rb(0xEA9); i++) aperta(DIR);
  aperta(START);
  if(!espera(-1, 4, 12)) { puts("nao chegou na tela de senha"); return 1; }
  for(int i = 0; i < 16; i++) {
    char h[2] = {senha[i], 0};
    int quer = (int) strtol(h, NULL, 16);
    for(int n = 0; n < 40 && rb(0x1D52) != i / 4; n++) aperta(BAIXO);
    for(int n = 0; n < 40 && rb(0x1D51) != i % 4; n++) aperta(DIR);
    for(int n = 0; n < 80 && rb(0x1D70 + i) != quer; n++) aperta(Y);
    if(rb(0x1D70 + i) != quer) { printf("letra %d nao entrou\n", i); return 1; }
  }
  if(fotos) foto("senha");
  for(int n = 0; n < 8 && rb(0x1D52) != 4; n++) aperta(BAIXO);
  aperta(START);
  if(!espera(94, 0x1C, 60)) { puts("nao chegou no mapa"); return 1; }
  if(fotos) foto("mapa");
  printf("SENHA ok: vida %d, crests %02X %02X, talismas %02X, HPs %02X %02X, frascos %02X %02X\n", rb(0x1E50), rb(0x1E51), rb(0x1E52), rb(0x1E53), rb(0x1E54), rb(0x1E55), rb(0x1E56), rb(0x1E57));
  uint8_t* d = malloc(1 << 20);
  int tam = snes_saveState(m[0], d);
  FILE* f = fopen(arq, "wbx");                       // nunca por cima de um estado que já existe
  if(!f) { printf("nao gravou: %s\n", arq); return 1; }
  fwrite(d, 1, tam, f);
  return fclose(f) != 0;
}

// A tela de pausa do jogo (placa, brasão, cursor e fonte): VRAM + CGRAM e a foto, que o ferramentas/arte.py recorta pro menu.
static int grava_pausa(const char* pasta) {
  char nome[600];
  while(!no_controle() && total < 6000) quadro(total % 30 < 3 ? START : 0);
  uint8_t* salvo = malloc(1 << 20);
  int tam = snes_saveState(m[0], salvo);
  if(!entra(4, 0, 4, 0, salvo, tam)) return 1;
  for(int i = 0; i < 120; i++) quadro(0);
  for(int i = 0; i < 93; i++) quadro(i < 3 ? START : 0);
  fotos = pasta;
  foto("pausa");
  snprintf(nome, sizeof nome, "%s/pausa.vram", pasta);
  FILE* f = fopen(nome, "wb");
  if(!f) return 1;
  fwrite(m[0]->ppu->vram, 1, 0x10000, f);
  fwrite(m[0]->ppu->cgram, 1, 512, f);
  return fclose(f) ? 1 : 0;
}

// --refaz gravação [--trecho N] [--vistas saida]: repete a partida no interpretador e escreve cada instrução que rodou (formato do decomp).
static uint8_t area_vista[128];
static void olha_quadro(Snes* s, uint32_t q) {
  (void) q;
  total++;
  atrasos += s->nmiEnabled && snes_jogoOcupado(s) && !rt_carregandoSom(s);
  static uint8_t itens[8], lugares[4];               // $1E50 a $1E57: vida máxima, crests, talismãs, HPs, vellums e poções; e, no randomizer, $1F90 a $1F93
  if(total > 1 && memcmp(itens, s->ram + 0x1E50, 8)) {
    printf("ITENS quadro %u area %d x %d y %d:", q, s->ram[0x8D] / 2, s->ram[0x1031] | s->ram[0x1032] << 8, s->ram[0x1034] | s->ram[0x1035] << 8);
    for(int i = 0; i < 8; i++) printf(" %02X", s->ram[0x1E50 + i]);
    puts("");
  }
  memcpy(itens, s->ram + 0x1E50, 8);
  if(total > 1 && s->rando && memcmp(lugares, s->ram + 0x1F90, 4)) printf("LUGARES quadro %u area %d: %02X%02X flags %02X arma %02X\n", q, s->ram[0x8D] / 2, s->ram[0x1F91], s->ram[0x1F90], s->ram[0x1F92], s->ram[0x1054]);
  memcpy(lugares, s->ram + 0x1F90, 4);
  if(s->nmiEnabled) area_vista[s->ram[0x8D] / 2 & 127] = 1;
}
static int refaz(const char* arquivo, int trecho, const char* vistas) {
  int igual;
  m[0]->interpretador = strcmp(vistas, "") != 0;
  m[0]->semImagem = true;                            // a imagem não entra no estado: a comparação do fim de cada trecho continua valendo
  if(m[0]->interpretador) rt_vistas = calloc(1 << 24, 1);
  int n = grav_refaz(arquivo, m[0], trecho, &igual, olha_quadro);
  if(n < 0) { printf("gravacao nao serve: %s\n", arquivo); return 3; }
  if(rt_vistas) {
    FILE* f = fopen(vistas, "w");
    if(!f) return 3;
    for(int a = 0; a < 1 << 24; a++) for(int v = 0; v < 4; v++) if(rt_vistas[a] & 1 << v) fprintf(f, "X %06X %02X\n", a, (v >> 1) << 5 | (v & 1) << 4);
    fclose(f);
  }
  printf("FINAL area %d:", m[0]->ram[0x8D] / 2);
  for(int i = 0; i < 9; i++) printf(" %02X", m[0]->ram[0x1E50 + i]);
  puts("");
  printf("REFEITO trechos=%d quadros=%d igual=%d atrasos=%d interpretadas=%llu areas=", n, total, igual, atrasos, m[0]->interpretador ? 0 : rt_n_interpretadas);
  for(int i = 0; i < 128; i++) if(area_vista[i]) printf("%d,", i);
  puts("");
  return igual == 0;
}

int main(int argc, char** argv) {
  const char *rom = argc > 1 ? argv[1] : "", *modo = "compara", *areas = NULL, *arq_faltas = NULL;
  int quadros = 3000;
  uint32_t semente = 0;
  int conjunto = 0, sem_lentidao = 0, versao = 0;
  const char *pausa = NULL, *grav = NULL, *vistas = "", *crests = NULL, *senha = NULL, *salva = "";
  int trecho = 0;
  const char *par = NULL;
  const char* codigo = NULL;                         // --codigo BBAAAA,MX: mostra o código nativo gerado pra esse endereço (só no pacote)
  for(int i = 2; i + 1 < argc; i += 2) {
    const char *o = argv[i], *v = argv[i + 1];
    if(!strcmp(o, "--modo")) modo = v;
    else if(!strcmp(o, "--quadros")) quadros = atoi(v);
    else if(!strcmp(o, "--semente")) semente = (uint32_t) atoi(v);
    else if(!strcmp(o, "--sem-lentidao")) sem_lentidao = atoi(v);
    else if(!strcmp(o, "--versao")) versao = atoi(v);
    else if(!strcmp(o, "--refaz")) { grav = v; modo = "recomp"; }
    else if(!strcmp(o, "--trecho")) trecho = atoi(v);
    else if(!strcmp(o, "--vistas")) vistas = v;
    else if(!strcmp(o, "--tela-de-pausa")) pausa = v;
    else if(!strcmp(o, "--crests")) crests = v;
    else if(!strcmp(o, "--senha")) senha = v;
    else if(!strcmp(o, "--salva")) salva = v;
    else if(!strcmp(o, "--itens")) conjunto = atoi(v);
    else if(!strcmp(o, "--areas")) areas = v;
    else if(!strcmp(o, "--faltas")) arq_faltas = v;
    else if(!strcmp(o, "--cenas")) cenas = v;
    else if(!strcmp(o, "--fotos")) fotos = v;
    else if(!strcmp(o, "--foto-cada")) foto_cada = atoi(v);
    else if(!strcmp(o, "--codigo")) codigo = v;
    else if(!strcmp(o, "--sorteio")) return faz_sorteios(rom, v);
    else if(!strcmp(o, "--presets")) return faz_presets(v);
    else if(!strcmp(o, "--insano")) return faz_insano(rom, v);
    else if(!strcmp(o, "--fim")) return faz_fim(rom, v);
    else if(!strcmp(o, "--par")) par = v;
    else { printf("opcao desconhecida: %s\n", o); return 3; }
  }
  rnd = semente * 2654435761u + 1;
  n_maq = !strcmp(modo, "compara") ? 2 : 1;
  rt_inicia();
  setvbuf(stdout, NULL, _IONBF, 0);
  if(par) return faz_pares(rom, par, quadros, areas ? areas : "1:0:4");
  for(int i = 0; i < n_maq; i++) {
    m[i] = snes_init();
    if(!rt_carrega_rom(m[i], rom)) { printf("ROM nao abriu ou nao e a Demon's Crest (USA): %s\n", rom); return 3; }
    m[i]->interpretador = i == 1 || !strcmp(modo, "interp");
    m[i]->extra = &troca[i];
    m[i]->semLentidao = sem_lentidao;
    m[i]->versaoJaponesa = versao;
    est[i] = malloc(1 << 20);
  }
#ifdef DC_PACOTE                                     // a arte feita pelo programa, pra comparar com a do arte.py
  if(pausa) { char nome[600]; snprintf(nome, sizeof nome, "%s/menu.dat", pausa); return !arte_faz(m[0], nome, NULL); }
#endif
  if(pausa) return grava_pausa(pausa);
#ifdef DC_PACOTE
  if(codigo) {
    unsigned end = 0, mx = 0;
    sscanf(codigo, "%x,%u", &end, &mx);
    const uint8_t* c = rt_acha(end, mx & 3);
    printf("CODIGO total=%zu\n", rt_tam_codigo);
    for(int i = 0; c && i < 400; i++) printf("0x%02X ", c[i]);
    return !c;
  }
#endif
  (void) codigo;
  if(grav) return refaz(grav, trecho, vistas);
  if(senha) return strlen(senha) == 16 ? digita_senha(senha, salva) : 3;
  if(crests) return mostra_crests(crests, areas ? atoi(areas) : 4);
  clock_t t0 = clock();
  int entrou = 0, nao_entrou = 0;
  if(!areas) {
    while(total < quadros && quadro(semente ? (total < 900 ? (total % 30 < 3 ? START : 0) : botoes_sorteados()) : 0));
  } else {
    while(!no_controle() && total < 6000 && quadro(total % 30 < 3 ? START : 0));
    for(int i = 0; i < 60; i++) quadro(0);
    uint8_t* salvo = malloc(1 << 20);
    int tam = snes_saveState(m[0], salvo);
    const char* p = areas;
    for(int k = 0; iguais && *p; k++) {
      int area = (int) strtol(p, (char**) &p, 10), ent = 0, tr = 4;
      if(*p == ':') ent = (int) strtol(p + 1, (char**) &p, 10);
      if(*p == ':') tr = (int) strtol(p + 1, (char**) &p, 10);
      if(*p == ',') p++;
      snprintf(rotulo, sizeof rotulo, "area_%03d", area);
      if(!entra(area, ent, tr, conjunto, salvo, tam)) { nao_entrou++; if(iguais) printf("area %d: nao ficou pronta (segue)\n", area); }
      else entrou++;
      if(fotos) foto(rotulo);
      int antes = atrasos, q0 = total;
      for(int n = 0; n < quadros && iguais; n++) { wb(0x1062, 20); quadro(botoes_sorteados()); }
      printf("ATRASO %d %d %d\n", area, atrasos - antes, total - q0);
    }
  }
  if(fotos) { strcat(rotulo, "_fim"); foto(rotulo); }
  int novas = arq_faltas ? rt_grava_faltas(arq_faltas) : 0;
  double s = (double) (clock() - t0) / CLOCKS_PER_SEC;
  printf("%s modo=%s quadros=%d areas=%d/%d interpretadas=%llu enderecos_novos=%d qps=%.0f\n", iguais ? "OK" : "FALHOU", modo, total,
    entrou, entrou + nao_entrou, rt_n_interpretadas, novas, total / (s > 0 ? s : 1));
  return !iguais ? 1 : novas ? 2 : 0;
}
