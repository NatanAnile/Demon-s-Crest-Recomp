#include "rando_tela.h"
#include "rando_textos.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commdlg.h>
#include <direct.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// as cores do Randomizer
enum { FUNDO = 0x0b1020, CARTAO = 0x0f172e, LINHA = 0x223057, CAMPO = 0x0a0f1f, CAMPO_L = 0x2b3a66, FOCO = 0x5d78ff, TEXTO = 0xeef1ff, APAGADO = 0xb3bde0, FRACO = 0x7f8bb3, ACENTO = 0x4a63f0,
  ACENTO2 = 0x5d78ff, SEL = 0x1a2a5c, BOTAO = 0x1c2a52, CIANO = 0x4fc3f7, PAINEL = 0x0c1430, DESCR = 0xd6ddf7, BRANCO = 0xffffff, BOM = 0x4ade80, RUIM = 0xf87171 };
enum { BT_B = 1, BT_Y = 2, BT_START = 8, BT_CIMA = 16, BT_BAIXO = 32, BT_ESQ = 64, BT_DIR = 128, BT_A = 256, BT_L = 1024, BT_R = 2048 };

RandoOpcoes rando_op = {.guia = 0, .dif = 3, .s = {1, 3, OBJ_VELLUMS, false, false, false, false, FIM_PHALANX, CHEFES_PADRAO},
  .a = {.nivel = 3, .densidade = 50, .categorias = C_TUDO, .objetivo = OBJ_VELLUMS, .crest = CREST_ORIGINAL, .hp = 2, .valor = 1, .ritmo = RITMO_UNIFORME, .nChefes = CHEFES_PADRAO}};
char tela_seed[TAM_SEED], tela_arquivo[260];

static const uint8_t* rom;
static int en, foco, guia_sp, segurado = -1, tempo;  // guia_sp = fase aberta no spoiler
static bool escrevendo, sujo = true, no_spoiler, abriu;
static char recado[200];
static uint32_t recado_cor;
static Sorteio sorteio;                              // o do spoiler
#define T(pt, ing) (en ? (ing) : (pt))

// ------------------------------------------------------------------ desenho: tudo em pontos de RT_L x RT_A, vezes k
static uint32_t* px;
static HDC dc;
static HBITMAP bm;
static int pl, pa;
static float k = 1;
static struct { int tam; bool forte, italico; HFONT f; } letras[24];
static int n_letras;

static wchar_t* largo(const char* s) {
  static wchar_t b[2000];
  if(!MultiByteToWideChar(CP_UTF8, 0, s, -1, b, 2000)) b[0] = 0;
  return b;
}

static bool prepara(int l, int a) {
  if(!dc) {
    wchar_t nome[1100];
    DWORD n = GetModuleFileNameW(NULL, nome, 1024);
    wchar_t* b = n && n < 1024 ? wcsrchr(nome, L'\\') : NULL;
    if(b) for(int i = 0; i < 2; i++) { wcscpy(b + 1, i ? L"dados\\Roboto-Bold.ttf" : L"dados\\Roboto-Regular.ttf"); AddFontResourceExW(nome, FR_PRIVATE, 0); }
    dc = CreateCompatibleDC(NULL);
    if(!dc) return false;
    SetBkMode(dc, TRANSPARENT);
  }
  if(l == pl && a == pa) return true;
  BITMAPINFO bi = {.bmiHeader = {sizeof(BITMAPINFOHEADER), l, -a, 1, 32, BI_RGB}};
  uint32_t* novo;
  HBITMAP b = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, (void**) &novo, NULL, 0);
  if(!b) return false;
  SelectObject(dc, b);
  if(bm) DeleteObject(bm);
  bm = b;
  px = novo;
  pl = l;
  pa = a;
  k = (float) l / RT_L;
  SelectObject(dc, GetStockObject(DEFAULT_GUI_FONT));
  while(n_letras) DeleteObject(letras[--n_letras].f);
  sujo = true;
  return true;
}

static void usa_letra(float tam, bool forte, bool italico) {
  int t = (int) (tam * k + 0.5f), i = 0;
  while(i < n_letras && !(letras[i].tam == t && letras[i].forte == forte && letras[i].italico == italico)) i++;
  if(i == (int) (sizeof letras / sizeof *letras)) i = 0;                         // não acontece: a tela usa menos tamanhos que isso
  if(i == n_letras) {
    letras[i].tam = t;
    letras[i].forte = forte;
    letras[i].italico = italico;
    letras[n_letras++].f = CreateFontW(-t, 0, 0, 0, forte ? 700 : 400, italico, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, L"Roboto");
  }
  SelectObject(dc, letras[i].f);
}
static void usa_cor(uint32_t c) { SetTextColor(dc, RGB(c >> 16 & 255, c >> 8 & 255, c & 255)); }
static float largura(const char* s) {                // com a letra em uso
  SIZE t;
  wchar_t* w = largo(s);
  return GetTextExtentPoint32W(dc, w, (int) wcslen(w), &t) ? t.cx / k : 0;
}
// y = o meio da linha; lado: 0 começa em x, 1 centrado, 2 termina em x. Devolve onde acabou
static float escreve(float x, float y, const char* s, float tam, uint32_t cor, bool forte, int lado) {
  TEXTMETRICW m;
  usa_letra(tam, forte, false);
  usa_cor(cor);
  float l = largura(s);
  if(lado) x -= lado == 1 ? l / 2 : l;
  GetTextMetricsW(dc, &m);
  wchar_t* w = largo(s);
  TextOutW(dc, (int) (x * k + 0.5f), (int) (y * k - m.tmHeight / 2.0f + 0.5f), w, (int) wcslen(w));
  return x + l;
}
static float paragrafo(float x, float y, float l, float a, const char* s, float tam, uint32_t cor) {       // quebra as linhas; devolve a altura usada
  RECT r = {(LONG) (x * k), (LONG) (y * k), (LONG) ((x + l) * k), (LONG) ((y + a) * k)}, m = r;
  usa_letra(tam, false, false);
  usa_cor(cor);
  DrawTextW(dc, largo(s), -1, &m, DT_WORDBREAK | DT_NOPREFIX | DT_CALCRECT);
  DrawTextW(dc, largo(s), -1, &r, DT_WORDBREAK | DT_NOPREFIX);
  return (m.bottom - m.top) / k;
}

static void mistura(int i, int j, uint32_t cor, float v) {
  if(v <= 0 || i < 0 || j < 0 || i >= pl || j >= pa) return;
  uint32_t* p = &px[j * pl + i], f = *p, s = 0;
  if(v > 1) v = 1;
  for(int b = 0; b < 24; b += 8) s |= (uint32_t) ((f >> b & 255) * (1 - v) + (cor >> b & 255) * v + 0.5f) << b;
  *p = s;
}
static void caixa(float x, float y, float l, float a, float r, uint32_t cor) {   // retângulo de cantos redondos, sem serrilhado
  x *= k; y *= k; l *= k; a *= k; r *= k;
  if(r > l / 2) r = l / 2;
  if(r > a / 2) r = a / 2;
  GdiFlush();
  for(int j = (int) y - 1; j <= (int) (y + a); j++) {
    float dy = fabsf(j + 0.5f - y - a / 2) - a / 2 + r;
    bool meio = dy <= 0 && j >= 0 && j < pa;                                      // longe dos cantos: o miolo vai direto
    int de = (int) (x + 2), ate = (int) (x + l - 2);
    for(int i = (int) x - 1; i <= (int) (x + l); i++) {
      if(meio && i == de && ate > de && de >= 0 && ate <= pl) { for(; i < ate; i++) px[j * pl + i] = cor; }
      float dx = fabsf(i + 0.5f - x - l / 2) - l / 2 + r;
      mistura(i, j, cor, 0.5f - (hypotf(dx > 0 ? dx : 0, dy > 0 ? dy : 0) + fminf(fmaxf(dx, dy), 0) - r));
    }
  }
}
static void moldura(float x, float y, float l, float a, float r, uint32_t cor, uint32_t borda, float e) {
  if(e * k < 1) e = 1 / k;
  caixa(x, y, l, a, r, borda);
  caixa(x + e, y + e, l - 2 * e, a - 2 * e, r > e ? r - e : 0, cor);
}
static void traco(float x0, float y0, float x1, float y1, float e, uint32_t cor) {
  x0 *= k; y0 *= k; x1 *= k; y1 *= k; e *= k / 2;
  GdiFlush();
  float vx = x1 - x0, vy = y1 - y0, q = vx * vx + vy * vy;
  for(int j = (int) (fminf(y0, y1) - e - 1); j <= (int) (fmaxf(y0, y1) + e + 1); j++) for(int i = (int) (fminf(x0, x1) - e - 1); i <= (int) (fmaxf(x0, x1) + e + 1); i++) {
    float t = q > 0 ? ((i + 0.5f - x0) * vx + (j + 0.5f - y0) * vy) / q : 0;
    t = t < 0 ? 0 : t > 1 ? 1 : t;
    mistura(i, j, cor, 0.5f + e - hypotf(i + 0.5f - x0 - t * vx, j + 0.5f - y0 - t * vy));
  }
}

