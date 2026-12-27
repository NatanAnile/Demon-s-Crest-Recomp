// O randomizer no jogo. Cada ponto é o mesmo que o DCOR muda na ROM (insanity_rom.py), aqui em C. Prova: recomp.py rando.
#include "rando.h"
#include "ganchos.h"
#include "rando_dados.h"
#include "sorteio_dados.h"
#include "insano_dados.h"
#include <stdio.h>
#include <string.h>

enum { TAB_POTES = 0x81D85C, POTES_DO_JOGO = 0x14, OBJ_INI = 0x1080, OBJ_FIM = 0x1D50, OBJ_TAM = 0x50, MENSAGEM = 0x8B, ESPERA_FIM = 40, ESPERA_SOMULO = 60 };
enum { LOC_FASES56 = 0x0002 | 0x1000 | 0x0010 | 0x0020 | 0x0040, LOC_CHEFES = 0xDFFF, LOC_SOMULO = 0x0800, F_FIRE = 1, F_SOMULO = 4 };
enum { SKULL = 0x2A, LISTA_NOVA = 0xF0 };            // $1066 com a Skull equipada; id da primeira lista de gráficos das gárgulas
enum { MEU_TEXTO = 0xBFD600, MEU_VAZIO = 0xBFD680, MINHA_ANIMA = 0xBFD700, MEU_HEAVEN = 0xBFDA00, MINHA_FALTA = 0xBFDB00, MEU_FEITO = 0xBFDD00 };         // dados novos, numa parte vazia da ROM (na cópia que está na memória)

static uint32_t pos(uint32_t a) { return (a >> 16 & 0x7F) * 0x8000 + (a & 0x7FFF); }
static uint16_t p16(const uint8_t* p) { return (uint16_t) (p[0] | p[1] << 8); }
static void poe16(uint8_t* p, int v) { p[0] = (uint8_t) v; p[1] = (uint8_t) (v >> 8); }

uint16_t rando_loc(int area) {
  switch(area) {
    case 1: return 0x0001;                           // Hippogriff 1
    case 3: return 0x0002;                           // Arma 1
    case 9: return 0x0004;                           // Belth
    case 13: return 0x0008;                          // Skulla
    case 14: case 50: case 51: return 0x0010;        // Flame Lord
    case 19: return 0x0020;                          // Flier 1
    case 23: return 0x0040;                          // Arma 2
    case 26: return 0x0080;                          // Holothurion
    case 27: case 59: return 0x0100;                 // Crawler; a 27 vira 59 depois que ele aparece
    case 30: return 0x0200;                          // Grewon
    case 36: return 0x0400;                          // Arma 3
    case 17: return LOC_SOMULO;
    case 8: return 0x1000;                           // Ovnunu
    case 52: case 53: case 54: return 0x2000;        // Trio the Pago
    case 34: return 0x4000;                          // Flier 2; o Hippogriff 2 é 8000, sem encerrar a área
    default: return 0;
  }
}

// --- montagem: o que muda nas tabelas --------------------------------------------------------------------------------------------------------------

static bool de_item(int id) { id &= 0xFF; return id == 0x2D || id == 0x2E || id == 0x48 || id == 0x49; }
static uint16_t no_lugar(int novo, int orig) { return (uint16_t) (de_item(novo) && de_item(orig) ? (novo & ~0x4000) | (orig & 0x4000) : novo); }     // bit 4000 = não quica

bool rando_troca(Rando* r, const uint8_t* rom, uint32_t o, int valor, int esperado) {
  if(p16(rom + o) != esperado || r->n + 2 > (int) (sizeof r->troca / sizeof *r->troca)) return false;
  for(int i = 0; i < 2; i++) r->troca[r->n++] = (RandoTroca) {o + i, rom[o + i], (uint8_t) (valor >> 8 * i)};
  return true;
}

// Procura o objeto nas duas listas de cada área (a normal e a da área já limpa) e troca o id (e a posição, se nx >= 0)
static bool troca_objeto(Rando* r, const uint8_t* rom, const uint8_t* areas, int n_areas, int x, int y, int orig, int novo, int nx, int ny) {
  static const struct { uint32_t tab; int n; } listas[2] = {{0x81C874, 116}, {0x81C9D0, 64}};
  int achou = 0;
  for(int l = 0; l < 2; l++) for(int a = 0; a < listas[l].n; a++) {
    bool serve = !n_areas;
    for(int i = 0; i < n_areas; i++) serve |= areas[i] == a;
    if(!serve) continue;
    const uint8_t* e = rom + pos(listas[l].tab + a * 3);
    uint32_t p = pos((uint32_t) p16(e) | (uint32_t) e[2] << 16);
    for(int i = 0; i < rom[p]; i++) {
      uint32_t o = p + 1 + 6 * i;
      if(p16(rom + o) != orig || p16(rom + o + 2) != x || p16(rom + o + 4) != y) continue;
      achou++;
      bool ja = false;                               // lista dividida entre áreas: uma vez só
      for(int k = 0; k < r->n; k++) ja |= r->troca[k].pos == o || r->troca[k].pos == o + 2;
      if(ja) continue;
      if(novo != orig && !rando_troca(r, rom, o, novo, orig)) return false;
      if(nx >= 0 && !(rando_troca(r, rom, o + 2, nx, x) && rando_troca(r, rom, o + 4, ny, y))) return false;
    }
  }
  return achou > 0;
}

bool rando_escreve(Rando* r, const uint8_t* rom, uint32_t end, const void* d, int n) {
  for(int i = 0; i < n; i++, end++) {
    if(r->n == (int) (sizeof r->troca / sizeof *r->troca)) return false;
    r->troca[r->n++] = (RandoTroca) {pos(end), rom[pos(end)], ((const uint8_t*) d)[i]};
  }
  return true;
}

// Crest inicial: a mensagem da Fire Crest (02 = outra linha, 6A = espera botão, ']' = ponto) e o quadro vazio do menu, dois pedaços de 2 tiles
static bool monta_fire(Rando* r, const uint8_t* rom) {
  static const char texto[] = "YOU GOT \"FIRE CREST\"]\x6A" "NOW YOU CAN\x02" "LIGHT TORCHES\x02" "AND DEAL BASIC DAMAGE";
  static const uint8_t vazio[8] = {0x34, 0x1C, 0x35, 0x1C, 0x44, 0x1C, 0x45, 0x1C};
  return rando_escreve(r, rom, MEU_TEXTO, texto, sizeof texto) && rando_escreve(r, rom, MEU_VAZIO, vazio, sizeof vazio);
}

// Dark Demon por último, aberto pela Heaven Crest (a 9ª crest): ela vira um item de verdade, subtipo 12, com o desenho que a 2ª forma do Phalanx já usa
enum { HEAVEN = 0x12, AREA_PHALANX = 42, PONTO_PHALANX = 6, PONTO_DEMON = 7, ESPERA_PHALANX = 90, ENTREGUE = 0xFF, EXPULSO = 0xFE };
static bool monta_heaven(Rando* r, const uint8_t* rom) {
  static const char texto[] = "YOU GOT \"HEAVEN CREST\"]\x6A" "NOW YOU CAN BECOME\x02" "THE INFINITY GARGOYLE\x02" "AND FACE DARK DEMON!";
  return rando_escreve(r, rom, MEU_HEAVEN, texto, sizeof texto);
}

