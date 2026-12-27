// O sorteio do randomizer. A lógica é a do DCOR (Natan Anile; colaboração do Asvel), passada pra C sem mudar uma regra. Quem manda na ordem de cada
// sorteio é o data/insanity_rando.py de lá: qualquer troca de ordem aqui dá outra seed. Conferir sempre com recomp.py sorteio.
#include "sorteio.h"
#include "itens_gfx.h"
#include "sorteio_dados.h"
#include "insano_dados.h"
#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#define BIT(i) (1u << (i))
#define LUGAR(i) (1ull << (i))                       // só pros 60 do jogo (chefes)
typedef struct { uint64_t v[2]; } Mapa;              // um bit por lugar
static bool tem_l(const Mapa* m, int l) { return m->v[l >> 6] >> (l & 63) & 1; }
static void poe_l(Mapa* m, int l) { m->v[l >> 6] |= 1ull << (l & 63); }
static Mapa junta(Mapa a, Mapa b) { return (Mapa) {{a.v[0] | b.v[0], a.v[1] | b.v[1]}}; }
static Mapa menos(Mapa a, Mapa b) { return (Mapa) {{a.v[0] & ~b.v[0], a.v[1] & ~b.v[1]}}; }
static Mapa comum(Mapa a, Mapa b) { return (Mapa) {{a.v[0] & b.v[0], a.v[1] & b.v[1]}}; }
static bool algum(Mapa a) { return a.v[0] | a.v[1]; }
static int quantos(Mapa a) { int k = 0; for(int i = 0; i < 2; i++) for(uint64_t r = a.v[i]; r; r &= r - 1) k++; return k; }
enum { HP_INICIAL = 4, VELLUMS_CASTELO = 5, SKULL_MIN = 3, TENTATIVAS = 500, MAX_ALT = 64 };
static const uint32_t FORTES = BIT(I_TIME) | BIT(I_DEMON) | BIT(I_FANG) | BIT(I_ARMOR) | BIT(I_AIR);
static const uint32_t PROGRESSO = BIT(I_FIRE) | BIT(I_BUSTER) | BIT(I_TORNADO) | BIT(I_CLAW) | BIT(I_DEMON) | BIT(I_EARTH) | BIT(I_AIR) | BIT(I_WATER) | BIT(I_TIME) |
  BIT(I_ARMOR) | BIT(I_VELLUM) | BIT(I_HP);
static const uint32_t CRESTS4 = BIT(I_EARTH) | BIT(I_AIR) | BIT(I_WATER) | BIT(I_TIME);
static const uint32_t TALISMAS = BIT(I_CROWN) | BIT(I_SKULL) | BIT(I_ARMOR) | BIT(I_FANG) | BIT(I_HAND);
static const uint8_t itens_loja[10] = {I_HOLD, I_DEATH, I_SHOCK, I_IMP, I_SHADOW, I_HERB, I_GINSENG, I_MERCURY, I_SULFUR, I_ELIXIR};    // ordem do id do jogo

// --- números sorteados: Mersenne Twister, com as mesmas contas do módulo random do Python -------------------------------------------------------------

static void mt_enche(Acaso* a, uint32_t s) {
  a->mt[0] = s;
  for(int i = 1; i < 624; i++) a->mt[i] = 1812433253u * (a->mt[i - 1] ^ a->mt[i - 1] >> 30) + i;
  a->i = 624;
}

void acaso_semeia(Acaso* a, uint64_t semente) {
  uint32_t chave[2] = {(uint32_t) semente, (uint32_t) (semente >> 32)}, *m = a->mt;
  int n = chave[1] ? 2 : 1, i = 1, j = 0;
  mt_enche(a, 19650218u);
  for(int k = 0; k < 624; k++) {
    m[i] = (m[i] ^ (m[i - 1] ^ m[i - 1] >> 30) * 1664525u) + chave[j] + j;
    if(++i >= 624) { m[0] = m[623]; i = 1; }
    if(++j >= n) j = 0;
  }
  for(int k = 0; k < 623; k++) {
    m[i] = (m[i] ^ (m[i - 1] ^ m[i - 1] >> 30) * 1566083941u) - i;
    if(++i >= 624) { m[0] = m[623]; i = 1; }
  }
  m[0] = 0x80000000u;
}

static uint32_t acaso32(Acaso* a) {
  uint32_t* m = a->mt;
  if(a->i >= 624) {
    for(int k = 0; k < 624; k++) {
      uint32_t y = (m[k] & 0x80000000u) | (m[(k + 1) % 624] & 0x7FFFFFFFu);
      m[k] = m[(k + 397) % 624] ^ y >> 1 ^ (y & 1 ? 0x9908B0DFu : 0);
    }
    a->i = 0;
  }
  uint32_t y = m[a->i++];
  y ^= y >> 11;
  y ^= y << 7 & 0x9D2C5680u;
  y ^= y << 15 & 0xEFC60000u;
  return y ^ y >> 18;
}

uint32_t acaso_ate(Acaso* a, uint32_t n) {           // _randbelow: gasta números mesmo com n = 1
  int bits = 0;
  while(n >> bits) bits++;
  uint32_t r;
  do r = acaso32(a) >> (32 - bits); while(r >= n);
  return r;
}

static double acaso_real(Acaso* a) {                 // random(): 0 a 1
  uint32_t x = acaso32(a) >> 5, y = acaso32(a) >> 6;
  return (x * 67108864.0 + y) * (1.0 / 9007199254740992.0);
}

static int acaso_entre(Acaso* a, int de, int ate) { return de + (int) acaso_ate(a, ate - de + 1); }       // randint

static void embaralha(Acaso* a, uint8_t* v, int n) {
  for(int i = n - 1; i > 0; i--) {
    int j = acaso_ate(a, i + 1);
    uint8_t t = v[i];
    v[i] = v[j];
    v[j] = t;
  }
}

static void amostra(Acaso* a, uint8_t* v, int n, int k) {        // sample de lista curta: os k primeiros de v viram o resultado
  uint8_t fora[32];
  for(int i = 0; i < k; i++) {
    int j = acaso_ate(a, n - i);
    fora[i] = v[j];
    v[j] = v[n - i - 1];
  }
  memcpy(v, fora, k);
}

static int escolhe_peso(Acaso* a, const double* peso, int n) {   // choices com pesos; todos zero = sem peso
  double soma[128], t = 0;
  for(int i = 0; i < n; i++) soma[i] = t += peso[i];
  if(t == 0) return (int) floor(acaso_real(a) * n);
  double x = acaso_real(a) * t;
  int i = 0;
  while(i < n - 1 && !(x < soma[i])) i++;
  return i;
}

// --- requisitos: o texto de cada lugar vira uma lista de alternativas ----------------------------------------------------------------------------------

typedef struct { uint32_t itens; uint64_t chefes; uint8_t hp, piso, termos; } Alt;       // tudo isto junto; termos = quantas exigências, com repetição
typedef struct { int n; Alt v[MAX_ALT]; } Req;

static bool igual_ate(const char* p, const char* fim, const char* s) {
  size_t n = strlen(s);
  return (size_t) (fim - p) == n && !memcmp(p, s, n);
}