// ------------------------------------------------------------------ o último chefe e os objetivos que o DCOR ainda não tem
enum { F_FINAL = N_CAMPOS, F_NCHEFES, F_CASTELO, N_MEUS, N_OBJETIVOS = 6 };
static const uint8_t objetivos[N_OBJETIVOS] = {OBJ_VELLUMS, OBJ_CHEFES, OBJ_SORTEADOS, OBJ_CRESTS, OBJ_HP, OBJ_TALISMAS};               // na ordem da tela: duas colunas de 3
static const uint8_t ordem_goal[N_OBJETIVOS + 1] = {OBJ_VELLUMS, OBJ_CHEFES, OBJ_CRESTS, OBJ_HP, OBJ_TALISMAS, OBJ_SORTEADOS, OBJ_SORTEIA};              // na lista do Avançado
static const char* nome_objetivo(int o) { return o < 4 ? t_objetivos[o][en] : o == OBJ_TALISMAS ? T("Todos os Talismãs", "All Talismans") : o == OBJ_SORTEADOS ? T("Chefes Sorteados", "Random Bosses") : "Rando"; }
static const char* desc_objetivo(int o) {
  return o < 4 ? t_objetivos_desc[o][en] : o == OBJ_TALISMAS ? T("O castelo aparece com os 5 talismãs: Crown, Skull, Armor, Fang e Hand (o que estiver no castelo não conta).", "The castle appears with the 5 talismans: Crown, Skull, Armor, Fang and Hand (one placed in the castle doesn't count).") :
    T("A seed escolhe alguns dos 15 chefes, e o castelo aparece depois de vencer esses. De 4 a 12: use - e +. Quais são: no Spoiler.", "The seed picks some of the 15 bosses, and the castle appears after beating those. From 4 to 12: use - and +. Which ones: in the Spoiler.");
}
static const char* nome_final(int f) { return f == FIM_PHALANX ? "Phalanx" : f == FIM_HEAVEN ? "Dark Demon (Heaven Crest)" : T("Dark Demon (direto)", "Dark Demon (direct)"); }
static const char* desc_final(int f) {
  return f == FIM_PHALANX ? T("O jogo acaba no Phalanx, como no original.", "The game ends at Phalanx, like the original.") :
    f == FIM_HEAVEN ? T("O Phalanx luta só até a 2ª forma e solta a Heaven Crest, que dá a forma Infinity. Ela abre o castelo do Dark Demon no mapa, e o jogo acaba nele.", "Phalanx only fights up to his 2nd form and drops the Heaven Crest, which grants the Infinity form. It opens Dark Demon's castle on the map, and the game ends with him.") :
    T("O castelo do Dark Demon está no mapa desde o início: basta conseguir chegar e lutar. O objetivo continua abrindo o castelo do Phalanx, que vira opcional; vencê-lo só devolve pro mapa.", "Dark Demon's castle is on the map from the start: just manage to get there and fight. The goal still opens Phalanx's castle, which becomes optional; beating him only returns you to the map.");
}
static const char* nome_castelo(void) { return T("Phalanx aberto", "Open Phalanx"); }
static const char* desc_castelo(void) {
  return T("O castelo do Phalanx fica no mapa desde o início, mas ele só luta com o objetivo cumprido. Se faltar algo, ele diz o que é (nos Chefes Sorteados, diz quais são os chefes) e expulsa pro mapa.", "Phalanx's castle is on the map from the start, but he only fights once the goal is met. If something is missing, he says what (with Random Bosses, he names the bosses) and throws you back to the map.");
}
enum { N_EXTRAS = 5 };
static const char* nome_extra(int i) { return i < 4 ? t_extra[i][en] : nome_castelo(); }
static const char* nome_campo(int f) { return f == F_CASTELO ? nome_castelo() : f == F_FINAL ? T("Chefe final", "Final boss") : f == F_NCHEFES ? T("Quantos chefes", "How many bosses") : t_campo[f][en]; }
static const char* desc_campo(int f) {
  if(f == F_POOL) return T("Quais itens entram no sorteio; o que ficar desmarcado continua no lugar original. Rando: o gerador escolhe de 1 a 7 categorias (o Insanity não entra nessa escolha).\nInsanity: mais 24 lugares que no jogo não têm item, um por sala: pote, janela, gárgula, lápide, pilha de ossos ou estátua.\nCrests fixas na pool com crest inicial, remoção de itens ou objetivo All Bosses / Chefes Sorteados / All 4 Main Crests.",
    "Which items are shuffled; anything unchecked stays in its original place. Rando: the generator picks 1 to 7 categories (Insanity is not part of that choice).\nInsanity: 24 more spots that hold no item in the game, one per room: pot, window, gargoyle, tombstone, bone pile or statue.\nCrests are locked in the pool with a starting crest, item removal or the All Bosses / Random Bosses / All 4 Main Crests goal.");
  return f == F_CASTELO ? desc_castelo() : f == F_FINAL ? T("Dark Demon (Heaven Crest): o Phalanx vai só até a 2ª forma e solta a Heaven Crest, que abre o castelo do Dark Demon.\nDark Demon (direto): o castelo dele está no mapa desde o início; o do Phalanx vira opcional.\nCom o Dark Demon, a remoção de 4 itens fica travada: sem Air e sem Tornado não dá pra subir até ele.",
      "Dark Demon (Heaven Crest): Phalanx only goes up to his 2nd form and drops the Heaven Crest, which opens Dark Demon's castle.\nDark Demon (direct): his castle is on the map from the start; Phalanx's becomes optional.\nWith Dark Demon, removing 4 items is locked: without Air and Tornado there is no way up to him.") :
    f == F_NCHEFES ? T("Só vale com o objetivo Chefes Sorteados: quantos dos 15 chefes a seed pede, de 4 a 12. Quais são: no Spoiler.", "Only used with the Random Bosses goal: how many of the 15 bosses the seed asks for, from 4 to 12. Which ones: in the Spoiler.") : t_campo_desc[f][en];
}

// ------------------------------------------------------------------ o que há na tela: cada peça desenhada guarda o lugar dela, e é por ele que mouse e controle andam
enum { W_NADA, W_GUIA, W_VOLTA = W_GUIA + 2, W_SEED, W_SORTEIA, W_SPOILER, W_JOGA, W_DIF, W_OBJ, W_FINAL = W_OBJ + N_OBJETIVOS, W_NCHEFES = W_FINAL + N_FINAIS, W_MODO, W_EXTRA = W_MODO + 4, W_CAMPO = W_EXTRA + N_EXTRAS, W_POOL = W_CAMPO + N_MEUS,
  W_PRIO = W_POOL + 9, W_FASE = W_PRIO + 14, W_SALVA = W_FASE + 9, W_CARREGA, W_GUARDA, W_ABERTA };   // W_ABERTA + i = linha i da lista aberta
typedef struct { int id; float x, y, l, a; } Zona;
static Zona zonas[120];
static int nz;
static int aberta, aberta_n;                         // campo (F_*) da lista aberta + 1; 0 = nenhuma
static float aberta_x, aberta_y, aberta_l;

static bool zona(int id, float x, float y, float l, float a) {
  if(nz < (int) (sizeof zonas / sizeof *zonas)) zonas[nz++] = (Zona) {id, x, y, l, a};
  return foco == id;
}
static const Zona* acha(int id) { for(int i = 0; i < nz; i++) if(zonas[i].id == id) return &zonas[i]; return NULL; }

// ------------------------------------------------------------------ os campos do Avançado
enum { MAX_VALORES = 8 };
static const uint8_t valores[N_MEUS][MAX_VALORES] = {       // V_* na ordem da lista
  [F_ACCESS] = {V_ALL, V_VANILLA, V_RANDO}, [F_STARTER] = {V_VANILLA, V_EARTH, V_BUSTER, V_CLAW, V_RANDO}, [F_HEAD] = {V_NO, V_YES, V_RANDO}, [F_SOMULO] = {V_NO, V_YES},
  [F_ANTI] = {V_NO, V_YES}, [F_HP] = {V_SPARSE, V_MEDIUM, V_FULL, V_RANDO}, [F_PACE] = {V_SLOW, V_UNIFORM, V_FAST}, [F_PLACEMENT] = {V_NEUTRAL, V_FORCED, V_LOCAL}, [F_PRIO_STRENGTH] = {V_MODERATE, V_STRONG},
  [F_SHOP] = {V_NO, V_YES, V_RANDO}};
static const uint8_t quantos[N_MEUS] = {[F_CASTELO] = 2, [F_FINAL] = N_FINAIS, [F_NCHEFES] = MAX_CHEFES - MIN_CHEFES + 1, [F_DIFF] = 6, [F_LEVEL] = 5, [F_ACCESS] = 3, [F_GOAL] = N_OBJETIVOS + 1, [F_STARTER] = 5, [F_HEAD] = 3, [F_SOMULO] = 2, [F_ANTI] = 2, [F_REMOVAL] = 5, [F_HP] = 4,
  [F_EARLY] = 8, [F_PACE] = 3, [F_PLACEMENT] = 3, [F_PRIO_STRENGTH] = 2, [F_SHOP] = 3, [F_VALUE] = 5};
static const int crests[5] = {CREST_ORIGINAL, I_EARTH, I_BUSTER, I_CLAW, CREST_SORTEIA};
static const uint8_t remocoes[5] = {0, 2, 3, 4, 5};
static const uint8_t cedo[8] = {I_HP, I_POTION, I_VELLUM, I_CROWN, I_SKULL, I_HAND, I_RECARGA, I_20G};
static const uint8_t prios[14] = {I_FIRE, I_BUSTER, I_TORNADO, I_CLAW, I_DEMON, I_EARTH, I_AIR, I_WATER, I_TIME, I_CROWN, I_SKULL, I_ARMOR, I_FANG, I_HAND};
static const uint8_t pools[8] = {C_CRESTS, C_VELLUM, C_POTION, C_TALISMA, C_HP, C_RECARGA, C_MOEDAS, C_INSANO};

static char presets[MAX_PRESETS][TAM_PRESET];        // os da pasta, lidos ao abrir a tela e ao salvar ou carregar um
static int n_presets;
static char preset_como[250];                        // as opções do preset escolhido, como texto: mexeu em alguma, vira Custom
static int n_valores(int f) { return f == F_PRESET ? n_presets + 1 : quantos[f]; }

static void opcoes_texto(char* s, int tam) { int n = snprintf(s, tam, "%d ", rando_op.dif); sorteio_escreve_avancado(&rando_op.a, s + n, tam - n); }
static int preset_atual(void) {                      // posição na lista, contando o Custom
  char s[sizeof preset_como];
  opcoes_texto(s, sizeof s);
  for(int i = 0; i < n_presets; i++) if(!strcmp(presets[i], rando_op.preset) && !strcmp(s, preset_como)) return i + 1;
  return 0;
}
static bool usa_preset(const char* nome);

static const char* nome_item(int i) { return i == I_RECARGA ? t_pool[5][en] : i == I_20G ? t_pool[6][en] : sorteio_item(i, en); }

