#include "menu.h"
#include "canais.h"
#ifdef DC_PACOTE                                     // no pacote, a arte vem do arte.c
#include "modulo.h"
#define FIG(n) (rt_arte.n)
#define placa_px FIG(placa).px
#define placa_l FIG(placa).l
#define placa_a FIG(placa).a
#define painel_px FIG(painel).px
#define painel_l FIG(painel).l
#define painel_a FIG(painel).a
#define brasao_px FIG(brasao).px
#define brasao_l FIG(brasao).l
#define brasao_a FIG(brasao).a
#define cursor_px FIG(cursor).px
#define cursor_l FIG(cursor).l
#define cursor_a FIG(cursor).a
#define fonte_px FIG(fonte)
#define fonte_cor FIG(fonte_cor)
#define marrom FIG(marrom)
#else
#include "../gerado/arte.h"
#endif
#include <stdio.h>
#include <string.h>

enum { LARG = 256, ALT = 224 };
enum { BT_B = 1, BT_Y = 2, BT_START = 8, BT_CIMA = 16, BT_BAIXO = 32, BT_ESQ = 64, BT_DIR = 128, BT_A = 256, BT_L = 1024, BT_R = 2048 };
enum { PRETO = 0xFF000000u };
static const uint32_t cinza_cor[4] = {0, 0xFFDEDEDEu, 0xFFA0A0A0u, 0xFF484848u};     // os 3 tons da fonte em cinza: opção não escolhida