// Phalanx aberto: a fala de entrada dele. Sem o objetivo, diz o que falta e expulsa; nos Chefes Sorteados, diz sempre quais são.
// Na caixa cabem 3 linhas de 22 letras: 02 = outra linha, 6A = espera botão e limpa, '\\' = vírgula, ']' = ponto
static int fala_chefes(char* t, const Sorteio* s) {
  char l[80] = "";
  int n = 0, linhas = 0, falta = 0;
  for(int i = 0; i < N_LUGARES; i++) falta += s->chefes >> i & 1;
  for(int i = 0; i < N_LUGARES; i++) {
    if(!(s->chefes >> i & 1)) continue;
    char nome[24];
    int c = snprintf(nome, sizeof nome, "%s%c", sorteio_chefe(i), --falta ? '\\' : ']');
    for(int k = 0; k < c; k++) if(nome[k] >= 'a' && nome[k] <= 'z') nome[k] -= 32;
    if(*l && strlen(l) + 1 + c > 22) { n += sprintf(t + n, "%s%c", l, ++linhas % 3 ? 2 : 0x6A); *l = 0; }
    if(*l) strcat(l, " ");
    strcat(l, nome);
  }
  return n + sprintf(t + n, "%s", l);
}
static bool monta_falas(Rando* r, const uint8_t* rom, const Sorteio* s) {
  static const char* const falta[N_OBJ] = {[OBJ_VELLUMS] = "COME BACK WITH\x02THE 5 VELLUMS]", [OBJ_CHEFES] = "COME BACK AFTER\x02""DEFEATING ALL THE\x02""15 BOSSES]", [OBJ_CRESTS] = "COME BACK WITH\x02THE 4 MAIN CRESTS]",
    [OBJ_HP] = "COME BACK WITH\x02""ALL THE HP]", [OBJ_TALISMAS] = "COME BACK WITH\x02""ALL THE TALISMANS]"};
  char t[0x200];
  int n = sprintf(t, "YOU ARE NOT READY\x02TO FACE ME\\\x02""FIREBRAND]\x6A"), o = s->regras.objetivo;
  if(o != OBJ_SORTEADOS) n += sprintf(t + n, "%s", falta[o] ? falta[o] : "");
  else { n += sprintf(t + n, "FIRST DEFEAT\x02THESE BOSSES]\x6A"); n += fala_chefes(t + n, s); }
  if(!rando_escreve(r, rom, MINHA_FALTA, t, n + 1)) return false;
  if(o != OBJ_SORTEADOS) return true;
  n = sprintf(t, "SO YOU DEFEATED\x02THEM ALL]\x6A");
  n += fala_chefes(t + n, s);
  n += sprintf(t + n, "\x6ANOW FACE ME!");
  return rando_escreve(r, rom, MEU_FEITO, t, n + 1);
}

// Cabeçada das gárgulas, que no jogo não têm: uma animação a mais no fim das do sprite, com 2 quadros que já existem, no tempo da do Firebrand
static const struct { uint8_t sprite, quadro[2]; uint32_t acoes; uint16_t grafico[2]; } gargulas[3] = {
  {0x66, {1, 30}, 0x81B1EB, {0x227C, 0x23B4}}, {0x67, {1, 33}, 0x81B26B, {0x23CC, 0x451C}}, {0x68, {1, 19}, 0x81B22B, {0x454C, 0x4540}}};      // Tidal, Aerial, Ground
static const uint8_t passo_tempo[5] = {12, 4, 16, 9, 9}, passo_quadro[5] = {0, 0, 1, 1, 1};

static bool monta_cabecada(Rando* r, const uint8_t* rom) {
  for(int k = 0; k < 3; k++) {
    uint32_t end = 0x8EC000 + p16(rom + pos(0x8EC000 + gargulas[k].sprite * 2));
    if(end > 0x8EFFFF) end |= 0xC000;
    const uint8_t* d = rom + pos(end) + 2;           // [tamanho][onde começa cada animação][passos: tempo, quadro]
    int n = p16(d - 2), tabela = 0xFFFF;
    for(int i = 0; i < p16(d); i += 2) if(p16(d + i) < tabela) tabela = p16(d + i);
    uint8_t b[0x100];
    int t = 2;
    if(n + 16 > (int) sizeof b || tabela >= 0xF0) return false;
    poe16(b, n + 14);
    for(int i = 0; i < tabela; i += 2, t += 2) poe16(b + t, p16(d + i) + 2);
    poe16(b + t, n + 2);
    t += 2;
    memcpy(b + t, d + tabela, n - tabela);
    t += n - tabela;
    for(int i = 0; i < 5; i++) { b[t++] = passo_tempo[i]; b[t++] = gargulas[k].quadro[passo_quadro[i]]; }
    b[t++] = 0;                                      // fim: fica no último passo, o 4
    b[t++] = 4;
    r->animaCabecada[k] = (uint8_t) tabela;
    uint8_t acao[2] = {(uint8_t) tabela, (uint8_t) (LISTA_NOVA + k * 2)};
    if(!rando_escreve(r, rom, MINHA_ANIMA + 0x100 * k, b, t) || !rando_escreve(r, rom, gargulas[k].acoes + 0x10, acao, 2) || !rando_escreve(r, rom, gargulas[k].acoes + 0x16, acao, 2)) return false;
  }
  return true;
}

static void conta_hp(Rando* r, int id) { if((id & 0xFF) == 0x49 && (id >> 8 & 0x1F) >= 1 && (id >> 8 & 0x1F) <= 16) r->hpObjetivo |= 1 << ((id >> 8 & 0x1F) - 1); }

// Modo Insano: um lugar por sala, escolhido pela seed. O pote entra na tabela de potes, como os do jogo; o que se quebra no cenário é gancho (sala_solta)
static bool monta_salas(Rando* r, const uint8_t* rom, const Sorteio* s) {
  for(int k = 0; k < N_SALAS; k++) {
    const InSala* sala = &in_salas[k];
    const InLugar* p = &in_lugares[sala->de + s->sala[k]];
    int id = s->id[L_SALAS + k];
    r->drop[L_SALAS + k] = (uint16_t) id;
    if(!id) continue;                                // drop comum: nada muda na sala
    if(sala->fase != 7) {
      conta_hp(r, id);
      if((id & 0xFF) == 0x2E) r->talismasObjetivo |= 0x08 << ((id >> 8 & 0x3F) / 2);
    }
    if(p->tipo != IN_POTE) { for(int i = 0; i < sala->n_areas; i++) r->sala_da_area[sala->areas[i]] = (int8_t) k; continue; }
    bool ovnunu = sala->area == 8;                   // esse pote sai do nicho onde se perdia
    if(r->potes == 64 || !troca_objeto(r, rom, sala->areas, sala->n_areas, p->x0, p->y0, p->extra, r->potes * 2 << 8 | 0x57, ovnunu ? 56 : -1, 656)) return false;
    r->pote[r->potes++] = (uint16_t) id;
  }
  return true;
}

