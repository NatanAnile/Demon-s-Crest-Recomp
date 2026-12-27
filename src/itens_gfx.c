// Planejamento da VRAM e da paleta de cada item fora do lugar (ver itens_gfx.h). Tudo sai da ROM da pessoa, na hora; aqui só há endereços e medidas.
// É o plan_all do insanity_gfx.py do DCOR, com as mesmas escolhas na mesma ordem. Conferir com recomp.py sorteio.
#include "itens_gfx.h"
#include "sorteio_dados.h"
#include "insano_dados.h"
#include <string.h>

enum { N_AREAS_JOGO = 116, POR_AREA = GFX_POR_AREA, N_TILES = 0x240, MAX_LISTA = 64, TAM_ROM = 0x200000 };
enum { DIR_TILES = 0x98D000, TAB_TILES = 0xBD9953, TAB_SPRITES = 0x81AE11, TAB_OPCOES = 0x81AD9D, OP_MEIO = 0x80BFB5, OP_TRECHOS = 0x80C11B, TAB_PALETAS = 0x818479, PALETAS = 0x999100 };
static const uint8_t* rom;

static uint8_t u8(uint32_t a) {
  uint32_t o = (a >> 16 & 0x7F) * 0x8000 + ((a - 0x8000) & 0xFFFF);
  return o < TAM_ROM ? rom[o] : 0;
}
static uint16_t u16(uint32_t a) {
  uint32_t o = (a >> 16 & 0x7F) * 0x8000 + ((a - 0x8000) & 0xFFFF);
  return o + 1 < TAM_ROM ? rom[o] | rom[o + 1] << 8 : 0;
}

typedef struct { uint32_t banco, y; bool fim; } Fluxo;           // leitura seguida, passando de um banco pro outro como o jogo
static uint8_t le(Fluxo* f) {
  if((f->banco & 0x7F) >= 0x40) f->fim = true;
  uint8_t b = f->fim ? 0 : u8(f->banco << 16 | f->y);
  f->y = (f->y + 1) & 0xFFFF;
  if(!f->y) { f->banco++; f->y = 0x8000; }
  return b;
}

// --- listas de cada área -------------------------------------------------------------------------------------------------------------------------------

typedef struct { uint8_t sprite, paleta; } Sprite;
typedef struct { uint16_t tiles, base; bool meio; bool principal; } Lugar;
typedef struct {
  int nt, ns, nfixos, nmeio, nl, ultimo;             // ultimo = primeiro tile depois do último ocupado
  uint16_t tiles[MAX_LISTA], fixos[MAX_LISTA], meio[MAX_LISTA];
  Sprite sprites[MAX_LISTA];
  Lugar lugares[MAX_LISTA * 4];
  int16_t antes[16], depois[16], chefe[16];          // paleta de cada slot, -1 = nenhuma: ao entrar, depois do meio da fase, e só a parte que o meio troca
  uint8_t opcoes;
} Area;
static Area areas[N_AREAS_JOGO];
static uint8_t bits_sprite[256];                     // slots de paleta que os pedaços de cada sprite somam (um bit por valor)
static int paleta_item[4];                           // a que o jogo mais usa pra cada sprite de item (4D a 50)

typedef struct { uint32_t s, a0; } Vaga;             // o empacotamento da VRAM de sprites do jogo (80:C2AF)
static uint16_t vaga_base(const Vaga* v) { return (uint16_t) (((v->s & 0x3FFF) >> 5) + v->a0); }
static void vaga_poe(Vaga* v, uint16_t tiles) {
  for(int i = u8(DIR_TILES + tiles + 3); i; i--) { v->s += 0x40; if(v->s & 0x200) v->s += 0x200; }
}
static Vaga vaga_nova(uint8_t opcoes) {
  static const struct { uint8_t bit; uint32_t lista; } fixos[3] = {{8, 0xBD8480}, {2, 0xBD8484}, {4, 0xBD8488}};
  Vaga v = {0x8000, opcoes & 1 ? 0x60 : 0};
  for(int i = 0; i < 3; i++) if(opcoes & fixos[i].bit) vaga_poe(&v, u16(fixos[i].lista));
  return v;
}

