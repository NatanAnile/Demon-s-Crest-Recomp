// Prova do Dark Demon como último chefe, no jogo e com botões: o ponto dele no mapa-múndi, a 2ª forma do Phalanx entregando a Heaven Crest, a volta pro
// mapa, o pouso na área 44, a porta pra 45 e o final 4.   --fim modo (0 Phalanx, 1 Heaven Crest, 2 aberto desde o início, 3 o jogo sem seed, 4 os chefes vencidos com a 9ª crest, 5 Phalanx aberto com Chefes Sorteados, 6 o mesmo com 5 Vellums e as fases como no original)   (FOTOS=pasta guarda imagens)
#include "ganchos.h"
#include "rando.h"
#include "teste_rando.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { B_B = 1, B_Y = 2, B_START = 8, B_CIMA = 16, B_BAIXO = 32, B_ESQ = 64, B_DIR = 128, B_A = 256 };
static Snes* s;
static Troca troca;
static int modo, falhas, provas, n_quadros, preso_x = -1, preso_y, volta;
static int w16(int a) { return s->ram[a] | s->ram[a + 1] << 8; }
static void p16(int a, int v) { s->ram[a] = (uint8_t) v; s->ram[a + 1] = (uint8_t) (v >> 8); }

static void quadro(int b) {
  if(preso_x >= 0) { p16(0x1031, preso_x); p16(0x1034, preso_y); p16(0x1022, 0); p16(0x101E, 0); }
  p16(0x1061, 20 << 8);
  s->ram[0x103C] = 60;                               // invencível
  s->input1->currentState = (uint16_t) b;
  rt_quadro(s);
  n_quadros++;
  static int antes = -1;
  int o = s->ram[0x8D] == 94 * 2 ? s->ram[0x1305] << 8 | s->ram[0x1326] : 0, k = s->ram[0x8D] << 16 | o;
  if(getenv("RASTRO") && k != antes) { antes = k; printf("    q%d area %d mapa %02X ponto %02X botoes %X tipo %02X EA6 %02X\n", n_quadros, s->ram[0x8D] / 2, o >> 8, o & 255, b, s->ram[0x1302], s->ram[0xEA6]); }
}

static void foto(const char* nome) {
  static uint8_t px[512 * 480 * 4];
  char arq[400];
  if(!getenv("FOTOS")) return;
  snprintf(arq, sizeof arq, "%s/fim%d_%s.bmp", getenv("FOTOS"), modo, nome);
  FILE* f = fopen(arq, "wb");
  if(!f) return;
  s->semImagem = false;
  quadro(0);
  quadro(0);
  snes_setPixels(s, px);
  s->semImagem = true;
  uint32_t c[13] = {54 + sizeof px, 0, 54, 40, 512, (uint32_t) -480, 1 | 32 << 16, 0, sizeof px, 0, 0, 0, 0};
  fwrite("BM", 1, 2, f);
  fwrite(c, 4, 13, f);
  fwrite(px, 1, sizeof px, f);
  fclose(f);
}

static void tela(const char* quando) {               // o que decide a cor da tela
  if(!getenv("TELA")) return;
  uint32_t soma[4] = {0};
  for(int i = 0; i < 256; i++) { uint16_t c = s->ppu->cgram[i]; soma[i / 64] += (c & 31) + (c >> 5 & 31) + (c >> 10 & 31); }
  printf("  TELA q%d %s: A0 %02X TM %02X TS %02X B0 %02X CGW %02X CGA %02X COLDATA %02X %02X %02X HDMA %02X E5B %02X cam %d,%d bg2 %d,%d E0 %02X efeitos %02X%02X cgram %u %u %u %u\n", n_quadros, quando, s->ram[0xA0], s->ram[0xAE], s->ram[0xAF], s->ram[0xB0], s->ram[0xB2], s->ram[0xB3],
    s->ram[0xB4], s->ram[0xB5], s->ram[0xB6], s->ram[0xB7], s->ram[0xE5B], w16(0xC0), w16(0xC4), w16(0xC2), w16(0xC6), s->ram[0xE0], s->ram[0x1D52], s->ram[0x1D51], soma[0], soma[1], soma[2], soma[3]);
}