static void le_requisito(const char* p, bool cabecada, Req* r) {
  r->n = 0;
  if(!strncmp(p, "n/a", 3)) { r->v[r->n++] = (Alt) {.piso = 1}; return; }
  while(*p) {
    const char* alt_fim = strchr(p, '/');
    if(!alt_fim) alt_fim = p + strlen(p);
    Req parcial = {1, {{.piso = 1}}};
    while(p < alt_fim) {
      const char* f = memchr(p, ',', alt_fim - p);
      if(!f) f = alt_fim;
      const char *t = p, *tf = f;
      while(t < tf && *t == ' ') t++;
      while(t < tf && tf[-1] == ' ') tf--;
      p = f < alt_fim ? f + 1 : alt_fim;
      const Capacidade* c = NULL;
      for(int i = 0; i < N_CAPACIDADES; i++) if(igual_ate(t, tf, capacidades[i].nome)) c = &capacidades[i];
      Req sub = {1, {{.piso = 1, .termos = 1}}};
      if(c) le_requisito(cabecada && c->cabecada ? "Skull" : c->requisito, cabecada, &sub);
      else if(*t >= '0' && *t <= '9') sub.v[0].hp = (uint8_t) atoi(t);
      else if(!memcmp(t, "beat ", 5)) {
        for(int l = 0; l < N_LUGARES && !sub.v[0].chefes; l++) if(!strncmp(lugares[l].nome, t + 5, tf - t - 5)) sub.v[0].chefes = LUGAR(l);
      } else for(int i = 0; i < N_ITENS; i++) if(igual_ate(t, tf, nome_item[i])) sub.v[0].itens = BIT(i);
      Req novo = {0};
      for(int i = 0; i < parcial.n; i++) for(int j = 0; j < sub.n && novo.n < MAX_ALT; j++) {
        Alt a = parcial.v[i], b = sub.v[j];
        a.itens |= b.itens;
        a.chefes |= b.chefes;
        a.termos += b.termos;
        if(b.hp > a.hp) a.hp = b.hp;
        if(b.piso > a.piso) a.piso = b.piso;
        if(c && c->piso > a.piso) a.piso = c->piso;
        novo.v[novo.n++] = a;
      }
      parcial = novo;
    }
    for(int i = 0; i < parcial.n && r->n < MAX_ALT; i++) r->v[r->n++] = parcial.v[i];
    if(*p == '/') p++;
  }
}

// --- lógica --------------------------------------------------------------------------------------------------------------------------------------------

typedef struct { int n; uint8_t v[MAX_LUGARES + 16]; } Lista;
typedef struct {
  SorteioRegras o;
  Req req[MAX_LUGARES];
  int n, fim;                                        // quantos lugares há nesta seed; até onde vão (com o Insano e sem as lojas, há um buraco)
  Mapa todos;                                        // quais são
  uint64_t livres;                                   // dos 60 do jogo, os que entram no sorteio
  uint64_t chefes;                                   // OBJ_SORTEADOS: os que a seed pede
  uint32_t progresso, itensObjetivo;
  int crest;
  uint32_t fora;                                     // tirados nesta tentativa
  bool garra;
  uint8_t precisa[N_TODOS];
} Logica;

static const int CASTELO[2] = {L_FANG, L_SINO};      // ordem das vagas do castelo
static bool no_castelo(int l) { return sorteio_fase(l) == 7; }
static const uint64_t M_CHEFES = LUGAR(L_SOMULO) | LUGAR(L_HIPPO1) | LUGAR(L_HIPPO2) | LUGAR(L_ARMA1) | LUGAR(L_BELTH) | LUGAR(L_OVNUNU) | LUGAR(L_FLAMELORD) | LUGAR(L_SKULLA) |
  LUGAR(L_FLIER1) | LUGAR(L_FLIER2) | LUGAR(L_ARMA2) | LUGAR(L_HOLOTHURION) | LUGAR(L_CRAWLER) | LUGAR(L_GREWON) | LUGAR(L_ARMA3);
static const uint64_t M_FASES56 = LUGAR(L_ARMA1) | LUGAR(L_OVNUNU) | LUGAR(L_FLAMELORD) | LUGAR(L_FLIER1) | LUGAR(L_ARMA2);       // acessibilidade vanilla: abrem as fases 5 e 6

static int categoria(int item) {
  switch(item) {
    case I_VELLUM: return C_VELLUM;
    case I_POTION: return C_POTION;
    case I_HP: return C_HP;
    case I_RECARGA: return C_RECARGA;
    case I_20G: return C_MOEDAS;
    default: return TALISMAS >> item & 1 ? C_TALISMA : C_CRESTS;
  }
}

// Todo pote pede uma crest que quebre pote no chão (canBreakgroundpot, V6), além do que é preciso pra chegar nele. Regra do Neitan, 27/12/2026,
// pra todos os modos (LOGICA_POTES).
// QUEBRA = "tem um deles de verdade": com o anti-softlock a Claw vale como Air ou Tornado pra subir, mas não quebra pote.
#define QUEBRA BIT(31)
static uint32_t que_quebra;                          // os itens do canBreakgroundpot
static void quebra_pote(Req* r) {
  if(!que_quebra) {
    Req q;
    le_requisito("canbreakgroundpot", false, &q);
    for(int i = 0; i < q.n; i++) que_quebra |= q.v[i].itens;
  }
  for(int i = 0; i < r->n; i++) { r->v[i].itens |= QUEBRA; r->v[i].termos++; }
}

static uint32_t itens_objetivo(int objetivo) {
  return objetivo == OBJ_TALISMAS ? TALISMAS : objetivo == OBJ_VELLUMS ? BIT(I_VELLUM) : objetivo == OBJ_CRESTS ? CRESTS4 : objetivo == OBJ_HP ? BIT(I_HP) : 0;
}

static bool proibido(int lugar, int item) {
  if(lugar == L_HOLOTHURION && item == I_WATER) return true;
  if(lugar == L_OVNUNU && (item == I_20G || item == I_RECARGA)) return true;     // o Ovnunu mexe no item a cada quadro: estes ficam presos
  return (item == I_NADA || item == I_COMUM) && !(lugar >= L_SALAS || lugares[lugar].pote);
}

static bool logica_inicia(Logica* g, const SorteioRegras* o, const uint8_t* sala) {
  bool insano = o->categorias & C_INSANO;
  memset(g, 0, sizeof *g);
  g->o = *o;
  g->n = N_LUGARES + (o->loja ? N_LOJAS : 0) + (insano ? N_SALAS : 0);
  g->fim = insano ? MAX_LUGARES : g->n;
  for(int l = 0; l < g->fim; l++) if(l < N_LUGARES || l >= L_SALAS || o->loja) poe_l(&g->todos, l);
  g->progresso = PROGRESSO | (o->cabecada ? BIT(I_SKULL) : 0);
  g->itensObjetivo = itens_objetivo(o->objetivo);
  if(!(o->categorias & C_CRESTS) && (o->crest != CREST_ORIGINAL || o->foraMin > 0)) return false;
  if(o->objetivo == OBJ_CRESTS && (o->foraMin > 0 || (o->foraMin == PADRAO_DIF && o->dif == 5))) return false;
  for(int l = 0; l < g->fim; l++) {
    if(l >= N_LUGARES && l < L_SALAS) continue;
    Req r;
    le_requisito(l < L_SALAS ? lugares[l].requisito : in_lugares[in_salas[l - L_SALAS].de + sala[l - L_SALAS]].requisito, o->cabecada, &r);
    if((insano || o->logica >= LOGICA_POTES) && (l < L_SALAS ? lugares[l].pote : in_lugares[in_salas[l - L_SALAS].de + sala[l - L_SALAS]].tipo == IN_POTE)) quebra_pote(&r);
    int fase = sorteio_fase(l);
    for(int i = 0; i < r.n; i++) {
      if(r.v[i].piso > o->nivel) continue;
      Alt a = r.v[i];
      if(o->faseVanilla && (fase == 5 || fase == 6)) { a.chefes |= M_FASES56; a.termos += 5; }
      g->req[l].v[g->req[l].n++] = a;
    }
    if(l < N_LUGARES && o->categorias & categoria(lugares[l].item)) g->livres |= LUGAR(l);
  }
  if(o->loja) for(int l = N_LUGARES; l < L_SALAS; l++) g->req[l].v[g->req[l].n++] = (Alt) {0};
  return true;
}