static void le_quadro_bits(int sprite) {             // todos os pedaços de todos os quadros do sprite
  uint32_t e = 0x8B8000 + sprite * 3, y = u16(e) + 0x8000, c = y > 0xFFFF;
  y &= 0xFFFF;
  if(c) y |= 0x8000;
  Fluxo f = {0x8B + u8(e + 2) + c, y};
  int n = le(&f), bits = 0;
  for(int i = 0; i < 2 * n; i++) le(&f);
  for(int i = 0; i < n && !f.fim; i++) for(int k = le(&f); k && !f.fim; k--) {
    le(&f); le(&f); le(&f); le(&f);
    bits |= 1 << (le(&f) >> 1 & 7);
  }
  bits_sprite[sprite] = (uint8_t) (f.fim ? 1 : bits);
}

static void le_area(int n) {
  Area* a = &areas[n];
  memset(a, 0, sizeof *a);
  a->opcoes = u8(TAB_OPCOES + n);
  for(uint32_t p = 0xBD0000 | u16(TAB_TILES + n * 2); u16(p) != 0xFFFF && a->nt < MAX_LISTA; p += 2) a->tiles[a->nt++] = u16(p);
  for(uint32_t p = 0x810000 | u16(TAB_SPRITES + n * 2); u8(p) && a->ns < MAX_LISTA; p += 2) a->sprites[a->ns++] = (Sprite) {u8(p), u8(p + 1)};
  memset(a->antes, -1, sizeof a->antes);
  memset(a->chefe, -1, sizeof a->chefe);
  int s = 1;
  for(uint32_t p = 0x810000 | u16(TAB_PALETAS + n * 2); u16(p) && s < 16; p += 2) a->antes[s++] = u16(p) / 32;
  uint32_t p = 0xBD0000 | u16((0xBD0000 | u16(OP_MEIO)) + n * 2);                // troca do meio da fase (chefe)
  if(u8(p)) {
    p += 3;
    for(; u8(p) >= 0x10; p += 2) if(a->nfixos < MAX_LISTA) a->fixos[a->nfixos++] = u8(p) * 16;
    if(u8(p++)) { for(; u16(p); p += 2) if(a->nmeio < MAX_LISTA) a->meio[a->nmeio++] = u16(p); p += 2; }
    for(int i = u8(p), k = 0; k < i; k++) a->chefe[u8(p + 2 + 2 * k) / 0x20] = u8(p + 1 + 2 * k);
  }
  for(int i = 0; i < 16; i++) a->depois[i] = a->chefe[i] >= 0 ? a->chefe[i] : a->antes[i];

  Vaga v = vaga_nova(a->opcoes), m = v, inicio = v;
#define OCUPA(vaga, t, do_meio, da_lista) (a->nl < MAX_LISTA * 4 ? (void) (a->lugares[a->nl++] = (Lugar) {t, vaga_base(&vaga), do_meio, da_lista}) : (void) 0, vaga_poe(&vaga, t))
  for(int i = 0; i < a->nt; i++) OCUPA(v, a->tiles[i], false, true);
  for(int i = 0; i < a->nmeio; i++) OCUPA(m, a->meio[i], true, false);
  a->ultimo = vaga_base(&v);
  uint16_t fim = a->nmeio ? vaga_base(&m) : vaga_base(&inicio);
  if(fim > a->ultimo) a->ultimo = fim;
  uint32_t q = 0xBD0000 | u16((0xBD0000 | u16(OP_TRECHOS)) + n * 2);             // gráficos trocados por trecho da área
  int c = u8(q), por = u8(q + 1);
  q += 2 + 9 * c;
  if(c) for(int volta = 0; volta <= c; volta++, q += 4 * por) {
    Vaga t = vaga_nova(a->opcoes);
    for(int i = 0; i < a->nt; i++) vaga_poe(&t, a->tiles[i]);
    for(int i = 0; i < por; i++) OCUPA(t, u16(q + 4 * i), false, false);
    fim = vaga_base(&t);
    if(fim > a->ultimo) a->ultimo = fim;
  }
}

static bool paleta_de_item(int p) { return p >= 0x45 && p <= 0x48; }

