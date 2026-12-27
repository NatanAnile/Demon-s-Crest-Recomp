// Shopsanity: os 5 spells e as 5 poções das lojas são itens da seed, e cada loja do mapa vende um item sorteado. Os mesmos pontos do DCOR (shop_items, em insanity_rom.py).
// $1FAC (RR_LOJA): 1 bit por spell ou poção achado, na ordem do id do jogo, e 2 bits de "comprado" nas lojas do mapa.
#include "rando.h"
#include "rando_dados.h"
#include <stdio.h>
#include <string.h>

enum { COMPROU_SPELLS = 0x0400, COMPROU_POCOES = 0x0800, POTE_VAZIO = 0x3F2D, PRIMEIRO = 0x20, DINHEIRO = 0x1063, TETO = 9999 };     // POTE_VAZIO: item que se apaga ao nascer
enum { TAB_MENSAGENS = 0x818A43, M_POCAO_CARA = 0x1F, M_SPELL_CARO = 0x0D, M_SPELLS = 0x0B, M_POCOES = 0x15 };
enum { M_DESCREVE, M_SEM_ONDE_POR = 2, M_ESGOTADO = 4, M_NAO_ACHOU = 6 };      // + 0 spells, 1 poções
static const uint8_t mensagem[8] = {0x4A, 0x49, 0x4C, 0x4B, 0x4E, 0x4D, 0x4F, 0x50};                       // entradas da tabela de mensagens que o jogo não usa
enum { P_NADA, P_CRIA, P_ACABA, P_CARO, P_SEM_ONDE_POR };                       // passos da compra: cada um chama uma rotina do jogo e volta pro mesmo endereço

static uint32_t pos(uint32_t a) { return (a >> 16 & 0x7F) * 0x8000 + (a & 0x7FFF); }
static uint16_t p16(const uint8_t* p) { return (uint16_t) (p[0] | p[1] << 8); }
static void poe16(uint8_t* p, int v) { p[0] = (uint8_t) v; p[1] = (uint8_t) (v >> 8); }

// --- os textos do vendedor: 86 = começo, 01 = outra linha, 02 xx = cor, 03 16 05 = espera o botão, 80 xx = segue na mensagem xx, 04 ou 05 = fim ------------------

typedef struct { uint8_t b[256]; int n; } Texto;
static void bota(Texto* t, const void* d, int n) { if(t->n + n <= (int) sizeof t->b) memcpy(t->b + t->n, d, n); t->n += n; }
static void letras(Texto* t, const char* s) {
  for(; *s; s++) { uint8_t c = (uint8_t) (*s == '\'' ? '[' : *s == '.' ? ']' : *s == ',' ? '\\' : *s); bota(t, &c, 1); }
}
static void fala(Texto* t, const char* l1, const char* l2, int volta) {
  bota(t, "\x86\x02\x38\x00", 4);
  letras(t, l1);
  bota(t, "\x01", 1);
  letras(t, l2);
  bota(t, "\x03\x16\x05\x80", 4);
  bota(t, &(uint8_t) {(uint8_t) volta}, 1);
}

typedef struct { int usado[3]; } Vago;               // três pedaços de 256 bytes sem uso no banco $85
static bool guarda(Rando* r, const uint8_t* rom, Vago* v, int qual, const Texto* t) {
  static const uint32_t onde[3] = {0x85FB00, 0x85FD00, 0x85FF00};
  for(int i = 0; i < 3; i++) {
    if(v->usado[i] + t->n > 256) continue;
    uint32_t end = onde[i] + v->usado[i], tab = pos(TAB_MENSAGENS) + 2 * qual;
    v->usado[i] += t->n;
    return rando_escreve(r, rom, end, t->b, t->n) && rando_troca(r, rom, tab, end & 0xFFFF, p16(rom + tab));
  }
  return false;
}

