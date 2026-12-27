// A tela do randomizer: guias Simples e Avançado e o spoiler, no layout do DCOR. Desenhada pelo Windows (GDI, Roboto) no tamanho da janela; não depende do SDL.
#pragma once
#include "menu.h"
#include "rando.h"
#include "rando_preset.h"

enum { RT_L = 1194, RT_A = 672 };                    // os pontos em que a tela foi desenhada: a janela 16:9 em 3x
typedef enum { TELA_NADA, TELA_VOLTA, TELA_JOGA, TELA_MUDOU } TelaAcao;                       // JOGA: a seed está em tela_seed; MUDOU: guardar as opções

typedef struct {
  int guia, dif;                                     // 0 = Simples, 1 = Avançado; dif = dificuldade marcada no Avançado (0 = Custom)
  SorteioSimples s;
  SorteioAvancado a;
  char nome[64];                                     // UTF-8; vazio = sorteia ao jogar
  char preset[TAM_PRESET];                           // o último escolhido; vazio = Custom. Só aparece enquanto as opções forem as dele
} RandoOpcoes;

extern RandoOpcoes rando_op;
extern char tela_arquivo[260];                       // pro teste sem janela: a resposta da próxima pergunta de arquivo; "-" = nunca perguntar
extern char tela_seed[TAM_SEED];                     // "opções<tab>nome" da última seed montada

void tela_abre(const uint8_t* rom);                  // rom: a original, sem seed ligada
bool tela_escrevendo(void);                          // o campo do nome está recebendo letras: as teclas não são botões do menu
TelaAcao tela_quadro(int botoes);         // botões do menu segurados agora; cuida de repetição e de soltar
TelaAcao tela_mouse(int x, int y, int clique, int roda);              // em pontos de RT_L x RT_A; clique 1 = esquerdo, 2 = direito, 3 = arrastando
TelaAcao tela_volta(void);                           // Esc
TelaAcao tela_letras(const char* utf8);              // texto digitado ou colado
TelaAcao tela_apaga(bool tudo);
void tela_erro(void);                                // a seed pedida não fechou
const uint32_t* tela_desenha(const Config* c, int l, int a, bool* nova);         // l x a pontos, 0x00RRGGBB; nova = mudou desde a última vez; NULL = o Windows recusou
bool tela_previa(const char* pasta, const uint8_t* rom);                         // um BMP de cada tela, nos dois idiomas, sem abrir janela
const char* tela_preset(void);                       // o preset em uso, pro config.ini; "" = Custom
int tela_foco(void);                                 // pro teste