static void prepara(const uint8_t* r) {
  static bool pronto;
  rom = r;
  if(pronto) return;
  pronto = true;
  for(int i = 0; i < 256; i++) le_quadro_bits(i);
  for(int i = 0; i < N_AREAS_JOGO; i++) le_area(i);
  for(int i = 0; i < 4; i++) {
    int vezes[256] = {0}, ordem[256], n = 0, melhor = -1;                        // empate: a que aparece primeiro
    for(int k = 0; k < N_AREAS_JOGO; k++) for(int j = 0; j < areas[k].ns; j++) if(areas[k].sprites[j].sprite == 0x4D + i) {
      int slot = areas[k].sprites[j].paleta / 2, p = slot > 15 ? -1 : (j < areas[k].nt ? areas[k].antes : areas[k].depois)[slot];
      if(p >= 0 && p < 256 && !vezes[p]++) ordem[n++] = p;
    }
    for(int k = 0; k < n; k++) if(paleta_de_item(ordem[k]) && (melhor < 0 || vezes[ordem[k]] > vezes[melhor])) melhor = ordem[k];
    paleta_item[i] = melhor < 0 ? 0x45 : melhor;
  }
}

// --- desenho dos itens ------------------------------------------------------------------------------------------------------------------------------------

typedef struct { int8_t lugar[3]; uint8_t tile, atributo; } Pedaco;
typedef struct { int n; Pedaco v[32]; } Quadro;

static void le_quadro(int sprite, int qual, Quadro* q) {
  uint32_t e = 0x8B8000 + sprite * 3, y = u16(e) + 0x8000, c = y > 0xFFFF;
  y &= 0xFFFF;
  if(c) y |= 0x8000;
  Fluxo f = {0x8B + u8(e + 2) + c, y};
  int n = le(&f);
  for(int i = 0; i < 2 * n; i++) le(&f);
  for(int i = 0; i <= qual && i < n; i++) {
    q->n = 0;
    for(int k = le(&f); k; k--) {
      Pedaco p;
      for(int j = 0; j < 3; j++) p.lugar[j] = (int8_t) le(&f);
      p.tile = le(&f);
      p.atributo = le(&f);
      if(q->n < 32) q->v[q->n++] = p;
    }
  }
}

static int unidade(int tile) { return tile / 32 * 8 + tile % 16 / 2; }

static int conta_unidades(const Quadro* q, int n) {
  uint8_t foi[256] = {0};
  int c = 0;
  for(int i = 0; i < n; i++) for(int k = 0; k < q[i].n; k++) c += !foi[unidade(q[i].v[k].tile)]++;
  return c;
}

static bool cabe_numa(const Quadro* q) {             // até 4 pedaços de 8x8 diferentes: dá pra juntar numa unidade só
  uint8_t foi[256] = {0};
  int c = 0;
  for(int k = 0; k < q->n; k++) { if(q->v[k].atributo & 0x10) return false; c += !foi[q->v[k].tile]++; }
  return c <= 4;
}

static bool define(int tipo, int sub, GfxItem* g) {  // sprite, conjunto de tiles e quadros; false = HP, 20G e recarga, que já estão nos conjuntos fixos
  static const uint16_t talisma[5] = {0x144, 0x140, 0x100, 0x13C, 0x148};
  static const uint8_t fogo[4] = {2, 3, 0, 4}, crest[4] = {0, 2, 1, 3};
  g->quadros = 1;
  g->q[0] = 0;
  if(tipo == 0x48 && (sub < 8 || sub == 0x10)) { g->sprite = 0x4F; g->tiles = 0x0FC; g->q[0] = sub == 0x10 ? 1 : fogo[sub / 2]; }
  else if(tipo == 0x48 && sub < 0x10) {
    g->sprite = 0x4D; g->tiles = 0x0F4; g->quadros = 3;
    g->q[0] = crest[sub / 2 - 4]; g->q[1] = 6 + g->q[0]; g->q[2] = 12;
  } else if(tipo == 0x2E && sub < 10) { g->sprite = 0x50; g->tiles = talisma[sub / 2]; }
  else if(tipo == 0x2D) { g->sprite = 0x4E; g->tiles = sub < 0x0A || (sub >= 0x20 && sub < 0x25) ? 0x138 : 0x0F8; }
  else return false;
  return true;
}

