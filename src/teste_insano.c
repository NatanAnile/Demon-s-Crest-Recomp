// Prova do modo Insano, no jogo e com botões: pra cada lugar novo, a seed põe um item ali, o Firebrand é levado pra perto e quebra a coisa; o item tem que nascer.
//   --insano parte/partes   (FOTOS=pasta guarda uma imagem por sala; SO=sala:lugar roda só esse)
#include "ganchos.h"
#include "rando.h"
#include "insano_dados.h"
#include "rando_dados.h"
#include "teste_rando.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { B_B = 1, B_Y = 2, B_START = 8, B_CIMA = 16, B_ESQ = 64, B_DIR = 128, B_A = 256 };
static Snes* s;
static Troca troca;
static int preso_x, preso_y;                         // -1 = solto

static int w16(int a) { return s->ram[a] | s->ram[a + 1] << 8; }
static void p16(int a, int v) { s->ram[a] = (uint8_t) v; s->ram[a + 1] = (uint8_t) (v >> 8); }
static void quadro(int b) {
  if(preso_x >= 0) {                                 // a câmera segue o passo do Firebrand, não a posição: vai junto na mão
    int cx = preso_x - 128, cy = preso_y - 128, mx = (s->ram[0x79] - 1) * 256, my = (s->ram[0x7A] - 1) * 256;
    p16(0x1031, preso_x); p16(0x1034, preso_y); p16(0x1022, 0); p16(0x101E, 0);
    p16(0xC0, cx < 0 ? 0 : cx > mx ? mx : cx);
    p16(0xC4, cy < 0 ? 0 : cy > my ? my : cy);
  }
  p16(0x1061, 20 << 8);
  s->ram[0x103C] = 60;                               // invencível: inimigo nenhum atrapalha
  s->input1->currentState = (uint16_t) b;
  rt_quadro(s);
  if(getenv("TRACO")) printf("%03X %d,%d e%02X.%02X a%02X %02X/%02X c%02X f%02X | 5E %02X 03 %02X 04 %02X E5C %02X 42 %02X 91 %02X 9F8 %02X 1000 %02X 5D %02X\n", b, w16(0x1031), w16(0x1034), s->ram[0x1005], s->ram[0x1006], s->ram[0x100D], s->ram[0x100E], s->ram[0x100F], s->ram[0x1009], s->ram[0x1002], s->ram[0x105E], s->ram[0x1003], s->ram[0x1004], s->ram[0xE5C], s->ram[0x1042], s->ram[0x90], s->ram[0x9F8], s->ram[0x1000], s->ram[0x105D]);
  if(getenv("TRACO") && s->ram[0x1005] != 0 && s->ram[0x100F] == 4 && s->ram[0x100E] == 0x0F) { printf("  OBJ sala %d:", s->ram[RR_SALA]); for(int o = 0x1080; o < 0x1D50; o += 0x50) if(s->ram[o]) printf(" %X=%02X%02X", o, s->ram[o + 3], s->ram[o + 2]); puts(""); }
}
static bool controle(void) { return !s->ram[0x9EA] && s->ram[0x1000]; }

static void forma(int f, int arma) {
  s->ram[0x1002] = (uint8_t) f;
  s->ram[0x1054] = (uint8_t) arma;
  s->ram[0x1038] = (uint8_t) (arma / 2);
  s->ram[0x1003] = s->cart->rom[0x01 * 0x8000 + 0x32EB + f / 2];
}

static int acha(int id) {                            // o objeto do item
  for(int o = 0x1080; o < 0x1D50; o += 0x50) if(s->ram[o] && s->ram[o + 2] == (id & 0xFF) && (s->ram[o + 3] & 0x3F) == (id >> 8 & 0x3F)) return o;
  return 0;
}

