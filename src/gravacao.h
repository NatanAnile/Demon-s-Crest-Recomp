// Gravação da partida: guarda só os botões de cada quadro e o que mudou por fora (estado carregado, reinício, opções).
// O sorteio do jogo sai da memória e do tempo dele mesmo, então o dc_teste --refaz repete tudo igual e extrai o que for preciso.
// A cada 5 minutos entra o estado inteiro: prova que a repetição está certa e deixa refazer os trechos em paralelo.
#pragma once
#include "rt.h"

extern uint32_t grav_cada;                           // quadros entre dois estados inteiros (18000)

bool grav_abre(const char* pasta);                   // cria AAAAMMDD_HHMMSS.dcg e .txt (engasgos e marcas) na pasta
void grav_quadro(Snes* snes);                        // logo antes de cada rt_quadro, com os botões já postos
void grav_reinicio(void);                            // logo depois de snes_reset(snes, true)
void grav_seed(const char* seed);                    // randomizer: a seed que passou a valer ("" = jogo original), antes do reinício ou do estado que vem com ela
void grav_estado(Snes* snes);                        // logo depois de carregar um estado salvo
void grav_nota(const char* fmt, ...);                // linha no .txt, com o número do quadro na frente
void grav_descarrega(void);                          // manda pro disco: se o programa cair, perde no máximo 1 segundo
uint32_t grav_total(void);

// Refaz um trecho (do estado inteiro até o seguinte). trecho -1 = só conta. Devolve quantos trechos há, ou -1 se o arquivo não serve.
// *igual: 1 = o estado no fim bate byte a byte com o gravado, 0 = divergiu, -1 = fim da gravação, sem estado pra comparar.
int grav_refaz(const char* arquivo, Snes* snes, int trecho, int* igual, void (*cada_quadro)(Snes*, uint32_t));