static uint8_t tile[1100][32], tem[1100];            // o último conjunto de tiles aberto
static void abre_tiles(uint16_t conjunto) {
  memset(tem, 0, sizeof tem);
  Fluxo f = {u8(DIR_TILES + conjunto + 2), u16(DIR_TILES + conjunto)};
  for(int k = 0, n = u8(DIR_TILES + conjunto + 3); k < n; k++) for(int meia = 0; meia < 2; meia++) {     // descompressão do jogo (80:C300)
    uint8_t b[64];
    for(int i = 0; i < 64; i += 16) {
      uint8_t m[2] = {le(&f)};
      m[1] = le(&f);
      uint8_t cheio = le(&f);
      for(int j = 0; j < 16; j++) b[i + j] = m[j / 8] & 0x80 >> j % 8 ? le(&f) : cheio;
    }
    int t = k / 8 * 32 + 2 * (k % 8) + meia * 16;
    memcpy(tile[t], b, 32);
    memcpy(tile[t + 1], b + 32, 32);
    tem[t] = tem[t + 1] = 1;
  }
}

static int cor_do_ponto(const uint8_t* t, int j) {   // ponto j (0 a 63) de um tile de 4 bits
  int l = j / 8 * 2, m = 0x80 >> j % 8;
  return !!(t[l] & m) | !!(t[l + 1] & m) << 1 | !!(t[16 + l] & m) << 2 | !!(t[17 + l] & m) << 3;
}

static uint32_t cores_usadas(const GfxItem* g, const Quadro* q) {                // índices de cor que o desenho usa (um bit por índice)
  uint32_t usa = 0;
  abre_tiles(g->tiles);
  for(int i = 0; i < g->quadros; i++) for(int k = 0; k < q[i].n; k++) for(int p = 0; p < (q[i].v[k].atributo & 0x10 ? 4 : 1); p++) {
    int t = q[i].v[k].tile + (p & 1) + (p >> 1) * 16;
    if(tem[t]) for(int j = 0; j < 64; j++) usa |= 1u << cor_do_ponto(tile[t], j);
  }
  return usa & ~1u;
}

// --- uma área ------------------------------------------------------------------------------------------------------------------------------------------------

typedef struct { bool ha; uint16_t cores[16]; uint32_t presas; } Mescla;          // o que os itens anteriores da área já puseram no slot
typedef struct { uint8_t ocupado[N_TILES]; uint32_t usadas[6]; Mescla mescla[2][6]; } Obra;

static bool livre(const Obra* o, int base, int n) {
  if(base % 16 + 2 * n > 16 || base + 16 + 2 * n - 1 >= 0x200) return false;
  for(int i = 0; i < 2 * n; i++) if(o->ocupado[base + i] || o->ocupado[base + 16 + i]) return false;
  return true;
}

static uint16_t cor(int paleta, int i) { return u16(PALETAS + paleta * 32 + 2 * i); }

static bool mescla_paleta(const Area* a, Obra* o, GfxItem* g, const Quadro* q, const int16_t* estado) {
  int pid = paleta_item[g->sprite - 0x4D], melhor = 99;
  uint32_t usa = cores_usadas(g, q);
  Mescla fica = {0};
  for(int s = 1; s <= 5; s++) {
    if(estado[s] < 0 || (!g->meio && a->chefe[s] >= 0)) continue;                // a paleta do chefe entraria por cima
    Mescla m = o->mescla[g->meio][s];
    if(!m.ha) for(int i = 0; i < 16; i++) m.cores[i] = cor(estado[s], i);
    int solto[16], ns = 0, prox = 0, novas = 0;
    uint8_t mapa[16];
    for(int i = 0; i < 16; i++) mapa[i] = (uint8_t) i;
    for(int i = 1; i < 16; i++) if(!((o->usadas[s] | m.presas) >> i & 1)) solto[ns++] = i;
    bool deu = true;
    for(int i = 1; i < 16 && deu; i++) if(usa >> i & 1) {
      int j = 1;
      while(j < 16 && m.cores[j] != cor(pid, i)) j++;
      if(j == 16) {
        if(prox == ns) { deu = false; break; }
        j = solto[prox++];
        m.cores[j] = cor(pid, i);
        novas++;
      }
      mapa[i] = (uint8_t) j;
      m.presas |= 1u << j;
    }
    if(!deu || novas >= melhor) continue;
    melhor = novas;
    m.ha = true;
    fica = m;
    g->slot = (uint8_t) s;
    memcpy(g->mapa, mapa, 16);
  }
  if(melhor == 99) return false;
  o->mescla[g->meio][g->slot] = fica;
  memcpy(g->cores, fica.cores, sizeof g->cores);
  g->paleta = PAL_MESCLADA;
  return true;
}

