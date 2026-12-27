// Randomizer: onde cabe o gráfico e a paleta de cada item fora do lugar dele. Mesmas contas do DCOR (insanity_gfx.py): o sorteio
// recusa a seed em que algum item ficaria sem desenho, então isto faz parte de dar a mesma seed.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "sorteio.h"
#include "../nucleo/snes.h"

enum { PAL_NENHUMA = -1, PAL_MESCLADA = -2 };        // o slot já tem a paleta; a paleta é a do slot com as cores do item encaixadas
typedef struct {
  uint8_t lugar, area, tipo, sub, sprite, quadros, q[3];
  uint8_t unidades, entrada, slot;                   // unidades de 16x16 na VRAM, entrada de sprite, slot de paleta
  bool chefe, meio;                                  // drop de chefe; na lista do meio da fase
  uint16_t tiles, vram;
  int16_t paleta;                                    // id da paleta do jogo ou PAL_*
  int16_t do_jogo;                                   // a paleta com que o item aparece, seja qual for o arranjo
  uint16_t cores[16];                                // PAL_MESCLADA: a paleta pronta
  uint8_t mapa[16];                                  // e pra qual índice vai cada cor do desenho
} GfxItem;
typedef struct { int n, sem; GfxItem v[MAX_LUGARES * 3]; } GfxPlano;           // sem = lugares cujo item ficaria sem desenho

enum { GFX_POR_AREA = 6 };
typedef struct {                                     // o item pronto pra pôr no jogo
  uint8_t tipo, sub, area, entrada, unidades;        // unidades = quantas de 16x16 o desenho completo usa
  uint8_t n_quadros, n_anima;                        // bytes usados
  uint8_t quadros[256], anima[32];
} GfxPronto;

// O plano (VRAM e paleta) é o do DCOR e só serve pra aceitar ou recusar a seed, e pra escolher a entrada e o slot: aqui o desenho vai inteiro, com as cores
// do jogo, numa memória à parte (SpriteProprio)
void gfx_monta(const uint8_t* rom, const GfxItem* g, GfxPronto* p, SpriteProprio* s);
bool gfx_mesma_area(int a, int b);                   // áreas gêmeas (mesmas listas de gráficos): o plano de uma vale pra outra. Só depois de um gfx_planeja
void gfx_planeja(const uint8_t* rom, const uint16_t* id, int n, bool puloSomulo, GfxPlano* p);     // n = lugares da seed (sorteio.h, Sorteio.n)