static const char* nome_valor(int f, int v) {
  static const char* num[5] = {"1", "2", "3", "4", "5"};
  switch(f) {
    case F_PRESET: return v ? presets[v - 1] : t_valor[V_CUSTOM][en];
    case F_DIFF: return v < 5 ? num[v] : t_valor[V_CUSTOM][en];
    case F_LEVEL: return num[v];
    case F_GOAL: return nome_objetivo(ordem_goal[v]);
    case F_CASTELO: return t_valor[v ? V_YES : V_NO][en];
    case F_FINAL: return nome_final(v);
    case F_NCHEFES: { static char q[4]; snprintf(q, sizeof q, "%d", MIN_CHEFES + v); return q; }
    case F_REMOVAL: return v == 0 ? t_valor[V_NONE][en] : v < 4 ? num[v] : t_valor[V_RANDO][en];
    case F_EARLY: return nome_item(cedo[v]);
    case F_VALUE: return v < 4 ? t_preco[v][en] : t_valor[V_RANDO][en];
    default: return t_valor[valores[f][v]][en];
  }
}

static int le(int f) {
  const SorteioAvancado* a = &rando_op.a;
  switch(f) {
    case F_DIFF: return rando_op.dif ? rando_op.dif - 1 : 5;
    case F_LEVEL: return a->nivel - 1;
    case F_ACCESS: return a->acesso;
    case F_GOAL: for(int i = 0; i <= N_OBJETIVOS; i++) if(ordem_goal[i] == a->objetivo) return i; return 0;
    case F_CASTELO: return a->castelo;
    case F_FINAL: return a->fim;
    case F_NCHEFES: return a->nChefes < MIN_CHEFES ? CHEFES_PADRAO - MIN_CHEFES : a->nChefes - MIN_CHEFES;
    case F_STARTER: for(int i = 0; i < 5; i++) if(crests[i] == a->crest) return i; return 0;
    case F_HEAD: return a->cabecada;
    case F_SOMULO: return a->puloSomulo;
    case F_ANTI: return a->antiSoftlock;
    case F_REMOVAL: for(int i = 0; i < 5; i++) if(remocoes[i] == a->remocao) return i; return 0;
    case F_HP: return a->hp;
    case F_PACE: return a->ritmo;
    case F_PLACEMENT: return a->chave;
    case F_PRIO_STRENGTH: return a->prioForte;
    case F_PRESET: return preset_atual();
    case F_SHOP: return a->loja;
    case F_VALUE: return a->valor;
    default: return 0;
  }
}

static const char* desc_modo(int m) {                // o Insano daqui é diferente do que o DCOR descreve: um lugar por sala
  return m < 3 ? t_modos_desc[m][en] : T("O Clássico Extra e mais 24 lugares: em cada sala, a seed escolhe um pote, janela, gárgula, lápide, pilha de ossos ou estátua que pode guardar um item. O resto da sala dá o drop normal.",
    "Classic Extra plus 24 more spots: in each room, the seed picks one pot, window, gargoyle, tombstone, bone pile or statue that may hold an item. The rest of the room gives its regular drops.");
}

static bool precisa_crests(void) { const SorteioAvancado* a = &rando_op.a; return a->crest != CREST_ORIGINAL || a->remocao || a->objetivo == OBJ_CHEFES || a->objetivo == OBJ_SORTEADOS || a->objetivo == OBJ_CRESTS; }

static const char* trava(int f, int v) {             // por que este valor não pode agora; NULL = pode
  const SorteioAvancado* a = &rando_op.a;
  bool sem = !a->sorteiaCategorias && !(a->categorias & C_CRESTS);
  if(f == F_GOAL) v = ordem_goal[v];
  if(f == F_GOAL && v == OBJ_CRESTS && a->remocao) return t_locked_removal[en];
  if(f == F_GOAL && (v == OBJ_CRESTS || v == OBJ_CHEFES || v == OBJ_SORTEADOS) && sem) return t_locked_crests[en];
  if(f == F_REMOVAL && remocoes[v] == 4 && a->fim != FIM_PHALANX) return T("(sem Air e Tornado não se chega ao Dark Demon)", "(no way to Dark Demon without Air and Tornado)");
  if(f == F_FINAL && v != FIM_PHALANX && a->remocao == 4) return T("(não com 4 itens removidos)", "(not with 4 items removed)");
  if(f == F_ANTI && !v && a->remocao == 4) return t_locked_anti[en];
  if((f == F_STARTER || f == F_REMOVAL) && v && sem) return t_locked_crests[en];
  if(f == F_EARLY && cedo[v] == I_SKULL && a->cabecada) return t_locked_key[en];
  return NULL;
}

static bool poe(int f, int v) {           // as mesmas consequências do DCOR
  static const uint8_t dens[5] = {0, 25, 50, 75, 100};
  SorteioAvancado* a = &rando_op.a;
  if(v < 0 || v >= n_valores(f) || trava(f, v)) return false;
  bool muda_dif = false;
  switch(f) {
    case F_DIFF:
      rando_op.dif = v < 5 ? v + 1 : 0;
      if(v == 5) break;
      a->acesso = 0;
      a->categorias = C_TUDO | (a->categorias & C_INSANO);
      a->sorteiaCategorias = false;
      a->densidade = dens[v];
      a->remocao = v == 4 ? 5 : 0;
      a->hp = v == 3 ? 1 : 2;
      a->crest = CREST_ORIGINAL;
      a->cabecada = 0;
      if(v == 4) { a->antiSoftlock = true; if(a->objetivo == OBJ_CRESTS) a->objetivo = OBJ_VELLUMS; }
      break;
    case F_LEVEL: a->nivel = v + 1; break;
    case F_PACE: a->ritmo = v; break;
    case F_PLACEMENT: a->chave = v; break;
    case F_PRIO_STRENGTH: a->prioForte = v; break;
    case F_SHOP: a->loja = v; break;
    case F_VALUE: a->valor = v; break;
    case F_PRESET:
      if(v) return usa_preset(presets[v - 1]);
      rando_op.preset[0] = 0;
      break;
    case F_EARLY: a->inicio ^= 1u << cedo[v]; break;
    case F_ACCESS: a->acesso = v; muda_dif = true; break;
    case F_GOAL: a->objetivo = ordem_goal[v]; muda_dif = true; break;
    case F_CASTELO: a->castelo = v; break;
    case F_FINAL: a->fim = v; break;                 // não mexe na dificuldade: é outro fim, não outra seed
    case F_NCHEFES: a->nChefes = MIN_CHEFES + v; break;
    case F_STARTER: a->crest = crests[v]; muda_dif = true; break;
    case F_SOMULO: a->puloSomulo = v; muda_dif = true; break;
    case F_ANTI: a->antiSoftlock = v; muda_dif = true; break;
    case F_HP: a->hp = v; muda_dif = true; break;
    case F_HEAD:
      a->cabecada = v;
      if(v) { a->categorias |= C_TALISMA; a->inicio &= ~(1u << I_SKULL); }        // a Skull vira item de progressão
      muda_dif = true;
      break;
    case F_REMOVAL:
      a->remocao = remocoes[v];
      if(v && a->objetivo == OBJ_CRESTS) a->objetivo = OBJ_VELLUMS;
      if(a->remocao == 4) a->antiSoftlock = true;
      muda_dif = true;
      break;
    default: return false;
  }
  if(muda_dif) rando_op.dif = 0;
  return true;
}


static bool poe_pool(int i) {                        // 0 a 7 = categorias (a 7 é o Insano, que o Rando não sorteia), 8 = Rando
  SorteioAvancado* a = &rando_op.a;
  if(i == 8) a->sorteiaCategorias = !a->sorteiaCategorias;
  else {
    if(i > 7 || (i < 7 && a->sorteiaCategorias)) return false;
    int novo = a->categorias ^ pools[i];
    if(!(novo & C_TUDO) || (!(novo & C_CRESTS) && precisa_crests() && i == 0) || (!(novo & C_TALISMA) && a->cabecada && i == 3)) return false;      // presas pelas outras opções
    a->categorias = novo;
  }
  rando_op.dif = 0;
  return true;
}

// As opções que as duas guias têm são uma só: mudou numa, muda na outra. (No DCOR cada guia guarda as suas; aqui o Neitan marcou o Skip Somulo numa e jogou pela outra.)
// O que só uma sabe dizer (Rando, uma crest escolhida) fica como está na outra.
static void acerta(void);
static void pro_avancado(void) {
  const SorteioSimples* s = &rando_op.s;
  SorteioAvancado* a = &rando_op.a;
  bool dif = rando_op.dif != 0;
  if(dif && rando_op.dif != s->dif) poe(F_DIFF, s->dif - 1);                      // com Custom, a pessoa montou o dela: a dificuldade da Simples não mexe
  a->puloSomulo = s->puloSomulo;
  a->antiSoftlock = s->antiSoftlock;
  if(a->objetivo != OBJ_SORTEIA) for(int i = 0; i < N_OBJETIVOS; i++) if(ordem_goal[i] == s->objetivo && !trava(F_GOAL, i)) a->objetivo = s->objetivo;
  if(!trava(F_FINAL, s->fim)) a->fim = s->fim;
  a->nChefes = s->nChefes;
  a->castelo = s->castelo;
  if(s->crest != (a->crest != CREST_ORIGINAL)) { a->crest = s->crest ? CREST_SORTEIA : CREST_ORIGINAL; rando_op.dif = 0; }
  if(s->cabecada != (a->cabecada != 0)) { a->cabecada = s->cabecada; rando_op.dif = 0; }
  acerta();
}
static void pro_simples(void) {
  SorteioSimples* s = &rando_op.s;
  const SorteioAvancado* a = &rando_op.a;
  if(rando_op.dif) s->dif = rando_op.dif;
  s->puloSomulo = a->puloSomulo;
  s->antiSoftlock = a->antiSoftlock;
  if(a->objetivo != OBJ_SORTEIA) s->objetivo = a->objetivo;
  s->fim = a->fim;
  s->nChefes = a->nChefes;
  s->castelo = a->castelo;
  s->crest = a->crest != CREST_ORIGINAL;
  if(a->cabecada != 2) s->cabecada = a->cabecada;
  acerta();
}