static int acha_slot(const Area* a, int area, const GfxItem* g, int original) {  // slot de paleta que já serve, ou -1
  static const uint8_t sprite_de[4][2] = {{0xF4, 0x4D}, {0xFC, 0x4F}, {0x38, 0x4E}, {0xF8, 0x4E}};
  if(original) {                                     // o lugar já era de um item destes: o slot é o do sprite original
    int spr = 0x50, slot = 0;
    for(int i = 0; i < 4; i++) if((original & 0xFF) == sprite_de[i][0] && (original > 0xFF) == (i == 2)) spr = sprite_de[i][1];
    bool ha = false;
    for(int i = 0; i < a->ns; i++) if(a->sprites[i].sprite == spr) { slot = a->sprites[i].paleta / 2; ha = true; }
    return ha ? slot : -1;
  }
  static uint8_t dono[136][256];
  int donos[136] = {0};
  memset(dono, 0, sizeof dono);
  for(int i = 0; i < a->ns; i++) for(int b = 0; b < 8; b++) if(bits_sprite[a->sprites[i].sprite] >> b & 1) {
    uint8_t* d = &dono[a->sprites[i].paleta / 2 + b][a->sprites[i].sprite];
    donos[a->sprites[i].paleta / 2 + b] += !*d;
    *d = 1;
  }
  for(int s = 1; s < 16; s++) if(paleta_de_item(a->antes[s]) && a->depois[s] == a->antes[s]) return s;
  for(int s = 1; s <= 5; s++) if(a->antes[s] < 0 && a->depois[s] < 0) return s;
  for(int s = 1; s <= 5; s++) if((a->antes[s] >= 0 || a->depois[s] >= 0) && donos[s] && donos[s] == dono[s][0x4D] + dono[s][0x4E] + dono[s][0x4F] + dono[s][0x50]) return s;
  if(!g->chefe) return -1;
  for(int s = 0; s < 16; s++) if(a->chefe[s] >= 0) return s;
  if(a->nmeio) for(int s = 0; s < 136; s++) if(donos[s]) {                       // o chefe não troca paleta: um slot só dos sprites dele
    int dele = 0;
    for(int k = 0; k < 256; k++) if(dono[s][k]) for(int i = a->nt; i < a->ns && i < a->nt + a->nfixos + a->nmeio; i++) if(a->sprites[i].sprite == k) { dele++; break; }
    if(dele == donos[s]) return s;
  }
  return area == 17 ? 4 : area == 0 ? 1 : -1;        // medidos no jogo pelo DCOR
}