typedef enum { IT_INICIAR, IT_OPCOES, IT_SOBRE, IT_YOUTUBE, IT_TWITCH, IT_SAIR, IT_TELA_CHEIA, IT_ESCALA, IT_VOLUME, IT_MUSICA, IT_EFEITOS, IT_LENTIDAO, IT_IDIOMA, IT_VOLTAR, IT_REINICIAR, IT_PADRAO, IT_BOTAO, IT_RAPIDO = IT_BOTAO + N_ENTRADAS, IT_SWAP, IT_RANDO, IT_INICIO, IT_VERSAO, N_ITENS } Item;
// nome (até 17 letras) e duas linhas de explicação (até 26 letras cada), em português e em inglês
static const struct { const char *nome, *l1, *l2; } itens[N_ITENS][2] = {
  [IT_INICIAR] = {{"INICIAR JOGO", "COMEÇA PELA ABERTURA.", ""}, {"START GAME", "FROM THE OPENING.", ""}},
  [IT_RANDO] = {{"RANDOMIZER", "OS ITENS TROCAM DE LUGAR.", ""}, {"RANDOMIZER", "THE ITEMS CHANGE PLACES.", ""}},
  [IT_INICIO] = {{"MENU INICIAL", "SAI DESTA PARTIDA.", "PERDE O QUE NÃO SALVOU."}, {"MAIN MENU", "LEAVES THIS GAME.", "UNSAVED PROGRESS IS LOST."}},
  [IT_OPCOES] = {{"OPÇÕES", "TELA, SOM E VELOCIDADE.", "NO JOGO, APERTE F1."}, {"OPTIONS", "SCREEN, SOUND AND SPEED.", "IN GAME, PRESS F1."}},
  [IT_SOBRE] = {{"SOBRE", "QUEM FEZ ESTA VERSÃO.", ""}, {"ABOUT", "WHO MADE THIS VERSION.", ""}},
  [IT_SAIR] = {{"SAIR", "FECHA O PROGRAMA.", ""}, {"EXIT", "CLOSES THE PROGRAM.", ""}},
  [IT_TELA_CHEIA] = {{"TELA CHEIA", "MUDA AGORA E CONTINUA", "ASSIM AO ABRIR DE NOVO."}, {"FULL SCREEN", "CHANGES NOW AND IS KEPT", "FOR THE NEXT TIME."}},
  [IT_ESCALA] = {{"TAMANHO DA JANELA", "VEZES O TAMANHO ORIGINAL.", "ESQUERDA E DIREITA."}, {"WINDOW SIZE", "TIMES THE ORIGINAL SIZE.", "LEFT AND RIGHT."}},
  [IT_VOLUME] = {{"VOLUME", "MÚSICA E EFEITOS JUNTOS.", "ESQUERDA E DIREITA."}, {"VOLUME", "MUSIC AND EFFECTS.", "LEFT AND RIGHT."}},
  [IT_MUSICA] = {{"MÚSICA", "LIGA OU DESLIGA", "SÓ A MÚSICA."}, {"MUSIC", "TURNS ONLY THE MUSIC", "ON OR OFF."}},
  [IT_EFEITOS] = {{"EFEITOS", "LIGA OU DESLIGA", "SÓ OS EFEITOS SONOROS."}, {"SOUND EFFECTS", "TURNS ONLY THE EFFECTS", "ON OR OFF."}},
  [IT_LENTIDAO] = {{"REMOVER LENTIDÃO", "SIM: REMOVE O LAG DO JOGO.", "NÃO: IGUAL AO CONSOLE."}, {"REMOVE SLOWDOWN", "YES: REMOVES THE GAME LAG.", "NO: SAME AS THE CONSOLE."}},
  [IT_IDIOMA] = {{"IDIOMA", "MUDA O TEXTO DO MENU.", "O JOGO SEGUE EM INGLÊS."}, {"LANGUAGE", "CHANGES THE MENU TEXT.", "THE GAME IS IN ENGLISH."}},
  [IT_VOLTAR] = {{"VOLTAR", "VOLTA PARA O MENU.", ""}, {"BACK", "BACK TO THE MENU.", ""}},
  [IT_REINICIAR] = {{"REINICIAR O JOGO", "VOLTA PARA A ABERTURA.", "PERDE O QUE NÃO SALVOU."}, {"RESET GAME", "BACK TO THE OPENING.", "UNSAVED PROGRESS IS LOST."}},
  [IT_PADRAO] = {{"RESTAURAR PADRÃO", "TECLADO E CONTROLE COMO", "VIERAM DE FÁBRICA."}, {"RESTORE DEFAULTS", "KEYBOARD AND GAMEPAD", "BACK TO THE ORIGINAL."}},
#define BOTAO(n, pt, en) [IT_BOTAO + n] = {{pt, "CONFIRME E APERTE O NOVO.", "DIREITA: TECLA OU BOTÃO."}, {en, "CONFIRM, THEN PRESS A NEW", "ONE. RIGHT: KEY OR PAD."}}
  BOTAO(0, "B", "B"), BOTAO(1, "Y", "Y"), BOTAO(2, "SELECT", "SELECT"), BOTAO(3, "START", "START"), BOTAO(4, "CIMA", "UP"), BOTAO(5, "BAIXO", "DOWN"),
  [IT_BOTAO + AT_SALVA] = {{"SALVAR", "GUARDA O PONTO EXATO", "NA VAGA ATUAL."}, {"SAVE", "KEEPS THIS EXACT POINT", "IN THE CURRENT SLOT."}},
  [IT_BOTAO + AT_CARREGA] = {{"CARREGAR", "VOLTA AO PONTO GUARDADO,", "QUANTAS VEZES QUISER."}, {"LOAD", "BACK TO THE SAVED POINT,", "AS MANY TIMES AS NEEDED."}},
  [IT_BOTAO + AT_VAGA] = {{"VAGA", "TROCA ENTRE AS 4 VAGAS", "DE SALVAR."}, {"SLOT", "SWITCHES BETWEEN THE", "4 SAVE SLOTS."}},
  [IT_BOTAO + AT_RAPIDO] = {{"ACELERAR", "SEGURE PRA ACELERAR.", "VELOCIDADE NA ABA EXTRAS."}, {"SPEED UP", "HOLD TO FAST FORWARD.", "SPEED: EXTRAS TAB."}},
  [IT_BOTAO + AT_CREST_ANTES] = {{"CREST L", "QUICK SWAP: VOLTA PARA A", "CREST ANTERIOR."}, {"CREST L", "QUICK SWAP: BACK TO THE", "PREVIOUS CREST."}},
  [IT_BOTAO + AT_CREST_DEPOIS] = {{"CREST R", "QUICK SWAP: PASSA PARA A", "PRÓXIMA CREST."}, {"CREST R", "QUICK SWAP: GOES TO THE", "NEXT CREST."}},
  [IT_SWAP] = {{"QUICK SWAP", "TROCA DE CREST SEM PAUSAR.", "BOTÕES NA ABA CONTROLES."}, {"QUICK SWAP", "CHANGES CREST, NO PAUSE.", "BUTTONS: CONTROLS TAB."}},
  [IT_VERSAO] = {{"VERSÃO", "SOMULO AGUENTA 6 GOLPES NA", "AMERICANA E 3 NA JAPONESA."}, {"VERSION", "SOMULO TAKES 6 HITS IN THE", "US VERSION, 3 IN JAPANESE."}},
  [IT_RAPIDO] = {{"AVANÇO RÁPIDO", "VELOCIDADE AO SEGURAR A", "TECLA DE ACELERAR."}, {"FAST FORWARD", "SPEED WHILE HOLDING THE", "SPEED UP KEY."}},
  BOTAO(6, "ESQUERDA", "LEFT"), BOTAO(7, "DIREITA", "RIGHT"), BOTAO(8, "A", "A"), BOTAO(9, "X", "X"), BOTAO(10, "L", "L"), BOTAO(11, "R", "R"),
};
static const Item lista_inicial[] = {IT_INICIAR, IT_RANDO, IT_OPCOES, IT_SOBRE, IT_SAIR};
static const Item lista_sobre[] = {IT_YOUTUBE, IT_TWITCH, IT_VOLTAR};
// Sobre: papel (em cinza) e nome (nas cores do jogo). Desenhado com 5 pontos por ponto do menu: cabe letra menor que a do jogo.
static const struct { const char *papel[2], *nome[2]; int meio, y, tam; } creditos[] = {
  {{"AUXÍLIO DE PROGRAMAÇÃO", "PROGRAMMING ASSISTANCE"}, {"CLAUDE OPUS 5.6", "CLAUDE OPUS 5.6"}, 128, 84, 4},
  {{"BASE DO CONSOLE", "CONSOLE CORE"}, {"LAKESNES, DE ANGELO_WF", "LAKESNES, BY ANGELO_WF"}, 80, 105, 3},
  {{"JANELA E SOM", "WINDOW AND SOUND"}, {"SDL2", "SDL2"}, 188, 105, 3},
  {{"AGRADECIMENTOS AOS PLAYTESTERS", "THANKS TO THE PLAYTESTERS"}, {"BLOODDJUAN, GR_PLANET, THZERO_ON,", "BLOODDJUAN, GR_PLANET, THZERO_ON,"}, 128, 123, 3},
};
static const char* creditos_resto = "METROIDGAMEPLAYS, ASVEL21";          // a segunda linha dos playtesters
static const char* aviso_legal[2][4] = {{"DEMON'S CREST É MARCA REGISTRADA DA CAPCOM.", "TODOS OS DIREITOS ESTÃO RESERVADOS.", "ESSE É UM PROJETO DE FÃ", "E SEM FINS LUCRATIVOS."},
  {"DEMON'S CREST IS A TRADEMARK OF CAPCOM.", "ALL RIGHTS RESERVED.", "THIS IS A NON PROFIT FAN PROJECT.", ""}};