static bool castelo_aberto(const Logica* g, const uint8_t* tem, uint64_t feitos) {      // feitos: aqui e no vale, só os 60 do jogo
  if(g->o.castelo) return true;
  if(g->o.faseVanilla && (feitos & M_FASES56) != M_FASES56) return false;
  if(g->o.objetivo == OBJ_CHEFES) return (feitos & M_CHEFES) == M_CHEFES;
  if(g->o.objetivo == OBJ_SORTEADOS) return (feitos & g->chefes) == g->chefes;
  for(int i = 0; i < N_ITENS; i++) if(g->itensObjetivo >> i & 1 && tem[i] < g->precisa[i]) return false;
  return true;
}

static uint32_t tem_quais(const Logica* g, const uint8_t* tem) {
  uint32_t m = 0;
  for(int i = 0; i < N_ITENS; i++) if(tem[i]) m |= BIT(i);
  if(m & que_quebra) m |= QUEBRA;
  if(g->garra && tem[I_CLAW]) m |= BIT(I_AIR) | BIT(I_TORNADO);
  return m;
}

static bool vale(const Alt* a, uint32_t m, int hp, uint64_t feitos) { return !(a->itens & ~m) && a->hp <= hp && !(a->chefes & ~feitos); }

static Mapa alcanca(const Logica* g, const uint8_t* tem, Mapa feitos) {      // "vencer X" só vale se X foi feito numa esfera anterior
  uint32_t m = tem_quais(g, tem);
  Mapa r = {0};
  int hp = HP_INICIAL + tem[I_HP];
  bool castelo = castelo_aberto(g, tem, feitos.v[0]);
  for(int l = 0; l < g->fim; l++) {
    if(no_castelo(l) && !castelo) continue;
    for(int i = 0; i < g->req[l].n; i++) if(vale(&g->req[l].v[i], m, hp, feitos.v[0])) { poe_l(&r, l); break; }
  }
  return r;
}

static int custo(const Logica* g, int l, const uint8_t* tem, Mapa feitos) {       // o caminho mais fácil que já abre o lugar
  uint32_t m = tem_quais(g, tem);
  int hp = HP_INICIAL + tem[I_HP], menor = 1 << 30;
  for(int i = 0; i < g->req[l].n; i++) {
    const Alt* a = &g->req[l].v[i];
    int c = a->piso << 8 | a->termos;
    if(c < menor && vale(a, m, hp, feitos.v[0])) menor = c;
  }
  return menor == 1 << 30 ? 0 : menor;
}

static void comeca_com(const Logica* g, uint8_t* tem) {
  memset(tem, 0, N_TODOS);
  tem[g->crest == CREST_ORIGINAL ? I_FIRE : g->crest] = 1;
}

static void conta_objetivo(Logica* g, const uint8_t* fora_do_castelo) {
  for(int i = 0; i < N_ITENS; i++) if(g->itensObjetivo >> i & 1) g->precisa[i] = i == I_VELLUM ? VELLUMS_CASTELO : fora_do_castelo[i];
}

static bool percorre(Logica* g, Sorteio* s) {        // joga a seed do zero e anota a esfera de cada lugar; true = dá pra pegar tudo
  uint8_t tem[N_TODOS] = {0};
  for(int l = 0; l < g->fim; l++) if(tem_l(&g->todos, l) && !no_castelo(l)) tem[s->item[l]]++;
  conta_objetivo(g, tem);
  comeca_com(g, tem);
  Mapa feitos = {0};
  for(s->esferas = 0;; s->esferas++) {
    Mapa novo = menos(alcanca(g, tem, feitos), feitos);
    if(!algum(novo)) return !algum(menos(g->todos, feitos));
    feitos = junta(feitos, novo);
    for(int l = 0; l < g->fim; l++) if(tem_l(&novo, l)) { tem[s->item[l]]++; s->esfera[l] = (uint8_t) (s->esferas + 1); }
  }
}

// --- preenchimento por esfera --------------------------------------------------------------------------------------------------------------------------

static bool tira(Lista* p, int item) {
  for(int i = 0; i < p->n; i++) if(p->v[i] == item) { memmove(p->v + i, p->v + i + 1, --p->n - i); return true; }
  return false;
}

static int conta(const Lista* p, int item) {
  int n = 0;
  for(int i = 0; i < p->n; i++) n += p->v[i] == item;
  return n;
}

static int conta_objetivo_em(const Lista* p, uint32_t itens) {
  int n = 0;
  for(int i = 0; i < p->n; i++) n += itens >> p->v[i] & 1;
  return n;
}

typedef struct { int alvo[N_TODOS]; double prio[N_TODOS]; double progresso; } Pesos;

static double peso(const Logica* g, const Pesos* p, int item, int esfera, bool chave) {
  int d = g->o.dif;
  double w;
  if(g->o.cabecada && item == I_SKULL) w = esfera < SKULL_MIN ? 0 : 1;
  else if(p->alvo[item]) w = esfera >= p->alvo[item] ? 50 : 0;
  else if(FORTES >> item & 1) w = d == 1 ? (esfera <= 2 ? 20 : 0.05) : d == 2 ? (esfera == 2 || esfera == 3 ? 20 : 0.05) : d == 3 ? (esfera <= 2 ? 0 : 1) : d == 4 ? (esfera < 4 ? 0 : 5) : 0;
  else if(item == I_HP) w = d <= 2 ? (esfera <= 2 ? 4 : 0.5) : d == 4 ? (esfera <= 3 ? 0.25 : 1.5) : 1;
  else w = chave || !(g->progresso >> item & 1) ? 1 : p->progresso;
  return w * p->prio[item];
}

static bool monta_pool(const Logica* g, Acaso* a, Lista* pool, int8_t* fixo) {
  uint8_t hp[N_LUGARES];
  int n_hp = 0;
  pool->n = 0;
  memset(fixo, -1, MAX_LUGARES);
  for(int l = 0; l < N_LUGARES; l++) {
    if(g->livres >> l & 1) pool->v[pool->n++] = lugares[l].item;
    else {
      fixo[l] = (int8_t) lugares[l].item;
      if(lugares[l].item == I_HP) hp[n_hp++] = (uint8_t) l;
    }
  }
  embaralha(a, hp, n_hp);
  int tirar = g->o.hpFora == PADRAO_DIF ? (g->o.dif == 4 ? 5 : 0) : g->o.hpFora;
  for(int i = 0; i < tirar; i++) {
    int no_lugar = i % 2 ? I_RECARGA : I_20G;
    if(tira(pool, I_HP)) pool->v[pool->n++] = (uint8_t) no_lugar;
    else if(n_hp) fixo[hp[--n_hp]] = (int8_t) no_lugar;
    else return false;
  }
  for(int i = 0, k = 0; i < N_ITENS; i++) if(g->fora >> i & 1) {
    if(!tira(pool, i)) return false;
    pool->v[pool->n++] = k++ % 2 ? I_RECARGA : I_20G;
  }
  if(g->crest != CREST_ORIGINAL && g->crest != I_FIRE) {
    if(!tira(pool, g->crest)) return false;
    pool->v[pool->n++] = I_FIRE;
  }
  if(g->o.loja) {
    for(int i = 0; i < 10; i++) {
      if(!tira(pool, I_20G) && !tira(pool, I_RECARGA)) return false;
      pool->v[pool->n++] = itens_loja[i];
    }
    for(int i = 0; i < N_LOJAS; i++) pool->v[pool->n++] = g->o.categorias & C_INSANO ? I_COMUM : I_NADA;
  }
  if(g->o.categorias & C_INSANO) for(int i = 0; i < N_SALAS; i++) pool->v[pool->n++] = I_COMUM;
  return true;
}