static bool planeja_item(Obra* o, GfxItem* g, int original, bool sem_brilho) {
  const Area* a = &areas[g->area];
  const int16_t* estado = g->meio ? a->depois : a->antes;
  Quadro q[3];
  for(int i = 0; i < g->quadros; i++) le_quadro(g->sprite, g->q[i], &q[i]);
  int minimo = conta_unidades(q, 1), ideal = conta_unidades(q, g->quadros), vram = -1, n = 0;
  int volta[2][2] = {{minimo, sem_brilho ? minimo : ideal}, {1, 1}}, voltas = minimo > 1 && cabe_numa(&q[0]) ? 2 : 1;
  for(int k = 0; k < voltas && vram < 0; k++) {
    int precisa = volta[k][0], quer = volta[k][1];
    if(original) {                                   // onde ficava o gráfico do item original: primeiro o da mesma lista, depois qualquer um
      bool ha = false;
      for(int i = 0; i < a->nl; i++) ha |= a->lugares[i].tiles == original && (g->meio ? a->lugares[i].meio : a->lugares[i].principal);
      for(int i = 0; i < a->nl && vram < 0; i++) {
        const Lugar* l = &a->lugares[i];
        if(l->tiles != original || (ha && !(g->meio ? l->meio : l->principal))) continue;
        int cabem = u8(DIR_TILES + original + 3);
        if(cabem > 2) cabem = 2;
        while(cabem > precisa && !livre(o, l->base, cabem)) cabem--;
        if(cabem >= precisa && livre(o, l->base, precisa)) { vram = l->base; n = cabem < quer ? cabem : quer; }
      }
    }
    if(vram < 0) {                                   // depois do último gráfico da área
      int teto = 0x200, b = a->ultimo;
      for(int i = 0; i < a->nfixos; i++) if(a->fixos[i] >= a->ultimo && (teto == 0x200 || a->fixos[i] < teto)) teto = a->fixos[i];
#define SERVE(u) (livre(o, b, u) && b + 16 + 2 * (u) - 1 < teto)
      while(b < teto && !SERVE(precisa)) b++;
      if(b < teto) { vram = b; n = SERVE(quer) ? quer : precisa; }
    }
    if(vram < 0 && g->area == 25 && precisa == 1 && livre(o, 0x0AE, 1)) { vram = 0x0AE; n = 1; }           // o único pote da área some ao quebrar: usa o lugar dele
  }
  int slot = acha_slot(a, g->area, g, original);
  g->paleta = PAL_NENHUMA;
  g->do_jogo = (int16_t) paleta_item[g->sprite - 0x4D];
  if(slot < 0) { if(!mescla_paleta(a, o, g, q, estado)) return false; }
  else {
    g->slot = (uint8_t) slot;
    if(slot > 15 || !paleta_de_item(estado[slot])) g->paleta = (int16_t) paleta_item[g->sprite - 0x4D];
    else g->do_jogo = estado[slot];
  }
  if(vram < 0) return false;
  g->vram = (uint16_t) vram;
  g->unidades = (uint8_t) n;
  for(int i = 0; i < 2 * n; i++) o->ocupado[vram + i] = o->ocupado[vram + 16 + i] = 1;
  return true;
}

typedef struct { uint8_t prio, lugar, area; const GfxLugar* g; } Pedido;
static bool mesma_area(int a, int b) {               // áreas gêmeas: as mesmas listas de gráficos
  uint32_t meio = 0xBD0000 | u16(OP_MEIO);
  return u16(TAB_TILES + a * 2) == u16(TAB_TILES + b * 2) && u16(TAB_SPRITES + a * 2) == u16(TAB_SPRITES + b * 2) && u16(meio + a * 2) == u16(meio + b * 2);
}

static int planeja_area(const uint16_t* id, const Pedido* p, int n, bool sem_brilho, GfxItem* saida, int* sem, bool* falhou) {
  static Obra o;
  int postos = 0;
  memset(&o, 0, sizeof o);
  *sem = 0;
  *falhou = false;
  int usa = 0;
  for(int k = 0; k < N_AREAS_JOGO; k++) if(mesma_area(k, p[0].area)) {
    int f = areas[k].opcoes, u = 2 + !!(f & 8) + !!(f & 2) + !!(f & 4) + areas[k].ns;
    if(u > usa) usa = u;
    for(int s = 1; s <= 5; s++) o.usadas[s] |= cores_area[k][s - 1];
  }
  for(int i = 0; i < n; i++) {
    bool ja = false;
    for(int k = 0; k < postos; k++) ja |= saida[k].lugar == p[i].lugar;
    if(ja) continue;                                 // o mesmo lugar numa área gêmea
    int entrada = 0x1E - 2 * postos;
    if(postos >= POR_AREA || entrada < 2 * usa) { ++*sem; continue; }
    GfxItem g = {.lugar = p[i].lugar, .area = p[i].area, .tipo = (uint8_t) id[p[i].lugar], .sub = id[p[i].lugar] >> 8 & 0x3F, .chefe = p[i].g->chefe, .meio = p[i].g->meio};
    define(g.tipo, g.sub, &g);
    if(g.lugar >= L_SALAS) {                         // sala do Insano: só existe aqui, onde o desenho não ocupa VRAM. Não disputa lugar com os outros
      const Area* a = &areas[g.area];
      int slot = acha_slot(a, g.area, &g, 0);
      g.do_jogo = (int16_t) (slot > 0 && slot < 16 && paleta_de_item(a->antes[slot]) ? a->antes[slot] : paleta_item[g.sprite - 0x4D]);
      g.slot = (uint8_t) (slot > 0 && slot < 8 ? slot : 1);
      g.paleta = PAL_NENHUMA;
      g.entrada = (uint8_t) entrada;
      saida[postos++] = g;
      continue;
    }
    int irmao = -1;                                  // o mesmo desenho já na área, na mesma situação: divide a VRAM e a paleta
    for(int k = 0; k < postos && irmao < 0; k++)
      if(saida[k].sprite == g.sprite && saida[k].tiles == g.tiles && !memcmp(saida[k].q, g.q, 3) && saida[k].chefe == g.chefe && saida[k].meio == g.meio) irmao = k;
    if(irmao >= 0) {
      GfxItem c = saida[irmao];
      c.lugar = g.lugar; c.area = g.area; c.tipo = g.tipo; c.sub = g.sub;
      g = c;
    } else if(!planeja_item(&o, &g, p[i].g->original, sem_brilho)) { *falhou = true; ++*sem; continue; }
    g.entrada = (uint8_t) entrada;
    saida[postos++] = g;
  }
  return postos;
}

