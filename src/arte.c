// A arte do menu sai da tela de pausa do próprio jogo: joga sozinho até lá, uma vez, e recorta as peças (o mesmo que ferramentas/arte.py faz).
// O resultado fica no menu.dat, ao lado do programa. É derivado da ROM: não distribuir.
#include "ganchos.h"
#include "modulo.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { MARCA = 0x314D4344, START = 8 };              // "DCM1"
static struct Dados {
  uint32_t marca, tam;
  uint32_t placa[224 * 256], painel[54 * 90], brasao[88 * 80], cursor[22 * 24], cursor_l, cursor_a, cor[4], marrom, soma;
  uint8_t fonte[64][8][8];
} d;
RtArte rt_arte;

static uint32_t soma(void) {                         // FNV: arquivo cortado ou estragado é refeito
  uint32_t s = 2166136261u, guarda = d.soma;
  d.soma = 0;
  for(size_t i = 0; i < sizeof d; i++) s = (s ^ ((uint8_t*) &d)[i]) * 16777619u;
  d.soma = guarda;
  return s;
}
static void usa(void) {
  rt_arte = (RtArte) {{d.placa, 256, 224}, {d.painel, 90, 54}, {d.brasao, 80, 88}, {d.cursor, (int) d.cursor_l, (int) d.cursor_a}, d.fonte, {d.cor[0], d.cor[1], d.cor[2], d.cor[3]}, d.marrom};
}
bool arte_le(const char* arquivo) {
  FILE* f = fopen(arquivo, "rb");
  bool ok = f && fread(&d, 1, sizeof d, f) == sizeof d && d.marca == MARCA && d.tam == sizeof d && d.cursor_l <= 24 && d.cursor_a <= 22 && d.soma == soma();
  if(f) fclose(f);
  if(ok) usa();
  return ok;
}

static int feitos;
static bool (*avisa)(int, int);
enum { TOTAL = 2000 };                               // por volta de quantos quadros leva, só pra barra
static bool quadro(Snes* s, int botoes) {
  s->input1->currentState = (uint16_t) botoes;
  rt_quadro(s);
  return ++feitos % 8 || !avisa || avisa(feitos < TOTAL ? feitos : TOTAL, TOTAL);
}

static bool ate_a_pausa(Snes* s) {                   // os mesmos passos do dc_teste --tela-de-pausa
  static Troca troca;
  uint8_t* r = s->ram;
  s->extra = &troca;
  for(int i = 0; !(r[0x9EA] == 0 && r[0x1000]); i++) if(i == 6000 || !quadro(s, i % 30 < 3 ? START : 0)) return false;
  troca = (Troca) {1, 4, 0, 4};                      // área 4, com tudo liberado
  static const int itens[][2] = {{0x1E51, 0xFF}, {0x1E52, 0xFF}, {0x1E53, 0xFF}, {0x1E50, 20}, {0x1062, 20}, {0x1E54, 0xFF}, {0x1E55, 0xFF}, {0x1E56, 0xFF},
    {0x1E57, 3}, {0x1E58, 0}, {0x1E000, 2}, {0x1E001, 2}, {0x1E002, 0x40}};
  for(int i = 0; i < (int) (sizeof itens / sizeof *itens); i++) r[itens[i][0]] = (uint8_t) itens[i][1];
  for(int n = 0, claros = 0; claros < 12; n++) {
    r[0x1062] = 20;
    if(n == 1500 || !quadro(s, 0)) return false;
    claros = troca.fase == 3 && r[0x8D] / 2 == 4 && (r[0xA0] & 0x8F) == 15 && ((r[0x9EA] == 0 && r[0x1000]) || n > 700) ? claros + 1 : 0;
  }
  for(int i = 0; i < 120; i++) if(!quadro(s, 0)) return false;
  for(int i = 0; i < 93; i++) {
    s->semImagem = i < 92;                           // só a última imagem interessa
    if(!quadro(s, i < 3 ? START : 0)) return false;
  }
  return true;
}