static bool sorteia_fora(Logica* g, Acaso* a) {      // 2 a 4 entre estes saem do jogo (dif. 5, ou o que o Avançado pedir)
  static const uint8_t podem[4] = {I_AIR, I_TIME, I_TORNADO, I_DEMON};
  int de = g->o.foraMin, ate = g->o.foraMax;
  g->fora = 0;
  if(de == PADRAO_DIF) { de = g->o.dif == 5 ? 2 : 0; ate = 4; }
  if(de > 0) {
    uint8_t v[4];
    int n = 0;
    for(int i = 0; i < 4; i++) if(podem[i] != g->crest) v[n++] = podem[i];
    int k = acaso_entre(a, de, ate < n ? ate : n);
    amostra(a, v, n, k);
    for(int i = 0; i < k; i++) g->fora |= BIT(v[i]);
  }
  uint32_t dois = BIT(I_AIR) | BIT(I_TORNADO);
  g->garra = g->o.antiSoftlock && (g->fora & dois) == dois;
  return g->o.fim == FIM_PHALANX || (g->fora & dois) != dois;                    // a subida da área 44, antes do Dark Demon, pede um dos dois
}

static int fixos_castelo(const Logica* g, uint8_t* v) {          // dif. 5: Time e Fang no castelo
  int n = 0;
  if(g->o.dif != 5) return 0;
  uint32_t nao = g->fora | g->itensObjetivo | (g->crest == CREST_ORIGINAL ? 0 : BIT(g->crest));
  if(!(nao >> I_TIME & 1) && g->o.categorias & C_CRESTS) v[n++] = I_TIME;
  if(!(nao >> I_FANG & 1) && g->o.categorias & C_TALISMA) v[n++] = I_FANG;
  return n;
}

typedef struct { uint8_t v[20]; int n, ganho; } Opcao;
static int ganho(const Logica* g, const uint8_t* tem, const uint8_t* mais, int n, Mapa ja, Mapa feitos) {
  uint8_t h[N_TODOS];
  memcpy(h, tem, N_TODOS);
  for(int i = 0; i < n; i++) h[mais[i]]++;
  return quantos(menos(alcanca(g, h, feitos), ja));
}

// Itens do pool que, somados ao inventário, abrem pelo menos um lugar novo: tenta 1 item, depois vários HPs, depois pares. Devolve quantos.
static int escolhe_chaves(const Logica* g, const Pesos* p, Acaso* a, const Lista* pool, const uint8_t* tem, Mapa ja, Mapa feitos, int vagas, int esfera, uint8_t* chaves) {
  static Opcao op[512];
  int n = 0, tipos[N_ITENS], nt = 0;
  if(vagas < 1) return 0;
  for(int i = 0; i < N_ITENS; i++) if(g->progresso >> i & 1 && conta(pool, i)) tipos[nt++] = i;
  for(int i = 0; i < nt; i++) {
    Opcao* o = &op[n];
    o->v[0] = (uint8_t) tipos[i];
    o->n = 1;
    if((o->ganho = ganho(g, tem, o->v, 1, ja, feitos))) n++;
  }
  if(!n) {
    int max = conta(pool, I_HP);
    if(vagas < max) max = vagas;
    memset(op[0].v, I_HP, sizeof op[0].v);
    for(op[0].n = 2; op[0].n <= max && !n; op[0].n += !n) if((op[0].ganho = ganho(g, tem, op[0].v, op[0].n, ja, feitos))) n = 1;
  }
  if(!n && vagas >= 2) for(int i = 0; i < nt; i++) for(int j = i; j < nt; j++) {
    if(i == j && conta(pool, tipos[i]) < 2) continue;
    Opcao* o = &op[n];
    o->v[0] = (uint8_t) tipos[i];
    o->v[1] = (uint8_t) tipos[j];
    o->n = 2;
    if((o->ganho = ganho(g, tem, o->v, 2, ja, feitos))) n++;
  }
  if(!n) return 0;
  double soma[512], t = 0;
  for(int i = 0; i < n; i++) {
    double w = peso(g, p, op[i].v[0], esfera, true), q = op[i].ganho;
    for(int k = 1; k < op[i].n; k++) { double w2 = peso(g, p, op[i].v[k], esfera, true); if(w2 < w) w = w2; }
    if(w < 0.001) w = 0.001;
    soma[i] = t += g->o.ritmo == RITMO_RAPIDO ? w * q : g->o.ritmo == RITMO_LENTO ? w / (q * q) : w / q;
  }
  double x = acaso_real(a) * t;
  int i = 0;
  while(i < n - 1 && !(x < soma[i])) i++;
  memcpy(chaves, op[i].v, op[i].n);
  return op[i].n;
}

enum { T_NENHUM, T_CHAVE, T_HP };
static int tipo_teto(const Logica* g, int item) { return item == I_HP ? T_HP : g->progresso >> item & 1 && item != I_VELLUM ? T_CHAVE : T_NENHUM; }

typedef struct { const Logica* g; const Pesos* p; Acaso* a; Lista* pool; int esfera, teto[3]; bool limitado[3]; } Rodada;
static bool cabe(const Rodada* r, int item) { int t = tipo_teto(r->g, item); return !r->limitado[t] || r->teto[t] > 0; }

// Um item do pool pra este lugar. regra: 0 = nunca do objetivo; 1 = só do objetivo; 2 = tanto faz
static int puxa(Rodada* r, int lugar, int regra) {
  uint32_t obj = r->g->itensObjetivo;
  for(int volta = 0; volta < (r->g->o.tetoMole ? 2 : 1); volta++) {              // guia Avançado: sem enchimento, passa do teto da 1ª esfera
    uint8_t cand[128];
    double w[128];
    int n = 0;
    for(int i = 0; i < r->pool->n; i++) {
      int it = r->pool->v[i];
      bool do_obj = obj >> it & 1;
      if((regra == 0 && do_obj) || (regra == 1 && !do_obj) || proibido(lugar, it) || (!volta && !cabe(r, it))) continue;
      cand[n] = (uint8_t) it;
      w[n++] = peso(r->g, r->p, it, r->esfera, false);
    }
    if(!n) continue;
    int it = cand[escolhe_peso(r->a, w, n)];
    tira(r->pool, it);
    r->teto[tipo_teto(r->g, it)]--;
    return it;
  }
  return -1;
}