void gfx_planeja(const uint8_t* r, const uint16_t* id, int n, bool pulo_somulo, GfxPlano* plano) {
  static const GfxLugar somulo = {L_SOMULO, 0, true, true, 1, {1}};              // sem a luta, o item dele nasce na área 1
  static GfxLugar da_sala[N_SALAS];
  Pedido p[MAX_LUGARES * 3];
  bool feito[MAX_LUGARES * 3] = {false};
  int np = 0;
  prepara(r);
  plano->n = plano->sem = 0;
  for(int i = 0; i < n; i++) {
    const GfxLugar* g = i == L_SOMULO && pulo_somulo ? &somulo : i < L_SALAS ? &gfx_lugares[i] : &da_sala[i - L_SALAS];
    int tipo = id[i] & 0xFF, sub = id[i] >> 8 & 0x3F;
    GfxItem nada;
    if(!define(tipo, sub, &nada)) continue;
    int prio = tipo == 0x48 ? 0 : tipo == 0x2E && sub == 4 ? 1 : tipo == 0x2D && sub < 0x0A ? 2 : tipo == 0x2E ? 3 : 4;
    if(i >= L_SALAS) {                               // por último: o plano dos lugares do jogo não muda
      const InSala* s = &in_salas[i - L_SALAS];
      GfxLugar novo = {.lugar = (uint8_t) i, .n = s->n_areas};
      memcpy(novo.areas, s->areas, sizeof novo.areas);
      da_sala[i - L_SALAS] = novo;
      prio = 10 + i - L_SALAS;
    }
    for(int k = 0; k < g->n; k++) {
      Pedido novo = {(uint8_t) prio, (uint8_t) i, g->areas[k], g};
      int j = np++;                                  // em ordem de prioridade, nome do lugar e área
      while(j > 0 && (p[j - 1].prio > prio || (p[j - 1].prio == prio && i < L_SALAS && (strcmp(lugares[p[j - 1].lugar].nome, lugares[i].nome) > 0)))) { p[j] = p[j - 1]; j--; }
      p[j] = novo;
    }
  }
  for(int i = 0; i < np; i++) if(!feito[i]) {
    Pedido grupo[MAX_LUGARES * 3];
    GfxItem v[2][POR_AREA];
    int ng = 0, sem[2];
    bool falhou, f2;
    for(int k = i; k < np; k++) if(!feito[k] && mesma_area(p[k].area, p[i].area)) { feito[k] = true; grupo[ng++] = p[k]; }
    int q = planeja_area(id, grupo, ng, false, v[0], &sem[0], &falhou), qual = 0;
    if(falhou) {                                     // área apertada: todos só com o desenho parado, sem o brilho
      int q2 = planeja_area(id, grupo, ng, true, v[1], &sem[1], &f2);
      if(q2 > q) { q = q2; qual = 1; }
    }
    plano->sem += sem[qual];
    memcpy(plano->v + plano->n, v[qual], q * sizeof(GfxItem));
    plano->n += q;
  }
}

// --- o item pronto (build_record do item_gfx.py) ---------------------------------------------------------------------------------------------------