static bool prova(bool certo, const char* o_que) {
  provas++;
  falhas += !certo;
  printf("%s fim %d: %s (quadro %d, area %d, modo %02X, Firebrand %d,%d)\n", certo ? "BOM" : "RUIM", modo, o_que, n_quadros, s->ram[0x8D] / 2, s->ram[0xF9], w16(0x1031), w16(0x1034));
  return certo;
}

static int acha(int tipo, int sub) {
  for(int o = 0x1080; o < 0x1D50; o += 0x50) if(s->ram[o] && s->ram[o + 2] == tipo && (sub < 0 || (s->ram[o + 3] & 0x3F) == sub)) return o;
  return 0;
}
static bool clara(void) { return (s->ram[0xA0] & 0x8F) == 15; }

static int controlador(void) { return acha(0x6A, -1); }
static bool espera_mapa(int limite) {
  for(int n = 0, claros = 0; n < limite; n++) {
    quadro(n % 40 < 3 && s->ram[0x8D] != 94 * 2 ? B_Y : 0);
    claros = s->ram[0x8D] == 94 * 2 && clara() && controlador() && s->ram[controlador() + 5] == 2 ? claros + 1 : 0;       // acabou o voo de chegada
    if(claros == 20) return true;
  }
  return false;
}

static bool pousa(int x, int y, int limite) {        // voa até lá (posto na mão), mergulha com Y; true = pousou num ponto
  for(int n = 0; n < limite; n++) {
    int o = controlador();
    if(!o || s->ram[0x8D] != 94 * 2) return true;
    if(s->ram[o + 5] < 6) { p16(o + 0x3B, x); p16(o + 0x3F, y); p16(o + 0x20, 0); }
    quadro(n % 90 < 4 ? B_Y : 0);
  }
  return false;
}

static bool vai(int area) {                          // troca de área pelos ganchos de teste; do mapa-múndi, pousa antes na fase 1
  if(s->ram[0x8D] == 94 * 2) {
    if(!pousa(0x104, 0x290, 900)) return false;
    for(int n = 0, c = 0; n < 2400 && c < 12; n++) { quadro(0); c = s->ram[0x8D] != 94 * 2 && clara() && !s->ram[0x9EA] && s->ram[0x1000] ? c + 1 : 0; }
  }
  troca = (Troca) {1, (uint8_t) area, 0, 4};
  for(int n = 0, claros = 0; n < 2400; n++) {
    quadro(0);
    claros = troca.fase == 3 && s->ram[0x8D] / 2 == area && clara() && !s->ram[0x9EA] && s->ram[0x1000] ? claros + 1 : 0;
    if(claros == 12) return true;
  }
  return false;
}

static void vista_de_cima(const char* nome) {
  for(int n = 0; n < 70; n++) quadro(n > 4 && n < 8 ? B_START : 0);
  foto(nome);
  for(int n = 0; n < 70; n++) quadro(n > 4 && n < 8 ? B_START : 0);
}