bool rando_monta(Rando* r, const uint8_t* rom, const Sorteio* s) {
  static const uint8_t area8[1] = {8};
  memset(r, 0, sizeof *r);
  memset(r->sala_da_area, -1, sizeof r->sala_da_area);
  r->s = *s;
  for(int i = 0; i < POTES_DO_JOGO; i += 2) r->pote[r->potes++] = p16(rom + pos(TAB_POTES) + i);
  for(int i = 0; i < N_VAGAS; i++) {
    const Vaga_* v = &vagas_item[i];
    int id = s->id[v->lugar], sub = r->potes * 2 << 8 | 0x57;
    r->drop[v->lugar] = no_lugar(id, v->original);
    switch(v->tipo) {
      case V_OBJETO: if(!troca_objeto(r, rom, NULL, 0, v->x, v->y, v->original, r->drop[v->lugar], -1, 0)) return false; break;
      case V_POTE:
        if(s->item[v->lugar] == I_COMUM) { if(!troca_objeto(r, rom, v->areas, v->n, v->x, v->y, v->original, 0x0057, -1, 0)) return false; break; }
        r->pote[r->potes++] = (uint16_t) id;
        if(!troca_objeto(r, rom, v->areas, v->n, v->x, v->y, v->original, sub, -1, 0)) return false;
        break;
      case V_SINO: r->pote[r->potes++] = (uint16_t) id; r->subSino = sub; break;
      case V_TABELA: if(!rando_troca(r, rom, pos(v->end), r->drop[v->lugar], v->original)) return false; break;
      default: break;                                // dado por código: ganchos
    }
    if(v->lugar == L_FANG || v->lugar == L_SINO) continue;
    conta_hp(r, id);
    if((id & 0xFF) == 0x2E) r->talismasObjetivo |= 0x08 << ((id >> 8 & 0x3F) / 2);
    if(s->chefes >> v->lugar & 1) r->chefesObjetivo |= v->lugar == L_HIPPO2 ? 0x8000 : rando_loc(sorteio_area(v->lugar));
  }
  if(s->regras.loja) for(int i = N_LUGARES; i < L_SALAS; i++) {
    r->drop[i] = s->id[i];
    conta_hp(r, s->id[i]);
    if((s->id[i] & 0xFF) == 0x2E) r->talismasObjetivo |= 0x08 << ((s->id[i] >> 8 & 0x3F) / 2);
  }
  if(s->regras.categorias & C_INSANO && !monta_salas(r, rom, s)) return false;
  if(s->regras.loja && !loja_monta(r, rom)) return false;
  static GfxPlano plano;
  gfx_planeja(rom, s->id, s->n, s->regras.puloSomulo, &plano);
  for(int i = 0; i < plano.n; i++) {
    gfx_monta(rom, &plano.v[i], &r->gfx[i], &r->proprio[i]);
    for(int a = 0; a < 116; a++) if(gfx_mesma_area(a, plano.v[i].area) && r->n_gfx[a] < GFX_POR_AREA) r->gfx_da_area[a][r->n_gfx[a]++] = (uint8_t) i;
  }
  r->fireItem = s->crest != CREST_ORIGINAL && s->crest != I_FIRE;
  if(r->fireItem && !monta_fire(r, rom)) return false;
  if(s->regras.fim == FIM_HEAVEN && !monta_heaven(r, rom)) return false;
  if(s->regras.castelo && !monta_falas(r, rom, s)) return false;
  if(s->regras.cabecada && !monta_cabecada(r, rom)) return false;
  const MapaByte* m = s->garra ? mapa_anti_garra : mapa_anti;
  int nm = s->garra ? sizeof mapa_anti_garra / sizeof *m : s->regras.antiSoftlock ? sizeof mapa_anti / sizeof *m : 0;
  for(int i = 0; i < nm; i++) if(!rando_escreve(r, rom, m[i].end, &m[i].valor, 1)) return false;
  return troca_objeto(r, rom, area8, 1, 64, 408, 0x0457, 0x0457, 56, 656);       // o vaso de recarga da sala do Ovnunu sai do nicho onde se perdia
}

bool rando_da_seed(Rando* r, const uint8_t* rom, const char* seed) {
  static Sorteio s;
  const char* nome = strchr(seed, '\t');
  return nome && sorteio_da_linha(rom, seed, nome + 1, &s, NULL, NULL, 0) && rando_monta(r, rom, &s);
}

void rando_liga(Snes* snes, const Rando* r) {
  if(snes->rando) for(int i = snes->rando->n; i--;) snes->cart->rom[snes->rando->troca[i].pos] = snes->rando->troca[i].antes;
  snes->rando = r;
  snes->proprios = r ? r->proprio : NULL;
  snes->spriteDono = snes->ram + RG_TELA;
  memset(snes->ram + RG_DONO, 0, RG_TELA + 128 - RG_DONO);
  if(r) for(int i = 0; i < r->n; i++) snes->cart->rom[r->troca[i].pos] = r->troca[i].depois;
}

// --- em jogo ------------------------------------------------------------------------------------------------------------------------------------------

static void marca(uint8_t* r, int obj, int id) {     // este objeto é o drop do chefe: a área acaba quando ele sumir
  poe16(r + RR_DROP, obj);
  poe16(r + RR_DROP_ID, id & 0xBFFF);                // a crest apaga o bit 4000 dela ao nascer
  poe16(r + RR_DROP_TEMPO, 0);
}

static bool ha_mensagem(const uint8_t* r) {
  for(int o = OBJ_INI; o < OBJ_FIM; o += OBJ_TAM) if(r[o] && r[o + 2] == MENSAGEM) return true;
  return false;
}

static bool objetivo_feito(const Rando* g, const uint8_t* r) {
  switch(g->s.regras.objetivo) {
    case OBJ_VELLUMS: return (r[0x1E56] & 0x1F) == 0x1F;
    case OBJ_CHEFES: return (p16(r + RR_LOC) & LOC_CHEFES) == LOC_CHEFES;
    case OBJ_CRESTS: return (r[0x1E51] & 0xF0) == 0xF0;
    case OBJ_TALISMAS: return (r[0x1E53] & g->talismasObjetivo) == g->talismasObjetivo;
    case OBJ_SORTEADOS: return (p16(r + RR_LOC) & g->chefesObjetivo) == g->chefesObjetivo;
    default: return (p16(r + 0x1E54) & g->hpObjetivo) == g->hpObjetivo;
  }
}