bool gfx_mesma_area(int a, int b) { return a < N_AREAS_JOGO && b < N_AREAS_JOGO && mesma_area(a, b); }

static int lista_unidades(const Quadro* q, int n, int* u) {                      // em ordem crescente
  uint8_t foi[256] = {0};
  int c = 0;
  for(int i = 0; i < n; i++) for(int k = 0; k < q[i].n; k++) foi[unidade(q[i].v[k].tile)] = 1;
  for(int i = 0; i < 256; i++) if(foi[i]) u[c++] = i;
  return c;
}

static void tempos_do_brilho(int sub, uint8_t* tempo) {                          // quanto dura cada quadro da crest no jogo (roteiro de animação do sprite 4D)
  uint32_t y = u16(0x8EC000 + 0x4D * 2) + 0xC000, c = y > 0xFFFF;
  y &= 0xFFFF;
  if(c) y |= 0xC000;
  Fluxo f = {0x8E + c, y};
  static uint8_t d[4096];
  int n = le(&f), anim = u8(0x81D744 + sub + 1);
  n |= le(&f) << 8;
  memset(d, 0, sizeof d);
  for(int i = 0; i < n && i < (int) sizeof d; i++) d[i] = le(&f);
  int o = (d[anim] | d[anim + 1] << 8) & 0xFFF;
  for(int i = 0; i < 3; i++) tempo[i] = d[(o + 2 * i) & 0xFFF];
}

void gfx_monta(const uint8_t* r, const GfxItem* g, GfxPronto* p, SpriteProprio* s) {
  static const uint8_t canto[4] = {0, 1, 16, 17};
  uint8_t destino[256] = {0};                        // tile do desenho -> tile da memória do item
  Quadro q[3];
  int u[256];
  prepara(r);
  memset(p, 0, sizeof *p);
  memset(s, 0, sizeof *s);
  p->tipo = g->tipo; p->sub = g->sub; p->area = g->area; p->entrada = g->entrada;
  for(int i = 0; i < g->quadros; i++) le_quadro(g->sprite, g->q[i], &q[i]);
  int n = lista_unidades(q, g->quadros, u);
  if(n > 8) n = 8;                                   // nenhum passa de 2
  p->unidades = (uint8_t) n;
  abre_tiles(g->tiles);
  for(int b = 0; b < n; b++) for(int i = 0; i < 4; i++) {
    int t = u[b] / 8 * 32 + 2 * (u[b] % 8) + canto[i];
    destino[t] = (uint8_t) (2 * b + canto[i]);
    if(tem[t]) memcpy(s->tiles[destino[t]], tile[t], 32);
  }
  for(int i = 0; i < 16; i++) s->cores[i] = cor(g->do_jogo, i);

  int o = 2 * g->quadros;                            // quadros já expandidos, como o jogo deixa em $7F:1000
  for(int i = 0; i < g->quadros; i++) {
    p->quadros[2 * i] = (uint8_t) o;
    p->quadros[o++] = (uint8_t) q[i].n;
    for(int k = 0; k < q[i].n && o + 8 <= (int) sizeof p->quadros; k++) {
      const Pedaco* v = &q[i].v[k];
      for(int j = 0; j < 3; j++) { p->quadros[o++] = (uint8_t) v->lugar[j]; p->quadros[o++] = v->lugar[j] < 0 ? 0xFF : 0; }
      p->quadros[o++] = destino[v->tile];
      p->quadros[o++] = (uint8_t) (v->atributo + g->slot * 2);                   // o slot ainda diz se a água e as sombras da área pegam no item
    }
  }
  p->n_quadros = (uint8_t) o;
  int n_anim = g->sprite == 0x4F ? 5 : g->sprite == 0x4D ? 4 : 1;                // o jogo pede a animação pelo número: todas levam à mesma
  uint8_t tempo[3] = {1};
  if(g->quadros == 3) tempos_do_brilho(g->sub, tempo);
  o = 2 * n_anim;
  for(int i = 0; i < n_anim; i++) p->anima[2 * i] = (uint8_t) o;
  for(int i = 0; i < g->quadros; i++) { p->anima[o++] = tempo[i]; p->anima[o++] = (uint8_t) i; }
  p->n_anima = (uint8_t) (o + 2);                    // acaba em 0, 0: volta ao começo
}