static bool preenche(Logica* g, Acaso* a, Sorteio* s) {
  static const uint8_t teto_chave[6] = {0, 3, 2, 2, 1, 1}, teto_hp[6] = {0, 0, 0, 5, 2, 3};       // 1ª esfera: 0 no HP = sem limite
  static const uint8_t ordem_inicio[8] = {I_HP, I_POTION, I_VELLUM, I_CROWN, I_SKULL, I_HAND, I_RECARGA, I_20G};
  Lista pool;
  int8_t fixo[MAX_LUGARES];
  uint8_t tem[N_TODOS], v[2], conta_fora[N_TODOS] = {0};
  Mapa postos = {0}, com_fixo = {0};
  int ultima_fase = -1;
  if(!sorteia_fora(g, a)) return false;
  if(!monta_pool(g, a, &pool, fixo)) return false;
  int nf = fixos_castelo(g, v);
  for(int i = 0, k = 0; i < 2 && k < nf; i++) if(fixo[CASTELO[i]] < 0) { if(!tira(&pool, v[k])) return false; fixo[CASTELO[i]] = (int8_t) v[k++]; }
  for(int i = 0; i < pool.n; i++) conta_fora[pool.v[i]]++;
  for(int l = 0; l < g->fim; l++) if(fixo[l] >= 0) { poe_l(&com_fixo, l); if(!no_castelo(l)) conta_fora[fixo[l]]++; }
  conta_objetivo(g, conta_fora);
  embaralha(a, pool.v, pool.n);
  Pesos p = {{0}};
  p.progresso = g->o.ritmo == RITMO_LENTO ? 0.15 : g->o.ritmo == RITMO_RAPIDO ? 1.5 : 0.3;
  double mult = g->o.prioForte ? 20 : 4;
  p.prio[I_COMUM] = 1;
  for(int i = 0; i < N_ITENS; i++) p.prio[i] = g->o.prio[i] > 0 ? mult : g->o.prio[i] < 0 ? 1 / mult : 1;
  if(g->o.dif == 1) for(int i = 0; i < N_ITENS; i++) if((FORTES & ~g->fora & ~(g->crest == CREST_ORIGINAL ? 0 : BIT(g->crest))) >> i & 1) p.alvo[i] = acaso_entre(a, 1, 3);
  comeca_com(g, tem);
  s->n = 0;
#define POE(l, it) (s->ordem[s->n++] = (uint8_t) (l), s->item[l] = (uint8_t) (it), poe_l(&postos, l), tem[it]++)
  for(int esfera = 1; s->n < g->n; esfera++) {
    Mapa antes = postos, alc = alcanca(g, tem, antes), desta = menos(alc, antes);
    uint8_t vagas[MAX_LUGARES], castelo[MAX_LUGARES], resto[MAX_LUGARES], chaves[20];
    int nv = 0, nc = 0, nr = 0, nk = 0;
    for(int l = 0; l < g->fim; l++) if(tem_l(&desta, l)) vagas[nv++] = (uint8_t) l;
    if(!nv) return false;
    embaralha(a, vagas, nv);
    for(int i = 0; i < nv; i++) {
      int l = vagas[i];
      if(fixo[l] >= 0) POE(l, fixo[l]);
      else if(no_castelo(l)) castelo[nc++] = (uint8_t) l;
      else resto[nr++] = (uint8_t) l;
    }
    int castelo_depois = 0;
    Mapa depois = junta(antes, desta), faltam = menos(g->todos, depois), sem_item = menos(faltam, com_fixo);
    for(int l = 0; l < g->fim; l++) castelo_depois += tem_l(&sem_item, l) && no_castelo(l);
    if(algum(faltam)) {
      Mapa alc2 = alcanca(g, tem, depois);           // a próxima esfera já conta os chefes e os fixos desta
      if(!algum(comum(alc2, faltam))) nk = escolhe_chaves(g, &p, a, &pool, tem, alc2, depois, nr, esfera, chaves);
    }
    for(int i = 0; i < nk; i++) tira(&pool, chaves[i]);
    Rodada r = {g, &p, a, &pool, esfera};
    if(esfera == 1) {
      r.teto[T_CHAVE] = teto_chave[g->o.dif];
      r.limitado[T_CHAVE] = true;
      r.teto[T_HP] = teto_hp[g->o.dif];
      r.limitado[T_HP] = r.teto[T_HP] > 0;
    }
    for(int i = 0; i < nk; i++) r.teto[tipo_teto(g, chaves[i])]--;
    int novo[MAX_LUGARES], seq[MAX_LUGARES], ns = 0;                              // o que entrou nesta rodada, na ordem
    memset(novo, -1, sizeof novo);
#define GANHA(l, it) (novo[l] = (it), seq[ns++] = (l))
    for(int i = 0; i < nc; i++) {
      int it = puxa(&r, castelo[i], 0);
      if(it < 0) return false;
      GANHA(castelo[i], it);
    }
    if(nk && (g->o.chave == CHAVE_FORCADA || (g->o.chave == CHAVE_LOCAL && ultima_fase >= 0))) {            // ordenação estável, como a do Python
      int c[MAX_LUGARES];
      for(int i = 0; i < nr; i++) c[i] = g->o.chave == CHAVE_FORCADA ? -custo(g, resto[i], tem, alc) : abs(sorteio_fase(resto[i]) - ultima_fase);
      for(int i = 1; i < nr; i++) for(int j = i; j > 0 && c[j - 1] > c[j]; j--) {
        int t = c[j]; c[j] = c[j - 1]; c[j - 1] = t;
        uint8_t u = resto[j]; resto[j] = resto[j - 1]; resto[j - 1] = u;
      }
    }
    for(int i = 0; i < nk; i++) GANHA(resto[i], chaves[i]);
    if(nk) ultima_fase = sorteio_fase(resto[nk - 1]);
    if(esfera == 1) for(int e = 0; e < 8; e++) {
      int it = ordem_inicio[e];
      if(!(g->o.inicio >> it & 1) || (g->o.cabecada && it == I_SKULL) || !conta(&pool, it) || !cabe(&r, it)) continue;
      int sobra = pool.n - conta_objetivo_em(&pool, g->itensObjetivo) - castelo_depois, l = -1;
      for(int i = nk; i < nr && l < 0; i++) if(novo[resto[i]] < 0 && !proibido(resto[i], it)) l = resto[i];
      if(l < 0 || !(g->itensObjetivo >> it & 1 || sobra > 0)) continue;
      tira(&pool, it);
      r.teto[tipo_teto(g, it)]--;
      GANHA(l, it);
    }
    for(int i = nk; i < nr; i++) {
      int l = resto[i];
      if(novo[l] >= 0) continue;
      int do_obj = conta_objetivo_em(&pool, g->itensObjetivo), sobra = pool.n - do_obj - castelo_depois, livres = 0;
      for(int k = 0; k < g->fim; k++) livres += tem_l(&g->todos, k) && !no_castelo(k) && !tem_l(&com_fixo, k) && !tem_l(&postos, k) && novo[k] < 0;
      int it = puxa(&r, l, (g->itensObjetivo && do_obj >= livres) || sobra <= 0 ? 1 : 2);          // o objetivo nunca cabe no castelo: no aperto, entra aqui
      if(it < 0) return false;
      GANHA(l, it);
    }
    for(int i = 0; i < ns; i++) POE(seq[i], novo[seq[i]]);
  }
  return true;
}

// --- regras que a seed pronta tem que cumprir ----------------------------------------------------------------------------------------------------------

