// DemonsCrest.exe: janela, som, controle, menu e estados salvos (SDL2) em volta do jogo traduzido.
#include "ganchos.h"
#include "gravacao.h"
#include "menu.h"
#include "montador.h"
#include "rando_tela.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <SDL.h>
#include <direct.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define QPS 60.0988                                  // quadros por segundo do console
enum { TAXA_JOGO = 32040, TAXA = 48000, FILA_ALVO = TAXA * 60 / 1000 };    // som: do chip, da placa, e quanto manter na fila (60 ms)
enum { GATILHO_E = 100, GATILHO_D = 101 };           // gatilhos do controle, junto com os números de botão do SDL

static const int teclas_padrao[N_ENTRADAS] = {SDL_SCANCODE_X, SDL_SCANCODE_Z, SDL_SCANCODE_RSHIFT, SDL_SCANCODE_RETURN, SDL_SCANCODE_UP, SDL_SCANCODE_DOWN,
  SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT, SDL_SCANCODE_S, SDL_SCANCODE_A, SDL_SCANCODE_Q, SDL_SCANCODE_W, SDL_SCANCODE_F5, SDL_SCANCODE_F7, SDL_SCANCODE_F6, SDL_SCANCODE_TAB,
  SDL_SCANCODE_Q, SDL_SCANCODE_W};                   // a troca de crest nasce junto com L e R
static const int controle_padrao[N_ENTRADAS] = {SDL_CONTROLLER_BUTTON_B, SDL_CONTROLLER_BUTTON_Y, SDL_CONTROLLER_BUTTON_BACK, SDL_CONTROLLER_BUTTON_START,
  SDL_CONTROLLER_BUTTON_DPAD_UP, SDL_CONTROLLER_BUTTON_DPAD_DOWN, SDL_CONTROLLER_BUTTON_DPAD_LEFT, SDL_CONTROLLER_BUTTON_DPAD_RIGHT,
  SDL_CONTROLLER_BUTTON_A, SDL_CONTROLLER_BUTTON_X, SDL_CONTROLLER_BUTTON_LEFTSHOULDER, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER,
  ENTRADA_NENHUMA, ENTRADA_NENHUMA, ENTRADA_NENHUMA, ENTRADA_NENHUMA,      // os atalhos só vão pro controle se a pessoa quiser
  SDL_CONTROLLER_BUTTON_LEFTSHOULDER, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER};
static const double velocidades[N_VELOCIDADES] = {1.5, 2, 3, 4, 5, 6, 8, 60};     // a última = o que o PC der
static const char* nomes_botoes[N_ENTRADAS] = {"B", "Y", "Select", "Start", "Cima", "Baixo", "Esquerda", "Direita", "A", "X", "L", "R", "Salvar", "Carregar", "Vaga", "Acelerar", "CrestAnterior", "CrestSeguinte"};

static Config cfg = {.idioma = -1, .escala = 3, .volume = 100, .musica = 1, .efeitos = 1, .sem_lentidao = 1, .velocidade = 3, .quick_swap = 1};
static int gravar;                                   // 1 = grava os botões de cada partida em gravacoes/ (ver gravacao.h)
static const struct { const char* chave; int* v; } opcoes[] = {{"idioma", &cfg.idioma}, {"escala", &cfg.escala}, {"tela_cheia", &cfg.tela_cheia},
  {"volume", &cfg.volume}, {"musica", &cfg.musica}, {"efeitos", &cfg.efeitos}, {"sem_lentidao", &cfg.sem_lentidao}, {"velocidade", &cfg.velocidade}, {"quick_swap", &cfg.quick_swap}, {"versao", &cfg.versao}, {"gravar", &gravar}, {"interpretador", &cfg.interpretador}};
enum { N_OPCOES = sizeof opcoes / sizeof *opcoes, N_CHAVES = N_OPCOES + 2 * N_ENTRADAS + 6 };         // as 6 últimas: o que está marcado na tela do randomizer
static const char* chaves_rando[6] = {"rando_nome", "rando_guia", "rando_dificuldade", "rando_simples", "rando_avancado", "rando_preset"};
#define T(pt, en) (cfg.idioma == 1 ? (en) : (pt))   // texto pra pessoa: sempre nos dois idiomas
static const char* arq_config = "config.ini";

// ------------------------------------------------------------------ config.ini
static const char* nome_controle(int cod) {          // nome do SDL: a, b, leftshoulder, lefttrigger...
  const char* s = cod == GATILHO_E ? "lefttrigger" : cod == GATILHO_D ? "righttrigger" : cod == ENTRADA_NENHUMA ? "nenhum" : SDL_GameControllerGetStringForButton(cod);
  return s ? s : "";
}

enum { TAM_CHAVE = 64, TAM_VALOR = 200 };            // a linha da guia Avançado do randomizer tem uns 120
static void chave_valor(int i, char* chave, char* valor) {
  int tam = TAM_VALOR;
  if(i < N_OPCOES) { snprintf(chave, TAM_CHAVE, "%s", opcoes[i].chave); snprintf(valor, tam, "%d", *opcoes[i].v); return; }
  i -= N_OPCOES;
  if(i >= 2 * N_ENTRADAS) {
    i -= 2 * N_ENTRADAS;
    snprintf(chave, TAM_CHAVE, "%s", chaves_rando[i]);
    if(i == 0) snprintf(valor, tam, "%s", rando_op.nome);
    else if(i < 3) snprintf(valor, tam, "%d", i == 1 ? rando_op.guia : rando_op.dif);
    else if(i == 3) sorteio_escreve_simples(&rando_op.s, valor, tam);
    else if(i == 4) sorteio_escreve_avancado(&rando_op.a, valor, tam);
    else snprintf(valor, tam, "%s", tela_preset());
    return;
  }
  bool pad = i >= N_ENTRADAS;
  snprintf(chave, TAM_CHAVE, "%s_%s", pad ? "controle" : "tecla", nomes_botoes[i % N_ENTRADAS]);
  snprintf(valor, tam, "%s", pad ? nome_controle(cfg.controle[i % N_ENTRADAS]) : SDL_GetScancodeName(cfg.teclas[i % N_ENTRADAS]));
}

static void le_config(void) {
  memcpy(cfg.teclas, teclas_padrao, sizeof cfg.teclas);
  memcpy(cfg.controle, controle_padrao, sizeof cfg.controle);
  FILE* f = fopen(arq_config, "r");
  char l[700];
  while(f && fgets(l, sizeof l, f)) {
    char* v = strchr(l, '=');
    if(l[0] == ';' || !v) continue;
    *v++ = 0;
    v[strcspn(v, "\r\n")] = 0;
    if(!strcmp(l, "rom")) snprintf(cfg.rom, sizeof cfg.rom, "%s", v);
    if(!strcmp(l, "rando_nome") && strlen(v) < sizeof rando_op.nome) strcpy(rando_op.nome, v);
    if(!strcmp(l, "rando_guia")) rando_op.guia = atoi(v) == 1;
    if(!strcmp(l, "rando_dificuldade")) rando_op.dif = atoi(v) >= 0 && atoi(v) <= 5 ? atoi(v) : 0;
    if(!strcmp(l, "rando_simples")) sorteio_le_simples(v, &rando_op.s);
    if(!strcmp(l, "rando_avancado")) sorteio_le_avancado(v, &rando_op.a);
    if(!strcmp(l, "rando_preset") && strlen(v) < sizeof rando_op.preset) strcpy(rando_op.preset, v);
    for(int i = 0; i < N_OPCOES; i++) if(!strcmp(l, opcoes[i].chave)) *opcoes[i].v = atoi(v);
    for(int i = 0; i < N_ENTRADAS; i++) {
      if(!strncmp(l, "tecla_", 6) && !strcmp(l + 6, nomes_botoes[i])) {
        SDL_Scancode s = SDL_GetScancodeFromName(v);
        if(s != SDL_SCANCODE_UNKNOWN) cfg.teclas[i] = s;
      }
      if(!strncmp(l, "controle_", 9) && !strcmp(l + 9, nomes_botoes[i])) {
        int b = !strcmp(v, "lefttrigger") ? GATILHO_E : !strcmp(v, "righttrigger") ? GATILHO_D : !strcmp(v, "nenhum") ? ENTRADA_NENHUMA : SDL_GameControllerGetButtonFromString(v);
        if(b != SDL_CONTROLLER_BUTTON_INVALID) cfg.controle[i] = b;
      }
    }
  }
  if(f) fclose(f);
  if(cfg.idioma != 0 && cfg.idioma != 1) cfg.idioma = PRIMARYLANGID(GetUserDefaultUILanguage()) != LANG_PORTUGUESE;
  if(cfg.escala < 1) cfg.escala = 1;
  if(cfg.escala > 8) cfg.escala = 8;
  if(cfg.velocidade < 0 || cfg.velocidade >= N_VELOCIDADES) cfg.velocidade = 3;
  cfg.versao = cfg.versao == 1;
  if(cfg.volume < 0) cfg.volume = 0;
  if(cfg.volume > 100) cfg.volume = 100;
}