static const Item lista_geral[] = {IT_TELA_CHEIA, IT_ESCALA, IT_IDIOMA, IT_VOLTAR, IT_INICIO, IT_REINICIAR, IT_SAIR};     // as três últimas só com o jogo aberto
static const Item lista_extras[] = {IT_SWAP, IT_LENTIDAO, IT_RAPIDO, IT_VERSAO, IT_VOLTAR};
static const Item lista_som[] = {IT_VOLUME, IT_MUSICA, IT_EFEITOS, IT_VOLTAR};
static const Item lista_controles[] = {IT_BOTAO + 4, IT_BOTAO + 5, IT_BOTAO + 6, IT_BOTAO + 7, IT_BOTAO + 0, IT_BOTAO + 1, IT_BOTAO + 8, IT_BOTAO + 9, IT_BOTAO + 10, IT_BOTAO + 11,
  IT_BOTAO + 3, IT_BOTAO + 2, IT_BOTAO + AT_CREST_ANTES, IT_BOTAO + AT_CREST_DEPOIS, IT_BOTAO + AT_SALVA, IT_BOTAO + AT_CARREGA, IT_BOTAO + AT_VAGA, IT_BOTAO + AT_RAPIDO, IT_PADRAO, IT_VOLTAR};
static const char* nome_velocidade[N_VELOCIDADES][2] = {{"1.5X", "1.5X"}, {"2X", "2X"}, {"3X", "3X"}, {"4X", "4X"}, {"5X", "5X"}, {"6X", "6X"}, {"8X", "8X"}, {"MÁXIMA", "MAX"}};
enum { ABA_GERAL, ABA_SOM, ABA_CONTROLES, ABA_EXTRAS, N_ABAS, VISIVEIS = 9 };
static const char* nome_aba[N_ABAS][2] = {{"GERAL", "MAIN"}, {"SOM", "SOUND"}, {"CONTROLES", "CONTROLS"}, {"EXTRAS", "EXTRAS"}};
static const struct Lugar { int x, l; } lugar_aba[2][N_ABAS] = {{{11, 53}, {66, 37}, {105, 81}, {188, 57}}, {{11, 45}, {58, 53}, {113, 74}, {189, 57}}};     // por idioma

MenuTela menu_tela;
MenuCaptura menu_captura;
static bool jogando, confirma, reservada;
static int cursor, segurado, tempo, relogio, aba, coluna, rolagem;     // cursor -1 = na barra de abas; coluna 0 = teclado, 1 = controle

static const Item* lista(int* n) {
  if(menu_tela == MENU_INICIAL) { *n = 5; return lista_inicial; }
  if(menu_tela == MENU_SOBRE) { *n = 3; return lista_sobre; }
  if(aba == ABA_SOM) { *n = 4; return lista_som; }
  if(aba == ABA_CONTROLES) { *n = 20; return lista_controles; }
  if(aba == ABA_EXTRAS) { *n = 5; return lista_extras; }
  *n = jogando ? 7 : 4;
  return lista_geral;
}

void menu_abre(MenuTela tela, bool em_jogo) {
  menu_tela = tela;
  menu_captura = CAPTURA_NADA;
  jogando = em_jogo;
  cursor = aba = coluna = rolagem = 0;
  confirma = reservada = false;
  segurado = -1;                                     // só vale botão apertado depois de abrir
}

MenuAcao menu_volta(void) {
  if(menu_captura) { menu_captura = CAPTURA_NADA; return ACAO_NADA; }
  if(jogando) { menu_tela = MENU_FECHADO; return ACAO_VOLTAR; }
  if(menu_tela == MENU_OPCOES) { menu_abre(MENU_INICIAL, false); cursor = 2; }
  else if(menu_tela == MENU_SOBRE) { menu_abre(MENU_INICIAL, false); cursor = 3; }
  else if(menu_tela == MENU_RANDO) { menu_abre(MENU_INICIAL, false); cursor = 1; }
  return ACAO_NADA;
}

static int limita(int v, int a, int b) { return v < a ? a : v > b ? b : v; }

static void poe_cursor(int novo) {
  if(novo == cursor) return;
  cursor = novo;
  confirma = reservada = false;
  relogio = 0;
  if(cursor >= 0) rolagem = limita(rolagem, cursor - VISIVEIS + 1, cursor);
}
static void poe_aba(int nova) {
  aba = nova;
  rolagem = 0;
  if(cursor > 0) cursor = 0;
  confirma = false;
}