static bool aceita(Logica* g, Sorteio* s) {
  if(!percorre(g, s)) return false;
  for(int l = 0; l < g->fim; l++) if(tem_l(&g->todos, l) && proibido(l, s->item[l])) return false;
  int d = g->o.dif, min_skull = (s->esferas + 1) / 2;
  if(min_skull < SKULL_MIN) min_skull = SKULL_MIN;
  if(s->esferas < g->o.minEsferas) return false;
  for(int l = 0; l < g->fim; l++) {
    if(l < N_LUGARES ? !(g->livres >> l & 1) : l < L_SALAS) continue;
    int it = s->item[l], e = s->esfera[l];
    if(g->o.cabecada && it == I_SKULL && e < min_skull) return false;
    if(no_castelo(l) && g->itensObjetivo >> it & 1) return false;
    if(FORTES >> it & 1 && ((d == 1 && e > 3) || (d == 3 && e < 3))) return false;
  }
  uint8_t v[2];
  int n = fixos_castelo(g, v);
  for(int i = 0, k = 0; i < 2 && k < n; i++) if(g->livres >> CASTELO[i] & 1 && s->item[CASTELO[i]] != v[k++]) return false;
  return true;
}

static void da_ids(Sorteio* s, uint32_t semente) {   // HPs, Vellums e Potions são vários ids da mesma coisa: sorteia qual vai onde
  uint8_t hp[16], vellum[5], potion[5];
  int nh = 16, nv = 5, np = 5;
  Acaso a;
  acaso_semeia(&a, semente ^ 0x5EED);
  for(int i = 0; i < 16; i++) hp[i] = (uint8_t) (i + 1);
  for(int i = 0; i < 5; i++) { vellum[i] = (uint8_t) (i * 2); potion[i] = (uint8_t) (0x0A + i * 2); }
  embaralha(&a, hp, 16);
  embaralha(&a, vellum, 5);
  embaralha(&a, potion, 5);
  for(int i = 0; i < s->n; i++) {
    int l = s->ordem[i], it = s->item[l], id = it == I_COMUM ? 0 : id_item[it];
    if(it == I_HP) id = hp[--nh] << 8 | 0x49;
    else if(it == I_VELLUM) id = vellum[--nv] << 8 | 0x2D;
    else if(it == I_POTION) id = potion[--np] << 8 | 0x2D;
    s->id[l] = (uint16_t) id;
  }
}

static void da_precos(Sorteio* s, uint32_t semente) {
  static const double faixa[4][2] = {{0, 1.0 / 3}, {1.0 / 3, 2.0 / 3}, {2.0 / 3, 1}, {1, 1}};
  Acaso a;
  acaso_semeia(&a, semente ^ 0x5409);
  for(int i = 0; i < N_LOJAS; i++) {
    int it = s->item[N_LUGARES + i], de = 100, ate = 100;
    const double* f = faixa[s->regras.valor];
    bool da_loja = false;
    for(int k = 0; k < 10; k++) da_loja |= itens_loja[k] == it;
    if(itens_objetivo(s->regras.objetivo) >> it & 1) { de = 1000; ate = 2000; }
    else if(CRESTS4 >> it & 1) { de = 750; ate = 2000; }
    else if(it == I_FIRE || it == I_BUSTER || it == I_TORNADO || it == I_CLAW || it == I_DEMON || it == I_HP) { de = 500; ate = 1000; }
    else if(TALISMAS >> it & 1) de = ate = 1000;
    else if(it == I_VELLUM || it == I_POTION || da_loja) de = ate = 300;
    double u = f[0] + (f[1] - f[0]) * acaso_real(&a);
    s->preco[i] = (uint16_t) (nearbyint((de + (ate - de) * u) / 50) * 50);
  }
}

bool sorteio_faz(const uint8_t* rom, uint32_t semente, const SorteioRegras* r, Sorteio* s) {
  static Logica g;
  static GfxPlano plano;
  Acaso a, b;
  memset(s, 0, sizeof *s);
  s->regras = *r;
  acaso_semeia(&b, semente ^ 0x5A1A);                // Insano: qual lugar de cada sala é o desta seed
  for(int i = 0; i < N_SALAS; i++) s->sala[i] = (uint8_t) acaso_ate(&b, in_salas[i].n);
  if(!logica_inicia(&g, r, s->sala)) return false;
  if(r->objetivo == OBJ_SORTEADOS) {
    uint8_t v[32];
    int n = 0, k = r->nChefes < MIN_CHEFES ? MIN_CHEFES : r->nChefes > MAX_CHEFES ? MAX_CHEFES : r->nChefes;
    for(int l = 0; l < N_LUGARES; l++) if(M_CHEFES >> l & 1) v[n++] = (uint8_t) l;
    acaso_semeia(&b, semente ^ 0xC4EF);
    amostra(&b, v, n, k);
    for(int i = 0; i < k; i++) g.chefes |= LUGAR(v[i]);
    s->chefes = g.chefes;
  }
  acaso_semeia(&a, semente);
  acaso_semeia(&b, semente ^ 0x57A7);                // a crest inicial é uma só por seed, não por tentativa
  static const uint8_t comecos[4] = {I_FIRE, I_CLAW, I_EARTH, I_BUSTER};
  g.crest = r->crest == CREST_SORTEIA ? comecos[acaso_ate(&b, 4)] : r->crest;
  for(s->tentativas = 1; s->tentativas <= TENTATIVAS; s->tentativas++) {
    if(!preenche(&g, &a, s) || !aceita(&g, s)) continue;
    da_ids(s, semente);
    s->n = g.fim;
    for(int l = 0; l < g.fim; l++) if(!tem_l(&g.todos, l)) s->item[l] = I_NADA;
    gfx_planeja(rom, s->id, s->n, r->puloSomulo, &plano);
    if(plano.sem) continue;                          // algum item ficaria com o desenho errado
    s->crest = g.crest;
    s->fora = g.fora;
    s->garra = g.garra;
    if(r->loja) da_precos(s, semente);
    return true;
  }
  return false;
}

// --- opções --------------------------------------------------------------------------------------------------------------------------------------------

bool sorteio_simples(const SorteioSimples* o, SorteioRegras* r) {
  static const int modos[4] = {C_CRESTS | C_TALISMA | C_POTION | C_VELLUM, C_CRESTS | C_TALISMA | C_POTION | C_VELLUM | C_HP, C_TUDO, C_TUDO | C_INSANO};
  *r = (SorteioRegras) {.dif = o->dif, .nivel = o->dif, .categorias = modos[o->modo], .objetivo = o->objetivo, .crest = o->crest ? CREST_SORTEIA : CREST_ORIGINAL, .hpFora = PADRAO_DIF,
    .foraMin = PADRAO_DIF, .foraMax = PADRAO_DIF, .minEsferas = 5, .ritmo = RITMO_UNIFORME, .antiSoftlock = o->antiSoftlock, .puloSomulo = o->puloSomulo, .cabecada = o->cabecada, .valor = 1,
    .fim = o->fim, .nChefes = o->nChefes, .castelo = o->castelo, .logica = o->logica};
  return !(o->dif == 5 && o->objetivo == OBJ_CRESTS);
}

