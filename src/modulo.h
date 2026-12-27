// Pacote pra outras pessoas (DC_PACOTE): vai sem nada da ROM e recompila o jogo no PC da pessoa, sem compilador. O programa leva o molde de cada instrução em
// código de máquina (gerado/moldes.c) e só os endereços do jogo (gerado/lista.c). Ao abrir, src/monta.c lê a ROM uma vez e gera o jogo inteiro em código
// nativo, na memória; dali em diante o processador roda esse código. Não cria arquivo executável nem abre outro programa.
// Sem DC_PACOTE é o programa de um PC só, com o jogo traduzido pra C (recomp.py compila).
#pragma once
#include <stddef.h>
#include "rt.h"

typedef struct { const uint32_t* px; int l, a; } RtFigura;
typedef struct { RtFigura placa, painel, brasao, cursor; const uint8_t (*fonte)[8][8]; uint32_t fonte_cor[4], marrom; } RtArte;

// Molde: código de máquina com buracos. Buraco: posição, se é distância (pulo ou chamada) ou valor, e o que entra ali (a ordem é a do moldes.py).
enum { Q_END, Q_BYTES, Q_ALVO_PC, Q_PROX, Q_ALVO, Q_SERVICOS };
typedef struct { uint16_t pos; uint8_t distancia, quem; } RtBuraco;
typedef struct { uint32_t ini, tam, buraco; uint8_t n; } RtMolde;
enum { M_ENTRA, M_SAI, M_GANCHO, M_INSTRUCAO };              // depois, instrução x 4 + (M << 1 | X)
extern const uint8_t rt_molde_codigo[];
extern const RtBuraco rt_buracos[];
extern const RtMolde rt_moldes[];
extern const uint8_t rt_lista[];                     // diferenças entre os endereços << 2 | MX, em 7 bits por byte; 0 = fim

bool rt_monta(const uint8_t* rom);                   // uma vez só; a ROM já conferida
const void* rt_acha(uint32_t end, uint32_t mx);      // o código nativo daquele endereço; NULL = sem tradução
extern void (*rt_entra)(Cpu* cpu, Snes* snes, const void* codigo);     // roda o código nativo até ele sair
extern size_t rt_tam_codigo;                         // bytes de código nativo gerados

extern RtArte rt_arte;
bool arte_le(const char* arquivo);
bool arte_faz(Snes* snes, const char* arquivo, bool (*anda)(int feito, int total));    // joga até a pausa e recorta o menu; anda = false interrompe