static MenuAcao escolhe(Config* c, bool ok, int lado) {               // ok = confirmar; lado = -1 ou 1
  int n;
  const Item* l = lista(&n);
  int* liga = NULL;
  Item it = l[cursor];
  switch(it) {
    case IT_INICIAR: if(ok) { menu_tela = MENU_FECHADO; return ACAO_INICIAR; } break;
    case IT_OPCOES: if(ok) menu_abre(MENU_OPCOES, false); break;
    case IT_RANDO: if(ok) menu_abre(MENU_RANDO, false); break;
    case IT_SOBRE: if(ok) { menu_abre(MENU_SOBRE, false); cursor = 2; } break;
    case IT_YOUTUBE: if(ok) return ACAO_YOUTUBE; break;
    case IT_TWITCH: if(ok) return ACAO_TWITCH; break;
    case IT_VOLTAR: if(ok) return menu_volta(); break;
    case IT_SAIR:
    case IT_INICIO:
    case IT_REINICIAR:
      if(!ok) break;
      if(jogando && !confirma) { confirma = true; break; }        // com partida aberta, pede de novo
      if(it == IT_SAIR) return ACAO_SAIR;
      if(it == IT_INICIO) return ACAO_INICIO;
      menu_tela = MENU_FECHADO;
      return ACAO_REINICIAR;
    case IT_PADRAO: if(ok) return ACAO_PADRAO; break;
    case IT_TELA_CHEIA: liga = &c->tela_cheia; break;
    case IT_MUSICA: liga = &c->musica; break;
    case IT_EFEITOS: liga = &c->efeitos; break;
    case IT_LENTIDAO: liga = &c->sem_lentidao; break;
    case IT_SWAP: liga = &c->quick_swap; break;
    case IT_VERSAO: liga = &c->versao; break;
    case IT_IDIOMA: liga = &c->idioma; break;
    case IT_ESCALA:
    case IT_RAPIDO:
    case IT_VOLUME: {
      int* v = it == IT_ESCALA ? &c->escala : it == IT_RAPIDO ? &c->velocidade : &c->volume;
      int novo = it == IT_ESCALA ? limita(*v + lado, 1, 8) : it == IT_RAPIDO ? limita(*v + lado, 0, N_VELOCIDADES - 1) : limita(*v + lado * 10, 0, 100);
      if(novo == *v) break;
      *v = novo;
      return ACAO_MUDOU;
    }
    default:                                         // um botão do SNES
      if(lado) coluna = lado > 0;
      if(ok) { menu_captura = coluna ? CAPTURA_CONTROLE : CAPTURA_TECLA; reservada = false; }
  }
  if(liga && (ok || lado)) { *liga = !*liga; return ACAO_MUDOU; }
  return ACAO_NADA;
}

MenuAcao menu_quadro(Config* c, int botoes) {
  int novos = segurado < 0 ? 0 : botoes & ~segurado;
  relogio++;
  tempo = botoes == segurado ? tempo + 1 : 0;
  if(tempo >= 24 && tempo % 6 == 0) novos |= botoes & (BT_CIMA | BT_BAIXO | BT_ESQ | BT_DIR);
  segurado = botoes;
  if(menu_captura) return ACAO_NADA;
  int n;
  lista(&n);
  bool abas = menu_tela == MENU_OPCOES;
  if(novos & (BT_CIMA | BT_BAIXO)) {                 // a volta passa pela barra de abas
    int topo = abas ? -1 : 0, tam = n - topo;
    poe_cursor((cursor - topo + (novos & BT_CIMA ? tam - 1 : 1)) % tam + topo);
    return ACAO_NADA;
  }
  if(novos & BT_B) return menu_volta();
  int lado = novos & BT_DIR ? 1 : novos & BT_ESQ ? -1 : 0;
  int troca = novos & BT_R ? 1 : novos & BT_L ? -1 : cursor < 0 ? lado : 0;
  if(abas && troca) { poe_aba((aba + troca + N_ABAS) % N_ABAS); return ACAO_NADA; }
  bool ok = novos & (BT_A | BT_Y | BT_START);
  if(menu_tela == MENU_SOBRE && lado && !ok) { poe_cursor((cursor + lado + n) % n); return ACAO_NADA; }       // os ícones ficam lado a lado
  if(cursor < 0) { if(ok) poe_cursor(0); return ACAO_NADA; }
  return ok || lado ? escolhe(c, ok, lado) : ACAO_NADA;
}

// L e R do SNES não fazem nada nas fases: a tecla deles pode ser também a da troca de crest (é assim que vem de fábrica).
static bool divide(int a, int b) {
  bool lr = a == 10 || a == 11, crest = b == AT_CREST_ANTES || b == AT_CREST_DEPOIS;
  return (lr && crest) || ((b == 10 || b == 11) && (a == AT_CREST_ANTES || a == AT_CREST_DEPOIS));
}

MenuAcao menu_capturou(Config* c, int codigo) {
  int n;
  const Item* l = lista(&n);
  if(!menu_captura) return ACAO_NADA;
  if(codigo < 0) { reservada = true; return ACAO_NADA; }
  int *v = menu_captura == CAPTURA_TECLA ? c->teclas : c->controle, b = l[cursor] - IT_BOTAO;
  if(codigo != ENTRADA_NENHUMA) for(int i = 0; i < N_ENTRADAS; i++) if(v[i] == codigo && !divide(i, b)) v[i] = v[b];     // já era de outro botão: os dois trocam, como nas opções do jogo
  v[b] = codigo;
  menu_captura = CAPTURA_NADA;
  segurado = -1;
  return ACAO_MUDOU;
}