static bool atira_nele(int tipo, int vida, int vale, int limite, bool (*pronto)(void)) {     // do lado do chefe, com um ponto de vida
  for(int n = 0; n < limite; n++) {
    if(pronto()) { preso_x = -1; return true; }
    int o = acha(tipo, -1), dir = n / 240 & 1;
    if(o && !s->ram[0xE5C] && s->ram[0x1000]) {
      s->ram[0x1002] = 0; s->ram[0x1054] = 2; s->ram[0x1038] = 1;                 // Buster
      preso_x = w16(o + 0x31) + (dir ? 44 : -44);
      preso_y = w16(o + 0x34) + (n / 480 % 3 - 1) * 12;
      int cx = w16(0xC0);
      if(preso_x < cx + 16) preso_x = cx + 16;
      if(preso_x > cx + 240) preso_x = cx + 240;
      if(vida) { if(s->ram[vida] > 1) s->ram[vida] = (uint8_t) vale; }
      else if((s->ram[o + 0x36] & 0x7F) > 1) s->ram[o + 0x36] = (uint8_t) ((s->ram[o + 0x36] & 0x80) | vale);
      if(getenv("VERBO") && n % 60 == 0) {
        printf("  n%d alvo %X: st %02X.%02X vida %02X em %d,%d | Firebrand %d,%d est %02X olha %02X arma %02X E5C %02X 1001 %02X tiros", n, o, s->ram[o + 5], s->ram[o + 6], s->ram[o + 0x36], w16(o + 0x31), w16(o + 0x34), w16(0x1031), w16(0x1034), s->ram[0x1005], s->ram[0x1009], s->ram[0x1054], s->ram[0xE5C], s->ram[0x1001]);
        for(int q = 0x1080; q < 0x12B0; q += 0x50) if(s->ram[q]) printf(" %02X%02X@%d,%d", s->ram[q + 3], s->ram[q + 2], w16(q + 0x31), w16(q + 0x34));
        for(int q = 0x1D50; q < 0x1E00; q += 0x50) if(s->ram[q]) printf(" t%02X@%d", s->ram[q + 2], w16(q + 0x31));
        puts("");
      }
      quadro((n % 12 < 3 ? B_Y : 0) | (n % 240 < 2 ? (dir ? B_ESQ : B_DIR) : 0));
    } else {
      if(getenv("VERBO") && n % 120 == 0) {
        printf("  n%d espera, alvo %X st %02X.%02X vida %02X E5C %02X 0EDB %02X 1000 %02X cam %d,%d 09F8 %02X%02X objetos", n, o, s->ram[o + 5], s->ram[o + 6], s->ram[o + 0x36], s->ram[0xE5C], s->ram[0xEDB], s->ram[0x1000], w16(0xC0), w16(0xC4), s->ram[0x9F9], s->ram[0x9F8]);
        for(int q = 0x1080; q < 0x1D50; q += 0x50) if(s->ram[q]) printf(" %02X%02X.%02X", s->ram[q + 3], s->ram[q + 2], s->ram[q + 5]);
        puts("");
      }
      preso_x = -1;
      quadro(n % 40 < 3 ? B_Y : 0);
    }
  }
  preso_x = -1;
  return false;
}
static bool caiu_1(void) { return acha(0x86, 0) && s->ram[0x1DD9]; }
static bool segunda(void) { return acha(0x86, 2) || acha(0x86, 4); }
static bool morreu_2(void) { return segunda() && s->ram[0x1DD9]; }
static bool secou(void) { return acha(0x86, 4) != 0; }
static bool final_4(void) { return s->ram[0xEB9] == 8; }

// Com a 9ª crest o jogo original põe todos os chefes pra lutar de novo. Na seed, vencido continua vencido: cada sala tem que dar o mesmo com e sem ela
static void chefes(void) {
  static const uint8_t salas[7] = {1, 3, 8, 14, 23, 30, 36};
  static uint8_t est[1 << 20];
  int tam = snes_saveState(s, est), mudam = 0, iguais = 0;
  for(int q = 0; q < 7; q++) {
    uint8_t v[4][4];
    for(int k = 0; k < 4; k++) {                     // k: bit 0 = vencido, bit 1 = com a 9ª crest
      snes_loadState(s, est, tam);
      s->ram[0x1E52] = (uint8_t) (k >> 1);
      p16(RR_LOC, k & 1 ? 0xFFFF : 0);
      vai(salas[q]);
      uint8_t pulou = 0, preso = 0, objs = 0;
      int y = w16(0x1034), fim = s->ram[0x79] * 256 - 24;
      for(int n = 0, x = w16(0x1031); n < 420 && s->ram[0x8D] / 2 == salas[q]; n++) {              // atravessa a sala até a arena
        x += x < fim ? 6 : 0;
        preso_x = x; preso_y = y;
        quadro(B_DIR);
        pulou |= s->ram[0xEAA] | (s->ram[0x9F8] == 0x14);
        preso |= s->ram[0xE5C] != 0;
      }
      preso_x = -1;
      for(int o = 0x12B0; o < 0x1D50; o += 0x50) objs += s->ram[o] ? s->ram[o + 2] : 0;
      uint8_t agora[4] = {s->ram[0x8D], pulou, preso, salas[q] == 36 || salas[q] == 8 ? objs : 0};
      memcpy(v[k], agora, 4);
    }
    bool muda = memcmp(v[0], v[1], 4) != 0, igual = !memcmp(v[0], v[2], 4) && !memcmp(v[1], v[3], 4);
    mudam += muda;
    iguais += igual;
    printf("  chefe da area %d: %s, %s:", salas[q], muda ? "vencido muda a sala" : "nao da pra ver a diferenca", igual ? "igual com a 9a crest" : "DIFERENTE com a 9a crest");
    for(int k = 0; k < 4; k++) printf(" %02X.%02X.%02X.%02X", v[k][0], v[k][1], v[k][2], v[k][3]);
    puts("");
  }
  prova(mudam >= 4 && iguais == 7, "chefe vencido e nao vencido: iguais com e sem a 9a crest");
}