// O jogo pergunta "tem o item do chefe tal?"; a resposta passa a ser "venceu o chefe tal?". item = endereço testado << 8 | máscara
static uint16_t loc_do_item(int item) {
  switch(item) {
    case 0x5101: return 0x1000;                      // Buster: Ovnunu
    case 0x5404: return 0x0004;                      // HP: Belth
    case 0x5102: return 0x0010;                      // Tornado: Flame Lord
    case 0x5408: return 0x0008;                      // HP: Skulla
    case 0x5104: return 0x0020;                      // Claw: Flier 1
    case 0x5420: return 0x0080;                      // HP: Holothurion
    case 0x5140: return 0x0100;                      // Water: Crawler
    case 0x5108: return 0x0200;                      // Demon Fire: Grewon
    case 0x5180: return 0x0400;                      // Time: Arma 3
    default: return 0;
  }
}

static bool responde(Cpu* c, const uint8_t* r, uint16_t loc, int pula) {         // LDA + teste em 8 bits: só o Z interessa
  c->a = (uint16_t) ((c->a & 0xFF00) | (loc ? r[RR_LOC + (loc > 0xFF)] : 0));
  c->z = !(p16(r + RR_LOC) & loc);
  c->pc += (uint16_t) pula;
  return true;
}

// Item que nasce fora do lugar: aponta a entrada de sprite pros quadros montados. Devolve a entrada, ou 0 se ele já tem o desenho na área.
// Os tiles e as cores ficam em g->proprio, fora da VRAM: não disputam lugar com nada, e cada item tem as cores dele.
static int item_desenha(const Rando* g, uint8_t* r, int tipo, int sub) {
  int area = r[0x8D] / 2;
  for(int i = 0; area < 116 && i < g->n_gfx[area]; i++) {
    int qual = g->gfx_da_area[area][i];
    const GfxPronto* p = &g->gfx[qual];
    if(p->tipo != tipo || p->sub != (sub & 0x3F)) continue;
    int k = (0x1E - p->entrada) / 2;
    r[RG_DONO + k] = (uint8_t) (qual + 1);
    memcpy(r + RG_QUADROS + k * 128, p->quadros, p->n_quadros);
    memcpy(r + RG_ANIMA + k * 128, p->anima, p->n_anima);
    poe16(r + 0x960 + p->entrada, (RG_QUADROS & 0xFFFF) - 0x1000 + k * 128);
    poe16(r + 0x980 + p->entrada, (RG_ANIMA & 0xFFFF) + k * 128);
    return p->entrada;
  }
  return 0;
}

bool rando_sem_fire(const Snes* snes) { return snes->rando && snes->rando->fireItem && !(snes->ram[RR_FLAGS] & F_FIRE); }

static bool hippo1_pula(const Rando* g, const uint8_t* r) {                      // sem como dar cabeçada, a luta não acontece e a área segue; voltando depois, acontece
  if(g->s.regras.cabecada) return !(r[0x1E53] & 0x10);                           // a Skull
  return g->s.crest == I_EARTH && !(r[0x1E51] & 0x8F) && !(r[RR_FLAGS] & F_FIRE);
}

static void poe_crest(const Snes* snes, uint8_t* r, int forma, int arma) {       // como o menu, 84:8DBE
  r[0x1002] = (uint8_t) forma;
  r[0x1054] = (uint8_t) arma;
  r[0x1038] = (uint8_t) (arma / 2);
  r[0x1003] = snes->cart->rom[pos(0x81B2EB) + forma / 2];                        // poderes da forma, 80:DF98
}

// O último é o Dark Demon: o ponto dele no mapa-múndi, a Heaven Crest e o Phalanx, que vai só até a 2ª forma e devolve pro mapa
static bool demon_aberto(const Rando* g, const uint8_t* r) { return g->s.regras.fim == FIM_DEMON || (g->s.regras.fim == FIM_HEAVEN && r[0x1E52] & 1); }

static bool phalanx_entrega(uint8_t* r) {            // a crest que caiu no chão vira o item, e o Firebrand é solto pra pegar
  for(int o = OBJ_INI; o < OBJ_FIM; o += OBJ_TAM) {
    if(!r[o] || r[o + 2] != 0x87 || r[o + 3] != 5) continue;
    poe16(r + o + 2, 0x4048 | HEAVEN << 8);          // como objeto_vira_item, 82:87E9; bit 4000 = não quica
    static const uint8_t zera[9] = {0x18, 0x19, 0x1A, 0x1B, 0x05, 0x06, 0x2C, 0x2D, 0x37};
    for(int i = 0; i < 9; i++) r[o + zera[i]] = 0;
    r[o] = (uint8_t) ((r[o] & 0x80) | 1);
    marca(r, o, 0x48 | HEAVEN << 8);
    r[0x0E5C] = r[0x1001] = 0;
    r[0x09F8] = r[0x09F9] = 0;                       // o evento 04 é o que o faz andar sozinho; a câmera continua presa na arena
    return true;
  }
  return false;
}

static bool gancho_castelo(Snes* snes, uint32_t aqui) {                          // Phalanx aberto
  const Rando* g = snes->rando;
  Cpu* c = snes->cpu;
  uint8_t* r = snes->ram;
  if(aqui == 0x85B0E6) { if((c->y & 0xFF) == 2) c->y = 0; return false; }        // só o castelo à mostra: no jogo, esse caso entra direto na luta
  if(r[0x8D] != AREA_PHALANX * 2) return false;
  bool falta = !objetivo_feito(g, r);
  switch(aqui) {
    case 0xBEC895: if(falta) c->z = true; return false;                          // já falou nesta visita? Enquanto faltar, fala sempre
    case 0xBEC8BA: {                                 // X = a caixa que acabou de nascer
      if(!falta && g->s.regras.objetivo != OBJ_SORTEADOS) return false;          // cumprido: a fala do jogo
      uint32_t t = falta ? MINHA_FALTA : MEU_FEITO;
      poe16(r + c->x + 0x3B, t & 0xFFFF);
      r[c->x + 0x3D] = t >> 16;
      c->pc = 0xC8C1;
      return true;
    }
    case 0xBEC8C5:                                   // fechou a mensagem
      if(!falta || !(c->a & 0xFF)) return false;
      r[0x1E004] = 0;                                // na volta, a fala é outra
      r[RR_FIM] = EXPULSO;
      c->pc = 0xC3CD;                                // solta a câmera e sai da área
      return true;
  }
  return false;
}