static bool lista(const uint8_t* rom, int qual, const char* nome, int preco, Texto* t) {      // a lista do jogo, com o item no lugar da linha vazia antes do EXIT
  static const uint8_t vazia[8] = {1, 1, 2, 0x38, 'E', 'X', 'I', 'T'};
  const uint8_t* d = rom + pos(0x850000 | p16(rom + pos(TAB_MENSAGENS) + 2 * qual));
  char fim[24];
  snprintf(fim, sizeof fim, "%*s%d G.P.", 12 - (int) strlen(nome) - snprintf(NULL, 0, "%d", preco), "", preco);
  for(int i = 0; i < 256; i++) {
    if(!memcmp(d + i, vazia, sizeof vazia)) {
      bota(t, "\x01\x02\x3C", 3);
      letras(t, nome);
      bota(t, "\x02\x28", 2);
      letras(t, fim);
      bota(t, vazia + 1, 7);
      i += 7;
      continue;
    }
    bota(t, d + i, 1);
    if(d[i] == 4 || d[i] == 5) return t->n <= 256;
  }
  return false;
}

bool loja_monta(Rando* r, const uint8_t* rom) {
  static const uint8_t volta[2] = {M_SPELLS, M_POCOES}, da_lista[2] = {0x0F, 0x16};
  Texto listas[2] = {0}, t;
  Vago v = {0};
  const char* nome[2];
  for(int k = 0; k < 2; k++) {
    nome[k] = nome_loja[r->s.item[N_LUGARES + k]];
    if(!*nome[k] || !lista(rom, da_lista[k], nome[k], r->s.preco[k], &listas[k])) return false;
  }
  int maior = listas[1].n > listas[0].n;
  for(int i = 0; i < 2; i++) { int k = i ^ maior; if(!guarda(r, rom, &v, da_lista[k], &listas[k])) return false; }
  static const uint8_t ordem[4] = {M_NAO_ACHOU, M_ESGOTADO, M_SEM_ONDE_POR, M_DESCREVE};
  for(int i = 0; i < 4; i++) for(int k = 0; k < 2; k++) {
    char s[40];
    t.n = 0;
    switch(ordem[i]) {
      case M_NAO_ACHOU: fala(&t, "YOU HAVEN'T FOUND", "THIS ITEM YET.", volta[k]); break;
      case M_ESGOTADO: fala(&t, "SORRY, THAT ITEM", "IS SOLD OUT.", volta[k]); break;
      case M_SEM_ONDE_POR: fala(&t, k ? "YOU NEED AN URN" : "YOU NEED A VELLUM", k ? "TO BUY POTIONS." : "TO BUY SPELLS.", volta[k]); break;
      default:
        bota(&t, "\x86\x02\x3C\x02", 4);
        snprintf(s, sizeof s, " %-7s", nome[k]);
        letras(&t, s);
        bota(&t, "\x02\x28", 2);
        snprintf(s, sizeof s, "%d G.P.", r->s.preco[k]);
        letras(&t, s);
        bota(&t, "\x01\x02\x38", 3);
        letras(&t, "WILL YOU BUY THIS");
        bota(&t, "\x01", 1);
        letras(&t, "ITEM?");
        bota(&t, k ? "\x05" : "\x04", 1);
    }
    if(!guarda(r, rom, &v, mensagem[ordem[i] + k], &t)) return false;
  }
  return rando_escreve(r, rom, 0x81E708, &(uint8_t) {1}, 1);                     // o cursor para também na posição que era vazia
}

// --- em jogo ------------------------------------------------------------------------------------------------------------------------------------------

static bool achado(const uint8_t* r, int qual) { return p16(r + RR_LOJA) >> qual & 1; }

uint16_t loja_pote(const uint8_t* r, uint16_t id) {  // o que sai do pote: nada, se o spell ou a poção já foi achado. Sem objeto nenhum, ele quebraria sem parar
  int sub = id >> 8 & 0x3F;
  return !id || ((id & 0xFF) == 0x2D && sub >= PRIMEIRO && achado(r, sub - PRIMEIRO)) ? POTE_VAZIO : id;
}

static void guarda_no_frasco(uint8_t* r, int qual) { // no primeiro vellum (ou frasco) vazio, se houver
  bool pocao = qual >= 5;
  for(int i = 0; i < 5; i++) {
    uint8_t* v = r + (pocao ? 0x1E35 : 0x1E30) + i;
    if(!(p16(r + 0x1E52) & (pocao ? 0x40 : 0x02) << i)) return;                  // esse ele não tem
    if(!*v) { *v = (uint8_t) ((qual + 1) * 2); return; }
  }
}

