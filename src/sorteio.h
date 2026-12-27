// Randomizer: o sorteio dos itens. Com LOGICA_DCOR, mesmo nome e mesmas opções dão a mesma seed do DCOR 0.3.5 (Python), item por item; com a lógica atual, não.
// Não toca no jogo: recebe as opções e devolve o que vai em cada lugar. Prova: recomp.py sorteio.
#pragma once
#include <stdbool.h>
#include <stdint.h>

// em ordem alfabética do nome que o DCOR usa: a ordem entra no sorteio
enum { I_20G, I_AIR, I_ARMOR, I_BUSTER, I_CLAW, I_CROWN, I_DEATH, I_DEMON, I_EARTH, I_ELIXIR, I_FANG, I_FIRE, I_GINSENG, I_HP, I_HAND, I_HERB, I_HOLD, I_IMP,
  I_MERCURY, I_NADA, I_POTION, I_RECARGA, I_SHADOW, I_SHOCK, I_SKULL, I_SULFUR, I_TIME, I_TORNADO, I_VELLUM, I_WATER, N_ITENS, I_COMUM = N_ITENS, N_TODOS };        // I_COMUM: só no modo Insano, o lugar sorteia moeda, vida ou nada, como no jogo
enum { N_LUGARES = 60, N_LOJAS = 2, N_SALAS = 24, L_SALAS = N_LUGARES + N_LOJAS, MAX_LUGARES = L_SALAS + N_SALAS };      // as 2 lojas do mapa só entram com o Shopsanity; as salas, com o modo Insano
enum { C_CRESTS = 1, C_VELLUM = 2, C_POTION = 4, C_TALISMA = 8, C_HP = 16, C_RECARGA = 32, C_MOEDAS = 64, C_TUDO = 127, C_INSANO = 128 };       // o que é embaralhado; C_INSANO: um lugar novo por sala (insano_dados.h)
enum { OBJ_VELLUMS, OBJ_CHEFES, OBJ_CRESTS, OBJ_HP, OBJ_SORTEIA, OBJ_TALISMAS, OBJ_SORTEADOS, N_OBJ };            // do OBJ_TALISMAS em diante, só do recomp; SORTEADOS = alguns chefes, escolhidos pela seed
enum { FIM_PHALANX, FIM_HEAVEN, FIM_DEMON, N_FINAIS };   // quem é o último: o Phalanx; o Dark Demon, aberto pela Heaven Crest que o Phalanx solta; o Dark Demon, aberto desde o início
// Mudou uma regra: versão nova, e a seed diz a dela no fim das opções (" L1"). Assim um save antigo continua com os itens no mesmo lugar.
// DCOR = a do 0.3.5 (sem marca na seed), a mesma lógica V6 que as provas comparam; POTES = todo pote pede o que quebre pote (27/12/2026)
enum { LOGICA_DCOR, LOGICA_POTES, LOGICA_ATUAL = LOGICA_POTES };
enum { MIN_CHEFES = 4, MAX_CHEFES = 12, CHEFES_PADRAO = 6 };
enum { CREST_ORIGINAL = -1, CREST_SORTEIA = -2 };    // ou um item I_*
enum { RITMO_LENTO, RITMO_UNIFORME, RITMO_RAPIDO };
enum { CHAVE_NEUTRA, CHAVE_FORCADA, CHAVE_LOCAL };
enum { PADRAO_DIF = -1 };                            // "o da dificuldade"

typedef struct {                                     // o que o sorteio usa, já resolvido
  int dif, nivel;                                    // 1 a 5: onde caem os itens; até onde a lógica pede truque
  int categorias, objetivo, crest;
  int hpFora, foraMin, foraMax;                      // HPs tirados; quantos entre Air, Time, Tornado e Demon Fire saem (0 = nenhum); aceitam PADRAO_DIF
  int minEsferas, ritmo, chave;
  bool antiSoftlock, puloSomulo, cabecada, faseVanilla, loja, tetoMole, prioForte;
  int valor;                                         // preço nas lojas: 0 barato, 1 moderado, 2 caro, 3 insano
  int8_t prio[N_ITENS];                              // 1 = cedo, -1 = tarde
  uint32_t inicio;                                   // um de cada item marcado (1 << I_*) garantido na 1ª esfera
  int fim, nChefes;                                  // FIM_*; quantos chefes o OBJ_SORTEADOS pede
  bool castelo;                                      // o castelo do Phalanx aberto desde o início: ele só luta com o objetivo cumprido; antes, diz o que falta e expulsa
  int logica;                                        // versão das regras de progressão (LOGICA_*)
} SorteioRegras;