static bool gancho_demon(Snes* snes, uint32_t aqui) {
  const Rando* g = snes->rando;
  Cpu* c = snes->cpu;
  uint8_t *r = snes->ram, *d = r + c->dp;
  bool na_luta = r[0x8D] == AREA_PHALANX * 2;
  switch(aqui) {
    case 0x85A17C:                                   // mapa-múndi, acabou de pôr os castelos: falta o dele. Segue na rotina de um remendo, que volta pra quem chamou
      if(r[0xF9] != 0x1C || !demon_aberto(g, r) || r[0x1E52] & 1) return false;                                       // com a 9ª crest o jogo já pôs
      c->y = 3;
      c->pc = 0xA17D;
      return true;
    case 0x85AEF5: if(demon_aberto(g, r)) c->a |= 1 << PONTO_DEMON; return false;                                     // onde dá pra pousar
    case 0x85BFDF:                                   // vista de cima: o ponto dele
      if(d[3] != PONTO_DEMON || !demon_aberto(g, r)) return false;
      c->pc = 0xBFF8;
      return true;
    case 0x80A464: case 0x8489F5: case 0xBEE3DF:     // com a 9ª crest os chefes vencidos voltariam a lutar: aqui não
      if(aqui == 0xBEE3DF) c->a &= 0xFF00;
      c->z = true;
      return false;
    case 0xBED829:                                   // até onde vai a luta: sempre as 2 primeiras formas
      if(!na_luta) return false;
      r[0x1E0D] = 2;
      c->pc = 0xD86A;
      return true;
    case 0xBEC34A:                                   // a crest dele chegou ao chão. No jogo, daqui sai o final 2
      if(!na_luta) return false;
      c->pc = 0xC359;
      r[0xAE] = 0x15;                                // sem o BG2: ele é a cortina preta com chamas que cobre a sala antes do final 2
      r[0xB6] = ha_mensagem(r) ? 5 : 0;              // e sem o azul somado ao fundo, a não ser dentro da caixa de mensagem
      if(g->s.regras.fim == FIM_HEAVEN && !(r[0x1E52] & 1)) {
        if(!r[RR_FIM] && phalanx_entrega(r)) r[RR_FIM] = ENTREGUE;
      } else if(r[RR_FIM] != ENTREGUE && ++r[RR_FIM] == ESPERA_PHALANX) c->pc = 0xC3CD;                   // nada a entregar: sai da área
      return true;
    case 0x80BB71:                                   // próxima área: depois do Phalanx vem o mapa, não a 3ª forma
      if(na_luta) c->a = (uint16_t) ((c->a & 0xFF00) | 0xF0 | PONTO_PHALANX);
      return false;
    case 0x82EA08: case 0x82EA17:                    // o item: sprite, animação, bit e mensagem
      c->a = aqui == 0x82EA08 ? 0x4D : 0x0A;
      c->pc += 6;
      return true;
    case 0x82EAA2:
      r[0x1E52] |= 1;
      c->pc += 6;
      return true;
    case 0x82EAC2:
      poe16(r + c->x + 0x3B, MEU_HEAVEN & 0xFFFF);
      r[c->x + 0x3D] = MEU_HEAVEN >> 16;
      c->pc += 6;
      return true;
  }
  return false;
}

static bool gancho_fire(Snes* snes, uint32_t aqui) {                             // seed com crest inicial: começa sem a Fire, e a Fire Crest é um item
  static const uint8_t bits[3] = {0x01, 0x04, 0x10}, armas[3] = {2, 6, 0x0A}, formas[3] = {0, 0, 6};
  const Rando* g = snes->rando;
  Cpu* c = snes->cpu;
  uint8_t *r = snes->ram, *d = r + c->dp;
  bool sem = rando_sem_fire(snes), parado = !r[0x1054] && !r[0x1002];            // parado = está com a Fire
  switch(aqui) {
    case 0x80F222:                                   // cria_tiro: A = força << 8 | tipo. Sai como quando não há vaga
      if((c->a & 0xFF) != 0x40 || !sem) return false;
      c->y = c->xf ? c->a & 0xFF : c->a;
      c->a = 0;
      c->pc = 0xF23D;
      return true;
    case 0x82EA08: case 0x82EA17:                    // sprite e animação da crest que nasce: X = subtipo
      if(c->x != 0x10) return false;
      c->a = aqui == 0x82EA08 ? 0x4F : 0;
      c->pc += 6;
      return true;
    case 0x82EAA2:
      if((c->x & 0xFF) != 0x10) return false;
      r[RR_FLAGS] |= F_FIRE;
      c->pc += 6;
      return true;
    case 0x82EAC2:                                   // X = a caixa de mensagem, Y = subtipo
      if(c->y != 0x10) return false;
      poe16(r + c->x + 0x3B, MEU_TEXTO & 0xFFFF);
      r[c->x + 0x3D] = MEU_TEXTO >> 16;
      c->pc += 6;
      return true;
    case 0x8488E8: {                                 // jogo novo: a crest inicial já escolhida, e a Earth já transformada
      int k = g->s.crest == I_BUSTER ? 0 : g->s.crest == I_CLAW ? 1 : 2;
      r[0x1E51] = bits[k];
      r[0x1E52] = 0;
      poe16(r + RR_FLAGS, 0);
      poe_crest(snes, r, formas[k], armas[k]);
      r[RR_ULTIMA] = formas[k];
      r[RR_ULTIMA + 1] = armas[k];
      c->pc += 6;
      return true;
    }
    case 0x84938A:                                   // menu, "tem o item do cursor?": 0 = Fire
      if((c->a & 0xFF) || !sem) return false;
      c->a = 0;
      c->pc = 0x93B9;
      return true;
    case 0x848FEF: {                                 // menu: o ícone da Fire faz parte do desenho fixo; cobre com o quadro vazio
      if(!sem) return false;
      uint8_t* f = r + 0x500 + r[0x81];              // fila de envio à VRAM: modo, destino, tamanho, origem
      for(int i = 0; i < 2; i++, f += 8) {
        f[0] = 0x80;
        poe16(f + 1, i ? 0x48A3 : 0x4883);
        poe16(f + 3, 4);
        poe16(f + 5, (MEU_VAZIO & 0xFFFF) + i * 4);
        poe16(f + 7, MEU_VAZIO >> 16);
      }
      r[0x81] += 0x10;
      return false;
    }
    case 0x80BB44: {                                 // o mapa é sempre com o Firebrand normal: guarda a crest (a morte já chega aqui sem ela)
      const uint8_t* de = r + RR_ULTIMA;
      r[RR_GUARDA] = parado && sem ? de[0] : r[0x1002];
      r[RR_GUARDA + 1] = (parado && sem ? de[1] : r[0x1054]) | 0x80;
      return false;
    }
    case 0x85B10A:                                   // e devolve antes de a área carregar
      if(!(r[RR_GUARDA + 1] & 0x80)) {
        if(!parado || !sem) return false;
        memcpy(r + RR_GUARDA, r + RR_ULTIMA, 2);
      }
      poe_crest(snes, r, r[RR_GUARDA], r[RR_GUARDA + 1] & 0x7F);
      r[RR_GUARDA + 1] = 0;
      return false;
    case 0x80EE27: case 0x80EE55:                    // entrada da fase: a Ground e a Tidal não têm essa animação; usam a de queda
      if(d[2] != 6 && d[2] != 2) return false;
      c->a = (uint16_t) ((c->a & 0xFF00) | 0x1C);
      c->pc += 2;
      return true;
  }
  return false;
}

static bool testa8(Cpu* c, int a, bool z, int pula) {                            // LDA + teste em 8 bits
  c->a = (uint16_t) ((c->a & 0xFF00) | a);
  c->z = z;
  c->pc += (uint16_t) pula;
  return true;
}