bool sorteio_avancado(const SorteioAvancado* o, uint32_t semente, int tentativa, SorteioRegras* r) {
  static const uint8_t faixa_hp[3][2] = {{6, 10}, {11, 15}, {16, 16}}, faixa_fora[6][2] = {{0, 0}, {0, 0}, {2, 2}, {3, 3}, {4, 4}, {2, 4}};
  Acaso a;
  acaso_semeia(&a, (uint64_t) semente ^ 0xADF00Dull ^ (uint64_t) tentativa * 0x9E3779B1ull);
  int cat = o->categorias, obj = o->objetivo;
  if(o->sorteiaCategorias) {
    uint8_t v[7] = {C_CRESTS, C_VELLUM, C_POTION, C_TALISMA, C_HP, C_RECARGA, C_MOEDAS};
    int k = acaso_entre(&a, 1, 7);
    amostra(&a, v, 7, k);
    cat = 0;
    for(int i = 0; i < k; i++) cat |= v[i];
    cat |= o->categorias & C_INSANO;                 // este não se sorteia: é o que a pessoa marcou
  }
  if(o->crest != CREST_ORIGINAL || o->remocao || obj == OBJ_CHEFES || obj == OBJ_CRESTS) cat |= C_CRESTS;
  int hp = o->hp == 3 ? (int) acaso_ate(&a, 3) : o->hp, ficam = acaso_entre(&a, faixa_hp[hp][0], faixa_hp[hp][1]);
  if(obj == OBJ_SORTEIA) {
    int v[4], n = 0;
    for(int i = 0; i < 4; i++) if(!(o->remocao && i == OBJ_CRESTS) && ((i != OBJ_CHEFES && i != OBJ_CRESTS) || cat & C_CRESTS)) v[n++] = i;
    obj = v[acaso_ate(&a, n)];
  }
  if(o->remocao && obj == OBJ_CRESTS) return false;
  int acesso = o->acesso == 2 ? (int) acaso_ate(&a, 2) : o->acesso;
  bool cabecada = o->cabecada == 1 || (o->cabecada == 2 && acaso_real(&a) < 0.5);
  if(cabecada) cat |= C_TALISMA;
  bool loja = o->loja == 1 || (o->loja == 2 && acaso_real(&a) < 0.5);
  if(loja) cat |= C_MOEDAS;
  int valor = o->valor == 4 ? (int) acaso_ate(&a, 4) : o->valor, dif = o->densidade / 20 + 1;
  *r = (SorteioRegras) {.dif = dif > 5 ? 5 : dif, .nivel = o->nivel, .categorias = cat, .objetivo = obj, .crest = o->crest, .hpFora = 16 - ficam, .foraMin = faixa_fora[o->remocao][0],
    .foraMax = faixa_fora[o->remocao][1], .minEsferas = 4, .ritmo = o->ritmo, .chave = o->chave, .antiSoftlock = o->antiSoftlock || o->remocao == 4, .puloSomulo = o->puloSomulo,
    .cabecada = cabecada, .faseVanilla = acesso == 1, .loja = loja, .tetoMole = true, .prioForte = o->prioForte, .valor = valor, .inicio = o->inicio,
    .fim = o->fim, .nChefes = o->nChefes, .castelo = o->castelo, .logica = o->logica};
  memcpy(r->prio, o->prio, sizeof r->prio);
  return true;
}

bool sorteio_faz_avancado(const uint8_t* rom, uint32_t semente, const SorteioAvancado* o, Sorteio* s) {
  SorteioRegras r;
  for(int t = 0; t < (o->sorteiaCategorias ? 20 : 1); t++)       // o que foi sorteado pra embaralhar pode não fechar: sorteia outro
    if(sorteio_avancado(o, semente, t, &r) && sorteio_faz(rom, semente, &r, s)) return true;
  return false;
}

// --- nome da seed ------------------------------------------------------------------------------------------------------------------------------------------

