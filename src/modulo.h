// Pacote pra outras pessoas (DC_PACOTE): vai sem nada da ROM e recompila o jogo no PC de quem joga. O programa lê a ROM da pessoa, traduz o 65816 pra C
// (src/traduz.c), compila com o Clang que vai junto (src/compila.c) e grava a jogo.dll, que é aberta por aqui.
// O zip leva só os endereços onde há código (gerado/lista.c) e o cabeçalho com a semântica de cada instrução (gerado/cabecalho.c).
// Sem DC_PACOTE é o programa de um PC só, com o jogo já traduzido e compilado dentro (recomp.py compila). DC_MODULO = compilando a jogo.dll.
#pragma once
#include <stddef.h>
#include "rt.h"

typedef struct {                                     // o que o jogo traduzido pede pro programa
  void (*busca)(Snes*, uint32_t, uint8_t);
  uint8_t (*le)(void*, uint32_t);
  void (*escreve)(void*, uint32_t, uint8_t);
  void (*ocioso)(void*, bool);
  bool (*gancho)(Snes*, uint32_t);
} RtServicos;
typedef struct { uint32_t versao, tam_snes, tam_cpu; int n_entradas; const RtFuncao* funcoes; const RtEntrada* entradas; } RtModulo;
typedef const RtModulo* (*RtAbre)(const RtServicos*);          // a única função exportada: dc_abre

#ifdef DC_MODULO
extern RtServicos rt_servicos __attribute__((visibility("hidden")));
#define snes_cpuBusca rt_servicos.busca
#define snes_cpuRead rt_servicos.le
#define snes_cpuWrite rt_servicos.escreve
#define snes_cpuIdle rt_servicos.ocioso
#define rt_gancho rt_servicos.gancho
#else
typedef struct { const uint32_t* px; int l, a; } RtFigura;
typedef struct { RtFigura placa, painel, brasao, cursor; const uint8_t (*fonte)[8][8]; uint32_t fonte_cor[4], marrom; } RtArte;

extern const uint8_t rt_lista[];                     // diferenças entre os endereços << 2 | MX, em 7 bits por byte; 0 = fim
extern const char rt_cabecalho[];                    // vai no começo de cada pedaço compilado
extern const uint32_t rt_versao;                     // soma do que entra na jogo.dll: a de outra versão do programa é recusada e refeita

typedef struct { char* p; size_t n, cabe; } Texto;
Texto* traduz_rom(const uint8_t* rom, int lotes);    // o jogo em C, dividido em lotes de tamanho parecido; a ROM já conferida. NULL = faltou memória
bool rt_abre_modulo(const char* arquivo);            // NULL = jogo.dll ao lado do programa
void rt_recusa_modulo(void);                         // fecha e apaga a jogo.dll que não passou na conferência
// Traduz, compila e grava a jogo.dll. anda recebe o andamento em milésimos e a etapa; false interrompe. Devolve NULL ou o código do erro.
typedef bool (*Anda)(int mil, const char* etapa);
const char* compila_jogo(const uint8_t* rom, Anda anda);
extern char compila_motivo[2000];                    // o que o compilador disse, se falhou
extern const RtModulo* rt_modulo;

extern RtArte rt_arte;
bool arte_le(const char* arquivo);
bool arte_faz(Snes* snes, const char* arquivo, bool (*anda)(int feito, int total));    // joga até a pausa e recorta o menu; anda = false interrompe
#endif