static bool gancho_cabecada(Snes* snes, uint32_t aqui) {                         // cabeçada só com a Skull equipada; as gárgulas também dão, com Cima
  const Rando* g = snes->rando;
  Cpu* c = snes->cpu;
  uint8_t *r = snes->ram, *d = r + c->dp;
  bool skull = r[0x1066] == SKULL, cima = r[0x91] & 8;
  int forma = r[0x1002], v;
  switch(aqui) {
    case 0x80F1B3: case 0x80F1C2: case 0x80E7FD:     // chão, ar e água: LDA $03 / AND #$04
      v = !skull ? 0 : d[3] & 4 ? 4 : r[0x91] & 8;
      return testa8(c, v, !v, 4);
    case 0x80F18C:                                   // LDA $02 / CMP #$0A: com Cima, a Ground segue o caminho da Ultimate
      return testa8(c, d[2], d[2] == 0x0A || (skull && cima), 4);
    case 0x80F1D1:                                   // voando
      if((d[3] & 4) || !skull || !cima) return false;
      c->sp += 2;                                    // não volta pra quem chamou, como em 80:F1C8
      c->pc = 0xE1A3;
      return true;
    case 0x80DA80:                                   // onde estão as animações do sprite: X = sprite * 2
      if(c->x < 0x66 * 2 || c->x > 0x68 * 2) return false;
      c->y = (uint16_t) (MINHA_ANIMA + 0x100 * (c->x / 2 - 0x66));
      c->a = MINHA_ANIMA >> 16;
      poe16(d + 0x12, c->a);
      c->pc = 0xDA96;
      return true;
    case 0x80F88D: {                                 // lista de gráficos da animação: uma palavra por passo. O jogo lê pelo banco $81, que enxerga a RAM baixa
      int k = ((c->y & 0xFF) - LISTA_NOVA) / 2;
      if((c->y & 0xFF) < LISTA_NOVA || k > 2) return false;
      memset(r + RR_LISTA, 0, 16);
      for(int i = 0; i < 5; i++) poe16(r + RR_LISTA + i * 2, gargulas[k].grafico[passo_quadro[i]]);
      poe16(d + 0x18, RR_LISTA);
      c->pc = 0xF897;
      return true;
    }
    case 0x809FC7: case 0x809FFC: return testa8(c, skull ? 4 : 0, !skull, 5);    // objeto que reage à cabeçada
    case 0x809FE2: {                                 // e a animação dela
      bool certa = forma == 2 || forma == 4 || forma == 6 ? r[0x100D] == g->animaCabecada[forma / 2 - 1] : r[0x100D] == 0x10 || r[0x100D] == 0x16;
      c->pc = certa ? 0x9FF0 : 0x9FF8;
      return true;
    }
  }
  return false;
}

// Insano: o que se quebrou é o lugar sorteado da sala? Devolve o id do item, ou 0 = o jogo segue com o drop dele
static int sala_solta(const Rando* g, uint8_t* r, int tipo, int x, int y, int registro) {
  int area = r[0x8D] / 2, k = area < 64 ? g->sala_da_area[area] : -1;
  if(k < 0 || r[RR_SALA]) return 0;                  // janela e painel de blocos: só o primeiro bloco quebrado
  const InLugar* p = &in_lugares[in_salas[k].de + g->s.sala[k]];
  if(p->tipo != tipo || (tipo == IN_EARTH ? registro != p->extra : x < p->x0 || x >= p->x1 || y < p->y0 || y >= p->y1)) return 0;
  bool vaga = false;                                 // sem vaga de objeto o item se perderia: fica pro próximo bloco
  for(int o = OBJ_INI; o < 0x12B0; o += OBJ_TAM) vaga |= !r[o];
  if(!vaga && tipo != IN_EARTH) return 0;
  r[RR_SALA] = 1;
  int id = g->drop[L_SALAS + k];
  return g->s.regras.loja ? loja_pote(r, (uint16_t) id) : id;
}