// ------------------------------------------------------------------ lugares na tela, os mesmos pro desenho e pro mouse
enum { X_NOME = 44, X_VALOR = 226, X_TECLA = 145, X_CONTROLE = 209, X_SETAS = 209 };
static int linha_y(int i) {
  if(menu_tela == MENU_INICIAL) return 60 + i * 18;

  return aba == ABA_CONTROLES ? 49 + (i - rolagem) * 12 : 38 + i * 15;
}
static int linha_a(void) { return menu_tela != MENU_OPCOES ? 18 : aba == ABA_CONTROLES ? 12 : 15; }

static const struct { int x, y, l, a; } sobre_lugar[3] = {{159, 63, 18, 14}, {186, 63, 11, 14}, {104, 187, 48, 12}};       // YouTube, Twitch, voltar

MenuAcao menu_mouse(Config* c, int x, int y, int clique, int roda) {
  int n;
  lista(&n);
  if(clique == 2) return menu_volta();
  if(menu_captura) { if(clique) menu_captura = CAPTURA_NADA; return ACAO_NADA; }
  bool opcoes = menu_tela == MENU_OPCOES, rola = opcoes && aba == ABA_CONTROLES;
  if(opcoes && clique) for(int i = 0; i < N_ABAS; i++)
    if(y >= 4 && y < 24 && x >= lugar_aba[c->idioma == 1][i].x && x < lugar_aba[c->idioma == 1][i].x + lugar_aba[c->idioma == 1][i].l) { cursor = 0; poe_aba(i); return ACAO_NADA; }
  if(roda && rola) {
    rolagem = limita(rolagem - roda, 0, n - VISIVEIS);
    if(cursor >= 0) cursor = limita(cursor, rolagem, rolagem + VISIVEIS - 1);
    return ACAO_NADA;
  }
  if(menu_tela == MENU_SOBRE) {
    for(int i = 0; i < n; i++) if(x >= sobre_lugar[i].x - 3 && x < sobre_lugar[i].x + sobre_lugar[i].l + 3 && y >= sobre_lugar[i].y - 3 && y < sobre_lugar[i].y + sobre_lugar[i].a + 3) {
      poe_cursor(i);
      return clique ? escolhe(c, true, 0) : ACAO_NADA;
    }
    return ACAO_NADA;
  }
  int dir = menu_tela == MENU_INICIAL ? 146 : 236;
  for(int i = rola ? rolagem : 0; i < n && (!rola || i < rolagem + VISIVEIS); i++) {
    int ly = linha_y(i) + 4 - linha_a() / 2;
    if(x < 22 || x >= dir || y < ly || y >= ly + linha_a()) continue;
    poe_cursor(i);
    const Item* l = lista(&n);
    bool setas = l[i] == IT_ESCALA || l[i] == IT_VOLUME || l[i] == IT_RAPIDO;
    if(l[i] >= IT_BOTAO && l[i] < IT_BOTAO + N_ENTRADAS && x >= 110) coluna = x >= 182;
    if(roda && setas) return escolhe(c, false, roda);
    if(clique) return setas ? escolhe(c, false, x >= X_SETAS - (l[i] == IT_RAPIDO ? 50 : 26) && x < X_SETAS - (l[i] == IT_RAPIDO ? 12 : 0) ? -1 : 1) : escolhe(c, true, 0);
    return ACAO_NADA;
  }
  return ACAO_NADA;
}

// ------------------------------------------------------------------ desenho
static uint32_t* tela;
static int esc = 1, ox, oy, tl = LARG, ta = ALT;      // cada ponto vira esc x esc na tela de tl x ta, a partir de (ox, oy): só o Sobre muda isto
static void ponto(int x, int y, uint32_t c) {
  if(!(c >> 24)) return;
  x = ox + x * esc;
  y = oy + y * esc;
  for(int j = y; j < y + esc; j++) for(int i = x; i < x + esc; i++) if(i >= 0 && i < tl && j >= 0 && j < ta) tela[j * tl + i] = c;
}
// Sombra das letras e setas: no menu, só a opção escolhida tem, preta a 60%; nos avisos por cima do jogo é preta cheia, pra ler em qualquer fundo.
static bool sobre_jogo;
static bool tem_sombra(bool aceso) { return aceso || sobre_jogo; }
static void sombra(int x, int y) {
  if(sobre_jogo) { ponto(x, y, PRETO); return; }
  x = ox + x * esc;
  y = oy + y * esc;
  for(int j = y; j < y + esc; j++) for(int i = x; i < x + esc; i++) {
    if(i < 0 || i >= tl || j < 0 || j >= ta) continue;
    uint32_t c = tela[j * tl + i];
    tela[j * tl + i] = (c & 0xFF000000u) | (c >> 16 & 255) * 4 / 10 << 16 | (c >> 8 & 255) * 4 / 10 << 8 | (c & 255) * 4 / 10;
  }
}
static void figura(const uint32_t* p, int l, int a, int x, int y) { for(int j = 0; j < a; j++) for(int i = 0; i < l; i++) ponto(x + i, y + j, p[j * l + i]); }