static const uint8_t* vram;
static int ponto(int adr, int bpp, int x, int y) {
  int v = 0;
  for(int k = 0; k < bpp; k++) v |= (vram[adr + k / 2 * 16 + y * 2 + k % 2] >> (7 - x) & 1) << k;
  return v;
}
static bool perto(uint32_t a, uint32_t b) {
  for(int k = 0; k < 24; k += 8) if(abs((int) (a >> k & 255) - (int) (b >> k & 255)) > 10) return false;
  return true;
}

static void recorta(Snes* s) {
  static uint32_t bg[224][256], cor[256];
  static uint8_t foto[512 * 480 * 4];
  vram = (const uint8_t*) s->ppu->vram;
  memset(&d, 0, sizeof d);
  memset(bg, 0, sizeof bg);
  snes_setPixels(s, foto);
  for(int i = 0; i < 256; i++) {
    int c = s->ppu->cgram[i];
    cor[i] = 0xFF000000u | (c & 31) * 255 / 31 << 16 | (c >> 5 & 31) * 255 / 31 << 8 | (c >> 10 & 31) * 255 / 31;
  }
  for(int y = 0; y < 224; y++) for(int x = 0; x < 256; x++) {
    int n = y / 8 * 32 + x / 8, e = vram[0x9000 + 2 * n] | vram[0x9001 + 2 * n] << 8;
    int v = ponto((e & 1023) * 32, 4, e & 0x4000 ? 7 - x % 8 : x % 8, e & 0x8000 ? 7 - y % 8 : y % 8);
    if(v) bg[y][x] = cor[(e >> 10 & 7) * 16 + v];
  }
  uint32_t cinza = bg[60][147];
  d.marrom = bg[165][200];
  for(int y = 0; y < 224; y++) for(int x = 0; x < 256; x++) d.placa[y * 256 + x] = x >= 17 && x < 243 && y >= 17 && y < 200 ? cinza : bg[y][x];      // tira os painéis e deixa a borda da pedra
  for(int y = 0; y < 54; y++) for(int x = 0; x < 90; x++) {
    uint32_t c = x >= 9 && x < 53 && y >= 6 && y < 15 ? d.marrom : bg[145 + y][152 + x];         // tira a palavra IDENTIFY
    d.painel[y * 90 + x] = c == cinza ? 0 : c;
  }
  for(int y = 0; y < 88; y++) for(int x = 0; x < 80; x++) d.brasao[y * 80 + x] = bg[24 + y][152 + x];
  uint32_t cur[22][24];
  int x0 = 24, y0 = 22, x1 = 0, y1 = 0;
  for(int y = 0; y < 22; y++) for(int x = 0; x < 24; x++) {
    const uint8_t* f = foto + (((y + 20) * 2 + 17) * 512 + (x + 28) * 2 + 1) * 4;
    uint32_t c = 0xFF000000u | f[2] << 16 | f[1] << 8 | f[0];
    cur[y][x] = perto(c, bg[y + 21][x + 28]) ? 0 : c;          // o fundo do SNES sai 1 linha pra cima
    if(!cur[y][x]) continue;
    if(x < x0) x0 = x;
    if(x > x1) x1 = x;
    if(y < y0) y0 = y;
    if(y > y1) y1 = y;
  }
  d.cursor_l = x1 - x0 + 1;
  d.cursor_a = y1 - y0 + 1;
  for(int y = y0; y <= y1; y++) for(int x = x0; x <= x1; x++) d.cursor[(y - y0) * d.cursor_l + x1 - x] = cur[y][x];       // espelhado
  for(int c = 0; c < 64; c++) for(int y = 0; y < 8; y++) for(int x = 0; x < 8; x++) d.fonte[c][y][x] = (uint8_t) ponto(0xA000 + (c + 32) * 16, 2, x, y);
  for(int i = 1; i < 4; i++) d.cor[i] = cor[i];
}

bool arte_faz(Snes* s, const char* arquivo, bool (*anda)(int, int)) {
  avisa = anda;
  feitos = 0;
  s->semImagem = true;
  if(!ate_a_pausa(s)) return false;
  recorta(s);
  d.marca = MARCA;
  d.tam = sizeof d;
  d.soma = soma();
  usa();
  FILE* f = fopen(arquivo, "wb");
  if(f) { fwrite(&d, 1, sizeof d, f); fclose(f); }   // não gravou (pasta protegida): funciona do mesmo jeito e refaz da próxima vez
  return true;
}
