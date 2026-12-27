// Pacote pra outras pessoas: o jogo traduzido fica numa jogo.dll, montada no PC de quem joga a partir da ROM dela (ferramentas/monta.py).
// DC_MODULO = compilando a jogo.dll (Clang, sem biblioteca C); DC_CARREGA = programa que abre a jogo.dll. Sem os dois, é tudo um programa só (recomp.py compila).
#pragma once
#include "rt.h"

#ifndef DC_VERSAO
#define DC_VERSAO 0                                  // soma dos fontes: programa e jogo.dll de versões diferentes não se misturam
#endif

typedef struct {                                     // o que o código traduzido pede pro programa
  void (*busca)(Snes*, uint32_t, uint8_t);
  uint8_t (*le)(void*, uint32_t);
  void (*escreve)(void*, uint32_t, uint8_t);
  void (*ocioso)(void*, bool);
  bool (*gancho)(Snes*, uint32_t);
} RtServicos;

typedef struct { const uint32_t* px; int l, a; } RtFigura;
typedef struct { RtFigura placa, painel, brasao, cursor; const uint8_t (*fonte)[8][8]; const uint32_t* fonte_cor; uint32_t marrom; } RtArte;
typedef struct { uint32_t versao, tam_snes, tam_cpu; int n_entradas; const RtFuncao* funcoes; const RtEntrada* entradas; RtArte arte; } RtModulo;
typedef const RtModulo* (*RtAbre)(const RtServicos*);          // a única função exportada: dc_abre

#ifdef DC_CARREGA
extern const RtModulo* rt_modulo;                    // NULL enquanto não abrir: só o modo interpretado funciona
bool rt_abre_modulo(const char* arquivo);            // NULL = jogo.dll ao lado do programa
#define rt_funcoes (rt_modulo->funcoes)
#define rt_entradas (rt_modulo->entradas)
#define rt_n_entradas (rt_modulo ? rt_modulo->n_entradas : 0)
#endif