static int estica(int i, int fim, int orig, int canto) {               // cantos inteiros; o meio repete indo e voltando
  if(i < canto) return i;
  if(i >= fim - canto) return orig - (fim - i);
  int meio = orig - 2 * canto, k = (i - canto) % (2 * meio);
  return canto + (k < meio ? k : 2 * meio - 1 - k);
}
static void painel(int x, int y, int l, int a) {
  for(int j = 0; j < a; j++) for(int i = 0; i < l; i++) ponto(x + i, y + j, painel_px[estica(j, a, painel_a, 16) * painel_l + estica(i, l, painel_l, 16)]);
}
static void desenha_aba(int x, int y, int l, int a, bool ativa) {       // um pedaço da mesma placa de pedra; as de trás, na sombra
  for(int j = 0; j < a; j++) for(int i = 0; i < l; i++) {
    uint32_t c = placa_px[(8 + estica(j, a, 200, 8)) * placa_l + 8 + estica(i, l, 240, 8)];
    ponto(x + i, y + j, ativa || !c ? c : (c >> 1 & 0x7F7F7F) + (c >> 3 & 0x1F1F1F) | 0xFF000000u);
  }
}
static void seta(int x, int y, int dx, int dy, bool aceso) {          // triângulo de 4 pontos de fundo, apontando pra (dx, dy)
  for(int passo = tem_sombra(aceso) ? 0 : 1; passo < 2; passo++) for(int k = 0; k < 4; k++) for(int s = -k; s <= k; s++) {
    int px = dx ? x - dx * k : x + s, py = dx ? y + s : y - dy * k;
    if(passo) ponto(px, py, (aceso ? fonte_cor : cinza_cor)[k < 2 ? 1 : 2]);
    else sombra(px + 1, py + 1);
  }
}

static int proxima(const char** s, int* acento) {    // UTF-8 -> letra da fonte + acento
  static const struct { unsigned char c; char letra, acento; } t[] = {{0x87, 'C', ','}, {0x83, 'A', '~'}, {0x95, 'O', '~'}, {0x81, 'A', '/'}, {0x89, 'E', '/'},
    {0x8D, 'I', '/'}, {0x93, 'O', '/'}, {0x9A, 'U', '/'}, {0x82, 'A', '^'}, {0x8A, 'E', '^'}, {0x94, 'O', '^'}};
  unsigned char c = (unsigned char) *(*s)++;
  *acento = 0;
  if(c == 0xC3 && **s) {
    c = (unsigned char) *(*s)++;
    for(int i = 0; i < (int) (sizeof t / sizeof *t); i++) if(t[i].c == c) { *acento = t[i].acento; return t[i].letra; }
    return ' ';
  }
  return c >= 0x20 && c < 0x60 ? c : ' ';
}

static void letra(int c, int acento, int x, int y, bool aceso) {
  // a fonte do jogo não tem estes quatro sinais no lugar do ASCII: desenhados aqui, no mesmo traço
  static const struct { char c; int8_t x, y, a; } sinais[] = {{'.', 1, 6, 2}, {',', 1, 6, 3}, {':', 2, 2, 2}, {':', 2, 6, 2}, {'\'', 2, 0, 3}};
  static const struct { char tipo; int8_t dx, dy; } marca[] = {{'/', 4, -2}, {'/', 3, -2}, {'/', 3, -1}, {'/', 2, -1}, {'~', 1, -2}, {'~', 2, -2}, {'~', 5, -2}, {'~', 0, -1},
    {'~', 3, -1}, {'~', 4, -1}, {'^', 2, -2}, {'^', 3, -2}, {'^', 1, -1}, {'^', 4, -1}, {',', 3, 8}, {',', 2, 9}, {',', 3, 9}};
  const uint32_t* cor = aceso ? fonte_cor : cinza_cor;
  for(int passo = tem_sombra(aceso) ? 0 : 1; passo < 2; passo++) {     // 0 = sombra, 1 = letra
    for(int j = 0; j < 8; j++) for(int i = 0; i < 8; i++) {
      int v = strchr(".,:'", c) ? 0 : fonte_px[c - 0x20][j][i];
      for(int k = 0; k < (int) (sizeof sinais / sizeof *sinais); k++)
        if(sinais[k].c == c && i >= sinais[k].x && i < sinais[k].x + 2 && j >= sinais[k].y && j < sinais[k].y + sinais[k].a) v = j == sinais[k].y ? 1 : 2;
      if(c == '_') v = j == 7 && i < 7;
      if(v && passo) ponto(x + i, y + j, cor[v]);
      else if(v) sombra(x + i + 1, y + j + 1);
    }
    for(int k = 0; k < (int) (sizeof marca / sizeof *marca); k++)
      if(marca[k].tipo == acento && passo) ponto(x + marca[k].dx, y + marca[k].dy, cor[acento == ',' ? 2 : 1]);
      else if(marca[k].tipo == acento) sombra(x + marca[k].dx + 1, y + marca[k].dy + 1);
  }
}
static int largura(const char* s) { int n = 0, a; while(*s) { proxima(&s, &a); n++; } return n * 8; }
static void texto(const char* s, int x, int y, bool aceso) { int a; while(*s) { int c = proxima(&s, &a); letra(c, a, x, y, aceso); x += 8; } }

static void centro(const char* s, int x, int y, bool aceso) { texto(s, x - largura(s) / 2, y, aceso); }

void menu_mensagem(uint32_t* px, const char* s, bool acelerando, const Config* c) {
  tela = px;
  memset(px, 0, LARG * ALT * 4);
  sobre_jogo = true;
  if(*s) texto(s, 10, 208, false);
  if(acelerando) {
    const char* v = nome_velocidade[c->velocidade][c->idioma == 1];
    int x = 246 - largura(v);
    texto(v, x, 208, false);
    seta(x - 5, 212, 1, 0, true);
    seta(x - 11, 212, 1, 0, true);
  }
  sobre_jogo = false;
}

