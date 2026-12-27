#include "gravacao.h"
#include "rando.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

// Arquivo: "DCG1", CRC da ROM (4) e registros:
//   'B' botões(2) quantos(2)   'O' opções(1)   'R' reinício   'E' tamanho(4) estado: carregado pela pessoa   'P' o mesmo: prova periódica
//   'S' tamanho(2) texto: a seed do randomizer que vale daqui pra frente; vazio = jogo original
static FILE *arq, *txt;
static uint32_t total;
static uint16_t botoes, seguidos;
static int opcoes = -1;
uint32_t grav_cada = 18000;

static void poe(const void* d, size_t n) { fwrite(d, 1, n, arq); }
static void fecha_botoes(void) {
  if(!seguidos) return;
  fputc('B', arq);
  poe(&botoes, 2);
  poe(&seguidos, 2);
  seguidos = 0;
}
static void poe_estado(Snes* snes, char tipo) {
  static uint8_t d[1 << 20];
  uint32_t t = (uint32_t) snes_saveState(snes, d);
  fecha_botoes();
  fputc(tipo, arq);
  poe(&t, 4);
  poe(d, t);
}

bool grav_abre(const char* pasta) {
  char nome[300];
  time_t t = time(NULL);
  struct tm* h = localtime(&t);
  size_t n = (size_t) snprintf(nome, sizeof nome, "%s/", pasta);
  strftime(nome + n, sizeof nome - n, "%Y%m%d_%H%M%S.dcg", h);
  arq = fopen(nome, "wb");
  if(!arq) return false;
  memcpy(nome + strlen(nome) - 4, ".txt", 5);
  txt = fopen(nome, "w");
  uint32_t crc = RT_CRC_ROM;
  poe("DCG1", 4);
  poe(&crc, 4);
  return true;
}

void grav_quadro(Snes* snes) {
  if(!arq) return;
  int op = snes->semLentidao | snes->apu->dsp->semMusica << 1 | snes->apu->dsp->semEfeitos << 2 | snes->versaoJaponesa << 3;
  if(total && total % grav_cada == 0) {
    uint16_t novo = snes->input1->currentState;      // o estado leva os botões do quadro anterior, como a repetição vai ter
    snes->input1->currentState = botoes;
    poe_estado(snes, 'P');
    snes->input1->currentState = novo;
  }
  if(op != opcoes) { fecha_botoes(); fputc('O', arq); fputc(op, arq); opcoes = op; }
  uint16_t b = snes->input1->currentState;
  if(b != botoes || seguidos == 0xFFFF) fecha_botoes();
  botoes = b;
  seguidos++;
  if(++total % 60 == 0) grav_descarrega();
}

void grav_reinicio(void) { if(arq) { fecha_botoes(); fputc('R', arq); } }
void grav_seed(const char* seed) {
  uint16_t t = (uint16_t) strlen(seed);
  if(!arq) return;
  fecha_botoes();
  fputc('S', arq);
  poe(&t, 2);
  poe(seed, t);
}
void grav_estado(Snes* snes) { if(arq) poe_estado(snes, 'E'); }
uint32_t grav_total(void) { return total; }
void grav_descarrega(void) { if(arq) { fecha_botoes(); fflush(arq); } if(txt) fflush(txt); }

void grav_nota(const char* fmt, ...) {
  if(!txt) return;
  va_list a;
  va_start(a, fmt);
  fprintf(txt, "%u ", total);
  vfprintf(txt, fmt, a);
  fputc('\n', txt);
  va_end(a);
}

int grav_refaz(const char* arquivo, Snes* snes, int trecho, int* igual, void (*cada_quadro)(Snes*, uint32_t)) {
  int tam = 0, n = 0;
  uint8_t* d = rt_le_arquivo(arquivo, &tam);
  uint32_t crc = 0, q = 0;
  if(!d || tam < 8 || memcmp(d, "DCG1", 4) || (memcpy(&crc, d + 4, 4), crc != RT_CRC_ROM)) { free(d); return -1; }
  static uint8_t meu[1 << 20];
  static Rando seed;
  rando_liga(snes, NULL);
  bool dentro = trecho == 0;
  int op = 0;
  *igual = -1;
  for(int p = 8; p < tam;) {
    char tipo = (char) d[p++];
    if(tipo == 'B') {
      if(p + 4 > tam) break;                         // o último registro ficou pela metade: o programa caiu ali
      uint16_t b, k;
      memcpy(&b, d + p, 2);
      memcpy(&k, d + p + 2, 2);
      p += 4;
      for(int i = 0; i < k; i++, q++) if(dentro) { snes->input1->currentState = b; rt_quadro(snes); cada_quadro(snes, q); }
    } else if(tipo == 'O') {
      if(p >= tam) break;
      op = d[p++];
    } else if(tipo == 'S') {
      uint16_t t;
      char s[TAM_SEED];
      if(p + 2 > tam) break;
      memcpy(&t, d + p, 2);
      p += 2;
      if(t > tam - p || t >= TAM_SEED) break;
      memcpy(s, d + p, t);
      s[t] = 0;
      p += t;
      rando_liga(snes, NULL);
      if(t && !rando_da_seed(&seed, snes->cart->rom, s)) { free(d); return -1; }
      if(t) rando_liga(snes, &seed);
    } else if(tipo == 'R') {
      if(dentro) snes_reset(snes, true);
    } else if(tipo == 'E' || tipo == 'P') {
      uint32_t t;
      if(p + 4 > tam) break;
      memcpy(&t, d + p, 4);
      p += 4;
      if(t > (uint32_t) (tam - p)) break;
      if(tipo == 'P') {
        n++;
        if(dentro) {                                 // fim do trecho: compara com o que a máquina da pessoa tinha
          *igual = (uint32_t) snes_saveState(snes, meu) == t && !memcmp(meu, d + p, t);
          dentro = false;
        }
        if(n == trecho) dentro = snes_loadState(snes, d + p, (int) t);
      } else if(dentro) snes_loadState(snes, d + p, (int) t);
      p += (int) t;
    } else break;
    snes->semLentidao = op & 1;
    snes->apu->dsp->semMusica = op >> 1 & 1;
    snes->apu->dsp->semEfeitos = op >> 2 & 1;
    snes->versaoJaponesa = op >> 3 & 1;
  }
  free(d);
  return n + 1;
}