static bool leva(int x, int y, int solta) {          // leva o Firebrand aos poucos; depois solta, e ele cai no chão
  preso_x = w16(0x1031);
  preso_y = w16(0x1034);
  for(int i = 0, parada = 0; parada < 12; i++) {
    int dx = x - preso_x, dy = y - preso_y;
    preso_x += dx > 8 ? 8 : dx < -8 ? -8 : dx;
    preso_y += dy > 8 ? 8 : dy < -8 ? -8 : dy;
    quadro(0);
    parada += !dx && !dy;
    if(getenv("VERBO") && i % 20 == 0) printf("  leva %d: %d,%d camera %d,%d estado %02X vivo %02X\n", i, w16(0x1031), w16(0x1034), w16(0xC0), w16(0xC4), s->ram[0x1005], s->ram[0x1000]);
    if(!s->ram[0x1000]) return false;
  }
  preso_x = -1;
  for(int i = 0; i < solta; i++) quadro(0);
  return true;
}

static const char* modo;                             // como quebrou
static bool atira(int id, int segura) {
  if(getenv("VERBO")) { printf("  atira de %d,%d f%02X:", w16(0x1031), w16(0x1034), s->ram[0x1002]); for(int o = 0x1080; o < 0x1D50; o += 0x50) if(s->ram[o] && s->ram[o + 2] == 0x57) printf(" pote %02X em %d,%d vida %02X", s->ram[o + 3], w16(o + 0x31), w16(o + 0x34), s->ram[o + 0x36]); puts(""); }
  for(int i = 0; i < 100; i++) { quadro(i % 14 < 3 ? B_Y | segura : segura); if(acha(id)) return true; }
  return false;
}
static bool do_chao(const InLugar* p, int id, int f, int arma, int* longe) {     // anda até perto do pote e atira parado, de um lado e do outro
  static uint8_t* est;
  if(!est) est = malloc(1 << 20);
  int tam = snes_saveState(s, est);
  for(int t = 0; t < 22; t++) {
    static const uint8_t passos[11] = {20, 32, 44, 60, 80, 104, 124, 144, 164, 184, 204};          // os longe pegam o chão que desce mais adiante
    bool dir = !(t & 1);
    snes_loadState(s, est, tam);
    forma(f, arma);
    *longe = dir ? -passos[t / 2] : passos[t / 2];
    if(!leva(p->x0 + *longe, p->y0 - 12, 40)) continue;
    for(int i = 0; i < 2; i++) quadro(dir ? B_DIR : B_ESQ);                      // vira pro pote
    if(atira(id, 0)) return true;
  }
  snes_loadState(s, est, tam);
  return false;
}

static bool bate(const InLugar* p, int id, int* longe) {
  static uint8_t* est;
  if(!est) est = malloc(1 << 20);
  int tam = snes_saveState(s, est), meio = (p->x0 + p->x1) / 2;
  *longe = 0;
  if(p->tipo == IN_POTE) {
    static const struct { uint8_t f, arma; const char* nome; } armas[6] = {{0, 0, "Fire do chao"}, {0, 2, "Buster do chao"}, {0, 8, "Demon Fire do chao"}, {8, 0x10, "Time do chao"}, {4, 0x0C, "Air do chao"}, {6, 0x0A, "Earth do chao"}};
    for(int i = 0; i < 6; i++) { modo = armas[i].nome; if(do_chao(p, id, armas[i].f, armas[i].arma, longe)) return true; }
    for(int t = 0; t < 4; t++) {                     // no ar, na altura do pote
      snes_loadState(s, est, tam);
      forma(0, 0);
      modo = "Fire na altura do pote";
      *longe = t & 1 ? 44 : -44;
      if(!leva(p->x0 + *longe, p->y0 - (t & 2 ? 0 : 4), 0)) continue;
      preso_x = p->x0 + *longe;
      preso_y = p->y0 - (t & 2 ? 0 : 4);
      quadro(t & 1 ? B_ESQ : B_DIR);
      if(atira(id, 0)) return true;
      preso_x = -1;
    }
    return false;
  }
  for(int t = 0; t < 14; t++) {
    snes_loadState(s, est, tam);
    if(p->tipo == IN_CABECADA) {                     // de frente pro bloco: primeiro do chão, depois preso no ar, em alturas diferentes
      static const int8_t alto[7] = {0, 16, 8, 24, 32, 40, 48};
      int x = t & 1 ? p->x0 + 8 : meio, y = p->y1 + 8 - alto[t / 2];
      forma(0, 0);
      modo = t < 2 ? "cabecada do chao" : "cabecada no ar";
      if(!leva(x, t < 2 ? p->y1 - 24 : y, t < 2 ? 25 : 0)) continue;
      if(t >= 2) { preso_x = x; preso_y = y; }
      for(int i = 0; i < 90; i++) { quadro(i % 45 < 4 ? B_A : 0); if(acha(id)) return true; }
    } else {
      static const int8_t passos[7] = {60, 40, 80, 32, 100, 48, 24};
      bool dir = !(t & 1);
      forma(6, 0x0A);
      modo = "Earth";
      *longe = dir ? -passos[t / 2] : passos[t / 2];
      if(!leva(dir ? p->x0 + *longe : p->x1 + *longe, p->y1 - 24, 30)) continue;
      for(int i = 0; i < 2; i++) quadro(dir ? B_DIR : B_ESQ);
      for(int i = 0; i < 110; i++) { quadro(B_A | (dir ? B_DIR : B_ESQ)); if(acha(id)) return true; }          // segura: arma 15 quadros e corre
    }
    preso_x = -1;
  }
  return false;
}