static bool na_vaga(const uint8_t* r, const uint8_t* d) { return r[0x1DFF] == 4 && !(d[3] & 0x0F); }         // o cursor está no item sorteado das lojas do mapa

static bool chama(Snes* snes, uint32_t rotina, uint32_t volta, int passo, int a, bool m16) {
  Cpu* c = snes->cpu;
  const uint8_t p[3] = {(uint8_t) (volta >> 16), (uint8_t) ((volta - 1) >> 8), (uint8_t) (volta - 1)};
  for(int i = 0; i < 3; i++) snes->ram[c->sp--] = p[i];
  snes->ram[RR_LOJA_PASSO] = (uint8_t) passo;
  c->mf = c->xf = !m16;
  c->a = (uint16_t) a;
  c->k = (uint8_t) (rotina >> 16);
  c->pc = (uint16_t) rotina;
  return true;
}

static bool diz(Cpu* c, uint8_t* r, int k, int msg) {        // o caminho do "sem dinheiro" do jogo: mostra e volta pra lista
  r[RR_LOJA_PASSO] = P_NADA;
  c->mf = c->xf = true;
  c->x &= 0xFF;
  c->y &= 0xFF;
  c->a = (uint16_t) msg;
  c->pc = k ? 0xA711 : 0xA634;
  return true;
}

static bool compra(Snes* snes, uint32_t aqui, int k) {       // o SIM: k = 0 spells, 1 poções
  static const uint8_t volta[2] = {M_SPELLS, M_POCOES}, caro[2] = {M_SPELL_CARO, M_POCAO_CARA};
  Cpu* c = snes->cpu;
  uint8_t *r = snes->ram, *d = r + c->dp;
  switch(r[RR_LOJA_PASSO]) {
    case P_CRIA: return chama(snes, 0x82877B, aqui, P_ACABA, snes->rando->s.id[N_LUGARES + k], true);         // cria_drop: nasce no vendedor...
    case P_ACABA:
      if(c->c) { memcpy(r + c->x + 0x31, r + 0x1031, 2); memcpy(r + c->x + 0x34, r + 0x1034, 2); }             // ...e vai pra cima do Firebrand
      return diz(c, r, k, volta[k]);
    case P_CARO: return diz(c, r, k, caro[k]);
    case P_SEM_ONDE_POR: return diz(c, r, k, mensagem[M_SEM_ONDE_POR + k]);
  }
  if(na_vaga(r, d)) {
    int resta = p16(r + DINHEIRO) - snes->rando->s.preco[k];
    if(resta < 0) return chama(snes, 0x80BD51, aqui, P_CARO, 0x1B, false);
    poe16(r + DINHEIRO, resta);
    poe16(r + RR_LOJA, p16(r + RR_LOJA) | (k ? COMPROU_POCOES : COMPROU_SPELLS));
    return chama(snes, 0x80BD51, aqui, P_CRIA, 0x50, false);
  }
  if(k ? d[0x46] & 1 : r[0x1E52] & 2) return false;  // tem pelo menos um frasco ou vellum: a compra do jogo
  return chama(snes, 0x80BD51, aqui, P_SEM_ONDE_POR, 0x1B, false);
}

static bool escolhe(Snes* snes, int k) {             // linha escolhida na lista: k = 0 spells, 1 poções
  Cpu* c = snes->cpu;
  uint8_t *r = snes->ram, *d = r + c->dp;
  if(!(snes->cart->rom[pos(k ? 0x81E6EB : 0x81E6E5) + (c->x & 0xFF)] & 0x80)) return false;
  if(na_vaga(r, d)) {
    if(p16(r + RR_LOJA) & (k ? COMPROU_POCOES : COMPROU_SPELLS)) return diz(c, r, k, mensagem[M_ESGOTADO + k]);
    d[0x43] = mensagem[M_DESCREVE + k];
    d[0x45] = 0;
    c->pc = k ? 0xA665 : 0xA57A;
    return true;
  }
  if(!r[RR_LOJA_FALTA]) return false;                // EXIT
  r[RR_LOJA_FALTA] = 0;
  return diz(c, r, k, mensagem[M_NAO_ACHOU + k]);
}