static void acerta(void) {                           // o que veio do config.ini também obedece às travas
  SorteioAvancado* a = &rando_op.a;
  SorteioSimples* s = &rando_op.s;
  if(!a->sorteiaCategorias && !(a->categorias & C_CRESTS) && precisa_crests()) a->categorias |= C_CRESTS;
  if(a->cabecada) { a->categorias |= C_TALISMA; a->inicio &= ~(1u << I_SKULL); }
  if(a->remocao && a->objetivo == OBJ_CRESTS) a->objetivo = OBJ_VELLUMS;
  if(a->remocao == 4) { a->antiSoftlock = true; a->fim = FIM_PHALANX; }
  if(s->dif == 5) { s->antiSoftlock = true; if(s->objetivo == OBJ_CRESTS) s->objetivo = OBJ_VELLUMS; }
}

// ------------------------------------------------------------------ peças
static void botao(int id, float x, float y, float l, float a, const char* s, bool cheio, float tam) {
  bool f = zona(id, x, y, l, a);
  moldura(x, y, l, a, 6, cheio ? (f ? ACENTO2 : ACENTO) : BOTAO, f ? (cheio ? BRANCO : FOCO) : cheio ? ACENTO2 : CAMPO_L, f ? 2.f : 1.f);
  escreve(x + l / 2, y + a / 2, s, tam, TEXTO, cheio, 1);
}
static void opcao(int id, float x, float y, float l, float a, const char* s, bool on, bool quadrada, const char* nota, bool morta, float tam) {
  bool f = !morta && zona(id, x, y, l, a);
  uint32_t fundo = on ? SEL : CARTAO, anel = morta ? FRACO : on ? ACENTO2 : APAGADO;
  if(f) moldura(x, y, l, a, 4, fundo, FOCO, 2);
  else if(on) caixa(x, y, l, a, 4, SEL);
  float cx = x + 20, cy = y + a / 2, r = quadrada ? 8.f : 9.f;
  moldura(cx - r, cy - r, 2 * r, 2 * r, quadrada ? 0 : r, fundo, anel, 2);
  if(on) caixa(cx - 4, cy - 4, 8, 8, quadrada ? 0.f : 4.f, BRANCO);
  float fim = escreve(x + 40, cy, s, tam, morta ? FRACO : TEXTO, false, 0);
  if(nota && *nota) {
    usa_letra(tam - 2, false, true);
    usa_cor(FRACO);
    TEXTMETRICW m;
    GetTextMetricsW(dc, &m);
    wchar_t* w = largo(nota);
    TextOutW(dc, (int) ((fim + 7) * k), (int) (cy * k - m.tmHeight / 2.0f + 0.5f), w, (int) wcslen(w));
  }
}
static void abas(int id, const char* const* nomes, int n, int qual, float l) {
  for(int i = 0; i < n; i++) {
    float x = 38 + i * (l + 4);
    bool f = zona(id + i, x, 64, l, 35);
    if(i == qual || f) moldura(x, 64, l, 36, 4, i == qual ? SEL : BOTAO, f ? BRANCO : ACENTO2, f ? 2.f : 1.f);
    else caixa(x, 64, l, 36, 4, BOTAO);
    if(i == qual) caixa(x, 96, l, 3, 0, CIANO);
    escreve(x + l / 2, 81, nomes[i], 15, i == qual ? TEXTO : APAGADO, true, 1);
  }
  caixa(28, 99, 1138, 2, 0, ACENTO2);
}
static void corta(char* s, float l) {                // não coube, com a letra em uso: termina em "..."
  size_t n = strlen(s);
  while(n && largura(s) > l) { do n--; while(n && (s[n] & 0xC0) == 0x80); strcpy(s + n, "..."); }
}
static void lista(int f, float xn, float x, float y, float l) { // nome à esquerda e a caixa que abre
  enum { ALT = 26 };
  bool aqui = zona(W_CAMPO + f, x, y, l, ALT);
  char s[90] = "";                                   // 80, e lugar pros três pontos
  escreve(xn, y + ALT / 2, nome_campo(f), 14, TEXTO, true, 0);
  moldura(x, y, l, ALT, 3, CAMPO, aqui || aberta == f + 1 ? FOCO : CAMPO_L, aqui || aberta == f + 1 ? 2.f : 1.f);
  if(f == F_EARLY) {
    for(int i = 0; i < 8; i++) if(rando_op.a.inicio >> cedo[i] & 1) { if(*s) strncat(s, ", ", 80 - strlen(s)); strncat(s, nome_item(cedo[i]), 80 - strlen(s)); }
    if(!*s) snprintf(s, sizeof s, "%s", t_early_none[en]);
  } else snprintf(s, sizeof s, "%s", nome_valor(f, le(f)));
  usa_letra(14, false, false);
  corta(s, l - 38);
  escreve(x + 10, y + ALT / 2, s, 14, TEXTO, false, 0);
  float cx = x + l - 15, cy = y + ALT / 2;
  traco(cx - 4, cy - 2, cx, cy + 2.5f, 1.8f, APAGADO);
  traco(cx, cy + 2.5f, cx + 4, cy - 2, 1.8f, APAGADO);
}

static void icone(int id, float x, float y) {        // Carregar (pasta) e Salvar (disquete), ao lado da lista de presets
  bool f = zona(id, x, y, 28, 26);
  uint32_t fundo = f ? CAMPO_L : BOTAO, cor = f ? BRANCO : APAGADO;
  moldura(x, y, 28, 26, 4, fundo, f ? FOCO : CAMPO_L, f ? 2.f : 1.f);
  if(id == W_CARREGA) {
    caixa(x + 6, y + 6, 7, 5, 1.5f, cor);
    caixa(x + 6, y + 8, 16, 12, 1.5f, cor);
    traco(x + 8, y + 12, x + 20, y + 12, 1.2f, fundo);
  } else {
    caixa(x + 7, y + 6, 14, 14, 1.5f, cor);
    caixa(x + 10, y + 6, 7, 5, 0, fundo);
    caixa(x + 10, y + 13, 8, 7, 0, fundo);
    caixa(x + 11.5f, y + 14.5f, 5, 5.5f, 0, cor);
  }
}

static void rodape(void) {
  bool f = false;
  char b[80];
  moldura(16, 576, 850, 82, 8, CARTAO, LINHA, 1);
  float fim = escreve(31, 596, t_seed[en], 15, TEXTO, true, 0);
  if(*recado) escreve(fim + 14, 596, recado, 14, recado_cor, false, 0);
  f = zona(W_SEED, 28, 612, 724, 35);
  moldura(28, 612, 724, 35, 3, CAMPO, f || escrevendo ? FOCO : CAMPO_L, f || escrevendo ? 2.f : 1.f);
  if(*rando_op.nome) fim = escreve(40, 630, rando_op.nome, 16, TEXTO, false, 0);
  else { fim = 40; if(!escrevendo) escreve(40, 630, t_seed_ph[en], 15, FRACO, false, 0); }
  if(escrevendo) caixa(fim + 1, 620, 2, 20, 0, FOCO);
  botao(W_SORTEIA, 762, 612, 92, 35, t_roll[en], false, 15);
  botao(W_SPOILER, 880, 586, 112, 50, "Spoiler", false, 17);
  botao(W_JOGA, 1004, 586, 174, 50, T("Jogar", "Play"), true, 21);
  snprintf(b, sizeof b, T("com a guia %s", "with the %s tab"), rando_op.guia ? t_tab_adv[en] : t_tab_simple[en]);
  escreve(1091, 648, b, 13, APAGADO, false, 1);
}

static void topo(const char* titulo) {
  for(int i = 0; i < pl * pa; i++) px[i] = FUNDO;
  moldura(16, 14, 1162, 550, 8, CARTAO, LINHA, 1);
  escreve(31, 40, titulo, 20, TEXTO, true, 0);
  botao(W_VOLTA, 1072, 24, 92, 32, T("Voltar", "Back"), false, 15);
}

static void seletor(float x, float y) {              // - 6 +, dentro da opção Chefes Sorteados
  char b[8];
  bool f = zona(W_NCHEFES, x, y, 64, 26);
  moldura(x, y, 64, 26, 3, CAMPO, f ? FOCO : CAMPO_L, f ? 2.f : 1.f);
  snprintf(b, sizeof b, "%d", rando_op.s.nChefes);
  escreve(x + 32, y + 13, b, 15, TEXTO, true, 1);
  caixa(x + 7, y + 12, 9, 2, 0, rando_op.s.nChefes > MIN_CHEFES ? CIANO : FRACO);
  uint32_t mais = rando_op.s.nChefes < MAX_CHEFES ? CIANO : FRACO;
  caixa(x + 48, y + 12, 9, 2, 0, mais);
  caixa(x + 51.5f, y + 8.5f, 2, 9, 0, mais);
}