void menu_desenha(uint32_t* px, const Config* c) {
  tela = px;
  memset(px, 0, LARG * ALT * 4);
  int n, en = c->idioma == 1;
  const Item* l = lista(&n);
  bool inicial = menu_tela == MENU_INICIAL, controles = menu_tela == MENU_OPCOES && aba == ABA_CONTROLES;
  const char *sim = en ? "YES" : "SIM", *nao = en ? "NO" : "NÃO";
  if(inicial) {
    figura(placa_px, placa_l, placa_a, 0, 4);
    painel(14, 18, 136, 140);
    figura(brasao_px, brasao_l, brasao_a, 155, 44);
    centro("DEMON'S CREST", 82, 34, false);
    painel(14, 162, 228, 44);
  } else {
    const struct Lugar* lugar = lugar_aba[en];
    for(int i = 0; i < N_ABAS; i++) if(i != aba) desenha_aba(lugar[i].x, 6, lugar[i].l, 24, false);
    figura(placa_px, placa_l, placa_a, 0, 14);
    desenha_aba(lugar[aba].x, 3, lugar[aba].l, 24, true);
    for(int j = 23; j < 27; j++) for(int i = 1; i < lugar[aba].l - 1; i++) ponto(lugar[aba].x + i, j, placa_px[60 * placa_l + 128]);   // emenda com a placa
    painel(14, 26, 228, 140);
    painel(14, 168, 228, 44);
    for(int i = 0; i < N_ABAS; i++) centro(nome_aba[i][en], lugar[i].x + lugar[i].l / 2, i == aba ? 11 : 13, i == aba);
    if(cursor < 0) figura(cursor_px, cursor_l, cursor_a, lugar[aba].x - 8 - (relogio / 20 & 1), 0);
  }
  if(controles) {
    centro(en ? "KEY" : "TECLA", X_TECLA, 36, false);
    centro(en ? "PAD" : "BOTÃO", X_CONTROLE, 36, false);
    if(rolagem > 0) seta(237, 47, 0, -1, true);
    if(rolagem + VISIVEIS < n) seta(237, 154, 0, 1, true);
  }
  for(int i = controles ? rolagem : 0; i < n && (!controles || i < rolagem + VISIVEIS); i++) {
    bool aceso = i == cursor;
    int y = linha_y(i);
    char v[16] = "";
    switch(l[i]) {
      case IT_TELA_CHEIA: strcpy(v, c->tela_cheia ? sim : nao); break;
      case IT_LENTIDAO: strcpy(v, c->sem_lentidao ? sim : nao); break;
      case IT_SWAP: strcpy(v, c->quick_swap ? sim : nao); break;
      case IT_VERSAO: strcpy(v, c->versao ? (en ? "JAPANESE" : "JAPONESA") : en ? "AMERICAN" : "AMERICANA"); break;
      case IT_MUSICA: strcpy(v, c->musica ? sim : nao); break;
      case IT_EFEITOS: strcpy(v, c->efeitos ? sim : nao); break;
      case IT_IDIOMA: strcpy(v, en ? "ENGLISH" : "PORTUGUÊS"); break;
      case IT_ESCALA: snprintf(v, sizeof v, "%dX", c->escala); break;
      case IT_RAPIDO: snprintf(v, sizeof v, "%s", nome_velocidade[c->velocidade][en]); break;
      case IT_VOLUME: snprintf(v, sizeof v, "%d", c->volume); break;
      default: break;
    }
    if(l[i] >= IT_BOTAO && l[i] < IT_BOTAO + N_ENTRADAS) {
      for(int k = 0; k < 2; k++) {
        bool este = aceso && coluna == k;
        char nome[24];
        menu_nome_entrada(k ? CAPTURA_CONTROLE : CAPTURA_TECLA, (k ? c->controle : c->teclas)[l[i] - IT_BOTAO], en, nome, sizeof nome);
        if(!(este && menu_captura && relogio / 16 & 1)) centro(este && menu_captura ? "..." : nome, k ? X_CONTROLE : X_TECLA, y, este);
      }
    } else if(l[i] == IT_ESCALA || l[i] == IT_VOLUME || l[i] == IT_RAPIDO) {
      int meio = l[i] == IT_RAPIDO ? X_SETAS - 12 : X_SETAS;           // "MÁXIMA" é larga: abre pra esquerda, e a seta da direita fica na coluna das outras
      centro(v, meio, y, aceso);
      seta(l[i] == IT_RAPIDO ? meio - 30 : meio - 20, y + 4, -1, 0, aceso);
      seta(X_SETAS + 18, y + 4, 1, 0, aceso);
    } else texto(v, X_VALOR - largura(v), y, aceso);
    texto(l[i] == IT_VOLTAR && jogando ? (en ? "BACK TO GAME" : "VOLTAR AO JOGO") : itens[l[i]][en].nome, X_NOME, y, aceso);
    if(aceso) figura(cursor_px, cursor_l, cursor_a, X_NOME - cursor_l - 1 - (relogio / 20 & 1), y + 6 - cursor_a);
  }
  const char *l1, *l2;
  if(cursor < 0) { l1 = en ? "LEFT AND RIGHT" : "ESQUERDA E DIREITA"; l2 = en ? "CHANGE THE TAB." : "TROCAM A ABA."; }
  else { l1 = itens[l[cursor]][en].l1; l2 = itens[l[cursor]][en].l2; }
  if(cursor >= 0 && jogando && l[cursor] == IT_VOLTAR) l1 = en ? "CONTINUES RIGHT HERE." : "CONTINUA DE ONDE PAROU.";
  if(cursor >= 0 && jogando && l[cursor] == IT_SAIR) l2 = itens[IT_REINICIAR][en].l2;
  if(confirma) { l1 = en ? "ARE YOU SURE?" : "TEM CERTEZA?"; l2 = en ? "CONFIRM AGAIN." : "CONFIRME DE NOVO."; }
  if(menu_captura) {
    l1 = menu_captura == CAPTURA_TECLA ? (en ? "PRESS THE NEW KEY." : "APERTE A TECLA NOVA.") : en ? "PRESS THE PAD BUTTON." : "APERTE NO CONTROLE.";
    l2 = reservada ? (en ? "THAT KEY IS TAKEN." : "ESSA É DO PROGRAMA.") : menu_captura == CAPTURA_CONTROLE ? (en ? "ESC CANCELS. DEL CLEARS." : "ESC CANCELA. DEL TIRA.") : en ? "ESC CANCELS." : "ESC CANCELA.";
  }
  int y = inicial ? 174 : 180;
  centro(l1, 128, *l2 ? y : y + 7, true);
  centro(l2, 128, y + 14, true);
}