// Troca só as linhas das opções e deixa o resto do arquivo (ROM, comentários) como estava. Lê tudo, fecha e escreve de uma vez.
// Só uma vez, depois que a pessoa para de mexer: trocar o arquivo a cada toque (18 vezes segurando o volume) é o que ransomware faz, e o Kaspersky apagava o programa.
static Uint32 config_mudou;                          // quando mudou pela última vez; 0 = nada pra gravar
static void muda_config(void) { config_mudou = SDL_GetTicks() | 1; }
static void grava_config(void) {
  static char novo[65536];
  char l[700], chave[TAM_CHAVE], valor[TAM_VALOR];
  bool feita[N_CHAVES] = {false};
  int n = 0;
#define POE(...) do { int q = snprintf(novo + n, sizeof novo - n, __VA_ARGS__); if(q < 0 || q >= (int) sizeof novo - n) { if(f) fclose(f); return; } n += q; } while(0)
  config_mudou = 0;
  FILE* f = fopen(arq_config, "r");
  while(f && fgets(l, sizeof l, f)) {
    l[strcspn(l, "\r\n")] = 0;
    int k = 0;
    for(; k < N_CHAVES; k++) {
      chave_valor(k, chave, valor);
      if(strlen(chave) == strcspn(l, "=") && !strncmp(l, chave, strlen(chave))) break;
    }
    if(k < N_CHAVES) { if(!feita[k]) POE("%s=%s\n", chave, valor); feita[k] = true; }
    else POE("%s\n", l);
  }
  for(int k = 0; k < N_CHAVES; k++) if(!feita[k]) { chave_valor(k, chave, valor); POE("%s=%s\n", chave, valor); }
#undef POE
  if(f) fclose(f);
  f = fopen(arq_config, "w");
  if(f) { fwrite(novo, 1, n, f); fclose(f); }
}

// ------------------------------------------------------------------ nomes de tecla e de botão pro menu (a fonte só tem A-Z, 0-9 e pouca pontuação)
void menu_nome_entrada(MenuCaptura tipo, int cod, int en, char* nome, int tam) {
  static const struct { int cod; const char *pt, *en; } teclas[] = {{SDL_SCANCODE_UP, "SETA CIMA", "ARROW UP"}, {SDL_SCANCODE_DOWN, "SETA BXO", "ARROW DN"},
    {SDL_SCANCODE_LEFT, "SETA ESQ", "ARROW L"}, {SDL_SCANCODE_RIGHT, "SETA DIR", "ARROW R"}, {SDL_SCANCODE_RETURN, "ENTER", "ENTER"}, {SDL_SCANCODE_SPACE, "ESPAÇO", "SPACE"},
    {SDL_SCANCODE_LSHIFT, "SHIFT ESQ", "L SHIFT"}, {SDL_SCANCODE_RSHIFT, "SHIFT DIR", "R SHIFT"}, {SDL_SCANCODE_LCTRL, "CTRL ESQ", "L CTRL"}, {SDL_SCANCODE_RCTRL, "CTRL DIR", "R CTRL"},
    {SDL_SCANCODE_LALT, "ALT ESQ", "L ALT"}, {SDL_SCANCODE_RALT, "ALT DIR", "R ALT"}, {SDL_SCANCODE_BACKSPACE, "APAGAR", "BACKSPACE"}, {SDL_SCANCODE_KP_ENTER, "ENTER NUM", "NUM ENTER"},
    {SDL_SCANCODE_INSERT, "INSERT", "INSERT"}, {SDL_SCANCODE_DELETE, "DELETE", "DELETE"}, {SDL_SCANCODE_HOME, "HOME", "HOME"}, {SDL_SCANCODE_END, "END", "END"}, {SDL_SCANCODE_TAB, "TAB", "TAB"}, {SDL_SCANCODE_CAPSLOCK, "CAPS", "CAPS"},
    {SDL_SCANCODE_PAGEUP, "PAG CIMA", "PAGE UP"}, {SDL_SCANCODE_PAGEDOWN, "PAG BAIXO", "PAGE DOWN"}, {SDL_SCANCODE_COMMA, "VÍRGULA", "COMMA"}, {SDL_SCANCODE_PERIOD, "PONTO", "PERIOD"}};
  static const char* controle[][2] = {{"A", "A"}, {"B", "B"}, {"X", "X"}, {"Y", "Y"}, {"SELECT", "BACK"}, {"GUIA", "GUIDE"}, {"START", "START"}, {"L3", "L3"}, {"R3", "R3"}, {"LB", "LB"}, {"RB", "RB"},
    {"CIMA", "UP"}, {"BAIXO", "DOWN"}, {"ESQ", "LEFT"}, {"DIR", "RIGHT"}};
  if(tipo == CAPTURA_CONTROLE) {
    if(cod == GATILHO_E || cod == GATILHO_D) snprintf(nome, tam, cod == GATILHO_E ? "LT" : "RT");
    else if(cod == ENTRADA_NENHUMA) snprintf(nome, tam, en ? "NONE" : "NENHUM");
    else if(cod >= 0 && cod < (int) (sizeof controle / sizeof *controle)) snprintf(nome, tam, "%s", controle[cod][en]);
    else snprintf(nome, tam, "B %d", cod);
    return;
  }
  for(int i = 0; i < (int) (sizeof teclas / sizeof *teclas); i++) if(teclas[i].cod == cod) { snprintf(nome, tam, "%s", en ? teclas[i].en : teclas[i].pt); return; }
  if(cod >= SDL_SCANCODE_F1 && cod <= SDL_SCANCODE_F12) { snprintf(nome, tam, "F%d", cod - SDL_SCANCODE_F1 + 1); return; }
  if(cod >= SDL_SCANCODE_KP_1 && cod <= SDL_SCANCODE_KP_0) { snprintf(nome, tam, "NUM %d", (cod - SDL_SCANCODE_KP_1 + 1) % 10); return; }
  const char* s = SDL_GetKeyName(SDL_GetKeyFromScancode(cod));         // a letra do teclado da pessoa, não a do teclado americano
  if(strlen(s) == 1 && ((*s >= 'A' && *s <= 'Z') || (*s >= '0' && *s <= '9'))) snprintf(nome, tam, "%s", s);
  else snprintf(nome, tam, en ? "KEY %d" : "TECLA %d", cod);
}

static int erro(const char* msg) {
  SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Demon's Crest", msg, NULL);
  return 1;
}

static SDL_Window* jan;
static SDL_Renderer* des;
static SDL_Texture *tex, *tex_menu, *tex_sobre, *tex_rando;
static SDL_AudioDeviceID som;
static SDL_GameController* ctl;
static int ctl_visto;                                // quantos botões já foram pro .txt da gravação (só os primeiros, pra investigar)
static Snes* snes;
static bool oculta;
static double hz = 60, periodo_jogo = 1 / QPS;       // do monitor; e quanto dura um quadro do jogo na prática
static int vezes_por_quadro;                         // quantas atualizações do monitor cada quadro dura; 0 = a taxa não casa com 60