// Phalanx aberto: o castelo no mapa desde o início. Sem o objetivo ele fala o que falta e expulsa; com ele, luta
static bool chega_no_phalanx(void) {
  if(!prova(vai(42), "entrou na area 42")) return false;
  for(int n = 0; n < 1500 && !(acha(0x86, 0) && s->ram[acha(0x86, 0) + 5]); n++) quadro(B_DIR | (n % 50 < 22 ? B_B : 0));
  for(int n = 0; n < 60 && !acha(0x8B, -1); n++) quadro(0);
  return prova(acha(0x8B, -1), "o Phalanx fala");
}
static bool le_fala(const char* nome) {              // fotografa cada página; fecha com Y. true = ele expulsou
  for(int p = 0; p < 9 && acha(0x8B, -1); p++) {
    for(int n = 0; n < 330; n++) { quadro(0); if(s->ram[0x8D] == 94 * 2) return true; }          // a página inteira escrita
    char arq[40];
    snprintf(arq, sizeof arq, "%s_%d", nome, p);
    foto(arq);
    for(int n = 0; n < 12; n++) quadro(n < 3 ? B_Y : 0);
  }
  for(int n = 0; n < 400; n++) { quadro(0); if(s->ram[0x8D] == 94 * 2) return true; }
  return false;
}
static void aberto(const Rando* r) {
  if(!prova(vai(3), "entrou na area 3")) return;
  p16(RR_DROP, 0x1080); p16(RR_DROP_ID, 0xBFFF); p16(RR_DROP_TEMPO, 0);
  if(!prova(espera_mapa(2400), "vai pro mapa-mundi")) return;
  prova((s->ram[controlador() + 0x37] & 0x7F) == (modo == 6 ? 0x4F : 0x7F), "o castelo do Phalanx aberto desde o inicio, e as fases certas");
  vista_de_cima("vista");
  if(!prova(pousa(0x1FD, 0xF8, 900), "pousa nele")) return;
  for(int n = 0; n < 200; n++) quadro(0);
  prova(s->ram[0x8D] == 37 * 2, "entra pela porta do castelo, nao na luta");
  for(int vez = 0; vez < 2; vez++) {                 // duas vezes: a fala nao pode sumir na segunda
    if(!chega_no_phalanx()) { foto("travou"); return; }
    if(!prova(le_fala(vez ? "falta_b" : "falta"), "sem o objetivo, expulsa pro mapa")) { foto("travou"); return; }
    prova(espera_mapa(900) && s->ram[0xEA6] == 6, "volta em cima do castelo");
  }
  if(modo == 5) p16(RR_LOC, r->chefesObjetivo); else s->ram[0x1E56] |= 0x1F;
  if(!chega_no_phalanx()) { foto("travou"); return; }
  prova(!le_fala("feito"), "com o objetivo, nao expulsa");
  prova(atira_nele(0x86, 0, 1, 4000, caiu_1), "e a luta acontece");
}