static uint32_t sha1_comeco(const uint8_t* d, int n) {           // os 4 primeiros bytes do SHA-1
  uint32_t h[5] = {0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0}, w[80];
  int total = (n + 9 + 63) / 64;
  for(int b = 0; b < total; b++) {
    for(int i = 0; i < 64; i++) {
      int p = b * 64 + i;
      uint32_t v = p < n ? d[p] : p == n ? 0x80 : p >= total * 64 - 4 ? (uint32_t) n * 8 >> (total * 64 - 1 - p) * 8 & 0xFF : 0;
      w[i / 4] = i % 4 ? w[i / 4] << 8 | v : v;
    }
#define GIRA(x, k) ((x) << (k) | (x) >> (32 - (k)))
    for(int i = 16; i < 80; i++) w[i] = GIRA(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
    uint32_t a = h[0], x = h[1], c = h[2], e = h[3], f = h[4];
    for(int i = 0; i < 80; i++) {
      uint32_t t = GIRA(a, 5) + f + w[i] + (i < 20 ? ((x & c) | (~x & e)) + 0x5A827999 : i < 40 ? (x ^ c ^ e) + 0x6ED9EBA1 : i < 60 ? ((x & c) | (x & e) | (c & e)) + 0x8F1BBCDC : (x ^ c ^ e) + 0xCA62C1D6);
      f = e; e = c; c = GIRA(x, 30); x = a; a = t;
    }
    h[0] += a; h[1] += x; h[2] += c; h[3] += e; h[4] += f;
  }
  return h[0];
}

uint32_t sorteio_semente(const char* nome, char* arrumado, int tam) {
  uint8_t s[256];
  int n = 0;
  for(const uint8_t* p = (const uint8_t*) nome; *p && n < 250; p++) {           // tudo minúsculo e um espaço só entre as palavras
    if(*p == ' ' || (*p >= 9 && *p <= 13)) { if(n && s[n - 1] != ' ') s[n++] = ' '; continue; }
    bool latino = n && s[n - 1] == 0xC3 && *p >= 0x80 && *p <= 0x9E && *p != 0x97;                        // À a Þ, menos o sinal de vezes
    s[n++] = (uint8_t) (*p >= 'A' && *p <= 'Z' ? *p + 32 : latino ? *p + 32 : *p);
  }
  if(n && s[n - 1] == ' ') n--;
  if(arrumado && tam > 0) {
    int k = 0;
    for(; k < n && k < tam - 1; k++) {
      bool inicio = !k || s[k - 1] == ' ', acento = k && s[k - 1] == 0xC3 && (k == 1 || s[k - 2] == ' ') && s[k] >= 0xA0 && s[k] <= 0xBE && s[k] != 0xB7;
      arrumado[k] = (char) ((inicio && s[k] >= 'a' && s[k] <= 'z') || acento ? s[k] - 32 : s[k]);
    }
    arrumado[k] = 0;
  }
  return sha1_comeco(s, n) & 0x7FFFFFFF;
}

void sorteio_nome(Acaso* a, char* nome, int tam) {   // sample(palavras, 5)
  int foi[5];
  nome[0] = 0;
  for(int i = 0; i < 5; i++) {
    bool repete;
    do {
      foi[i] = acaso_ate(a, N_PALAVRAS);
      repete = false;
      for(int k = 0; k < i; k++) repete |= foi[k] == foi[i];
    } while(repete);
    if(i) strncat(nome, " ", tam - strlen(nome) - 1);
    strncat(nome, palavras[foi[i]], tam - strlen(nome) - 1);
  }
}

// --- nomes ---------------------------------------------------------------------------------------------------------------------------------------------------

static const InLugar* da_sala(const Sorteio* s, int l) { return &in_lugares[in_salas[l - L_SALAS].de + s->sala[l - L_SALAS]]; }
const char* sorteio_lugar(const Sorteio* s, int l, bool ingles) {
  if(l < L_SALAS) return ingles ? lugares[l].ingles : lugares[l].nome;
  return ingles ? da_sala(s, l)->ingles : da_sala(s, l)->nome;
}
const char* sorteio_chefe(int l) {                    // o nome do chefe que guarda o lugar; "" = não é de chefe
  static const struct { uint8_t l; const char* nome; } v[15] = {{L_SOMULO, "Somulo"}, {L_HIPPO1, "Hippogriff 1"}, {L_ARMA1, "Arma 1"}, {L_OVNUNU, "Ovnunu"}, {L_BELTH, "Belth"}, {L_SKULLA, "Skulla"}, {L_FLAMELORD, "Flame Lord"}, {L_FLIER1, "Flier 1"},
    {L_HIPPO2, "Hippogriff 2"}, {L_ARMA2, "Arma 2"}, {L_HOLOTHURION, "Holothurion"}, {L_CRAWLER, "Crawler"}, {L_GREWON, "Grewon"}, {L_FLIER2, "Flier 2"}, {L_ARMA3, "Arma 3"}};
  for(int i = 0; i < 15; i++) if(v[i].l == l) return v[i].nome;
  return "";
}
const char* sorteio_item(int i, bool ingles) { return i == I_COMUM ? (ingles ? "Regular drop" : "Drop comum") : ingles ? nome_item_en[i] : nome_item[i]; }
int sorteio_area(int l) { return l < L_SALAS ? lugares[l].area : in_salas[l - L_SALAS].area; }
int sorteio_fase(int l) { return l < L_SALAS ? lugares[l].fase : in_salas[l - L_SALAS].fase; }
bool sorteio_tem(const Sorteio* s, int l) { return l < s->n && s->esfera[l]; }
bool sorteio_embaralhado(const Sorteio* s, int l) { return l >= N_LUGARES || s->regras.categorias & categoria(lugares[l].item); }

// --- a seed como texto -------------------------------------------------------------------------------------------------------------------------------------

static int na_faixa(int v, int a, int b) { return v < a ? a : v > b ? b : v; }
static int numeros(const char* linha, char tipo, int* v, int max) {
  int n = 0;
  if(*linha != tipo) return 0;
  for(char* p = (char*) linha + 1; *p && *p != '\t' && n < max;) {
    char* q;
    int x = (int) strtol(p, &q, 10);
    if(q == p) break;
    v[n++] = x;
    p = q;
  }
  return n;
}

// O que só o recomp tem vai no fim, e só se foi usado: a linha das opções do DCOR continua a mesma
static void escreve_fim(char* l, int tam, int fim, int n_chefes, int objetivo, bool castelo) {
  if(tam > 0 && (fim || objetivo == OBJ_SORTEADOS || castelo)) snprintf(l, tam, castelo ? " %d %d 1" : " %d %d", fim, n_chefes);
}
static int n_chefes_certo(int v) { return v ? na_faixa(v, MIN_CHEFES, MAX_CHEFES) : CHEFES_PADRAO; }
static int objetivo_certo(int v, bool simples) { v = na_faixa(v, 0, N_OBJ - 1); return simples && v == OBJ_SORTEIA ? OBJ_HP : v; }

void sorteio_escreve_simples(const SorteioSimples* o, char* l, int tam) {
  int n = snprintf(l, tam, "S %d %d %d %d %d %d %d", o->modo, o->dif, o->objetivo, o->antiSoftlock, o->puloSomulo, o->crest, o->cabecada);
  escreve_fim(l + n, tam - n, o->fim, o->nChefes, o->objetivo, o->castelo);
}

void sorteio_escreve_avancado(const SorteioAvancado* o, char* l, int tam) {
  int n = snprintf(l, tam, "A %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %u", o->nivel, o->densidade, o->categorias, o->objetivo, o->crest, o->acesso, o->remocao, o->hp, o->cabecada, o->loja,
    o->valor, o->ritmo, o->chave, o->sorteiaCategorias, o->puloSomulo, o->antiSoftlock, o->prioForte, o->inicio);
  for(int i = 0; i < N_ITENS && n < tam; i++) n += snprintf(l + n, tam - n, " %d", o->prio[i]);
  escreve_fim(l + n, tam - n, o->fim, o->nChefes, o->objetivo, o->castelo);
}

bool sorteio_le_simples(const char* l, SorteioSimples* o) {
  int v[10] = {0};
  if(numeros(l, 'S', v, 10) < 7) return false;
  *o = (SorteioSimples) {na_faixa(v[0], 0, 3), na_faixa(v[1], 1, 5), objetivo_certo(v[2], true), v[3] != 0, v[4] != 0, v[5] != 0, v[6] != 0, na_faixa(v[7], 0, N_FINAIS - 1), n_chefes_certo(v[8]), .castelo = v[9] != 0};
  return true;
}

bool sorteio_le_avancado(const char* l, SorteioAvancado* o) {
  int v[21 + N_ITENS] = {0};
  if(numeros(l, 'A', v, 21 + N_ITENS) < 18 + N_ITENS) return false;
  bool crest = v[4] == CREST_ORIGINAL || v[4] == CREST_SORTEIA || v[4] == I_EARTH || v[4] == I_BUSTER || v[4] == I_CLAW;
  *o = (SorteioAvancado) {.nivel = na_faixa(v[0], 1, 5), .densidade = na_faixa(v[1], 0, 100), .categorias = (v[2] & C_TUDO ? v[2] & C_TUDO : C_TUDO) | (v[2] & C_INSANO), .objetivo = objetivo_certo(v[3], false),
    .crest = crest ? v[4] : CREST_ORIGINAL, .acesso = na_faixa(v[5], 0, 2), .remocao = v[6] == 1 ? 0 : na_faixa(v[6], 0, 5), .hp = na_faixa(v[7], 0, 3), .cabecada = na_faixa(v[8], 0, 2),
    .loja = na_faixa(v[9], 0, 2), .valor = na_faixa(v[10], 0, 4), .ritmo = na_faixa(v[11], 0, 2), .chave = na_faixa(v[12], 0, 2), .sorteiaCategorias = v[13] != 0, .puloSomulo = v[14] != 0,
    .antiSoftlock = v[15] != 0, .prioForte = v[16] != 0, .inicio = (uint32_t) v[17],
    .fim = na_faixa(v[18 + N_ITENS], 0, N_FINAIS - 1), .nChefes = n_chefes_certo(v[19 + N_ITENS]), .castelo = v[20 + N_ITENS] != 0};
  for(int i = 0; i < N_ITENS; i++) o->prio[i] = (int8_t) na_faixa(v[18 + i], -1, 1);
  return true;
}

bool sorteio_da_linha(const uint8_t* rom, const char* linha, const char* nome, Sorteio* s, uint32_t* semente, char* arrumado, int tam) {
  SorteioSimples o;
  SorteioAvancado a;
  SorteioRegras r;
  uint32_t n = sorteio_semente(nome, arrumado, tam);
  if(semente) *semente = n;
  size_t fim = strcspn(linha, "\t");                 // depois do tab vem o nome da seed, que não conta
  const char* versao = strstr(linha, " L");
  int logica = versao && (size_t) (versao - linha) < fim ? atoi(versao + 2) : LOGICA_DCOR;
  if(sorteio_le_simples(linha, &o)) {
    o.logica = logica;
    return sorteio_simples(&o, &r) && sorteio_faz(rom, n, &r, s);
  }
  if(!sorteio_le_avancado(linha, &a)) return false;
  a.logica = logica;
  return sorteio_faz_avancado(rom, n, &a, s);
}