static void simples(void) {
  const SorteioSimples* s = &rando_op.s;
  bool on[N_EXTRAS] = {s->antiSoftlock, s->puloSomulo, s->crest, s->cabecada, s->castelo};
  char b[1600];
  escreve(31, 124, t_diff[en], 15, TEXTO, true, 0);
  bool f = zona(W_DIF, 28, 138, 670, 40);
  moldura(28, 138, 670, 40, 4, CAMPO, f ? FOCO : CAMPO_L, f ? 2.f : 1.f);
  moldura(29, 139, 52, 38, 4, SEL, ACENTO2, 1);
  snprintf(b, sizeof b, "%d", s->dif);
  escreve(55, 158, b, 20, TEXTO, true, 1);
  for(int i = 0; i < 5; i++) caixa(90.f + i * 121, 151, 115, 14, 0, i < s->dif ? CIANO : SEL);
  escreve(31, 204, t_go[en], 19, TEXTO, true, 0);
  escreve(501, 204, t_mode[en], 19, TEXTO, true, 0);
  for(int i = 0; i < N_OBJETIVOS; i++) {
    int o = objetivos[i];
    bool nao = o == OBJ_CRESTS && s->dif == 5;
    opcao(W_OBJ + i, 28.f + i / 3 * 236, 222.f + i % 3 * 37, i < 3 ? 232.f : 222.f, 34, nome_objetivo(o), s->objetivo == o, false, nao ? T("(não na 5)", "(not on 5)") : "", nao, 15);
  }
  if(s->objetivo == OBJ_SORTEADOS) seletor(192, 300);
  escreve(31, 354, T("Chefe final", "Final boss"), 19, TEXTO, true, 0);
  static const float xf[N_FINAIS] = {28, 160, 404}, lf[N_FINAIS] = {128, 240, 200};
  for(int i = 0; i < N_FINAIS; i++) opcao(W_FINAL + i, xf[i], 372, lf[i], 34, nome_final(i), s->fim == i, false, "", false, 15);
  for(int i = 0; i < 4; i++) {
    opcao(W_MODO + i, 498, 222.f + i * 37, 200, 34, t_modos[i][en], s->modo == i, false, "", false, 15);
  }
  escreve(31, 429, t_extras[en], 19, TEXTO, true, 0);
  for(int i = 0; i < N_EXTRAS; i++) opcao(W_EXTRA + i, 28.f + i % 3 * 226, 447.f + i / 3 * 37, i % 3 < 2 ? 222.f : 218.f, 34, nome_extra(i), on[i], true, "", false, 15);
  moldura(710, 118, 454, 432, 2, PAINEL, LINHA, 1);
  float y = 132;
  y += paragrafo(726, y, 424, 100, desc_modo(s->modo), 14.5f, DESCR) + 9;
  snprintf(b, sizeof b, "%s %d: %s", t_diff[en], s->dif, t_dif_desc[s->dif - 1][en]);
  y += paragrafo(726, y, 424, 200, b, 14.5f, DESCR) + 9;
  int n = snprintf(b, sizeof b, "%s: %s", t_go[en], nome_objetivo(s->objetivo));
  if(s->objetivo == OBJ_SORTEADOS) n += snprintf(b + n, sizeof b - n, " (%d)", s->nChefes);
  n += snprintf(b + n, sizeof b - n, "\n%s: %s", T("Chefe final", "Final boss"), nome_final(s->fim));
  for(int i = 0; i < N_EXTRAS; i++) n += snprintf(b + n, sizeof b - n, "\n%s: %s", nome_extra(i), on[i] ? t_on[en] : t_off[en]);
  y += paragrafo(726, y, 424, 200, b, 14.5f, DESCR) + 12;
  const char* d = foco >= W_OBJ && foco < W_OBJ + N_OBJETIVOS ? desc_objetivo(objetivos[foco - W_OBJ]) : foco == W_NCHEFES ? desc_objetivo(OBJ_SORTEADOS) : foco >= W_FINAL && foco < W_FINAL + N_FINAIS ? desc_final(foco - W_FINAL) : foco == W_EXTRA + 4 ? desc_castelo() : foco >= W_EXTRA && foco < W_EXTRA + 4 ? t_extra_desc[foco - W_EXTRA][en] : foco >= W_MODO && foco < W_MODO + 4 && foco - W_MODO != s->modo ?
    desc_modo(foco - W_MODO) : NULL;
  if(d) {                                            // a opção em que a pessoa está
    caixa(726, y, 422, 1, 0, CAMPO_L);
    paragrafo(726, y + 9, 424, 540 - y - 9, d, 14.5f, CIANO);
  }
}

static void avancado(void) {
  static const uint8_t c1[12] = {F_PRESET, F_DIFF, F_LEVEL, F_ACCESS, F_GOAL, F_NCHEFES, F_CASTELO, F_FINAL, F_STARTER, F_HEAD, F_SOMULO, F_ANTI}, c2[5] = {F_REMOVAL, F_HP, F_EARLY, F_SHOP, F_VALUE}, c3[3] = {F_PACE, F_PLACEMENT, F_PRIO_STRENGTH};
  enum { Y0 = 112, P = 30, X2 = 420, X3 = 808 };
  const SorteioAvancado* a = &rando_op.a;
  char b[16];
  for(int i = 0; i < 12; i++) lista(c1[i], 31, 188, (float) (Y0 + i * P), i ? 212.f : 148.f);
  icone(W_CARREGA, 340, Y0);
  icone(W_GUARDA, 372, Y0);
  escreve(X2, Y0 + 13, t_campo[F_POOL][en], 14, TEXTO, true, 0);
  opcao(W_POOL + 8, X2 + 130, Y0, 130, 26, t_pool[8][en], a->sorteiaCategorias, true, "", false, 14);
  for(int i = 0; i < 8; i++) {
    bool presa = !a->sorteiaCategorias && ((i == 0 && precisa_crests()) || (i == 3 && a->cabecada)), morta = i < 7 && a->sorteiaCategorias;
    opcao(W_POOL + i, X2 - 3.f + i % 2 * 186, Y0 + 30.f + i / 2 * 30, 182, 27, t_pool[i][en], !morta && a->categorias & pools[i], true, presa ? t_fixed_crests[en] : "", morta, 14);
  }
  float y = Y0 + 5 * P + 6;
  escreve(X2, y + 13, t_campo[F_DENSITY][en], 14, TEXTO, true, 0);
  bool f = zona(W_CAMPO + F_DENSITY, X2 + 140, y, 229, 26);
  moldura(X2 + 140, y, 229, 26, 3, CAMPO, f ? FOCO : CAMPO_L, f ? 2.f : 1.f);
  moldura(X2 + 140, y, 46, 26, 3, SEL, ACENTO2, 1);
  snprintf(b, sizeof b, "%d", a->densidade);
  escreve(X2 + 163, y + 13, b, 16, TEXTO, true, 1);
  float q = a->densidade * 1.55f;
  caixa(X2 + 200, y + 11, 155, 4, 2, SEL);
  caixa(X2 + 200, y + 11, q + 2, 4, 2, CIANO);
  caixa(X2 + 193 + q, y + 6, 14, 14, 7, BRANCO);
  for(int i = 0; i < 5; i++) lista(c2[i], X2, X2 + 140, y + (i + 1) * P, 229);
  escreve(X3, Y0 + 13, t_campo[F_PROG][en], 14, CIANO, true, 0);
  for(int i = 0; i < 3; i++) lista(c3[i], X3, X3 + 112, (float) (Y0 + (i + 1) * P), 244);
  escreve(X3, Y0 + 4 * P + 13, t_campo[F_PRIO][en], 14, TEXTO, true, 0);
  for(int i = 0; i < 14; i++) {
    float x = X3 - 2.f + i % 2 * 181, yy = Y0 + 5.f * P + i / 2 * P;
    int p = a->prio[prios[i]];
    f = zona(W_PRIO + i, x, yy, 177, 26);
    moldura(x, yy, 177, 26, 3, CAMPO, f ? FOCO : CAMPO_L, f ? 2.f : 1.f);
    escreve(x + 9, yy + 13, nome_item(prios[i]), 14, TEXTO, false, 0);
    escreve(x + 168, yy + 13, t_valor[p > 0 ? V_EARLY : p < 0 ? V_LATE : V_DEFAULT][en], 12.5f, p ? CIANO : FRACO, false, 2);
  }
  moldura(28, 478, 1136, 78, 2, PAINEL, LINHA, 1);
  int d = aberta ? aberta - 1 : foco >= W_PRIO && foco < W_PRIO + 14 ? F_PRIO : foco >= W_POOL && foco < W_POOL + 9 ? F_POOL : foco >= W_CAMPO && foco < W_CAMPO + N_MEUS ? foco - W_CAMPO : foco == W_CARREGA || foco == W_GUARDA ? F_PRESET : F_DIFF;
  paragrafo(42, 483, 1108, 72, desc_campo(d), 13.5f, DESCR);
  if(!aberta) return;
  int fa = aberta - 1;                               // a lista aberta, por cima de tudo. Só ela recebe mouse e controle
  const Zona* z = acha(W_CAMPO + fa);
  if(!z) { aberta = 0; return; }
  aberta_x = z->x;
  aberta_l = fa == F_PRESET ? 480 : z->l;            // nome de preset pode ser comprido
  aberta_n = n_valores(fa);
  aberta_y = z->y + z->a + 2;
  if(aberta_y + aberta_n * 27 + 4 > 560) aberta_y = z->y - 2 - (aberta_n * 27 + 4);
  if(aberta_y < 104) aberta_y = 560.f - (aberta_n * 27 + 4);                      // não cabe nem embaixo nem em cima
  nz = 0;
  moldura(aberta_x, aberta_y, aberta_l, aberta_n * 27.f + 4, 3, CAMPO, FOCO, 1);
  for(int i = 0; i < aberta_n; i++) {
    float yy = aberta_y + 2 + i * 27;
    const char* nota = trava(fa, i);
    bool aqui = zona(W_ABERTA + i, aberta_x + 2, yy, aberta_l - 4, 27), on = fa == F_EARLY ? rando_op.a.inicio >> cedo[i] & 1 : le(fa) == i;
    if(aqui) caixa(aberta_x + 2, yy, aberta_l - 4, 27, 2, nota ? CARTAO : BOTAO);
    float x = aberta_x + 10;
    if(fa == F_EARLY) {
      moldura(x, yy + 6, 15, 15, 0, CAMPO, on ? ACENTO2 : APAGADO, 2);
      if(on) caixa(x + 4, yy + 10, 7, 7, 0, BRANCO);
      x += 24;
    }
    char s[90];
    snprintf(s, sizeof s, "%s", nome_valor(fa, i));
    usa_letra(14, on && fa != F_EARLY, false);
    corta(s, aberta_x + aberta_l - x - 10);
    float fim = escreve(x, yy + 13.5f, s, 14, nota ? FRACO : on ? CIANO : TEXTO, on && fa != F_EARLY, 0);
    if(nota) escreve(fim + 7, yy + 13.5f, nota, 11, FRACO, false, 0);
  }
}