// ------------------------------------------------------------------ Sobre: tela de SOBRE_L x SOBRE_A, 5 vezes a do menu
static void fino(const char* s, int meio, int y, int tam, bool aceso) {      // meio e y em pontos do menu; tam 5 = letra do jogo, 4 e 3 = menores
  esc = tam;
  ox = meio * 5 - largura(s) * tam / 2;
  oy = y * 5;
  texto(s, 0, 0, aceso);
}
static void pinta(int x, int y, uint32_t c) { if(x >= 0 && x < tl && y >= 0 && y < ta) tela[y * tl + x] = c; }
static void redondo(int x, int y, int l, int a, int r, uint32_t c) {
  for(int j = 0; j < a; j++) for(int i = 0; i < l; i++) {
    int dx = i < r ? r - i : i >= l - r ? i - (l - r - 1) : 0, dy = j < r ? r - j : j >= a - r ? j - (a - r - 1) : 0;
    if(dx * dx + dy * dy <= r * r) pinta(x + i, y + j, c);
  }
}
static void icone_canal(int i, bool aceso) {
  int l = i ? twitch_l : youtube_l, a = i ? twitch_a : youtube_a;
  int x = sobre_lugar[i].x * 5 + (sobre_lugar[i].l * 5 - l) / 2, y = sobre_lugar[i].y * 5;
  const uint32_t* p = i ? twitch_px : youtube_px;
  if(aceso) redondo(x - 14, y - 12, l + 28, a + 24, 18, 0xFFFFFFFFu);        // contorno do escolhido
  if(aceso) redondo(x - 9, y - 7, l + 18, a + 14, 14, 0xFF30281Cu);
  for(int j = 0; j < a; j++) for(int k = 0; k < l; k++) {
    uint32_t c = p[j * l + k], f = tela[(y + j) * tl + x + k], v = c >> 24, s = 0xFF000000u;
    for(int b = 0; b < 24; b += 8) s |= ((c >> b & 255) * v + (f >> b & 255) * (255 - v) + 127) / 255 << b;
    if(v) pinta(x + k, y + j, s);
  }
}

void menu_desenha_sobre(uint32_t* px, const Config* c) {
  int en = c->idioma == 1;
  tela = px;
  tl = SOBRE_L;
  ta = SOBRE_A;
  memset(px, 0, sizeof(uint32_t) * SOBRE_L * SOBRE_A);
  esc = 5;
  ox = oy = 0;
  figura(placa_px, placa_l, placa_a, 0, 4);
  painel(14, 18, 228, 188);
  fino("DEMON'S CREST", 128, 29, 5, true);
  fino(en ? "NATIVE VERSION FOR WINDOWS" : "VERSÃO NATIVA PARA WINDOWS", 128, 41, 3, false);
  fino(en ? "CREATED BY" : "CRIADO POR", 128, 56, 3, false);
  fino("NATAN ANILE", 106, 66, 5, true);
  for(int i = 0; i < 2; i++) icone_canal(i, cursor == i);
  for(int i = 0; i < (int) (sizeof creditos / sizeof *creditos); i++) {
    fino(creditos[i].papel[en], creditos[i].meio, creditos[i].y, 3, false);
    fino(creditos[i].nome[en], creditos[i].meio, creditos[i].y + 7, creditos[i].tam, true);
  }
  fino(creditos_resto, 128, 138, 3, true);
  for(int i = 0; i < 4; i++) fino(aviso_legal[en][i], 128, 149 + i * 8, 3, false);
  fino(en ? "BACK" : "VOLTAR", 128, 189, 5, cursor == 2);
  if(cursor == 2) { esc = 5; ox = oy = 0; figura(cursor_px, cursor_l, cursor_a, 128 - (en ? 16 : 24) - cursor_l - 2 - (relogio / 20 & 1), 195 - cursor_a); }
  esc = 1;
  ox = oy = 0;
  tl = LARG;
  ta = ALT;
}