bool gancho_rando(Snes* snes) {
  const Rando* g = snes->rando;
  if(!g) return false;
  Cpu* c = snes->cpu;
  uint8_t *r = snes->ram, *d = r + c->dp;            // d = o objeto atual, nas rotinas de objeto
  uint32_t aqui = (uint32_t) c->k << 16 | c->pc;
  int lugar = -1;
  bool vira = false;
  if(aqui == 0x80BB71 && r[0x8D] == AREA_PHALANX * 2 && r[RR_FIM] == EXPULSO) { c->a = (uint16_t) ((c->a & 0xFF00) | 0xF0 | PONTO_PHALANX); return false; }
  if(g->s.regras.fim != FIM_PHALANX) switch(aqui) {
    case 0x85A17C: case 0x85AEF5: case 0x85BFDF: case 0x80A464: case 0x8489F5: case 0xBEE3DF: case 0xBED829: case 0xBEC34A: case 0x80BB71: return gancho_demon(snes, aqui);
    case 0x82EA08: case 0x82EA17: case 0x82EAA2: if((c->x & 0xFF) == HEAVEN) return gancho_demon(snes, aqui); break;
    case 0x82EAC2: if((c->y & 0xFF) == HEAVEN) return gancho_demon(snes, aqui); break;
  }
  switch(aqui) {
    case 0x85A17C: case 0x85AEF5: case 0x85BFDF: case 0x80A464: case 0x8489F5: case 0xBEE3DF: case 0xBED829: case 0xBEC34A: case 0x80BB71: return false;
    case 0x85B0E6: case 0xBEC895: case 0xBEC8BA: case 0xBEC8C5: return g->s.regras.castelo && gancho_castelo(snes, aqui);
    case 0x80F222: case 0x82EA08: case 0x82EA17: case 0x82EAA2: case 0x82EAC2: case 0x8488E8: case 0x84938A: case 0x848FEF: case 0x80BB44: case 0x85B10A: case 0x80EE27: case 0x80EE55:
      return g->fireItem && gancho_fire(snes, aqui);
    case 0x80F1B3: case 0x80F1C2: case 0x80E7FD: case 0x80F18C: case 0x80F1D1: case 0x80DA80: case 0x80F88D: case 0x809FC7: case 0x809FFC: case 0x809FE2:
      return g->s.regras.cabecada && gancho_cabecada(snes, aqui);
    case 0x82E08B: case 0x82E109: case 0x82EAB0: case 0x82C9E0: case 0x84CFC6: case 0x8493BE: case 0x849443: case 0x849452: case 0xBCAA05: case 0xBC9D79: case 0xBC9E86: case 0xBCAA94: case 0xBCAA9C:
    case 0xBCA56B: case 0xBCA656: case 0xBCA5C0: case 0xBCA69F:
      return g->s.regras.loja && gancho_loja(snes, aqui);
    // --- itens dados por código: roda antes do JSL que cria o item (cria) ou transforma o objeto nele (vira)
    case 0x8396D5: lugar = L_SOMULO; vira = true; break;
    case 0x82999B: lugar = L_HIPPO1; vira = true; break;
    case 0x83E8DA: lugar = L_BELTH; vira = true; break;
    case 0xBD85AF: lugar = L_SKULLA; break;
    case 0xBD8B9B: lugar = L_SKULLA; vira = true; break;
    case 0x83D7B9: lugar = L_HOLOTHURION; break;
    case 0x83C6D6: lugar = L_OVNUNU; break;
    case 0x82CCFF: lugar = L_FLAMELORD; break;
    case 0x82BA16: lugar = L_CRAWLER; vira = true; break;
    case 0xBEE4E8: r[RR_CRIOU] = 1; return false;    // Arma 1 e 2: o id já vem da tabela trocada
    case 0x82F00B: lugar = L_ARMA3; vira = true; break;
    case 0x85DBA9: case 0x85EF28: lugar = d[3] ? L_FLIER2 : L_FLIER1; break;
    case 0xBCA140: c->a = g->drop[L_TRIO]; return false;                         // minigame: não encerra a área
    case 0x8299A9:                                   // Hippogriff das áreas 20 (subtipo 2) e 37: só o da 20 dá o item; nenhum encerra a área
      if(r[0x1DD8] == 2) { c->a = g->drop[L_HIPPO2]; r[RR_LOC + 1] |= 0x80; }
      return false;
    case 0xBE9E35:                                   // Grewon da área 30; o da 41 continua com a recarga
      if(d[3]) return false;
      lugar = L_GREWON; vira = true; break;
    case 0xBD85B3: case 0x83D7BD: case 0x83C6DA: case 0x82CD03: case 0xBEE4EC: case 0x85DBAD: case 0x85EF2C:       // voltou do JSL: X = o objeto criado, C = achou vaga
      if(r[RR_CRIOU] && c->c) marca(r, c->x, p16(r + c->x + 2));
      r[RR_CRIOU] = 0;
      return false;
    case 0x84C4E2:                                   // pote quebrado: X = subtipo
      if((c->x & 0xFF) / 2 >= g->potes) return false;
      c->a = g->s.regras.loja ? loja_pote(r, g->pote[(c->x & 0xFF) / 2]) : g->pote[(c->x & 0xFF) / 2];
      c->z = !c->a;
      c->n = c->a >> 15;
      c->pc += 3;
      return true;
    case 0x80F59F: {                                 // cenário quebrado com a cabeçada: procura o item escondido na posição
      int id = sala_solta(g, r, IN_CABECADA, p16(d + 0x31), p16(d + 0x34) - 8, 0);         // o ponto em que a testa bate (81:B34F). O jogo olha o centro dele, e um golpe mais baixo perdia o item
      if(!id) return false;
      c->a = (uint16_t) id;
      c->pc = 0xF5C6;                                // cria o item, com "achou" na volta
      return true;
    }
    case 0x80F641: {                                 // quebrado com a Earth: X = registro da lista da área
      int id = sala_solta(g, r, IN_EARTH, 0, 0, (c->x - p16(snes->cart->rom + pos(0x81B5C3 + r[0x8D]))) / 6);
      if(!id) return false;
      c->a = (uint16_t) id;
      c->pc = 0xF64D;
      return true;
    }
    case 0xBEFA03: if(c->x == 0x1257) c->x = (uint16_t) g->subSino; return false;

    // --- o item não encerra mais a área
    case 0x82EB28: c->pc += 2; return true;          // HP de chefe = HP comum
    case 0x82EB7F:                                   // crest pega: sem a caixa de mensagem na tela, some e devolve o controle
      if(ha_mensagem(r)) { c->pc = 0xEB85; return true; }
      r[0x0E5C] = 0;
      c->pc = 0x8752;
      return true;
    case 0x828B4D: r[RR_SALA] = r[RR_FIM] = 0; poe16(r + RR_DROP, 0); poe16(r + RR_DROP_TEMPO, 0); return false;           // carga de área
    case 0x82EA22: {                                 // crest que ele já tem não nasce de novo
      int sub = d[3] & 0x3F;
      bool tem = sub == 0x10 ? r[RR_FLAGS] & F_FIRE : sub == HEAVEN ? r[0x1E52] & 1 : p16(r + 0x1E51) & p16(snes->cart->rom + pos(0x81D730 + sub));
      c->pc = tem ? 0x8752 : 0xEA60;
      return true;
    }

    // --- desenho dos itens fora do lugar: A = entrada de sprite, e segue no STA $08
    case 0x82E086: case 0x82E09B: case 0x82EA0F: {   // talismã; vellum e potion; crest
      int e = item_desenha(g, r, aqui == 0x82E086 ? 0x2E : aqui == 0x82E09B ? 0x2D : 0x48, d[3]);
      if(!e) return false;
      c->a = (uint16_t) e;
      c->pc = aqui == 0x82EA0F ? 0xEA15 : 0xE09E;
      return true;
    }
    case 0x808A1F: memset(r + RG_MARCA, 0, 128); return false;                   // lista de sprites limpa
    case 0x80F7B1: {                                 // um pedaço de sprite entra na lista: X = de que quadro ele veio, em $7F:1000
      int k = c->x + 0x11000 - RG_QUADROS;
      r[RG_MARCA + (c->y >> 2 & 127)] = k >= 0 && k < GFX_POR_AREA * 128 ? r[RG_DONO + k / 128] : 0;
      return false;
    }
    case 0x808418: memcpy(r + RG_TELA, r + RG_MARCA, 128); return false;          // a NMI manda a lista pro vídeo

    // --- caixa de mensagem: devolve a janela de cor ao fechar, e não mexe nas contas de cor da área (senão a água some)
    case 0xBEDC77:
      r[RG_CAIXA + 1] = r[0xB2];
      r[RG_CAIXA + 2] = r[0xB3];
      r[RG_CAIXA + 3] = r[0x0E5B];
      r[RG_CAIXA] = 0xA5;
      return false;
    case 0xBEDC88: case 0xBEDC8D:
      if(!(r[RG_CAIXA + 2] & 0x3F)) return false;
      c->pc = aqui == 0xBEDC88 ? 0xDC8D : 0xDC9C;
      return true;
    case 0xBEDE92:
      if(r[RG_CAIXA] == 0xA5) {
        r[0xB2] = r[RG_CAIXA + 1];
        r[0xB3] = r[RG_CAIXA + 2];
        r[0x0E5B] = r[RG_CAIXA + 3];
        r[RG_CAIXA] = 0;
      }
      return false;

    // --- progresso pelo lugar
    case 0x80A483: {                                 // portão de chefe: A = máscara do item
      if(!(p16(r + RR_LOC) & rando_loc(r[0x8D] / 2)) && !(r[0x8D] == 2 && hippo1_pula(g, r))) c->a = 0;
      c->z = !c->a;
      c->pc += 3;
      return true;
    }
    case 0x85A1EE: {                                 // mapa-múndi: Y diz quais fases aparecem
      int y = p16(r + 0x1E51) & 0x100 ? 3 : g->s.regras.castelo || objetivo_feito(g, r) ? 0 : 1;        // 0 = com o castelo, 1 = fases 1 a 6
      if(g->s.regras.faseVanilla && y != 3 && (p16(r + RR_LOC) & LOC_FASES56) != LOC_FASES56) y = g->s.regras.castelo ? 2 : 0xFF;                // só as fases 1 a 4; 2 = e o castelo
      c->y = (uint16_t) y;
      c->mf = false;
      c->pc = 0xA21A;
      return true;
    }
    case 0x848906: {                                 // jogo novo
      bool pulo = g->s.regras.puloSomulo;
      poe16(r + RR_LOJA, 0);
      poe16(r + RR_LOC, pulo ? LOC_SOMULO : 0);
      if(pulo) {
        r[RR_FLAGS] |= F_SOMULO;
        poe16(r + RR_SOMULO, 0);
        r[0x8D] = 1 * 2;                             // direto na área 1, como quem vem da 17
        r[0x0E56] = 17 * 2;
      }
      return false;
    }
    case 0x84C17F:                                   // senha: ela não guarda o progresso do randomizer
      poe16(r + RR_LOC, 0);
      if(g->s.regras.puloSomulo) r[RR_FLAGS] &= ~F_SOMULO;
      return false;
    case 0x849902:                                   // abertura do Hippogriff 1
      if(g->s.regras.cabecada || g->s.crest == I_EARTH) { bool passa = r[RR_LOC] & 1 || hippo1_pula(g, r); return testa8(c, passa, !passa, 5); }
      return responde(c, r, 0x0001, 5);
    case 0x8489F7: return responde(c, r, 0x1000, 5);             // área 8 sem o Ovnunu
    case 0x848A18: return responde(c, r, 0x0100, 5);             // área 27 sem o Crawler
    case 0x848564: return responde(c, r, 0x0002, 5);             // Arma 1
    case 0xBEE3E1: {                                 // cada Arma olha o próprio lugar
      int loc = d[3] < 2 ? 0x0002 : d[3] == 2 ? 0x0040 : 0x0400;
      responde(c, r, (uint16_t) loc, 5);
      c->a &= 0xFF00 | (loc > 0xFF ? loc >> 8 : loc);
      return true;
    }
    case 0xBCAAEC:                                   // Trio the Pago
      c->a = p16(r + RR_LOC);
      c->z = !(c->a & 0x2000);
      c->pc += 6;
      return true;
    case 0x84996F:                                   // arena do Crawler: vencido = A com o bit 40 e Z ligado
      c->a = p16(r + RR_LOC) & 0x0100 ? 0x40 : 0;
      c->z = true;
      c->pc += 6;
      return true;
  }
  if(c->k == 0xBE && lugar < 0) {                    // roteiro de entrada das fases: LDA $1E5x / BIT #máscara
    const uint8_t* rom = snes->cart->rom + pos(aqui);
    return responde(c, r, loc_do_item(rom[1] << 8 | rom[4]), 5);
  }
  if(lugar < 0) return false;
  c->a = g->drop[lugar];
  if(vira) marca(r, c->dp, c->a);
  else r[RR_CRIOU] = 1;
  return false;
}