// ------------------------------------------------------------------ ritmo: quem marca o tempo é o monitor
// Com taxa perto de 60 (ou 120, 180, 240), cada quadro do jogo dura um número certo de atualizações: nenhum se repete nem se perde.
// O jogo fica até 1,5% fora da velocidade do console (num monitor de 60 Hz, 0,16%) e o som acompanha. Nas outras taxas (75, 144,
// 165), vale o relógio, no quadro que estiver mais perto.
static void mede_monitor(void) {
  SDL_DisplayMode m;
  int d = SDL_GetWindowDisplayIndex(jan);
  hz = d >= 0 && !SDL_GetCurrentDisplayMode(d, &m) && m.refresh_rate > 0 ? m.refresh_rate : 60;
  int k = (int) (hz / QPS + 0.5);
  vezes_por_quadro = !oculta && k >= 1 && fabs(hz / k / QPS - 1) < 0.015 ? k : 0;
  periodo_jogo = vezes_por_quadro ? k / hz : 1 / QPS;
}

// ------------------------------------------------------------------ som: converte pra taxa da placa, ajustando até 0,5% pra fila não secar nem crescer
static uint16_t som_lido;
static int pico;
static double fila_media = FILA_ALVO;

static int fila(void) { return som ? (int) (SDL_GetQueuedAudioSize(som) / 4) : FILA_ALVO; }

static void toca_quadro(bool vale) {                 // vale = false joga fora o som deste quadro (avanço rápido)
  static int16_t hist[4][2], saida[4096][2];
  static double fase;
  Dsp* d = snes->apu->dsp;
  uint16_t ate = d->sampleOffset;
  if((uint16_t) (ate - som_lido) > 1000) som_lido = ate - 1000;
  if(!vale) { som_lido = ate; return; }
  fila_media += (fila() - fila_media) * 0.05;
  double aj = (fila_media - FILA_ALVO) / FILA_ALVO;
  double passo = TAXA_JOGO / (periodo_jogo * QPS) / TAXA * (1 + 0.005 * (aj > 1 ? 1 : aj < -1 ? -1 : aj));
  int n = 0;
  for(; som_lido != ate; som_lido++) {
    memmove(hist[0], hist[1], sizeof hist - sizeof hist[0]);
    for(int c = 0; c < 2; c++) hist[3][c] = d->sampleBuffer[(som_lido & 0x3ff) * 2 + c];
    for(; fase < 1 && n < 4096; fase += passo, n++) for(int c = 0; c < 2; c++) {            // curva por 4 amostras (Hermite)
      double a = hist[0][c], b = hist[1][c], e = hist[2][c], g = hist[3][c], x = fase;
      double v = b + 0.5 * x * (e - a + x * (2 * a - 5 * b + 4 * e - g + x * (3 * (b - e) + g - a)));
      v = v * cfg.volume / 100;
      saida[n][c] = (int16_t) (v > 32767 ? 32767 : v < -32768 ? -32768 : v);
      if(abs(saida[n][c]) > pico) pico = abs(saida[n][c]);
    }
    fase -= 1;
  }
  if(som && fila() < TAXA / 5) SDL_QueueAudio(som, saida, n * 4);
}

static void liga_som(bool liga) {
  static const int16_t nada[FILA_ALVO * 2];
  if(!som) return;
  if(liga && fila() < FILA_ALVO) SDL_QueueAudio(som, nada, (FILA_ALVO - fila()) * 4);
  fila_media = FILA_ALVO;
  SDL_PauseAudioDevice(som, !liga);
}

