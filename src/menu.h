// Menu inicial e janela de opções, desenhados com as peças da tela de pausa do jogo. Não depende do SDL.
#pragma once
#include <stdbool.h>
#include <stdint.h>

enum { N_BOTOES = 12,                                // na ordem do SNES: B Y Select Start Cima Baixo Esquerda Direita A X L R
  AT_SALVA = N_BOTOES, AT_CARREGA, AT_VAGA, AT_RAPIDO, AT_CREST_ANTES, AT_CREST_DEPOIS, N_ENTRADAS,     // atalhos do programa, remapeáveis do mesmo jeito
  ENTRADA_NENHUMA = 255, N_VELOCIDADES = 8 };

typedef struct {
  char rom[512];
  int idioma;                                        // 0 = português, 1 = inglês, -1 = o do Windows
  int escala, tela_cheia, volume, musica, efeitos, sem_lentidao, interpretador;
  int quick_swap, versao;                            // troca de crest sem pausar; versao: 0 = americana, 1 = japonesa (só o Somulo da 1ª luta)
  int velocidade;                                    // do avanço rápido: 0 a N_VELOCIDADES - 1 (nomes no menu.c, valores no main.c)
  int teclas[N_ENTRADAS], controle[N_ENTRADAS];      // código da tecla e do botão do controle; quem entende os números é o main.c
} Config;

typedef enum { MENU_FECHADO, MENU_INICIAL, MENU_OPCOES, MENU_SOBRE, MENU_RANDO } MenuTela;
typedef enum { ACAO_NADA, ACAO_INICIAR, ACAO_VOLTAR, ACAO_REINICIAR, ACAO_SAIR, ACAO_MUDOU, ACAO_PADRAO, ACAO_YOUTUBE, ACAO_TWITCH, ACAO_INICIO } MenuAcao;   // MUDOU = aplicar e gravar; PADRAO = controles de fábrica; INICIO = sair da partida, pro menu inicial. MENU_RANDO é desenhado pelo rando_tela.c
typedef enum { CAPTURA_NADA, CAPTURA_TECLA, CAPTURA_CONTROLE } MenuCaptura;

extern MenuTela menu_tela;
extern MenuCaptura menu_captura;                     // esperando a pessoa apertar a tecla ou o botão novo
void menu_abre(MenuTela tela, bool em_jogo);         // em_jogo: opções com voltar ao jogo e reiniciar
MenuAcao menu_quadro(Config* c, int botoes);         // botões do SNES segurados agora; cuida de repetição e de soltar
MenuAcao menu_volta(void);                           // o mesmo que o botão B: cancela a captura, volta uma tela ou volta ao jogo
MenuAcao menu_mouse(Config* c, int x, int y, int clique, int roda);   // em pontos de 256 x 224; clique 1 = esquerdo, 2 = direito; roda 1 = pra cima
MenuAcao menu_capturou(Config* c, int codigo);       // codigo < 0 = tecla reservada do programa
void menu_nome_entrada(MenuCaptura tipo, int codigo, int en, char* nome, int tam);    // no main.c: até 9 letras (tecla) ou 6 (controle)
void menu_mensagem(uint32_t* px, const char* texto, bool acelerando, const Config* c);     // aviso por cima do jogo; texto "" = nenhum
enum { SOBRE_L = 256 * 5, SOBRE_A = 224 * 5 };
void menu_desenha_sobre(uint32_t* px, const Config* c);        // o Sobre, SOBRE_L x SOBRE_A: letra menor que a do jogo
void menu_desenha(uint32_t* px, const Config* c);    // 256 x 224, 0xAARRGGBB; alfa 0 = deixa ver o fundo