int faz_fim(const char* rom, const char* qual) {
  static Rando r;
  static Sorteio t;
  int tam_rom;
  modo = atoi(qual);
  uint8_t* original = rt_le_arquivo(rom, &tam_rom);
  if(!original) return 3;
  original += tam_rom & 0x7FFF;
  rt_inicia();
  setvbuf(stdout, NULL, _IONBF, 0);
  s = snes_init();
  if(!rt_carrega_rom(s, rom)) return 3;
  snes_setPixelFormat(s, pixelFormatXRGB);
  s->semImagem = s->semLentidao = true;
  s->extra = &troca;
  char linha[60];
  snprintf(linha, sizeof linha, "S 1 3 1 0 0 0 0 %d 6 L1", modo == 4 ? FIM_HEAVEN : modo % 3);
  if(modo > 4) snprintf(linha, sizeof linha, "S 1 3 %d 0 0 0 0 0 12 1 L1", modo == 5 ? OBJ_SORTEADOS : OBJ_VELLUMS);
  if(!sorteio_da_linha(original, linha, "Prova", &t, NULL, NULL, 0) || (t.regras.faseVanilla = modo == 6, !rando_monta(&r, original, &t))) { puts("RUIM a seed nao montou"); return 1; }
  if(getenv("DEFEITO")) r.s.regras.fim = FIM_PHALANX, r.s.regras.castelo = false;                            // de propósito: sem os ganchos, a prova tem que falhar
  bool puro = modo == 3;                             // 3: o jogo original, só pra comparar a queda da crest
  if(!puro) rando_liga(s, &r);
  snes_reset(s, true);
  for(int n = 0; n < 6000 && !(n > 900 && !s->ram[0x9EA] && s->ram[0x1000]); n++) { s->input1->currentState = n % 30 < 3 ? B_START : 0; rt_quadro(s); }
  s->ram[0x1E51] = 0x01; s->ram[0x1E52] = 0; s->ram[0x1E50] = 20;                 // só a Buster: no jogo, o Phalanx pararia na 1ª forma
  s->ram[0x1054] = 2; s->ram[0x1038] = 1;

  if(puro) { s->ram[0x1E51] = 0x37; goto phalanx; }
  if(modo == 4) { chefes(); goto fim; }
  if(modo > 4) { aberto(&r); goto fim; }

  // 1. o mapa, antes: chega nele encerrando a área 3 (ponto 0)
  if(!prova(vai(3), "entrou na area 3")) goto fim;
  p16(RR_DROP, 0x1080); p16(RR_DROP_ID, 0xBFFF); p16(RR_DROP_TEMPO, 0);
  if(!prova(espera_mapa(2400), "a area acaba e vai pro mapa-mundi")) goto fim;
  foto("mapa_antes");
  vista_de_cima("vista_antes");
  prova(!(s->ram[controlador() + 0x37] & 0x40), "sem o objetivo, o castelo do Phalanx fechado");
  prova((s->ram[controlador() + 0x37] >> 7 & 1) == (modo == FIM_DEMON), "o ponto do Dark Demon so esta aberto no modo dele");
  p16(controlador() + 0x3B, 0x2E6); p16(controlador() + 0x3F, 0x3D0);
  { int o = controlador(); for(int n = 0; n < 60; n++) { p16(o + 0x3B, 0x2C0); p16(o + 0x3F, 0x3FF); quadro(0); } foto("castelo_antes"); }
  bool pousou = pousa(0x2E6, 0x3D0, 700);
  prova(pousou == (modo == FIM_DEMON), "pousar nele");
  if(pousou) goto demonio;
  if(modo == FIM_PHALANX) goto fim;

phalanx:
  if(!prova(vai(42), "entrou na area 42")) goto fim;
  for(int n = 0; n < 1500 && !(acha(0x86, 0) && s->ram[acha(0x86, 0)  + 5]); n++) quadro(B_DIR | (n % 50 < 22 ? B_B : 0));       // anda até a câmera prender e ele falar
  prova(acha(0x86, 0) && s->ram[acha(0x86, 0) + 5], "a luta comeca");
  if(!prova(atira_nele(0x86, 0, 1, 4000, segunda), "a 1a forma cai e vem a 2a")) goto fim;
  for(int n = 0; n < 300 && s->ram[0x1DD9]; n++) quadro(0);                       // o aviso de "morreu" ainda é o da 1ª
  prova(s->ram[0x1E0D] == 2, "a luta vai ate a 2a forma");
  for(int n = 0; n < 480; n++) quadro(n % 40 < 3 ? B_Y : 0);
  tela("lutando com a 2a");
  foto("luta_2");
  if(!prova(atira_nele(0x86, 0, 45, 6000, secou), "na metade da vida a agua escoa")) { foto("travou"); goto fim; }       // é aí que o jogo carrega o desenho da crest
  for(int n = 0; n < 200; n++) quadro(0);
  if(!prova(atira_nele(0x86, 0, 1, 6000, morreu_2), "a 2a forma cai")) { foto("travou"); goto fim; }
  if(puro || (modo == FIM_HEAVEN && !(s->ram[0x1E52] & 1))) {
    int o = 0;
    tela("2a forma caiu");
    foto("caiu");
    for(int n = 0; n < (puro ? 1500 : 4000) && !o; n++) { quadro(n % 40 < 3 ? B_Y : 0); o = acha(0x48, 0x12); if(n % 60 == 0) tela("esperando"); if(acha(0x87, 5) && s->ram[acha(0x87, 5) + 5] == 0x1E && getenv("TELA")) { static int k; char nome[20]; int q = acha(0x87, 5); printf("    cai k%d em %d,%d entrada %02X anim %02X passo %02X\n", k, w16(q + 0x31), w16(q + 0x34), s->ram[q + 8], s->ram[q + 0x0D], s->ram[q + 0x0F]); snprintf(nome, sizeof nome, "cai%02d", k++); if(k <= 24) foto(nome); } if(n == 700 || n == 900) foto(n == 700 ? "meio1" : "meio2"); }
    if(puro) goto fim;
    tela("virou item");
    foto("virou");
    if(!prova(o != 0, "a Heaven Crest virou item")) { foto("travou"); goto fim; }
    for(int n = 0; n < 60; n++) quadro(0);
    int x0 = w16(0x1031);
    tela("no chao");
    if(getenv("TELA")) { printf("  win"); for(int i = 0; i < 6; i++) printf(" %d:%d%d%d%d/%d%d", i, s->ppu->windowLayer[i].window1enabled, s->ppu->windowLayer[i].window2enabled, s->ppu->windowLayer[i].window1inversed, s->ppu->windowLayer[i].window2inversed, s->ppu->layer[i < 5 ? i : 4].mainScreenEnabled, s->ppu->layer[i < 5 ? i : 4].mainScreenWindowed); printf(" w1 %d-%d w2 %d-%d | bg1 %d,%d bg2 %d,%d\n", s->ppu->window1left, s->ppu->window1right, s->ppu->window2left, s->ppu->window2right, s->ppu->bgLayer[0].hScroll, s->ppu->bgLayer[0].vScroll, s->ppu->bgLayer[1].hScroll, s->ppu->bgLayer[1].vScroll); }
    foto("crest_no_chao");
    prova(s->ram[0x8D] == 42 * 2 && s->ram[o], "ela espera no chao");
    for(int n = 0; n < 30; n++) quadro(w16(0x1031) > w16(o + 0x31) ? B_DIR : B_ESQ);              // o controle está na mão da pessoa: anda pro lado contrário
    prova(w16(0x1031) != x0, "o Firebrand anda");
    bool pegou = false;
    for(int n = 0; n < 1500 && !pegou; n++) { quadro(w16(0x1031) > w16(o + 0x31) ? B_ESQ : B_DIR); pegou = s->ram[0x1E52] & 1; }
    if(!prova(pegou, "pegou a Heaven Crest")) { foto("travou"); goto fim; }
    int fim_msg = -1;
    for(int n = 0; n < 700 && fim_msg < 0; n++) {
      quadro(n > 420 && n % 40 < 3 ? B_Y : 0);
      if(n % 30 == 0 && getenv("TELA")) printf("    msg n%d A0 %02X caixa %X item %02X.%02X %02X drop %04X tempo %d E5C %02X 0EDB %02X FIM %02X AE %02X B7 %02X\n", n, s->ram[0xA0], acha(0x8B, -1), s->ram[o], s->ram[o + 2], s->ram[o + 5], w16(RR_DROP), w16(RR_DROP_TEMPO), s->ram[0xE5C], s->ram[0xEDB], s->ram[RR_FIM], s->ram[0xAE], s->ram[0xB7]);
      if(n == 120 || n == 260 || n == 400) foto(n == 120 ? "msg1" : n == 260 ? "msg2" : "msg3");
      if(!clara()) fim_msg = n;
    }
    prova(fim_msg > 420, "a mensagem espera a pessoa fechar");
  }
  if(!prova(espera_mapa(4000), "do Phalanx pro mapa-mundi")) { foto("travou"); goto fim; }
  prova(s->ram[0xEA6] == 6, "volta em cima do castelo do Phalanx");
  if(modo == FIM_HEAVEN && !volta) {
    volta = 1;
    prova(s->ram[controlador() + 0x37] >> 7 & 1, "o ponto do Dark Demon abriu");
    foto("mapa_depois");
    vista_de_cima("vista_depois");
    goto phalanx;                                    // de novo: já com a crest, vence e só volta pro mapa
  }
  if(!prova(pousa(0x2E6, 0x3D0, 900), "pousa no Dark Demon")) goto fim;

demonio:
  for(int n = 0, c = 0; n < 900 && c < 20; n++) { quadro(0); c = s->ram[0x8D] == 44 * 2 && s->ram[0x8D] != 94 * 2 && clara() && s->ram[0x1005] == 2 ? c + 1 : 0; }
  if(!prova(s->ram[0x8D] == 44 * 2, "chegou na area 44")) goto fim;
  printf("  agua da area 44: %02X %02X\n", s->ram[0x9E8], s->ram[0x9E9]);
  foto("area_44");
  if(modo == FIM_DEMON && !volta) { volta = 1; if(!prova(vai(42), "do Dark Demon pro Phalanx")) goto fim; goto phalanx; }
  for(int x = w16(0x1031), y = w16(0x1034); x < 936 || y > 72;) {                // aos poucos: os objetos nascem conforme a câmera anda
    if(x < 936) x += 936 - x < 6 ? 936 - x : 6;
    if(y > 72) y -= y - 72 < 6 ? y - 72 : 6;
    preso_x = x; preso_y = y;
    p16(0xC0, x < 128 ? 0 : x - 128); p16(0xC4, y < 128 ? 0 : y - 128);
    quadro(0);
  }
  for(int n = 0, y = 0; n < 1500 && s->ram[0x8D] == 44 * 2; n++) {                // na frente da porta: quebra a parede com a cabeçada, depois aperta pra cima
    int o = acha(0x25, -1);
    if(getenv("TELA") && n % 60 == 20) printf("    porta %X st %02X em %d,%d vida %02X | Firebrand %d,%d est %02X.%02X anim %02X vivo %02X forma %02X trava %02X cam %d,%d\n", o, s->ram[o + 5], w16(o + 0x31), w16(o + 0x34), s->ram[o + 0x36], w16(0x1031), w16(0x1034), s->ram[0x1005], s->ram[0x1006], s->ram[0x100D], s->ram[0x1000], s->ram[0x1002], s->ram[0xE5C], w16(0xC0), w16(0xC4));
    if(n == 100) foto("porta");
    if(n % 60 == 0) y = 72 + n / 60 % 8 * 8;
    preso_x = 936; preso_y = o && s->ram[o + 5] ? 72 : y;
    p16(0xC0, 808); p16(0xC4, 0);
    quadro(o && s->ram[o + 5] ? (n % 20 < 6 ? B_CIMA : 0) : n % 60 < 8 ? B_A : 0);
    if(o && s->ram[o + 5] == 2 && volta < 2) { volta = 2; prova(true, "a parede da porta quebrou com a cabecada"); }
  }
  preso_x = -1;
  if(!prova(s->ram[0x8D] == 45 * 2, "a porta leva a area 45")) { foto("travou"); goto fim; }
  for(int n = 0; n < 900; n++) quadro(0);
  foto("dark_demon");
  s->ram[0x1054] = 2; s->ram[0x1038] = 1; s->ram[0x1002] = 0;
  prova(atira_nele(0x89, 0x1DD0, 1, 8000, final_4), "vencer o Dark Demon chama o final 4");
  foto("final");
fim:
  printf("FIM provas=%d falhas=%d\n", provas, falhas);
  char faltas[100];
  snprintf(faltas, sizeof faltas, "build/fim/p%d.faltas", modo);
  printf("FALTAS %d\n", rt_grava_faltas(faltas));
  return falhas > 0;
}