static const uint8_t fases[9] = {1, 2, 3, 4, 5, 6, 7, 10, 0};                  // a última, só com o Shopsanity
static int n_fases(void) { return sorteio.regras.loja ? 9 : 8; }
static const char* const* nomes_fase(void) {
  static const char* n[2][9] = {{"Fase 1", "Fase 2", "Fase 3", "Fase 4", "Fase 5", "Fase 6", "Castelo", "Minigame", "Lojas"}, {"Stage 1", "Stage 2", "Stage 3", "Stage 4", "Stage 5", "Stage 6", "Castle", "Minigame", "Shops"}};
  return n[en];
}
static const char* item_de(int l) {                  // o que há no lugar, e o preço se for à venda
  static char s[80];
  if(l < N_LUGARES || l >= L_SALAS) return sorteio_item(sorteio.item[l], en);
  snprintf(s, sizeof s, "%s (%d G.P.)", sorteio_item(sorteio.item[l], en), sorteio.preco[l - N_LUGARES]);
  return s;
}
static bool pedido(int l) { return l < N_LUGARES && sorteio.chefes >> l & 1; }                    // chefe que o objetivo Chefes Sorteados pede
static void resumo(char* s, int tam) {               // objetivo, com os chefes pedidos, e o último chefe
  int n = snprintf(s, tam, "%s: %s   |   %s: %s", t_go[en], nome_objetivo(sorteio.regras.objetivo), T("Chefe final", "Final boss"), nome_final(sorteio.regras.fim));
  if(sorteio.regras.castelo) n += snprintf(s + n, tam - n, "   |   %s", nome_castelo());
  for(int l = 0, q = 0; l < N_LUGARES && n < tam; l++) if(pedido(l)) n += snprintf(s + n, tam - n, "%s%s", q++ ? ", " : "\n", sorteio_chefe(l));
}
static bool mostra(int l) { return sorteio_tem(&sorteio, l) && !(l >= L_SALAS && sorteio.item[l] == I_COMUM); }      // a sala do Insano que não ganhou item não interessa
static void spoiler(void) {
  char r[400];
  resumo(r, sizeof r);
  paragrafo(130, 20, 930, 40, r, 13.5f, DESCR);
  abas(W_FASE, nomes_fase(), n_fases(), guia_sp, 104);
  for(int l = 0, n = 0; l < sorteio.n; l++) {
    if(sorteio_fase(l) != fases[guia_sp] || !mostra(l)) continue;
    float x = 28.f + n / 12 * 574, y = 114.f + n % 12 * 36;
    moldura(x, y, 562, 33, 3, CAMPO, CAMPO_L, 1);
    escreve(x + 12, y + 17, sorteio_lugar(&sorteio, l, en), 15, pedido(l) ? CIANO : APAGADO, pedido(l), 0);
    escreve(x + 550, y + 17, item_de(l), 15, TEXTO, true, 2);
    n++;
  }
  moldura(16, 576, 974, 82, 8, CARTAO, LINHA, 1);
  float fim = escreve(31, 596, t_seed[en], 15, TEXTO, true, 0);
  if(*recado) escreve(fim + 14, 596, recado, 14, recado_cor, false, 0);
  escreve(31, 630, rando_op.nome, 17, TEXTO, false, 0);
  botao(W_SALVA, 1004, 596, 174, 50, T("Salvar em texto", "Save as text"), false, 16);
}

const uint32_t* tela_desenha(const Config* c, int l, int a, bool* nova) {
  int e = c->idioma == 1;
  *nova = false;
  if(!prepara(l, a)) return NULL;
  if(e != en) sujo = true;
  if(!sujo) return px;
  en = e;
  sujo = false;
  *nova = true;
  nz = 0;
  topo(no_spoiler ? "Spoiler" : "Randomizer");
  if(no_spoiler) spoiler();
  else {
    const char* g[2] = {t_tab_simple[en], t_tab_adv[en]};
    abas(W_GUIA, g, 2, rando_op.guia, 124);
    rodape();
    if(rando_op.guia) avancado(); else simples();
  }
  GdiFlush();
  return px;
}

// ------------------------------------------------------------------ o que cada peça faz
static void diz(uint32_t cor, const char* s) { snprintf(recado, sizeof recado, "%s", s); recado_cor = cor; sujo = true; }

static void monta_seed(void) {                       // o texto da seed com o que está marcado; sem nome, sorteia um
  char l[300];
  if(!rando_op.nome[strspn(rando_op.nome, " ")]) {
    Acaso a;
    LARGE_INTEGER q;
    QueryPerformanceCounter(&q);
    acaso_semeia(&a, (uint64_t) q.QuadPart ^ (uint64_t) GetTickCount64() << 20);
    sorteio_nome(&a, rando_op.nome, sizeof rando_op.nome);
  } else {
    char b[sizeof rando_op.nome];
    sorteio_semente(rando_op.nome, b, sizeof b);     // com as iniciais maiúsculas, como a seed é mostrada
    strcpy(rando_op.nome, b);
  }
  if(rando_op.guia) sorteio_escreve_avancado(&rando_op.a, l, sizeof l); else sorteio_escreve_simples(&rando_op.s, l, sizeof l);
  snprintf(tela_seed, sizeof tela_seed, "%s L%d\t%s", l, LOGICA_ATUAL, rando_op.nome);
}

void tela_erro(void) {
  char s[200];
  snprintf(s, sizeof s, T("\"%s\" não fechou com essas opções. Tente outro nome.", "\"%s\" does not work with these options. Try another name."), rando_op.nome);
  diz(RUIM, s);
}

static void escreve_texto(FILE* f) {
  char l[300];
  snprintf(l, sizeof l, "%.*s", (int) strcspn(tela_seed, "\t"), tela_seed);
  const SorteioRegras* r = &sorteio.regras;
  fprintf(f, "Demon's Crest Recomp - Randomizer\n\nSeed: %s\n%s: %s\n", rando_op.nome, T("Guia", "Tab"), rando_op.guia ? t_tab_adv[en] : t_tab_simple[en]);
  if(!rando_op.guia) fprintf(f, "%s: %s\n%s: %d\n", t_mode[en], t_modos[rando_op.s.modo][en], t_diff[en], r->dif);
  char res[400];
  resumo(res, sizeof res);
  fprintf(f, "%s\n", res);
  fprintf(f, "%s: %s\n", T("Crest inicial", "Starting crest"), sorteio.crest == CREST_ORIGINAL ? sorteio_item(I_FIRE, en) : sorteio_item(sorteio.crest, en));
  const char *sim = t_valor[V_YES][en], *nao = t_valor[V_NO][en];
  fprintf(f, "%s: %s\n%s: %s\n%s: %s\n", t_extra[0][en], r->antiSoftlock ? sim : nao, t_extra[1][en], r->puloSomulo ? sim : nao, t_extra[3][en], r->cabecada ? sim : nao);
  fprintf(f, "%s: %s", t_campo[F_SHOP][en], r->loja ? sim : nao);
  fprintf(f, r->loja ? " (%s: %s)\n" : "\n", t_campo[F_VALUE][en], t_preco[r->valor][en]);
  if(sorteio.fora) {
    fprintf(f, "%s:", T("Fora do jogo", "Out of the game"));
    for(int i = 0, n = 0; i < N_ITENS; i++) if(sorteio.fora >> i & 1) fprintf(f, "%s %s", n++ ? "," : "", sorteio_item(i, en));
    fputc('\n', f);
  }
  fprintf(f, "%s: %s\n", T("Código das opções", "Options code"), l);
  for(int i = 0; i < n_fases(); i++) {
    fprintf(f, "\n== %s ==\n", nomes_fase()[i]);
    for(int j = 0; j < sorteio.n; j++) if(sorteio_fase(j) == fases[i] && mostra(j)) fprintf(f, "%s: %s\n", sorteio_lugar(&sorteio, j, en), item_de(j));
  }
  fprintf(f, "\n\n%s\n", T("ORDEM EM QUE DÁ PRA PEGAR (cada etapa abre com os itens das anteriores)", "ORDER IN WHICH THEY CAN BE REACHED (each step opens with the items of the previous ones)"));
  for(int e = 1; e <= sorteio.esferas; e++) {
    fprintf(f, "\n-- %d --\n", e);
    for(int j = 0; j < sorteio.n; j++) if(sorteio.esfera[j] == e && mostra(j)) fprintf(f, "%s: %s\n", sorteio_lugar(&sorteio, j, en), item_de(j));
  }
}

static void salva_texto(void) {                      // só quando a pessoa pede; a mesma seed não é escrita de novo
  static char escrita[TAM_SEED + 2];
  char esta[TAM_SEED + 2], nome[120], s[200];
  snprintf(esta, sizeof esta, "%d%s", en, tela_seed);
  int n = snprintf(nome, sizeof nome, "spoilers/%s.txt", rando_op.nome);
  for(int i = 9; i < n - 4; i++) if((unsigned char) nome[i] < 32 || strchr("\\/:*?\"<>|", nome[i])) nome[i] = '_';
  if(strcmp(esta, escrita)) {
    _mkdir("spoilers");
    FILE* f = fopen(nome, "w");
    if(!f) { diz(RUIM, T("Não consegui salvar o arquivo.", "Could not save the file.")); return; }
    escreve_texto(f);
    fclose(f);
    strcpy(escrita, esta);
  }
  snprintf(s, sizeof s, "%s %s", T("Salvo em", "Saved to"), nome);
  diz(BOM, s);
}

// --- presets: a lista é a pasta presets/, ao lado do programa. O disco só é tocado quando a pessoa pede
static bool usa_arquivo(const char* arquivo, const char* nome) {
  SorteioAvancado a;
  int dif;
  char dele[TAM_PRESET];
  if(!preset_le(arquivo, &a, &dif, dele)) { diz(RUIM, T("Não consegui ler esse preset.", "Could not read that preset.")); return false; }
  rando_op.a = a;
  rando_op.dif = dif;
  snprintf(rando_op.preset, sizeof rando_op.preset, "%s", nome);
  acerta();
  opcoes_texto(preset_como, sizeof preset_como);
  pro_simples();
  return true;
}
static bool usa_preset(const char* nome) {
  char arq[120], n[TAM_PRESET];
  snprintf(n, sizeof n, "%s", nome);                 // o nome pode ser o da própria lista, que muda
  preset_arquivo(n, arq, sizeof arq);
  if(usa_arquivo(arq, n)) return true;
  n_presets = preset_lista(presets);                 // apagado ou estragado: a lista se acerta
  return false;
}