// ------------------------------------------------------------------ opções
static void aplica_config(void) {
  snes->semLentidao = cfg.sem_lentidao;
  snes->versaoJaponesa = cfg.versao;
  snes->interpretador = cfg.interpretador;
  snes->apu->dsp->semMusica = !cfg.musica;
  snes->apu->dsp->semEfeitos = !cfg.efeitos;
  if(oculta) return;
  static int escala;
  bool cheia = SDL_GetWindowFlags(jan) & SDL_WINDOW_FULLSCREEN_DESKTOP;
  if(cheia != !!cfg.tela_cheia) SDL_SetWindowFullscreen(jan, cfg.tela_cheia ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
  if(!cfg.tela_cheia && (cheia || escala != cfg.escala)) {             // só mexe no tamanho se ele mudou: respeita quem arrastou a borda
    SDL_SetWindowSize(jan, 224 * cfg.escala * 16 / 9, 224 * cfg.escala);
    if(escala) {
      int d = SDL_GetWindowDisplayIndex(jan);                           // no monitor em que a janela já está
      SDL_SetWindowPosition(jan, SDL_WINDOWPOS_CENTERED_DISPLAY(d < 0 ? 0 : d), SDL_WINDOWPOS_CENTERED_DISPLAY(d < 0 ? 0 : d));
    }
    escala = cfg.escala;
  }
}

static void abre_menu(MenuTela qual, bool em_jogo) { // o som para na hora, não quando a fila acaba
  menu_abre(qual, em_jogo);
  liga_som(false);
  SDL_ShowCursor(SDL_ENABLE);
}

// ------------------------------------------------------------------ teclado e controle
static bool aperta_controle(int cod) {
  if(!ctl || cod == ENTRADA_NENHUMA) return false;
  if(cod == GATILHO_E || cod == GATILHO_D)
    return SDL_GameControllerGetAxis(ctl, cod == GATILHO_E ? SDL_CONTROLLER_AXIS_TRIGGERLEFT : SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > 12000;
  return SDL_GameControllerGetButton(ctl, cod);
}

static int direcional(void) {                        // a alavanca vale sempre como direcional
  if(!ctl) return 0;
  int x = SDL_GameControllerGetAxis(ctl, SDL_CONTROLLER_AXIS_LEFTX), y = SDL_GameControllerGetAxis(ctl, SDL_CONTROLLER_AXIS_LEFTY);
  return (y < -16000 ? 16 : y > 16000 ? 32 : 0) | (x < -16000 ? 64 : x > 16000 ? 128 : 0);
}

static int botoes_jogo(const uint8_t* tk) {
  int b = direcional();
  for(int i = 0; i < N_BOTOES; i++)
    if((tk[cfg.teclas[i]] && !(cfg.teclas[i] == SDL_SCANCODE_RETURN && SDL_GetModState() & KMOD_ALT)) || aperta_controle(cfg.controle[i])) b |= 1 << i;
  if((b & 48) == 48) b &= ~48;                       // direções opostas não existem no controle do SNES
  if((b & 192) == 192) b &= ~192;
  return b;
}

// Quick Swap: o pedido vai nos bits 12 e 13 dos botões, que o console não vê (gancho_crest). tk NULL = teste, só com as teclas do roteiro.
static int botoes_crest(const uint8_t* tk, int tecla, int botao) {
  int b = 0;
  for(int i = 0; i < 2 && cfg.quick_swap; i++) {
    int t = cfg.teclas[AT_CREST_ANTES + i], c = cfg.controle[AT_CREST_ANTES + i];
    if(tk ? tk[t] || aperta_controle(c) : tecla == t || (botao >= 0 && botao == c)) b |= 1 << (12 + i);
  }
  return b;
}

static int botoes_menu(const uint8_t* tk) {          // fixos: remapear nunca tranca ninguém pra fora do menu
  static const struct { int tecla, botao, bit; } m[] = {{SDL_SCANCODE_UP, SDL_CONTROLLER_BUTTON_DPAD_UP, 16}, {SDL_SCANCODE_DOWN, SDL_CONTROLLER_BUTTON_DPAD_DOWN, 32},
    {SDL_SCANCODE_LEFT, SDL_CONTROLLER_BUTTON_DPAD_LEFT, 64}, {SDL_SCANCODE_RIGHT, SDL_CONTROLLER_BUTTON_DPAD_RIGHT, 128}, {SDL_SCANCODE_RETURN, SDL_CONTROLLER_BUTTON_START, 8},
    {SDL_SCANCODE_SPACE, SDL_CONTROLLER_BUTTON_A, 256}, {SDL_SCANCODE_BACKSPACE, SDL_CONTROLLER_BUTTON_B, 1}, {SDL_SCANCODE_PAGEUP, SDL_CONTROLLER_BUTTON_LEFTSHOULDER, 1024},
    {SDL_SCANCODE_PAGEDOWN, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, 2048}, {SDL_SCANCODE_Q, SDL_CONTROLLER_BUTTON_LEFTSHOULDER, 1024}, {SDL_SCANCODE_W, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, 2048}};
  int b = direcional();
  bool letras = menu_tela == MENU_RANDO && tela_escrevendo();          // escrevendo o nome da seed: espaço, Q, W e apagar são letras, não botões
  for(int i = 0; i < (int) (sizeof m / sizeof *m); i++)
    if((tk[m[i].tecla] && !(SDL_GetModState() & KMOD_ALT) && !(letras && i > 4)) || aperta_controle(m[i].botao)) b |= m[i].bit;
  return b;
}

static bool tecla_reservada(int s) {                 // F1 menu, F8 lentidão, F9 interpretador, F11 tela cheia, F12 marca
  return s == SDL_SCANCODE_F1 || s == SDL_SCANCODE_F8 || s == SDL_SCANCODE_F9 || s == SDL_SCANCODE_F11 || s == SDL_SCANCODE_F12 || s == SDL_SCANCODE_LGUI || s == SDL_SCANCODE_RGUI; }
static bool tecla_do_jogo(int s) { for(int i = 0; i < N_ENTRADAS; i++) if(cfg.teclas[i] == s) return true; return false; }

// ------------------------------------------------------------------ roteiro de teste: "botoes:quadros,F1,ESC,tecla=X,botao=a,mouse=x:y,clique=x:y,foto=x,log=x"
typedef struct { bool f1, esc; int tecla, botao, mx, my, clique; char foto[80], texto[80]; } Item;
static const char* roteiro;
static int rot_b, rot_n, rot_tecla = -1, limite;                     // limite: > 0 fecha depois de N quadros; -1 fecha agora
static FILE* rot_log;
static const char* canais[] = {"https://www.youtube.com/@NatanAnile", "https://www.twitch.tv/natan_anile"};      // os do Randomizer
static const char* canal = "nenhum";                 // o último aberto pelo Sobre

static const char* seed_log(void);
static void proximo_item(Item* it) {
  while(roteiro && !rot_n) {
    char s[80];
    int tam = (int) strcspn(roteiro, ",");
    snprintf(s, sizeof s, "%.*s", tam, roteiro);
    roteiro = roteiro[tam] ? roteiro + tam + 1 : NULL;
    if(!roteiro) limite = -1;                        // acabou: fecha depois do último item
    rot_b = 0;
    rot_n = 1;
    if(strncmp(s, "foto=", 5)) rot_tecla = -1;       // a foto sai com a tecla anterior ainda apertada
    if(!strcmp(s, "F1")) it->f1 = true;
    else if(!strcmp(s, "ESC")) it->esc = true;
    else if(!strncmp(s, "texto=", 6)) snprintf(it->texto, sizeof it->texto, "%s", s + 6);        // letras no nome da seed; "apaga" tira a última
    else if(!strncmp(s, "arquivo=", 8)) snprintf(tela_arquivo, sizeof tela_arquivo, "%s", s + 8);                                 // a resposta de Carregar ou Salvar preset
    else if(!strncmp(s, "segura=", 7)) {              // segura=Tab:60 = a tecla fica apertada 60 quadros
      char* d = strchr(s, ':');
      if(d) { *d = 0; rot_n = atoi(d + 1); }
      rot_tecla = SDL_GetScancodeFromName(s + 7);
    }
    else if(!strncmp(s, "tecla=", 6)) it->tecla = SDL_GetScancodeFromName(s + 6);
    else if(!strncmp(s, "botao=", 6)) it->botao = SDL_GameControllerGetButtonFromString(s + 6);
    else if(sscanf(s, "mouse=%d:%d", &it->mx, &it->my) == 2) ;
    else if(sscanf(s, "clique=%d:%d", &it->mx, &it->my) == 2) it->clique = 1;
    else if(!strncmp(s, "foto=", 5)) snprintf(it->foto, sizeof it->foto, "%s.bmp", s + 5);
    else if(!strncmp(s, "log=", 4)) {
      char chave[TAM_CHAVE], valor[TAM_VALOR];
      int jl = 0, ja = 0;
      SDL_GetWindowSize(jan, &jl, &ja);
      if(!rot_log) rot_log = fopen("roteiro.log", "w");
      if(rot_log) {
        fprintf(rot_log, "%s janela=%dx%d real=%d menu=%d captura=%d quadros=%u arma=%d forma=%d japones=%d pico=%d som=%d canal=%s foco=%d area=%d crest=%02X seed=%s", s + 4, jl, ja, !!(SDL_GetWindowFlags(jan) & SDL_WINDOW_FULLSCREEN_DESKTOP), menu_tela,
          menu_captura, snes->frames, snes->ram[0x1054], snes->ram[0x1002], snes->versaoJaponesa, pico, som && SDL_GetAudioDeviceStatus(som) == SDL_AUDIO_PLAYING, canal, tela_foco(), snes->ram[0x8D] / 2, snes->ram[0x1E51], seed_log());
        for(int i = 0; i < N_CHAVES; i++) { chave_valor(i, chave, valor); for(char* c = valor; *c; c++) if(*c == ' ') *c = '_'; fprintf(rot_log, " %s=%s", chave, valor); }
        fputc('\n', rot_log);
      }
      pico = 0;
      rot_n = 0;
    } else if(sscanf(s, "%d:%d", &rot_b, &rot_n) != 2) rot_n = 0;
  }
}

// ------------------------------------------------------------------ avisos por cima do jogo e estados salvos
static char aviso[80];
static int aviso_n;                                  // atualizações da tela que o aviso ainda fica
#define AVISA(...) (snprintf(aviso, sizeof aviso, __VA_ARGS__), aviso_n = 110)

// ------------------------------------------------------------------ randomizer: a seed em jogo
static Rando rando;
static char seed[TAM_SEED];                          // "opções<tab>nome"; vazio = jogo original
static const char* seed_log(void) {
  static char s[TAM_SEED];
  snprintf(s, sizeof s, "%s", *seed ? seed : "nenhuma");
  for(char* c = s; *c; c++) if(*c == ' ' || *c == '\t') *c = '_';
  return s;
}
// Troca a seed ("" = jogo original). Logo depois tem que vir um reinício ou um estado carregado. false = não fechou, e fica o jogo original
static bool poe_seed(const char* nova) {
  char s[TAM_SEED];
  snprintf(s, sizeof s, "%s", nova);
  rando_liga(snes, NULL);
  bool ok = !*s || rando_da_seed(&rando, snes->cart->rom, s);
  if(!ok) *s = 0;
  if(*s) rando_liga(snes, &rando);
  strcpy(seed, s);
  grav_seed(seed);
  grav_nota("SEED %s", *seed ? seed : "nenhuma");
  return ok;
}

// REGRA: o que a pessoa pode repetir à vontade fica na memória. Salvar e carregar nunca tocam no disco na hora: cada vaga é lida uma
// vez, no primeiro uso, e gravada depois que ela para de mexer. Trocar arquivo a cada toque é o que ransomware faz, e o Kaspersky apagava o programa.
static struct { uint8_t* d; int tam; bool lida, mudou; SYSTEMTIME hora; } vagas[5];     // 1 a 4
static Uint32 vaga_mudou;                            // quando a última mudou; 0 = nada pra gravar

static void nome_estado(int vaga, char* nome, int tam) { snprintf(nome, tam, "salvos/estado%d.dc", vaga); }

static void le_vaga(int vaga) {
  char nome[40];
  WIN32_FILE_ATTRIBUTE_DATA a;
  SYSTEMTIME u;
  if(vagas[vaga].lida) return;
  vagas[vaga].lida = true;
  nome_estado(vaga, nome, sizeof nome);
  vagas[vaga].d = rt_le_arquivo(nome, &vagas[vaga].tam);
  if(vagas[vaga].d && GetFileAttributesExA(nome, GetFileExInfoStandard, &a) && FileTimeToSystemTime(&a.ftLastWriteTime, &u)) SystemTimeToTzSpecificLocalTime(NULL, &u, &vagas[vaga].hora);
}

static void grava_vagas(void) {
  vaga_mudou = 0;
  for(int i = 1; i <= 4; i++) {
    char nome[40];
    if(!vagas[i].mudou) continue;
    vagas[i].mudou = false;
    nome_estado(i, nome, sizeof nome);
    _mkdir("salvos");
    FILE* f = fopen(nome, "wb");
    bool ok = f && fwrite(vagas[i].d, 1, vagas[i].tam, f) == (size_t) vagas[i].tam;
    if(f) ok = fclose(f) == 0 && ok;
    grav_nota("GRAVA vaga %d: %s", i, ok ? "ok" : "falhou");
    if(!ok) AVISA(T("VAGA %d NÃO FOI PRO DISCO", "SLOT %d NOT WRITTEN"), i);
  }
}

static void salva_estado(int vaga) {
  static uint8_t* novo;
  if(!novo) novo = malloc(1 << 20);
  int t = novo ? snes_saveState(snes, novo) : 0;
  if(t && *seed) {                                   // com o randomizer, a seed vai no fim: texto, tamanho (2) e "SEED"
    uint16_t n = (uint16_t) strlen(seed);
    memcpy(novo + t, seed, n);
    memcpy(novo + t + n, &n, 2);
    memcpy(novo + t + n + 2, "SEED", 4);
    t += n + 6;
  }
  uint8_t* d = t ? malloc(t) : NULL;
  grav_nota("SALVA vaga %d: %s", vaga, d ? "ok" : "falhou");
  if(!d) { AVISA(T("NÃO SALVOU: VAGA %d", "NOT SAVED: SLOT %d"), vaga); return; }
  memcpy(d, novo, t);
  free(vagas[vaga].d);
  vagas[vaga].d = d;
  vagas[vaga].tam = t;
  vagas[vaga].lida = vagas[vaga].mudou = true;
  GetLocalTime(&vagas[vaga].hora);
  vaga_mudou = SDL_GetTicks() | 1;
  AVISA(T("SALVO NA VAGA %d", "SAVED IN SLOT %d"), vaga);
}

static void carrega_estado(int vaga) {
  le_vaga(vaga);
  uint8_t* d = vagas[vaga].d;
  int t = vagas[vaga].tam;
  char dela[TAM_SEED] = "", antes[TAM_SEED];
  uint16_t ns = 0;
  if(d && t > 6 && !memcmp(d + t - 4, "SEED", 4)) {
    memcpy(&ns, d + t - 6, 2);
    if(ns < TAM_SEED && ns + 6 < t) { t -= ns + 6; memcpy(dela, d + t, ns); dela[ns] = 0; }
  }
  bool troca = d && strcmp(dela, seed);              // o estado é de outra seed: ela volta junto
  strcpy(antes, seed);
  bool ok = d && (!troca || poe_seed(dela)) && snes_loadState(snes, d, t);
  if(!ok && troca) poe_seed(antes);
  if(ok) grav_estado(snes);
  som_lido = snes->apu->dsp->sampleOffset;
  grav_nota("CARREGA vaga %d: %s", vaga, ok ? "ok" : d ? "falhou" : "vazia");
  if(ok) AVISA(T("VAGA %d CARREGADA", "SLOT %d LOADED"), vaga);
  else if(d) AVISA(T("NÃO CARREGOU: VAGA %d", "NOT LOADED: SLOT %d"), vaga);
  else AVISA(T("VAGA %d ESTÁ VAZIA", "SLOT %d IS EMPTY"), vaga);
}

static void mostra_vaga(int vaga) {                  // com a hora do que está guardado nela
  le_vaga(vaga);
  if(vagas[vaga].d) AVISA(T("VAGA %d: SALVA %02d:%02d", "SLOT %d: SAVED %02d:%02d"), vaga, vagas[vaga].hora.wHour, vagas[vaga].hora.wMinute);
  else AVISA(T("VAGA %d: VAZIA", "SLOT %d: EMPTY"), vaga);
}

// Leva pro disco o que ficou na memória: 3 s depois da última mudança e no máximo uma vez a cada 30 s. Ao sair, leva o que faltar.
static void grava_pendencias(bool saindo) {
  static Uint32 ultima;
  Uint32 agora = SDL_GetTicks();
  if(!saindo && ((!config_mudou && !vaga_mudou) || (ultima && agora - ultima < 30000) || (config_mudou && agora - config_mudou < 3000) || (vaga_mudou && agora - vaga_mudou < 3000))) return;
  ultima = agora | 1;
  if(config_mudou) grava_config();
  if(vaga_mudou) grava_vagas();
}

static LONG WINAPI caiu(EXCEPTION_POINTERS* e) {     // o programa quebrou: anota onde o jogo estava antes de fechar
  grav_nota("CAIU codigo %08lX em %02X:%04X area %d", e->ExceptionRecord->ExceptionCode, snes->cpu->k, snes->cpu->pc, snes->ram[0x8D] / 2);
  grav_descarrega();
  grava_pendencias(true);                            // o que ela salvou nesta partida não se perde
  return EXCEPTION_CONTINUE_SEARCH;
}

int main(int argc, char** argv) {
  char* base = SDL_GetBasePath();
  if(base) _chdir(base);                             // config.ini, salvos e faltas.txt ficam ao lado do exe
  int vaga = 1, abre_vaga = 0;                       // --vaga N: abre já com o estado salvo na vaga N
  bool spam = false;
  bool direto = false;                               // --direto: pula o menu inicial
  const char *rom = NULL, *arq_ritmo = NULL, *previa = NULL;         // --ritmo arq: tempo de cada atualização da tela, pra procurar engasgo
  for(int i = 1; i < argc; i++) {
    bool tem = i + 1 < argc;
    if(!strcmp(argv[i], "--oculta")) { oculta = true; strcpy(tela_arquivo, "-"); }  // roda tudo sem mostrar a janela
    else if(!strcmp(argv[i], "--direto")) direto = true;
    else if(!strcmp(argv[i], "--spam")) spam = true;    // teste: salva e carrega sem parar e mexe na configuração, no ritmo de verdade
    else if(!strcmp(argv[i], "--previa-rando") && tem) previa = argv[++i];      // salva um BMP de cada tela do randomizer e sai
    else if(!strcmp(argv[i], "--vaga") && tem) { abre_vaga = atoi(argv[++i]); direto = true; }
    else if(!strcmp(argv[i], "--config") && tem) arq_config = argv[++i];
    else if(!strcmp(argv[i], "--roteiro") && tem) roteiro = argv[++i];
    else if(!strcmp(argv[i], "--quadros") && tem) limite = atoi(argv[++i]);
    else if(!strcmp(argv[i], "--segura") && tem) rot_tecla = SDL_GetScancodeFromName(argv[++i]);      // no ritmo de verdade, com essa tecla de atalho apertada
    else if(!strcmp(argv[i], "--prova") && tem) grav_cada = (uint32_t) atoi(argv[++i]);        // teste da gravação
    else if(!strcmp(argv[i], "--ritmo") && tem) arq_ritmo = argv[++i];
#ifdef DC_PACOTE
    else if(!strcmp(argv[i], "--monta") && tem) return montador_monta(argv[++i]);        // sem tela: monta e sai
    else if(!strcmp(argv[i], "--previa") && tem) return !montador_previa(argv[++i]);
#endif
    else rom = argv[i];
  }
  bool teste = roteiro != NULL;                      // roteiro roda sem ritmo, o mais rápido que der
  SDL_SetHint(SDL_HINT_RENDER_DRIVER, "direct3d11");
  if(SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER)) return erro(SDL_GetError());
  le_config();
  if(rom) snprintf(cfg.rom, sizeof cfg.rom, "%s", rom);
#ifdef DC_PACOTE                                     // pacote: na 1ª vez pede a ROM e prepara o menu
  if(!montador_prepara(cfg.rom, sizeof cfg.rom, cfg.idioma, arq_config, oculta)) { SDL_Quit(); return 1; }
#endif
  snes = snes_init();
  rt_inicia();
  if(!rt_carrega_rom(snes, cfg.rom))
    return erro(T("A ROM não abriu ou não é a Demon's Crest (USA).\nConfira a linha rom= do config.ini.", "The ROM did not open or is not Demon's Crest (USA).\nCheck the rom= line in config.ini."));
  if(previa) return !tela_previa(previa, snes->cart->rom);
  jan = SDL_CreateWindow("Demon's Crest", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 224 * cfg.escala * 16 / 9, 224 * cfg.escala,      // sempre 16:9; o jogo e o menu ficam em 4:3, no meio
    SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI | (oculta ? SDL_WINDOW_HIDDEN : cfg.tela_cheia ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0));
  des = jan ? SDL_CreateRenderer(jan, -1, SDL_RENDERER_ACCELERATED | (oculta || teste ? 0 : SDL_RENDERER_PRESENTVSYNC)) : NULL;
  tex = des ? SDL_CreateTexture(des, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_STREAMING, 512, 480) : NULL;
  tex_menu = des ? SDL_CreateTexture(des, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, 256, 224) : NULL;
  tex_sobre = des ? SDL_CreateTexture(des, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, SOBRE_L, SOBRE_A) : NULL;
  if(!tex || !tex_menu || !tex_sobre) return erro(SDL_GetError());
  SDL_SetTextureBlendMode(tex_sobre, SDL_BLENDMODE_BLEND);
  SDL_SetTextureScaleMode(tex_sobre, SDL_ScaleModeLinear);             // a letra menor não cai em ponto inteiro da tela
  SDL_SetTextureBlendMode(tex_menu, SDL_BLENDMODE_BLEND);
  SDL_SetTextureScaleMode(tex, SDL_ScaleModeNearest);                  // pixels sempre definidos: a "imagem suave" borrava o menu
  SDL_SetTextureScaleMode(tex_menu, SDL_ScaleModeNearest);
  SDL_AudioSpec quer = {.freq = TAXA, .format = AUDIO_S16SYS, .channels = 2, .samples = 512};
  som = SDL_OpenAudioDevice(NULL, 0, &quer, NULL, 0);      // sem placa de som, segue mudo
  som_lido = snes->apu->dsp->sampleOffset;
  aplica_config();
  mede_monitor();
  if(gravar) {
    _mkdir("gravacoes");
    if(!grav_abre("gravacoes")) gravar = 0;
  }
  SetUnhandledExceptionFilter(caiu);
  if(abre_vaga >= 1 && abre_vaga <= 4) carrega_estado(vaga = abre_vaga);
  if(direto) { liga_som(true); SDL_ShowCursor(SDL_DISABLE); } else abre_menu(MENU_INICIAL, false);

  static uint8_t px[512 * 480 * 4];
  static uint32_t px_menu[256 * 224];
  static struct { float ms, conta; int quadros, fila; } *ritmo;
  int n_ritmo = 0;
  enum { MAX_RITMO = 60000 };
  if(arq_ritmo) ritmo = calloc(MAX_RITMO, sizeof *ritmo);
  double freq = (double) SDL_GetPerformanceFrequency(), antes = (double) SDL_GetPerformanceCounter(), acumulado = 0;
  double t_titulo = antes, inicio = antes;
  double conta_antes = 0;
  bool roda = true, pausa = false, comecou = direto;
  int n = 0, n_titulo = 0, ignora = 0;
  SDL_Rect dest = {0, 0, 1, 1};
  while(roda) {
    bool avanca = false;
    int clique = 0, roda_mouse = 0, mx = -1, my = -1;
    bool digitou = false;
    Item it = {.tecla = -1, .botao = -1, .mx = -1, .my = -1};
    MenuAcao acao = ACAO_NADA;
    proximo_item(&it);
    SDL_Event e;
    while(SDL_PollEvent(&e)) {
      if(e.type == SDL_QUIT) roda = false;
      if(e.type == SDL_CONTROLLERDEVICEADDED && !ctl) {
        ctl = SDL_GameControllerOpen(e.cdevice.which);
        grav_nota("CONTROLE ligado: %s%s%s", ctl ? SDL_GameControllerName(ctl) : "não abriu, ", ctl ? "" : SDL_GetError(), SDL_GetKeyboardFocus() ? "" : " (janela sem foco)");
        ctl_visto = 0;
      }
      if(e.type == SDL_CONTROLLERDEVICEREMOVED && ctl && e.cdevice.which == SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(ctl))) {
        SDL_GameControllerClose(ctl);
        grav_nota("CONTROLE desligado");
        ctl = SDL_NumJoysticks() ? SDL_GameControllerOpen(0) : NULL;
      }
      if((e.type == SDL_WINDOWEVENT && (e.window.event == SDL_WINDOWEVENT_DISPLAY_CHANGED || e.window.event == SDL_WINDOWEVENT_SIZE_CHANGED)) || e.type == SDL_DISPLAYEVENT) mede_monitor();
      if(teste) continue;                            // no teste, só o roteiro mexe
      if(e.type == SDL_WINDOWEVENT && (e.window.event == SDL_WINDOWEVENT_FOCUS_GAINED || e.window.event == SDL_WINDOWEVENT_FOCUS_LOST))          // sem foco, o SDL não entrega o controle
        grav_nota("JANELA %s foco", e.window.event == SDL_WINDOWEVENT_FOCUS_GAINED ? "com" : "sem");
      if(e.type == SDL_CONTROLLERBUTTONDOWN && ctl_visto < 12) { ctl_visto++; grav_nota("CONTROLE botão %s, menu %d", SDL_GameControllerGetStringForButton(e.cbutton.button), menu_tela); }
      if(e.type == SDL_CONTROLLERBUTTONDOWN && e.cbutton.button != SDL_CONTROLLER_BUTTON_GUIDE) it.botao = e.cbutton.button;
      if(e.type == SDL_CONTROLLERAXISMOTION && e.caxis.value > 16000 && (e.caxis.axis == SDL_CONTROLLER_AXIS_TRIGGERLEFT || e.caxis.axis == SDL_CONTROLLER_AXIS_TRIGGERRIGHT))
        it.botao = e.caxis.axis == SDL_CONTROLLER_AXIS_TRIGGERLEFT ? GATILHO_E : GATILHO_D;
      if(e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN) {
        int jl, ja, lw, lh;
        SDL_GetWindowSize(jan, &jl, &ja);
        SDL_GetRendererOutputSize(des, &lw, &lh);
        int x = e.type == SDL_MOUSEMOTION ? e.motion.x : e.button.x, y = e.type == SDL_MOUSEMOTION ? e.motion.y : e.button.y;
        bool larga = menu_tela == MENU_RANDO;        // o dest é o da tela que está aberta
        mx = (int) floor(((double) x * lw / jl - dest.x) * (larga ? RT_L : 256) / dest.w);
        my = (int) floor(((double) y * lh / ja - dest.y) * (larga ? RT_A : 224) / dest.h);
        if(larga && e.type == SDL_MOUSEMOTION && e.motion.state & SDL_BUTTON_LMASK && !clique) clique = 3;
        if(e.type == SDL_MOUSEBUTTONDOWN) clique = e.button.button == SDL_BUTTON_LEFT ? 1 : e.button.button == SDL_BUTTON_RIGHT ? 2 : 0;
      }
      if(e.type == SDL_MOUSEWHEEL) roda_mouse += e.wheel.y > 0 ? 1 : e.wheel.y < 0 ? -1 : 0;
      if(menu_tela == MENU_RANDO && tela_escrevendo()) {                         // o nome da seed: letras, apagar (com repetição), copiar e colar
        if(e.type == SDL_TEXTINPUT) digitou |= tela_letras(e.text.text) == TELA_MUDOU;
        if(e.type == SDL_KEYDOWN) {
          SDL_Keycode q = e.key.keysym.sym;
          if(q == SDLK_BACKSPACE || q == SDLK_DELETE) digitou |= tela_apaga(q == SDLK_DELETE || e.key.keysym.mod & KMOD_CTRL) == TELA_MUDOU;
          if(q == SDLK_c && e.key.keysym.mod & KMOD_CTRL) SDL_SetClipboardText(rando_op.nome);
          if(q == SDLK_v && e.key.keysym.mod & KMOD_CTRL) { char* s = SDL_GetClipboardText(); if(s) { digitou |= tela_letras(s) == TELA_MUDOU; SDL_free(s); } }
        }
      }
      if(e.type != SDL_KEYDOWN || e.key.repeat) continue;
      SDL_Keycode k = e.key.keysym.sym;
      if(k == SDLK_ESCAPE) { it.esc = true; continue; }
      if(menu_captura) { it.tecla = e.key.keysym.scancode; continue; }
      if(k == SDLK_F1) it.f1 = true;
      if(k == SDLK_F11 || (k == SDLK_RETURN && e.key.keysym.mod & KMOD_ALT)) { cfg.tela_cheia = !cfg.tela_cheia; aplica_config(); muda_config(); }
      if(menu_tela != MENU_FECHADO) continue;        // daqui pra baixo, só com o jogo rodando
      if(k == SDLK_F12) { grav_nota("MARCA area %d", snes->ram[0x8D] / 2); AVISA(T("MARCADO", "MARKED")); }
      if(k == SDLK_F8) { cfg.sem_lentidao = !cfg.sem_lentidao; aplica_config(); muda_config(); if(cfg.sem_lentidao) AVISA(T("SEM LENTIDÃO", "NO SLOWDOWN")); else AVISA(T("LENTIDÃO ORIGINAL", "ORIGINAL SLOWDOWN")); }
      if(k == SDLK_F9) { snes->interpretador = !snes->interpretador; if(snes->interpretador) AVISA(T("INTERPRETADO", "INTERPRETED")); else AVISA(T("TRADUZIDO", "RECOMPILED")); }
      if(tecla_do_jogo(e.key.keysym.scancode)) continue;                 // P e N servem ao jogo se a pessoa quiser
      if(k == SDLK_p) { pausa = !pausa; if(pausa) AVISA(T("PAUSA", "PAUSED")); else aviso_n = 0; }
      if(k == SDLK_n) avanca = pausa = true;
    }

    // ---------------------------------------------------------------- menu
    if(!teste) grava_pendencias(false);
    const uint8_t* tk = SDL_GetKeyboardState(NULL);
    int b = rot_n ? rot_b : teste ? 0 : menu_tela != MENU_FECHADO ? botoes_menu(tk) : botoes_jogo(tk);
    if(menu_tela == MENU_FECHADO) b |= botoes_crest(teste ? NULL : tk, it.tecla >= 0 ? it.tecla : rot_tecla, it.botao);
    if(rot_n) rot_n--;
    bool abriu = false;
    if(menu_captura && !it.esc) {
      if(menu_captura == CAPTURA_TECLA && it.tecla >= 0) acao = menu_capturou(&cfg, tecla_reservada(it.tecla) ? -1 : it.tecla);
      else if(menu_captura == CAPTURA_CONTROLE && it.botao >= 0) acao = menu_capturou(&cfg, it.botao);
      else if(menu_captura == CAPTURA_CONTROLE && it.tecla == SDL_SCANCODE_DELETE) acao = menu_capturou(&cfg, ENTRADA_NENHUMA);
      else if(clique) acao = menu_mouse(&cfg, mx, my, clique, 0);
    } else if(menu_tela == MENU_FECHADO) {
      if((abriu = it.f1 || it.esc)) abre_menu(MENU_OPCOES, true);
    } else if(menu_tela == MENU_RANDO) {
      static int ux = -1, uy = -1;
      TelaAcao t = TELA_NADA;
      if(it.mx >= 0) { mx = it.mx; my = it.my; clique = it.clique; }
      if(it.texto[0]) digitou |= (!strcmp(it.texto, "apaga") ? tela_apaga(false) : tela_letras(it.texto)) == TELA_MUDOU;
      if(mx >= 0) { ux = mx; uy = my; }
      if(it.esc) t = tela_volta();
      else if(mx >= 0) t = tela_mouse(mx, my, clique, 0);
      if(roda_mouse && t == TELA_NADA) t = tela_mouse(ux, uy, 0, roda_mouse);
      if(t == TELA_NADA) t = tela_quadro(b);
      if(t == TELA_MUDOU || t == TELA_JOGA || digitou) muda_config();
      if(t == TELA_VOLTA) menu_volta();
      if(t == TELA_JOGA) {                           // o jogo começa do zero, com a seed no lugar
        if(poe_seed(tela_seed)) { menu_tela = MENU_FECHADO; acao = ACAO_REINICIAR; }
        else { tela_erro(); }
      }
    } else if(it.f1 || it.esc) {                     // F1 fecha a janela de opções; Esc cancela ou volta uma tela
      if(menu_tela == MENU_INICIAL) { if(it.esc) roda = false; }
      else acao = menu_volta();
    } else {
      if(it.mx >= 0) { mx = it.mx; my = it.my; clique = it.clique; }
      static int ux = -1, uy = -1;
      if(mx >= 0) { ux = mx; uy = my; }
      if(mx >= 0 || clique) acao = menu_mouse(&cfg, mx, my, clique, 0);
      if(roda_mouse && acao == ACAO_NADA && ux >= 0) acao = menu_mouse(&cfg, ux, uy, 0, roda_mouse);
      if(acao == ACAO_NADA && menu_tela != MENU_FECHADO) acao = menu_quadro(&cfg, b);
      if(menu_tela == MENU_RANDO) tela_abre(snes->cart->rom);                    // no menu inicial não há seed ligada: a ROM na memória é a original
    }
    if(acao == ACAO_INICIO) poe_seed("");
    if(acao == ACAO_PADRAO) {
      memcpy(cfg.teclas, teclas_padrao, sizeof cfg.teclas);
      memcpy(cfg.controle, controle_padrao, sizeof cfg.controle);
    }
    if(acao == ACAO_MUDOU || acao == ACAO_PADRAO) { aplica_config(); muda_config(); }
    if(acao == ACAO_SAIR) roda = false;
    if(acao == ACAO_YOUTUBE || acao == ACAO_TWITCH) {
      canal = canais[acao == ACAO_TWITCH];
      if(!oculta && !teste) SDL_OpenURL(canal);      // no navegador da pessoa; no teste, só anota
    }
    if(acao == ACAO_REINICIAR || acao == ACAO_INICIO) {
      snes_reset(snes, true);
      grav_reinicio();
      aplica_config();
      som_lido = snes->apu->dsp->sampleOffset;
      pausa = false;
      if(som) SDL_ClearQueuedAudio(som);
    }
    if(acao == ACAO_INICIO) { comecou = false; aviso_n = 0; abre_menu(MENU_INICIAL, false); }
    if(acao == ACAO_INICIAR || acao == ACAO_VOLTAR || acao == ACAO_REINICIAR) {
      comecou = true;
      ignora = teste ? b : botoes_jogo(tk) | botoes_crest(tk, -1, -1);          // o botão que fechou o menu não vale no jogo até soltar
      b = ignora;
      liga_som(true);
      SDL_ShowCursor(SDL_DISABLE);
      acumulado = 1;
    }
    ignora &= b;
    snes->input1->currentState = (uint16_t) (b & ~ignora);

    // atalhos: valem pela apertada, no teclado ou no controle; nenhum age com o menu aberto
    static int atalhos_antes;
    int atalhos = 0;
    for(int i = N_BOTOES; i < N_ENTRADAS; i++)
      if(teste ? it.tecla == cfg.teclas[i] || rot_tecla == cfg.teclas[i] || it.botao == cfg.controle[i] : tk[cfg.teclas[i]] || rot_tecla == cfg.teclas[i] || aperta_controle(cfg.controle[i])) atalhos |= 1 << i;
    static int spam_n;
    if(spam) { spam_n++; if(spam_n % 8 == 0) atalhos |= 1 << AT_SALVA; if(spam_n % 8 == 4) atalhos |= 1 << AT_CARREGA; if(spam_n % 8 == 2) muda_config(); }
    if(menu_tela != MENU_FECHADO || acao != ACAO_NADA || abriu) atalhos_antes = atalhos;
    int novos = atalhos & ~atalhos_antes;
    atalhos_antes = atalhos;
    if(novos & 1 << AT_SALVA) salva_estado(vaga);
    if(novos & 1 << AT_CARREGA) carrega_estado(vaga);
    if(novos & 1 << AT_VAGA) { vaga = vaga % 4 + 1; mostra_vaga(vaga); }

    // ---------------------------------------------------------------- quantos quadros do jogo cabem nesta atualização da tela
    double agora = (double) SDL_GetPerformanceCounter(), passou = (agora - antes) / freq;
    antes = agora;
    bool parado = menu_tela != MENU_FECHADO || (pausa && !avanca), rapido = !parado && atalhos >> AT_RAPIDO & 1;
    double vel = rapido ? velocidades[cfg.velocidade] : 1;
    acumulado += (teste ? 1 : vezes_por_quadro ? 1.0 / vezes_por_quadro : passou * QPS) * vel;
    if(acumulado > 2 * vel) acumulado = 2 * vel;                 // atrasou demais (janela arrastada): não tenta recuperar
    int vezes = 0;
    if(parado) acumulado = 0;
    else if(avanca) vezes = 1;
    else for(; acumulado >= 0.999; acumulado -= 1) vezes++;
    bool desenhou = vezes > 0;
    for(int i = 0; i < vezes; i++) {
      // acelerado, só o último quadro é desenhado; se o PC não der conta da velocidade, para no que coube e a tela segue lisa
      if(rapido && !teste && i < vezes - 1 && ((double) SDL_GetPerformanceCounter() - agora) / freq > 0.65 / hz) { vezes = i + 1; acumulado = 0; }
      snes->semImagem = i < vezes - 1;
      grav_quadro(snes);
      rt_quadro(snes);
      toca_quadro(!rapido || i == vezes - 1);
    }
    int feitos = vezes;
    // carga de música: no console a imagem congela por até 1 s enquanto ela vai pro chip de som. A tela não muda nesse tempo,
    // então dá pra correr o que couber em 10 ms por atualização.
    if(vezes && cfg.sem_lentidao && !teste) {
      snes->semImagem = true;
      while(rt_carregandoSom(snes) && ((double) SDL_GetPerformanceCounter() - agora) / freq < 0.010) { grav_quadro(snes); rt_quadro(snes); toca_quadro(false); feitos++; }
    }
    if(desenhou) {
      if(feitos == vezes) { snes_setPixels(snes, px); SDL_UpdateTexture(tex, NULL, px, 512 * 4); }
      n += vezes;
      n_titulo += vezes;
    }
    double conta = ((double) SDL_GetPerformanceCounter() - agora) / freq;
    static int estavel, area = -1;                   // engasgo = a tela demorou mais de uma atualização e meia, com o jogo já andando
    estavel = parado || rapido ? 0 : estavel + 1;
    if(estavel > 60 && passou * hz > 1.5) grav_nota("ENGASGO %.0f ms (conta do quadro anterior %.0f ms) area %d fila %d ms", passou * 1000, conta_antes * 1000, snes->ram[0x8D] / 2, fila() * 1000 / TAXA);
    if(feitos > vezes) grav_nota("CARGA %d quadros corridos, area %d", feitos - vezes, snes->ram[0x8D] / 2);
    if(area != snes->ram[0x8D] / 2) grav_nota("AREA %d", area = snes->ram[0x8D] / 2);
    conta_antes = conta;

    // ---------------------------------------------------------------- tela
    int lw, lh;
    SDL_GetRendererOutputSize(des, &lw, &lh);
    SDL_Rect orig = {0, 16, 512, 448};
    bool larga = menu_tela == MENU_RANDO;            // a única em 16:9
    dest = (SDL_Rect) {0, 0, larga ? lh * RT_L / RT_A : lh * 4 / 3, lh};
    if(dest.w > lw) { dest.w = lw; dest.h = larga ? lw * RT_A / RT_L : lw * 3 / 4; }
    if(dest.w < 1) dest.w = 1;
    if(dest.h < 1) dest.h = 1;
    dest.x = (lw - dest.w) / 2;
    dest.y = (lh - dest.h) / 2;
    SDL_SetRenderDrawColor(des, larga ? 0x0b : 0, larga ? 0x10 : 0, larga ? 0x20 : 0, 255);
    SDL_RenderClear(des);
    bool menu = menu_tela != MENU_FECHADO;
    SDL_SetTextureColorMod(tex, menu ? 80 : 255, menu ? 80 : 255, menu ? 80 : 255);
    if(comecou && !larga) SDL_RenderCopy(des, tex, &orig, &dest);              // antes do jogo, o fundo é preto
    if(larga) {
      static int tl, ta;
      bool nova;
      const uint32_t* p = tela_desenha(&cfg, dest.w, dest.h, &nova);
      if(p && (!tex_rando || tl != dest.w || ta != dest.h)) {
        if(tex_rando) SDL_DestroyTexture(tex_rando);
        tex_rando = SDL_CreateTexture(des, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_STREAMING, tl = dest.w, ta = dest.h);
        nova = true;
      }
      if(p && tex_rando && nova) SDL_UpdateTexture(tex_rando, NULL, p, dest.w * 4);
      if(p && tex_rando) SDL_RenderCopy(des, tex_rando, NULL, &dest);
    } else if(menu_tela == MENU_SOBRE) {
      static uint32_t px_sobre[SOBRE_L * SOBRE_A];
      menu_desenha_sobre(px_sobre, &cfg);
      SDL_UpdateTexture(tex_sobre, NULL, px_sobre, SOBRE_L * 4);
      SDL_RenderCopy(des, tex_sobre, NULL, &dest);
    } else if(menu) {
      menu_desenha(px_menu, &cfg);
      SDL_UpdateTexture(tex_menu, NULL, px_menu, 256 * 4);
      SDL_RenderCopy(des, tex_menu, NULL, &dest);
    }
    if(!menu && (aviso_n > 0 || rapido)) {
      menu_mensagem(px_menu, aviso_n > 0 ? aviso : "", rapido, &cfg);
      SDL_UpdateTexture(tex_menu, NULL, px_menu, 256 * 4);
      SDL_RenderCopy(des, tex_menu, NULL, &dest);
    }
    if(aviso_n > 0 && !pausa) aviso_n--;
    if(it.foto[0]) {
      SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, lw, lh, 32, SDL_PIXELFORMAT_ARGB8888);
      if(s) { SDL_RenderReadPixels(des, NULL, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch); SDL_SaveBMP(s, it.foto); SDL_FreeSurface(s); }
    }
    SDL_RenderPresent(des);                          // espera o monitor
    if(limite < 0 && !rot_n) roda = false;
    if(teste) continue;
    // sem espera do monitor (janela escondida ou minimizada, driver com ela desligada), quem segura é o relógio
    double alvo = agora + (vezes_por_quadro ? 1 / hz : 1 / QPS) * freq * 0.98;
    if((double) SDL_GetPerformanceCounter() < agora + freq * 0.6 / hz) {
      double falta = (alvo - (double) SDL_GetPerformanceCounter()) / freq * 1000;
      if(falta > 2) SDL_Delay((Uint32) (falta - 1.5));
      while((double) SDL_GetPerformanceCounter() < alvo) SDL_Delay(0);
    }
    if(ritmo && n_ritmo < MAX_RITMO) {
      ritmo[n_ritmo].ms = (float) (passou * 1000);
      ritmo[n_ritmo].conta = (float) (conta * 1000);
      ritmo[n_ritmo].quadros = feitos;
      ritmo[n_ritmo++].fila = fila();
    }
    agora = (double) SDL_GetPerformanceCounter();
    if(agora - t_titulo > freq) {
      char t[160];
      if(menu) snprintf(t, sizeof t, "Demon's Crest");
      else snprintf(t, sizeof t, "Demon's Crest - %.0f fps%s", n_titulo * freq / (agora - t_titulo), pausa ? T(" - pausa", " - paused") : gravar ? T(" - gravando", " - recording") : "");
      SDL_SetWindowTitle(jan, t);
      t_titulo = agora;
      n_titulo = 0;
    }
    if(limite > 0 && n >= limite) {
      FILE* f = fopen("janela.log", "w");
      if(f) {
        fprintf(f, "quadros %d em %.1f s, interpretadas %llu, som na fila %d ms, pico do som %d, monitor %.0f Hz\n", n, (agora - inicio) / freq, (unsigned long long) rt_n_interpretadas, fila() * 1000 / TAXA, pico, hz);
        fclose(f);
      }
      roda = false;
    }
  }
  if(ritmo) {
    FILE* f = fopen(arq_ritmo, "w");
    for(int i = 0; f && i < n_ritmo; i++) fprintf(f, "%.3f %.3f %d %d\n", ritmo[i].ms, ritmo[i].conta, ritmo[i].quadros, ritmo[i].fila);
    if(f) fclose(f);
  }
  if(rot_log) fclose(rot_log);
  grava_pendencias(true);
  grav_nota("FIM");
  grav_descarrega();
  rt_grava_faltas("faltas.txt");                     // o que a partida achou sem tradução: o recomp.py junta na próxima
  SDL_Quit();
  return 0;
}