static void foto(const char* nome) {
  static uint8_t px[512 * 480 * 4];
  FILE* f = fopen(nome, "wb");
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

int faz_insano(const char* rom, const char* partes) {
  static const uint16_t ids[4] = {0x0A2D, 0x082E, 0x0149, 0x002D};               // Potion, Hand, HP e Vellum: nada disso ele tem, e nenhum outro lugar da sala dá
  static Rando r;
  static uint8_t ini[1 << 20];
  int parte = 0, n_partes = 1, so_sala = -1, so_lugar = -1, tam = 0, tam_rom, vez = 0, provas = 0, falhas = 0;
  sscanf(partes, "%d/%d", &parte, &n_partes);
  if(getenv("SO")) sscanf(getenv("SO"), "%d:%d", &so_sala, &so_lugar);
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
  static Sorteio modelo;
  if(!sorteio_da_linha(original, "S 3 3 0 0 0 0 0 L1", "Prova", &modelo, NULL, NULL, 0)) return 3;
  snes_reset(s, true);
  preso_x = -1;
  for(int n = 0; n < 6000 && !(controle() && n > 900); n++) { s->input1->currentState = n % 30 < 3 ? B_START : 0; rt_quadro(s); }
  tam = snes_saveState(s, ini);
  if(getenv("VELHOS")) for(int v = 0; v < N_VAGAS; v++) {        // os potes que já eram do randomizer: com que arma, do chão, se quebram
    const Vaga_* w = &vagas_item[v];
    if(w->tipo != V_POTE || vez++ % n_partes != parte) continue;
    static Sorteio t;
    int longe = 0;
    t = modelo;
    t.id[w->lugar] = 0x0A2D;
    t.item[w->lugar] = I_HP;
    for(int l = 0; l < N_LUGARES; l++) if(l != w->lugar && t.id[l] == 0x0A2D) t.id[l] = 0x0023;
    rando_liga(s, NULL);                             // desfaz a seed anterior antes de escrever por cima dela
    if(!rando_monta(&r, original, &t)) { puts("RUIM nao montou"); continue; }
    rando_liga(s, &r);
    snes_loadState(s, ini, tam);
    int area = w->areas[0] == 14 ? 50 : w->areas[0];
    troca = (Troca) {1, (uint8_t) area, 0, 4};
    s->ram[0x1E51] = 0xFF; s->ram[0x1E52] = 0; s->ram[0x1E53] = 0; s->ram[0x1E50] = 20;
    for(int i = 0x1E54; i < 0x1E59; i++) s->ram[i] = 0;
    p16(RR_LOC, area == 27 ? 0 : 0xFFFF);
    for(int n = 0, claros = 0; n < 2400 && claros < 12; n++) { quadro(0); claros = troca.fase == 3 && (s->ram[0xA0] & 0x8F) == 15 && s->ram[0x1005] == 2 ? claros + 1 : 0; }
    InLugar p = {IN_POTE, w->x, w->y, 0, 0, 0, "", "", ""};
    bool deu = bate(&p, 0x0A2D, &longe);
    printf("VELHO %s: %s (%d) area %d\n", sorteio_lugar(&t, w->lugar, false), deu ? modo : "NAO QUEBROU", longe, s->ram[0x8D] / 2);
  }
  else for(int k = 0; k < N_SALAS; k++) for(int j = 0; j < in_salas[k].n; j++) {
    if(so_sala >= 0 ? k != so_sala || (so_lugar >= 0 && j != so_lugar) : vez++ % n_partes != parte) continue;
    const InLugar* p = &in_lugares[in_salas[k].de + j];
    static Sorteio t;
    int id = ids[(k + j) % 4], como = 0;
    t = modelo;
    for(int l = L_SALAS; l < t.n; l++) { t.id[l] = 0; t.item[l] = I_COMUM; }
    t.sala[k] = (uint8_t) j;
    t.id[L_SALAS + k] = (uint16_t) id;
    t.item[L_SALAS + k] = I_HP;
    provas++;
    rando_liga(s, NULL);                             // desfaz a seed anterior antes de escrever por cima dela
    if(!rando_monta(&r, original, &t)) { printf("RUIM %s: a seed nao montou\n", p->nome); falhas++; continue; }
    rando_liga(s, &r);
    snes_loadState(s, ini, tam);
    int area = in_salas[k].area == 14 ? 50 : in_salas[k].area;                    // a parede da 14 fica no lugar da luta: a 50 é a mesma sala, depois dela
    troca = (Troca) {1, (uint8_t) area, 0, 4};
    s->ram[0x1E51] = 0xFF; s->ram[0x1E52] = 0; s->ram[0x1E53] = 0; s->ram[0x1E50] = 20;
    for(int i = 0x1E54; i < 0x1E59; i++) s->ram[i] = 0;
    p16(RR_LOC, area == 8 || area == 27 ? 0 : 0xFFFF);              // chefes vencidos, pra câmera não prender; menos onde a sala vira outra depois disso
    bool chegou = false;
    for(int n = 0, claros = 0; n < 1500 && !chegou; n++) { quadro(0); claros = troca.fase == 3 && s->ram[0x8D] / 2 == area && (s->ram[0xA0] & 0x8F) == 15 && controle() ? claros + 1 : 0; chegou = claros == 12; }
    if(!chegou) { printf("RUIM %s: nao entrou na area (esta na %d)\n", p->nome, s->ram[0x8D] / 2); falhas++; continue; }
    for(int n = 0; n < 900 && s->ram[0x1005] != 2; n++) quadro(0);               // a entrada dele na fase acaba
    if(!bate(p, id, &como)) { printf("RUIM %s: o item nao saiu (Firebrand em %d,%d, camera %d,%d)\n", p->nome, w16(0x1031), w16(0x1034), w16(0xC0), w16(0xC4)); falhas++; continue; }
    int o = acha(id);
    preso_x = -1;
    int x0 = w16(o + 0x31), y0 = w16(o + 0x34);
    for(int i = 0; i < 40; i++) quadro(0);
    int e = s->ram[o + 8];
    bool desenho = (id & 0xFF) == 0x49 || !s->ram[o] || (e <= 0x1E && s->ram[RG_DONO + (0x1E - e) / 2]);        // HP usa o desenho do jogo; se já foi pego, passou
    printf("%s %s: %s (%d), item em %d,%d -> %d,%d%s\n", desenho ? "BOM" : "RUIM", p->nome, modo, como, x0, y0, w16(o + 0x31), w16(o + 0x34), desenho ? "" : ", sem desenho");
    falhas += !desenho;
    if(getenv("FOTOS")) { char nome[400]; snprintf(nome, sizeof nome, "%s/sala_%02d_%02d.bmp", getenv("FOTOS"), in_salas[k].area, j); foto(nome); }
  }
  printf("INSANO provas=%d falhas=%d\n", provas, falhas);
  char faltas[100];
  snprintf(faltas, sizeof faltas, "build/insano/p%d.faltas", parte);
  printf("FALTAS %d\n", rt_grava_faltas(faltas));
  return falhas > 0;
}