// Select tira metade da vida, e com 1 de vida mata: pra sair de onde ficou preso
static void select_machuca(uint8_t* r) {
  int antes = r[RR_SELECT], e = r[0x1005];
  r[RR_SELECT] = r[0x91] & 0x20;
  if(!r[RR_SELECT] || antes || !r[0x1000] || r[0x103C] || !(e == 2 || e == 4 || e == 6 || e == 0x14)) return;
  poe16(r + 0x1061, p16(r + 0x1061) >> 1 & 0xFF00);
  r[0x1067] = 0;
  r[0x1005] = 0x0C;                                  // tomou dano
}

static bool somulo_entrega(Snes* snes) {             // Skip Somulo: o item dele aparece em cima do Firebrand, na área 1
  uint8_t* r = snes->ram;
  Cpu* c = snes->cpu;
  if(!(r[RR_FLAGS] & F_SOMULO) || r[0x8D] != 2 || !r[0x1000]) return false;
  int n = p16(r + RR_SOMULO) + 1;
  poe16(r + RR_SOMULO, n);
  if(n < ESPERA_SOMULO) return false;
  r[RR_FLAGS] &= ~F_SOMULO;
  r[QS_PASSO] = QS_TROCOU;                           // na volta a este ponto, não olha a crest de novo
  static const uint8_t volta[3] = {0x82, (0x86A7 - 1) >> 8, (0x86A7 - 1) & 0xFF};              // cria_drop, e volta pra este mesmo ponto
  for(int i = 0; i < 3; i++) r[c->sp--] = volta[i];
  c->dp = 0x1000;
  c->a = snes->rando->drop[L_SOMULO];
  c->pc = 0x877B;
  return true;
}

// Crest inicial: já em controle, devolve a crest de antes do mapa que tenha ficado pendente, ou tira a Fire de quem não tem a Fire Crest
static int crest_certa(Snes* snes) {           // a arma pra onde trocar, ou -1
  uint8_t* r = snes->ram;
  int e = r[0x1005], arma = r[0x1054] / 2;
  if(!snes->rando->fireItem || !r[0x1000] || !(e == 2 || e == 4 || e == 6 || e == 8 || e == 0x14)) return -1;
  bool errada = !r[0x1054] && !r[0x1002] && rando_sem_fire(snes);
  if(!errada) { r[RR_ULTIMA] = r[0x1002]; r[RR_ULTIMA + 1] = r[0x1054]; }
  if(r[RR_GUARDA + 1] & 0x80) {
    int volta = (r[RR_GUARDA + 1] & 0x7F) / 2;
    r[RR_GUARDA + 1] = 0;
    return volta == arma || volta > 9 ? -1 : volta;
  }
  for(int a = 1; errada && a < 9; a++) if(r[0x1E51] >> (a - 1) & 1) return a;
  return -1;
}

bool rando_fim_dos_objetos(Snes* snes, bool trocou) {
  if(!snes->rando) return false;
  uint8_t* r = snes->ram;
  Cpu* c = snes->cpu;
  select_machuca(r);
  int troca_pra = trocou ? -1 : crest_certa(snes);
  if(troca_pra >= 0) return crest_troca(snes, troca_pra);
  if(snes->rando->s.regras.puloSomulo && somulo_entrega(snes)) return true;
  int obj = p16(r + RR_DROP);
  if(!obj || (r[obj] && (p16(r + obj + 2) & 0xBFFF) == p16(r + RR_DROP_ID))) return false;      // sem drop, ou ele ainda está lá
  if(ha_mensagem(r)) { poe16(r + RR_DROP_TEMPO, 0); return false; }
  int t = p16(r + RR_DROP_TEMPO) + 1;
  poe16(r + RR_DROP_TEMPO, t);
  if(t < ESPERA_FIM) return false;
  poe16(r + RR_LOC, p16(r + RR_LOC) | rando_loc(r[0x8D] / 2));
  poe16(r + RR_DROP, 0);
  poe16(r + RR_DROP_TEMPO, 0);
  c->dp = 0;                                         // saida_de_area
  c->mf = c->xf = true;
  c->x &= 0xFF;
  c->y &= 0xFF;
  c->k = 0x80;
  c->pc = 0xBB58;
  return true;
}
