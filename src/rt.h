// Execução do código traduzido: acha a função de cada endereço, trata interrupção, anota o que faltou traduzir.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "../nucleo/snes.h"

#define RT_CRC_ROM 0xE8236AD2u   // Demon's Crest (USA), 2 MB, sem cabeçalho

typedef void (*RtFuncao)(Cpu* cpu, Snes* snes, int entrada);
typedef struct { uint32_t chave; uint16_t funcao, entrada; } RtEntrada;   // chave = endereço << 2 | M << 1 | X
typedef struct { uint32_t end; bool (*f)(Snes*); } RtGancho;              // devolve true se mudou o PC

extern const RtFuncao rt_funcoes[];
extern const RtEntrada rt_entradas[];
extern const int rt_n_entradas;
extern const RtGancho rt_ganchos[];

void rt_inicia(void);
bool rt_carregandoSom(const Snes* snes);              // o quadro acabou com o jogo parado enviando música ao chip de som
bool rt_gancho(Snes* snes, uint32_t end);
bool rt_tem_gancho(uint32_t end);
void rt_passo(Snes* snes);                           // uma instrução (interpretado) ou um trecho (traduzido)
void rt_quadro(Snes* snes);                          // roda um quadro (snes->interpretador escolhe o modo)
int rt_grava_faltas(const char* arquivo);            // junta às que já estão no arquivo; devolve quantas são novas
uint8_t* rt_le_arquivo(const char* nome, int* tam);  // NULL se não abrir
bool rt_confere_rom(const char* nome);
bool rt_carrega_rom(Snes* snes, const char* nome);   // só aceita a versão US que foi traduzida

extern uint8_t* rt_vistas;                           // se não for NULL (16 MB), cada instrução do modo interpretado marca aqui: um bit por M << 1 | X
extern uint64_t rt_n_interpretadas;                  // instruções que caíram no interpretador, no modo traduzido