typedef struct {                                     // guia Simples
  int modo, dif, objetivo;                           // modo: 0 limitado, 1 clássico, 2 clássico extra, 3 insano
  bool antiSoftlock, puloSomulo, crest, cabecada;
  int fim, nChefes, logica;
  bool castelo;
} SorteioSimples;

typedef struct {                                     // guia Avançado, como a pessoa marca; o último valor de cada uma é "sorteado pela seed"
  int nivel, densidade, categorias, objetivo, crest;
  int acesso, remocao, hp, cabecada, loja, valor;    // 0 todas 1 vanilla 2 sorteia | 0 2 3 4, 5 sorteia | 0 pouco 1 médio 2 tudo 3 sorteia | 0 não 1 sim 2 sorteia | idem | 0 a 3, 4 sorteia
  int ritmo, chave;
  bool sorteiaCategorias, puloSomulo, antiSoftlock, prioForte;
  int8_t prio[N_ITENS];
  uint32_t inicio;
  int fim, nChefes, logica;
  bool castelo;
} SorteioAvancado;

typedef struct {
  int n, esferas, tentativas;                        // n = até onde vão os lugares; com o Insano e sem Shopsanity, as 2 lojas ficam no meio, vazias (esfera 0)
  uint8_t sala[N_SALAS];                             // Insano: qual dos lugares de cada sala é o desta seed
  uint64_t chefes;                                   // OBJ_SORTEADOS: um bit por lugar de chefe pedido
  uint8_t ordem[MAX_LUGARES];                        // ordem em que os lugares foram preenchidos
  uint8_t item[MAX_LUGARES], esfera[MAX_LUGARES];    // por lugar (esfera conta de 1)
  uint16_t id[MAX_LUGARES];                          // id do item no jogo: tipo | subtipo << 8
  uint16_t preco[N_LOJAS];
  int crest;                                         // CREST_ORIGINAL (opção desligada) ou a crest com que ele começa
  uint32_t fora;                                     // itens tirados do jogo, 1 << I_*
  bool garra;                                        // Air e Tornado fora com o anti-softlock: a Claw vale no lugar delas (mapas 29 e 38)
  SorteioRegras regras;
} Sorteio;

typedef struct { uint32_t mt[624]; int i; } Acaso;   // o random.Random do Python
void acaso_semeia(Acaso* a, uint64_t semente);
uint32_t acaso_ate(Acaso* a, uint32_t n);            // 0 a n - 1

uint32_t sorteio_semente(const char* nome, char* arrumado, int tam);          // número da seed e o nome com as iniciais maiúsculas (UTF-8)
void sorteio_nome(Acaso* a, char* nome, int tam);                            // cinco palavras do jogo
bool sorteio_simples(const SorteioSimples* o, SorteioRegras* r);             // false = combinação que não existe
bool sorteio_avancado(const SorteioAvancado* o, uint32_t semente, int tentativa, SorteioRegras* r);
bool sorteio_faz(const uint8_t* rom, uint32_t semente, const SorteioRegras* r, Sorteio* s);     // rom: a original, 2 MB; false = não fechou
bool sorteio_faz_avancado(const uint8_t* rom, uint32_t semente, const SorteioAvancado* o, Sorteio* s);

// A mesma seed como texto, pra config, estado salvo e gravação: "S modo dif objetivo anti pulo crest cabeçada" ou "A ..." (os campos de SorteioAvancado, na ordem)
void sorteio_escreve_simples(const SorteioSimples* o, char* linha, int tam);
void sorteio_escreve_avancado(const SorteioAvancado* o, char* linha, int tam);
bool sorteio_le_simples(const char* linha, SorteioSimples* o);                // false = não é uma linha dessas; valor fora da faixa vira o mais perto
bool sorteio_le_avancado(const char* linha, SorteioAvancado* o);
bool sorteio_da_linha(const uint8_t* rom, const char* linha, const char* nome, Sorteio* s, uint32_t* semente, char* arrumado, int tam);

const char* sorteio_lugar(const Sorteio* s, int lugar, bool ingles);
const char* sorteio_chefe(int lugar);                // o nome do chefe do lugar; "" = nenhum
const char* sorteio_item(int item, bool ingles);
int sorteio_area(int lugar);
bool sorteio_tem(const Sorteio* s, int lugar);       // o lugar existe nesta seed
int sorteio_fase(int lugar);                         // 1 a 6, 7 castelo, 10 minigame, 0 loja do mapa
bool sorteio_embaralhado(const Sorteio* s, int lugar);