static bool pede_preset(bool salvar, char* arquivo, int tam) {
  if(*tela_arquivo) {
    if(!strcmp(tela_arquivo, "-")) return false;
    snprintf(arquivo, tam, "%s", tela_arquivo);
    strcpy(tela_arquivo, "-");
    return true;
  }
  wchar_t nome[1024] = L"", pasta[1024];
  if(salvar) wcscpy(nome, largo(preset_atual() ? rando_op.preset : "Preset"));
  if(!GetFullPathNameW(L"" PASTA_PRESETS, 1024, pasta, NULL)) return false;
  OPENFILENAMEW o = {.lStructSize = sizeof o, .hwndOwner = GetActiveWindow(), .lpstrFile = nome, .nMaxFile = 1024, .lpstrInitialDir = pasta, .lpstrDefExt = L"json",
    .lpstrTitle = salvar ? T(L"Salvar preset", L"Save preset") : T(L"Carregar preset", L"Load preset"), .lpstrFilter = L"Preset (*.json)\0*.json\0",
    .Flags = OFN_HIDEREADONLY | OFN_NOCHANGEDIR | (salvar ? OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST : OFN_FILEMUSTEXIST)};
  bool ok = salvar ? GetSaveFileNameW(&o) : GetOpenFileNameW(&o);
  segurado = -1;                                     // o botão que abriu a pergunta já foi solto
  return ok && WideCharToMultiByte(CP_UTF8, 0, nome, -1, arquivo, tam, NULL, NULL) > 0;
}

static void poe_na_lista(const char* nome) {         // garante um arquivo com essas opções na pasta; se já há outro com o nome, sem passar por cima dele
  char n[TAM_PRESET], arq[120], base[TAM_PRESET], lido[TAM_PRESET], quer[250], tem[250];
  SorteioAvancado a;
  int dif;
  snprintf(base, sizeof base, "%s", nome);
  strcpy(n, base);
  opcoes_texto(quer, sizeof quer);
  for(int i = 2; i < 100; i++) {
    preset_arquivo(n, arq, sizeof arq);
    FILE* f = _wfopen(largo(arq), L"rb");
    if(!f) { preset_grava(arq, &rando_op.a, rando_op.dif, n); break; }
    fclose(f);
    if(preset_le(arq, &a, &dif, lido)) {
      int k = snprintf(tem, sizeof tem, "%d ", dif);
      sorteio_escreve_avancado(&a, tem + k, sizeof tem - k);
      if(!strcmp(tem, quer)) break;
    }
    size_t t = strlen(base);
    while(t > TAM_PRESET - 7) { do t--; while(t && (base[t] & 0xC0) == 0x80); }
    snprintf(n, sizeof n, "%.*s (%d)", (int) t, base, i);
  }
  strcpy(rando_op.preset, n);
  strcpy(preset_como, quer);
  n_presets = preset_lista(presets);
}

static TelaAcao preset_botao(bool salvar) {
  char arq[1100], nome[TAM_PRESET], s[200];
  _mkdir(PASTA_PRESETS);                             // a pergunta abre nela
  if(!pede_preset(salvar, arq, sizeof arq)) return TELA_NADA;
  preset_nome(arq, nome);
  if(salvar) {
    if(!preset_grava(arq, &rando_op.a, rando_op.dif, nome)) { diz(RUIM, T("Não consegui salvar o preset.", "Could not save the preset.")); return TELA_NADA; }
  } else if(!usa_arquivo(arq, nome)) return TELA_NADA;
  poe_na_lista(nome);
  snprintf(s, sizeof s, "%s: %s", salvar ? T("Preset salvo", "Preset saved") : T("Preset carregado", "Preset loaded"), rando_op.preset);
  diz(BOM, s);
  return TELA_MUDOU;
}

static TelaAcao faz(int id, int lado) {   // lado = 0 confirma; -1 ou 1 = botão direito ou setas, onde há valor pra mudar
  SorteioSimples* s = &rando_op.s;
  sujo = true;
  if(id != W_SALVA) recado[0] = 0;
  if(id >= W_ABERTA) {
    int f = aberta - 1;
    bool ok = poe(f, id - W_ABERTA);
    if(ok) pro_simples();
    if(f != F_EARLY && ok) { aberta = 0; foco = W_CAMPO + f; }
    return ok ? TELA_MUDOU : TELA_NADA;
  }
  if(id >= W_FASE && id < W_FASE + 9) { guia_sp = id - W_FASE; return TELA_NADA; }
  if(id >= W_PRIO && id < W_PRIO + 14) {             // Padrão, Cedo, Tarde
    int8_t* p = &rando_op.a.prio[prios[id - W_PRIO]];
    *p = (int8_t) (lado < 0 ? (*p == 0 ? -1 : *p < 0 ? 1 : 0) : *p == 0 ? 1 : *p > 0 ? -1 : 0);
    return TELA_MUDOU;
  }
  if(id >= W_POOL && id < W_POOL + 9) return poe_pool(id - W_POOL) ? TELA_MUDOU : TELA_NADA;
  if(id == W_CAMPO + F_DENSITY) {
    int v = rando_op.a.densidade + lado * 5;
    v = v < 0 ? 0 : v > 100 ? 100 : v;
    if(!lado || v == rando_op.a.densidade) return TELA_NADA;
    rando_op.a.densidade = v;
    rando_op.dif = 0;
    return TELA_MUDOU;
  }
  if(id >= W_CAMPO && id < W_CAMPO + N_MEUS) {
    int f = id - W_CAMPO, v = le(f);
    if(lado && f != F_EARLY) {
      do v += lado; while(v >= 0 && v < n_valores(f) && trava(f, v));
      if(!poe(f, v)) return TELA_NADA;
      pro_simples();
      return TELA_MUDOU;
    }
    aberta = f + 1;
    foco = W_ABERTA + (f == F_EARLY ? 0 : v);
    return TELA_NADA;
  }
  if(id >= W_EXTRA && id < W_EXTRA + N_EXTRAS) {
    int i = id - W_EXTRA;
    if(i == 0 && s->dif == 5 && s->antiSoftlock) { diz(RUIM, T("Na dificuldade 5 a Prevenção Anti-Softlock fica sempre ligada.", "On difficulty 5 the Anti-Softlock Prevention is always on.")); return TELA_NADA; }
    bool* v[N_EXTRAS] = {&s->antiSoftlock, &s->puloSomulo, &s->crest, &s->cabecada, &s->castelo};
    *v[i] = !*v[i];
    pro_avancado();
    return TELA_MUDOU;
  }
  if(id >= W_MODO && id < W_MODO + 4) { s->modo = id - W_MODO; return TELA_MUDOU; }
  if(id >= W_OBJ && id < W_OBJ + N_OBJETIVOS) { s->objetivo = objetivos[id - W_OBJ]; pro_avancado(); return TELA_MUDOU; }
  if(id >= W_FINAL && id < W_FINAL + N_FINAIS) {
    s->fim = id - W_FINAL;
    if(s->fim != FIM_PHALANX && rando_op.a.remocao == 4) { rando_op.a.remocao = 3; rando_op.dif = 0; }                    // sem Air e sem Tornado não se chega nele
    pro_avancado();
    return TELA_MUDOU;
  }
  if(id == W_NCHEFES) {
    int v = s->nChefes + (lado ? lado : 1);
    if(v > MAX_CHEFES && !lado) v = MIN_CHEFES;
    if(v < MIN_CHEFES || v > MAX_CHEFES) return TELA_NADA;
    s->nChefes = v;
    pro_avancado();
    return TELA_MUDOU;
  }
  switch(id) {
    case W_GUIA: case W_GUIA + 1: rando_op.guia = id - W_GUIA; return TELA_MUDOU;
    case W_VOLTA: return tela_volta();
    case W_DIF: {
      int v = s->dif + (lado ? lado : 1);
      s->dif = v < 1 ? 1 : v > 5 ? (lado ? 5 : 1) : v;
      acerta();                                      // a 5 liga o anti-softlock e não aceita "4 crests"
      pro_avancado();
      return TELA_MUDOU;
    }
    case W_SEED: escrevendo = true; return TELA_NADA;
    case W_SORTEIA: rando_op.nome[0] = 0; monta_seed(); return TELA_MUDOU;
    case W_JOGA: monta_seed(); return TELA_JOGA;
    case W_SPOILER:
      monta_seed();
      if(!sorteio_da_linha(rom, tela_seed, rando_op.nome, &sorteio, NULL, NULL, 0)) { tela_erro(); return TELA_MUDOU; }
      no_spoiler = true;
      guia_sp = 0;
      foco = W_FASE;
      return TELA_MUDOU;
    case W_SALVA: salva_texto(); return TELA_NADA;
    case W_CARREGA: case W_GUARDA: return preset_botao(id == W_GUARDA);
  }
  return TELA_NADA;
}

void tela_abre(const uint8_t* r) {
  rom = r;
  abriu = true;
  n_presets = preset_lista(presets);
  if(*rando_op.preset) {                             // as opções dele, pra saber se ainda são as que estão marcadas
    RandoOpcoes antes = rando_op;
    char arq[120], n[TAM_PRESET];
    preset_arquivo(rando_op.preset, arq, sizeof arq);
    preset_como[0] = 0;
    if(preset_le(arq, &rando_op.a, &rando_op.dif, n)) { acerta(); opcoes_texto(preset_como, sizeof preset_como); }
    rando_op = antes;
  }
  if(rando_op.guia) pro_simples(); else pro_avancado();                          // config.ini de antes, com as guias diferentes: vale a que estava aberta
  no_spoiler = escrevendo = false;
  aberta = 0;
  recado[0] = 0;
  foco = W_JOGA;
  segurado = -1;
  sujo = true;
}