static bool trancado(Snes* snes, int k) {            // posição do cursor -> qual spell ou poção; 5 = nenhum
  Cpu* c = snes->cpu;
  uint8_t* r = snes->ram;
  const uint8_t* rom = snes->cart->rom;
  int v = rom[pos(k ? 0x81E6C7 : 0x81E6B5) + (c->x & 0xFF)];
  r[RR_LOJA_FALTA] = v < 5 && !achado(r, rom[pos(k ? 0x81E692 : 0x81E68D) + v] / 2 - 1);
  if(!r[RR_LOJA_FALTA]) return false;
  c->a = 1;
  c->x = 5;
  c->pc += 4;
  return true;
}

static int dinheiro(uint8_t* r, uint8_t* p, int vazio) {     // 4 algarismos na lista de tiles; sem zeros à esquerda
  int v = p16(r + DINHEIRO) & 0x3FFF, ja = 0;
  for(int i = 0, u = 1000; i < 4; i++, u /= 10) {
    int n = v / u % 10;
    ja |= n || i == 3;
    poe16(p + i * 2, ja ? 0x2030 + n : vazio);
  }
  return 8;
}

bool gancho_loja(Snes* snes, uint32_t aqui) {
  Cpu* c = snes->cpu;
  uint8_t *r = snes->ram, *d = r + c->dp;
  int sub = d[3] & 0x3F;
  switch(aqui) {
    case 0x82E08B:                                   // vellum, poção, spell... nasce: o que ele já tem some na hora
      if(sub < PRIMEIRO) return false;
      c->x = (uint16_t) sub;
      c->pc = sub == POTE_VAZIO >> 8 || achado(r, sub - PRIMEIRO) ? 0xE0C3 : 0xE099;
      return true;
    case 0x82E109:                                   // pegou
      if(sub < PRIMEIRO) return false;
      poe16(r + RR_LOJA, p16(r + RR_LOJA) | 1 << (sub - PRIMEIRO));
      guarda_no_frasco(r, sub - PRIMEIRO);
      c->pc = 0x8752;
      return true;
    case 0x82EAB0:                                   // crest comprada: a caixa de mensagem apagaria a janela da loja
      if(r[0x8D] != 49 * 2 && r[0x8D] != 55 * 2) return false;
      c->c = false;
      c->pc = 0xEAB4;
      return true;
    case 0x82C9E0: case 0x84CFC6:                    // dinheiro: o teto sobe de 999 pra 9999
      if(c->a > TETO) c->a = TETO;
      c->pc = aqui == 0x82C9E0 ? 0xC9E8 : 0xCFCE;
      return true;
    case 0x8493BE:                                   // menu de pausa: 4 algarismos, um tile mais à esquerda
      dinheiro(r, r + 0x1B000 + p16(r + 0x8A), 0);
      c->pc = 0x941E;
      return true;
    case 0x849443: c->a = 0x5A15; c->pc += 3; return true;
    case 0x849452: c->a = 8; c->pc += 3; return true;
    case 0xBCAA05: {                                 // e na loja
      static const uint8_t gp[4] = {0x47, 0x5D, 0x50, 0x5D};
      uint8_t* p = r + 0x1B800 + 0x1C4;
      p += dinheiro(r, p, 0x2020);
      for(int i = 0; i < 4; i++) poe16(p + i * 2, 0x2000 | gp[i]);
      c->pc = 0xAA8E;
      return true;
    }
    case 0xBC9D79: case 0xBC9E86: c->pc += 5; return true;       // entra na loja mesmo sem vellum ou frasco vazio
    case 0xBCAA94: case 0xBCAA9C: return trancado(snes, aqui == 0xBCAA9C);
    case 0xBCA56B: case 0xBCA656: return escolhe(snes, aqui == 0xBCA656);
    case 0xBCA5C0: case 0xBCA69F: return compra(snes, aqui, aqui == 0xBCA69F);
  }
  return false;
}
