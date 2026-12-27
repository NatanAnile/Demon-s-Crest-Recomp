// Randomizer dentro do jogo: põe cada item sorteado no lugar dele e faz o progresso depender do lugar vencido, não do item.
// Dado de tabela é trocado na cópia da ROM que está na memória (o arquivo da pessoa nunca muda); o que era código vira gancho (dados/ganchos.txt).
#pragma once
#include "rt.h"
#include "sorteio.h"
#include "itens_gfx.h"

typedef struct { uint32_t pos; uint8_t antes, depois; } RandoTroca;
struct Rando {
  Sorteio s;
  uint16_t drop[MAX_LUGARES];                        // id do item, com o "não quica" do lugar
  uint16_t pote[64];                                 // o que há em cada pote, por subtipo / 2: os do jogo e, depois, um por pote sorteado
  int potes, subSino;
  int8_t sala_da_area[64];                           // Insano: que sala (0 a 23) é a desta área, -1 = nenhuma
  uint16_t talismasObjetivo;                         // bits de $1E53 que o objetivo "todos os talismãs" pede
  uint16_t chefesObjetivo;                           // RR_LOC dos chefes sorteados
  bool fireItem;                                     // crest inicial sorteada: ele começa sem a Fire, e a Fire Crest é um item
  uint8_t animaCabecada[3];                          // animação nova da Tidal, da Aerial e da Ground (0 = a cabeçada não é item)
  uint16_t hpObjetivo;                               // bits de $1E54 que o objetivo "todos os HP" pede
  int n;
  RandoTroca troca[3000];
  GfxPronto gfx[MAX_LUGARES * 3];                    // desenho dos itens fora do lugar
  SpriteProprio proprio[255];                        // e os tiles e as cores de cada um, fora da VRAM
  uint8_t n_gfx[116], gfx_da_area[116][GFX_POR_AREA];                            // quais servem em cada área
};
typedef struct Rando Rando;
enum { TAM_SEED = 400 };                             // a seed como texto: "opções<tab>nome" (sorteio.h)

// RAM do randomizer, a mesma do DCOR ($1E71 a $1FFF o jogo não usa). Vai junto no estado salvo. $1F9A a $1FAB são do Quick Swap (ganchos.c).
enum { RR_DROP = 0x1F80, RR_DROP_ID = 0x1F82, RR_DROP_TEMPO = 0x1F84, RR_CRIOU = 0x1F86, RR_LOC = 0x1F90, RR_FLAGS = 0x1F92, RR_SOMULO = 0x1F94, RR_SELECT = 0x1F96, RR_GUARDA = 0x1F98, RR_LOJA = 0x1FAC, RR_LOJA_FALTA = 0x1FB4, RR_LOJA_PASSO = 0x1FB6,
  RR_ULTIMA = 0x1FBE, RR_LISTA = 0x1EC0, RR_SALA = 0x1FC0, RR_FIM = 0x1FC1 };           // LOJA_FALTA: o item em que o cursor parou ainda não foi achado; LOJA_PASSO: em que ponto está a compra (rando_loja.c); GUARDA: forma, e arma | $80, de antes do mapa; ULTIMA: forma e arma da última crest que ele tinha mesmo; SALA: o item da sala do Insano já saiu nesta visita; FIM: a 2ª forma do Phalanx caiu (0 = não; FF = a Heaven Crest já foi entregue; FE = expulso, sem o objetivo; senão, quadros até sair); LISTA: gráficos da cabeçada da gárgula
// Em $7F, nos lugares que o DCOR também usa. DONO: que item está em cada entrada de sprite (de $1E pra baixo). MARCA: de que item é cada um dos 128 sprites da
// lista que o jogo está montando; TELA: a mesma, da lista que está na tela
enum { RG_CAIXA = 0x17FE8, RG_DONO = 0x1E100, RG_MARCA = 0x1E180, RG_TELA = 0x1E200, RG_QUADROS = 0x1E700, RG_ANIMA = 0x1EA00 };

bool rando_monta(Rando* r, const uint8_t* rom, const Sorteio* s);              // rom: a original; false = ROM diferente da esperada
bool rando_da_seed(Rando* r, const uint8_t* rom, const char* seed);             // sorteia e monta; rom: a original (nenhuma seed ligada)
void rando_liga(Snes* snes, const Rando* r);         // só com o jogo parado ou antes de reiniciar; NULL desliga e devolve a ROM como era
bool rando_sem_fire(const Snes* snes);               // a Fire é item nesta seed, e ele ainda não achou
bool rando_fim_dos_objetos(Snes* snes, bool trocou);  // trocou = acabou de trocar de crest neste quadro; chamada pelo gancho_crest, no fim do laço de objetos
bool rando_escreve(Rando* r, const uint8_t* rom, uint32_t end, const void* d, int n);           // bytes novos na ROM da memória, a partir de um endereço do jogo
bool rando_troca(Rando* r, const uint8_t* rom, uint32_t o, int valor, int esperado);           // uma palavra, na posição o do arquivo
bool loja_monta(Rando* r, const uint8_t* rom);       // Shopsanity (rando_loja.c)
bool gancho_loja(Snes* snes, uint32_t aqui);
uint16_t loja_pote(const uint8_t* ram, uint16_t id);
uint16_t rando_loc(int area);                        // bit de "lugar vencido" do chefe da área; 0 = nenhum