bool tela_escrevendo(void) { return escrevendo; }
int tela_foco(void) { return foco; }
const char* tela_preset(void) { return !abriu || preset_atual() ? rando_op.preset : ""; }          // sem abrir a tela, fica o que veio do config.ini

TelaAcao tela_volta(void) {
  sujo = true;
  if(aberta) { foco = W_CAMPO + aberta - 1; aberta = 0; return TELA_NADA; }
  if(escrevendo) { escrevendo = false; return TELA_NADA; }
  recado[0] = 0;
  if(no_spoiler) { no_spoiler = false; foco = W_SPOILER; return TELA_NADA; }
  return TELA_VOLTA;
}

static void anda(int dx, int dy) {                   // a peça mais perto nessa direção
  const Zona* z = acha(foco);
  int melhor = 0;
  float menor = 1e9f;
  if(!z) { foco = nz ? zonas[0].id : 0; return; }
  for(int i = 0; i < nz; i++) {
    const Zona* o = &zonas[i];
    if(o == z) continue;
    float ao = dy ? (dy > 0 ? o->y - (z->y + z->a) : z->y - (o->y + o->a)) : dx > 0 ? o->x - (z->x + z->l) : z->x - (o->x + o->l);          // distância na direção
    float fora = dy ? fmaxf(0, fmaxf(o->x - (z->x + z->l), z->x - (o->x + o->l))) : fmaxf(0, fmaxf(o->y - (z->y + z->a), z->y - (o->y + o->a)));
    float meio = dy ? fabsf(o->x - z->x) : fabsf(o->y + o->a / 2 - z->y - z->a / 2);
    if(ao < -3) continue;
    float d = ao + fora * 3 + meio * 0.2f;
    if(d < menor) { menor = d; melhor = o->id; }
  }
  if(melhor) { foco = melhor; escrevendo = foco == W_SEED; }                      // chegou no nome pelo teclado ou controle: já pode escrever
}

TelaAcao tela_quadro(int b) {
  int novos = segurado < 0 ? 0 : b & ~segurado;
  tempo = b == segurado ? tempo + 1 : 0;
  if(tempo >= 24 && tempo % 5 == 0) novos |= b & (BT_CIMA | BT_BAIXO | BT_ESQ | BT_DIR);
  segurado = b;
  if(!novos) return TELA_NADA;
  sujo = true;
  int lado = novos & BT_DIR ? 1 : novos & BT_ESQ ? -1 : 0, troca = novos & BT_R ? 1 : novos & BT_L ? -1 : 0;
  if(novos & BT_B) return tela_volta();
  if(troca && !aberta && !escrevendo) {
    if(no_spoiler) { guia_sp = (guia_sp + troca + n_fases()) % n_fases(); if(foco >= W_FASE && foco < W_FASE + 9) foco = W_FASE + guia_sp; return TELA_NADA; }
    foco = W_GUIA + !rando_op.guia;
    return faz(foco, 0);
  }
  if(novos & (BT_CIMA | BT_BAIXO)) { anda(0, novos & BT_BAIXO ? 1 : -1); return TELA_NADA; }
  if(lado && (foco == W_DIF || foco == W_NCHEFES || foco == W_CAMPO + F_DENSITY)) return faz(foco, lado);
  if(lado && !aberta) { anda(lado, 0); return TELA_NADA; }
  if(novos & (BT_A | BT_START | BT_Y)) {
    if(escrevendo) { escrevendo = false; foco = W_JOGA; return TELA_MUDOU; }       // Enter no nome: vai pro Jogar
    return faz(foco, 0);
  }
  return TELA_NADA;
}

TelaAcao tela_mouse(int x, int y, int clique, int roda) {
  const Zona* z = NULL;
  for(int i = nz - 1; i >= 0 && !z; i--) if(x >= zonas[i].x && x < zonas[i].x + zonas[i].l && y >= zonas[i].y && y < zonas[i].y + zonas[i].a) z = &zonas[i];
  int id = z ? z->id : 0;
  if(clique == 3) {                                  // arrastando: só a densidade e a dificuldade acompanham
    if(foco != W_CAMPO + F_DENSITY && foco != W_DIF) return TELA_NADA;
    id = foco;
    z = acha(id);
    if(!z || y < z->y - 30 || y > z->y + z->a + 30) return TELA_NADA;
  } else if(!escrevendo && id && id != foco) { foco = id; sujo = true; }
  if(roda) return id == W_DIF || id == W_NCHEFES || id == W_CAMPO + F_DENSITY || (id >= W_CAMPO && id < W_CAMPO + N_MEUS && id != W_CAMPO + F_EARLY) ? faz(id, roda) : TELA_NADA;
  if(!clique) return TELA_NADA;
  sujo = true;
  if(!id) {                                          // clique no vazio: fecha a lista, para de escrever
    if(aberta) return tela_volta();
    escrevendo = false;
    return TELA_NADA;
  }
  if(escrevendo && id != W_SEED) { escrevendo = false; foco = id; }
  if(clique == 2 && !(id >= W_PRIO && id < W_PRIO + 14)) return tela_volta();
  if(id == W_DIF && x >= 88) {
    int v = (x - 90) / 121 + 1;
    v = v < 1 ? 1 : v > 5 ? 5 : v;
    if(v == rando_op.s.dif) return TELA_NADA;
    recado[0] = 0;
    rando_op.s.dif = v;
    acerta();
    pro_avancado();
    return TELA_MUDOU;
  }
  if(id == W_CAMPO + F_DENSITY) {
    int v = (int) ((x - z->x - 60) / 1.55f + 0.5f);
    v = v < 0 ? 0 : v > 100 ? 100 : v;
    if(v == rando_op.a.densidade) return TELA_NADA;
    rando_op.a.densidade = v;
    rando_op.dif = 0;
    return TELA_MUDOU;
  }
  if(id == W_NCHEFES) return faz(id, x < z->x + 32 ? -1 : 1);
  return faz(id, clique == 2 ? -1 : 0);
}

TelaAcao tela_letras(const char* s) {
  if(!escrevendo || no_spoiler) return TELA_NADA;
  char* n = rando_op.nome;
  size_t t = strlen(n);
  bool mudou = false;
  while(*s) {
    int c = (unsigned char) *s, b = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;                 // letra inteira ou nada
    if(strlen(s) < (size_t) b) break;
    if(c >= 32 && c != 127 && t + b < sizeof rando_op.nome) { memcpy(n + t, s, b); t += b; n[t] = 0; mudou = true; }
    s += b;
  }
  usa_letra(16, false, false);                       // o nome tem que caber no campo
  while(t && largura(n) > 690) { do t--; while(t && (n[t] & 0xC0) == 0x80); n[t] = 0; }
  sujo = true;
  recado[0] = 0;
  return mudou ? TELA_MUDOU : TELA_NADA;
}

TelaAcao tela_apaga(bool tudo) {
  if(!escrevendo || !rando_op.nome[0]) return TELA_NADA;
  size_t t = strlen(rando_op.nome);
  do t--; while(t && (rando_op.nome[t] & 0xC0) == 0x80);
  rando_op.nome[tudo ? 0 : t] = 0;
  sujo = true;
  return TELA_MUDOU;
}

bool tela_previa(const char* pasta, const uint8_t* r) {
  static const char* nomes[10] = {"simples", "avancado", "lista", "nome", "spoiler", "lojas", "presets", "dark_demon", "lista_final", "spoiler_chefes"};
  const RandoOpcoes antes = rando_op;
  Config c = {0};
  char arq[600];
  bool nova;
  for(c.idioma = 0; c.idioma < 2; c.idioma++) for(int i = 0; i < 10; i++) {
    rando_op = antes;
    if(i > 6) { rando_op.s.objetivo = rando_op.a.objetivo = OBJ_SORTEADOS; rando_op.s.castelo = rando_op.a.castelo = true; rando_op.s.fim = rando_op.a.fim = i == 9 ? FIM_DEMON : FIM_HEAVEN; if(i == 9) rando_op.s.nChefes = rando_op.a.nChefes = MAX_CHEFES; }
    tela_abre(r);
    snprintf(rando_op.nome, sizeof rando_op.nome, "Flier Hydra Crawler Air Belth");
    rando_op.guia = i == 1 || i == 2 || i == 5 || i == 6 || i == 8;
    if(i == 5) rando_op.a.loja = 1;
    if(i == 6) { n_presets = 3; strcpy(presets[0], "Corrida de sexta"); strcpy(presets[1], "Preset DemonRando - Tornado Holothurion Firebrand Colosse"); strcpy(presets[2], "Só poções"); }
    foco = i == 7 ? W_EXTRA + 4 : i == 0 ? W_EXTRA + 2 : i == 1 ? W_CAMPO + F_ACCESS : W_SEED;
    if(i == 3) { strcpy(rando_op.nome, "Live de Sexta"); escrevendo = true; }
    if(!tela_desenha(&c, RT_L, RT_A, &nova)) return false;
    if(i == 2) faz(W_CAMPO + F_STARTER, 0);
    if(i == 8) faz(W_CAMPO + F_CASTELO, 0);
    if(i == 4 || i == 5 || i == 9) { faz(W_SPOILER, 0); guia_sp = i == 5 ? 8 : i == 4 ? 2 : 4; }
    if(i == 6) { strcpy(rando_op.preset, presets[1]); opcoes_texto(preset_como, sizeof preset_como); faz(W_CAMPO + F_PRESET, 0); }
    sujo = true;
    tela_desenha(&c, RT_L, RT_A, &nova);
    snprintf(arq, sizeof arq, "%s/%d_%s_%s.bmp", pasta, i + 1, nomes[i], c.idioma ? "en" : "pt");
    FILE* f = fopen(arq, "wb");
    if(!f) return false;
    uint32_t h[13] = {54 + RT_L * RT_A * 4, 0, 54, 40, RT_L, (uint32_t) -RT_A, 1 | 32 << 16, 0, RT_L * RT_A * 4, 0, 0, 0, 0};
    fwrite("BM", 1, 2, f);
    fwrite(h, 4, 13, f);
    fwrite(px, 4, RT_L * RT_A, f);
    fclose(f);
  }
  rando_op = antes;
  return true;
}
