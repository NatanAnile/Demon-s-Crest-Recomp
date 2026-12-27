#include "montador.h"
#include "modulo.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <bcrypt.h>
#include <commdlg.h>
#include <ctype.h>
#include <SDL.h>
#include <SDL_syswm.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { L = 760, A = 460 };
typedef enum { T_ESCOLHE, T_MONTA, T_ERRO } Tela;
#define COR(h) ((h) >> 16 & 255 | (h) & 0xff00 | ((h) & 255) << 16)          // 0xRRGGBB -> COLORREF
enum { FUNDO = 0x0b1020, CARTAO = 0x0f172e, LINHA = 0x223057, TEXTO = 0xeef1ff, APAGADO = 0xb3bde0, FRACO = 0x7f8bb3, ACENTO = 0x4a63f0, ACENTO2 = 0x5d78ff, ERRO_COR = 0xf87171 };   // as cores do Randomizer

static uint32_t* px;                                 // L x A, 0x00RRGGBB, de cima pra baixo
static HDC dc;
static HFONT f_titulo, f_medio, f_texto, f_botao;
static HICON icone;
static int ingles;
#define T(pt, en) (ingles ? (en) : (pt))

static wchar_t* largo(const char* s) {               // UTF-8 -> UTF-16, num de 4 lugares que se revezam
  static wchar_t b[4][1400];
  static int i;
  i = (i + 1) % 4;
  if(!MultiByteToWideChar(CP_UTF8, 0, s, -1, b[i], 1400)) b[i][0] = 0;
  return b[i];
}

// ------------------------------------------------------------------ desenho
static bool prepara_desenho(void) {
  if(dc) return true;
  char base[1100];
  DWORD n = GetModuleFileNameA(NULL, base, 1024);
  char* b = n && n < 1024 ? strrchr(base, '\\') : NULL;
  if(b) {
    static const char* fontes[] = {"Roboto-Regular.ttf", "Roboto-Bold.ttf"};
    for(int i = 0; i < 2; i++) { sprintf(b + 1, "dados\\%s", fontes[i]); AddFontResourceExW(largo(base), FR_PRIVATE, 0); }
  }
  BITMAPINFO bi = {.bmiHeader = {sizeof(BITMAPINFOHEADER), L, -A, 1, 32, BI_RGB}};
  dc = CreateCompatibleDC(NULL);
  HBITMAP bm = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, (void**) &px, NULL, 0);
  if(!dc || !bm) return false;
  SelectObject(dc, bm);
  SetBkMode(dc, TRANSPARENT);
#define LETRA(alt, peso) CreateFontW(-(alt), 0, 0, 0, peso, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, L"Roboto")
  f_titulo = LETRA(40, 700);
  f_medio = LETRA(22, 700);
  f_texto = LETRA(17, 400);
  f_botao = LETRA(18, 700);
  icone = LoadImageW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(1), IMAGE_ICON, 128, 128, 0);
  return true;
}

static void caixa(float x, float y, float l, float a, float r, uint32_t cor) {        // retângulo de cantos redondos, sem serrilhado
  GdiFlush();
  for(int j = (int) y - 1; j <= (int) (y + a); j++) for(int i = (int) x - 1; i <= (int) (x + l); i++) {
    if(i < 0 || j < 0 || i >= L || j >= A) continue;
    float dx = fabsf(i + 0.5f - x - l / 2) - l / 2 + r, dy = fabsf(j + 0.5f - y - a / 2) - a / 2 + r;
    float d = hypotf(dx > 0 ? dx : 0, dy > 0 ? dy : 0) + fminf(fmaxf(dx, dy), 0) - r, v = 0.5f - d;
    if(v <= 0) continue;
    if(v > 1) v = 1;
    uint32_t f = px[j * L + i], s = 0;
    for(int k = 0; k < 24; k += 8) s |= (uint32_t) ((f >> k & 255) * (1 - v) + (cor >> k & 255) * v + 0.5f) << k;
    px[j * L + i] = s;
  }
}

static void escreve(HFONT f, uint32_t cor, int x, int y, int l, int a, UINT modo, const char* s) {
  RECT r = {x, y, x + l, y + a};
  SelectObject(dc, f);
  SetTextColor(dc, COR(cor));
  DrawTextW(dc, largo(s), -1, &r, modo | DT_NOPREFIX);
}

static const SDL_Rect botao = {240, 312, 280, 54};

static const char* nome_etapa(const char* e) {
  static const char* t[][3] = {{"ROM", "Conferindo a ROM", "Checking the ROM"}, {"TRADUZ", "Traduzindo o jogo", "Translating the game"}, {"COMPILA", "Compilando o jogo", "Compiling the game"},
    {"LIGA", "Juntando as peças", "Putting the pieces together"}, {"CONFERE", "Conferindo o resultado", "Checking the result"}, {"MENU", "Preparando o menu", "Preparing the menu"}};
  for(int i = 0; i < 6; i++) if(!strcmp(e, t[i][0])) return t[i][1 + ingles];
  return "";
}

static void texto_erro(const char* c, const char** t, const char** d) {
  static const char* e[][5] = {
    {"MODIFICADA", "Esta ROM foi modificada", "O jogo só pode ser montado a partir da ROM americana original. Hack, tradução, randomizer e patch não servem.",
      "This ROM has been modified", "The game can only be built from the original American ROM. Hacks, translations, randomizers and patches are not accepted."},
    {"OUTRA_REGIAO", "Esta ROM é de outra região", "É preciso a versão americana: Demon's Crest (USA). A japonesa e a europeia não servem.",
      "This ROM is from another region", "The American version is required: Demon's Crest (USA). The Japanese and European ones are not accepted."},
    {"NAO_ROM", "Este arquivo não é o Demon's Crest", "Escolha a ROM americana original, um arquivo .sfc ou .smc de 2 MB.",
      "This file is not Demon's Crest", "Choose the original American ROM, a 2 MB .sfc or .smc file."},
    {"COMPACTADA", "Este arquivo está compactado", "Extraia a ROM primeiro e escolha o arquivo .sfc ou .smc que estava dentro dele.",
      "This file is compressed", "Extract the ROM first, then choose the .sfc or .smc file that was inside."},
    {"NAO_ABRIU", "Não consegui abrir este arquivo", "Confira se ele ainda está no lugar e se outro programa não o está usando.",
      "Could not open this file", "Check that it is still there and that no other program is using it."},
    {"SEM_ESCRITA", "Não consegui gravar nesta pasta", "Mova a pasta do jogo pra um lugar seu, como Documentos ou a Área de Trabalho, e abra de novo.",
      "Could not write to this folder", "Move the game folder to a place of your own, such as Documents or the Desktop, and open it again."},
    {"SEM_ESPACO", "Falta espaço no disco", "A montagem precisa de 60 MB livres.",
      "Not enough disk space", "The build needs 60 MB free."},
    {"MONTAGEM", "A montagem não terminou", "Um antivírus pode ter bloqueado. O motivo está em montador.log.",
      "The build did not finish", "An antivirus may have blocked it. The reason is in montador.log."}};
  int k = 7;
  for(int i = 0; i < 8; i++) if(!strcmp(c, e[i][0])) k = i;
  *t = e[k][1 + 2 * ingles];
  *d = e[k][2 + 2 * ingles];
}

static bool culpa_da_rom(const char* c) { return strcmp(c, "SEM_ESCRITA") && strcmp(c, "SEM_ESPACO") && strcmp(c, "MONTAGEM"); }     // senão, vale tentar de novo com a mesma

static void desenha(Tela tela, bool aceso, int mil, const char* etapa, const char* codigo) {
  enum { C = DT_CENTER | DT_WORDBREAK };
  for(int i = 0; i < L * A; i++) px[i] = FUNDO;
  DrawIconEx(dc, 56, 30, icone, 128, 128, 0, NULL, DI_NORMAL);
  escreve(f_titulo, TEXTO, 200, 52, 520, 50, DT_SINGLELINE, "Demon's Crest");
  escreve(f_texto, APAGADO, 202, 104, 520, 30, DT_SINGLELINE, T("Versão nativa para Windows", "Native version for Windows"));
  caixa(40, 176, L - 80, 214, 14, LINHA);
  caixa(41, 177, L - 82, 212, 13, CARTAO);
  if(tela == T_MONTA) {
    char s[80];
    snprintf(s, sizeof s, "%d%%", mil / 10);
    escreve(f_medio, TEXTO, 80, 212, 500, 30, DT_SINGLELINE, nome_etapa(etapa));
    escreve(f_medio, TEXTO, 580, 212, 100, 30, DT_SINGLELINE | DT_RIGHT, s);
    caixa(80, 256, 600, 18, 9, 0x1e2a4d);
    caixa(80, 256, 18 + 582 * mil / 1000.0f, 18, 9, ACENTO2);
    escreve(f_texto, APAGADO, 80, 300, 600, 60, DT_WORDBREAK, T("O jogo está sendo montado neste computador, a partir da sua ROM.\nIsso só acontece na primeira vez.",
      "The game is being built on this computer, from your ROM.\nThis only happens the first time."));
  } else {
    const char *t = T("Escolha a sua ROM do jogo", "Choose your game ROM"), *d = T("Precisa ser a americana original: Demon's Crest (USA), .sfc ou .smc.\nVocê também pode arrastar o arquivo pra esta janela.",
      "It must be the original American one: Demon's Crest (USA), .sfc or .smc.\nYou can also drag the file into this window.");
    if(tela == T_ERRO) texto_erro(codigo, &t, &d);
    escreve(f_medio, tela == T_ERRO ? ERRO_COR : TEXTO, 60, 202, L - 120, 32, C, t);
    escreve(f_texto, APAGADO, 80, 242, L - 160, 56, C, d);
    caixa((float) botao.x, (float) botao.y, (float) botao.w, (float) botao.h, 10, aceso ? ACENTO2 : ACENTO);
    escreve(f_botao, 0xffffff, botao.x, botao.y, botao.w, botao.h, DT_CENTER | DT_VCENTER | DT_SINGLELINE, tela == T_ERRO && !culpa_da_rom(codigo) ? T("TENTAR DE NOVO", "TRY AGAIN") : tela == T_ERRO ? T("ESCOLHER OUTRA ROM", "CHOOSE ANOTHER ROM") : T("ESCOLHER A ROM", "CHOOSE THE ROM"));
  }
  escreve(f_texto, FRACO, 40, 410, L - 80, 30, C, T("A ROM não vem junto e não sai do seu computador.", "The ROM is not included and never leaves your computer."));
  GdiFlush();
}

// ------------------------------------------------------------------ montagem: confere a ROM, traduz e compila o jogo (compila.c), prova o resultado e recorta o menu
// Só a americana original passa. Diz o motivo da recusa, pra pessoa saber o que procurar; NULL = é ela.
static const char* confere(const char* nome) {
  static const uint8_t certa[32] = {0x18, 0xd4, 0x0a, 0x80, 0x7d, 0x5f, 0x88, 0xc5, 0xb6, 0xa1, 0xad, 0x84, 0x9e, 0xec, 0x7e, 0x0f, 0x18, 0x92, 0x25, 0xd9, 0xa1, 0x58, 0x60, 0x37,
    0xc8, 0x50, 0xf6, 0x68, 0x0b, 0x58, 0x44, 0xde};
  WIN32_FILE_ATTRIBUTE_DATA at;
  if(!GetFileAttributesExA(nome, GetFileExInfoStandard, &at) || at.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) return "NAO_ABRIU";
  if(at.nFileSizeHigh || at.nFileSizeLow > 64u << 20) return "NAO_ROM";
  int tam = 0;
  uint8_t* d = rt_le_arquivo(nome, &tam);
  if(!d) return "NAO_ABRIU";
  int pula = tam % 0x8000 == 512 ? 512 : 0;          // cabeçalho de copiadora (.smc): não faz parte do jogo
  const uint8_t* r = d + pula;
  int n = tam - pula;
  uint8_t h[32] = {0};
  char titulo[22] = "";
  BCryptHash(BCRYPT_SHA256_ALG_HANDLE, NULL, 0, (PUCHAR) r, n, h, sizeof h);
  if(n >= 0x8000) for(int i = 0; i < 21; i++) titulo[i] = (char) toupper(r[0x7FC0 + i]);
  const char* e = "NAO_ROM";
  if(!memcmp(h, certa, 32)) e = NULL;
  else if(n > 4 && (!memcmp(r, "PK\3\4", 4) || !memcmp(r, "Rar!", 4) || !memcmp(r, "7z\xbc\xaf", 4))) e = "COMPACTADA";
  else if(!strncmp(titulo, "DEMON'S BLAZON", 14)) e = "OUTRA_REGIAO";
  else if(!strncmp(titulo, "DEMON'S CREST", 13)) e = r[0x7FD9] == 1 ? "MODIFICADA" : "OUTRA_REGIAO";
  free(d);
  return e;
}

static Anda avisa_tela;
static bool parte_menu(int feito, int total) { return !avisa_tela || avisa_tela(950 + 50 * feito / total, "MENU"); }

// A jogo.dll só vale se der o mesmo jogo que o interpretador: os dois rodam juntos do boot até a demonstração, apertando os mesmos botões.
static bool confere_jogo(const char* rom) {
  enum { QUADROS = 900, CADA = 30 };
  Snes* s[2] = {snes_init(), snes_init()};
  bool ok = rt_carrega_rom(s[0], rom) && rt_carrega_rom(s[1], rom);
  s[1]->interpretador = true;
  uint64_t antes = rt_n_interpretadas;
  for(int q = 0; ok && q < QUADROS; q++) {
    for(int i = 0; i < 2; i++) { s[i]->input1->currentState = q > 500 && q % 40 < 3 ? 8 : 0; s[i]->semImagem = true; rt_quadro(s[i]); }
    ok = !memcmp(s[0]->ram, s[1]->ram, sizeof s[0]->ram) && s[0]->cpu->pc == s[1]->cpu->pc && s[0]->cpu->a == s[1]->cpu->a;
    if(ok && q % CADA == 0 && avisa_tela) ok = avisa_tela(910 + 40 * q / QUADROS, "CONFERE");
  }
  ok = ok && rt_n_interpretadas - antes < 100;       // e é o traduzido que está rodando, não o interpretador
  snes_free(s[0]);
  snes_free(s[1]);
  return ok;
}

static const char* prepara(const char* rom, Anda anda) {                     // NULL = pronto
  const char* e = confere(rom);
  avisa_tela = anda;
  if(e) return e;
  if(!rt_abre_modulo(NULL)) {
    int tam = 0;
    uint8_t* d = rt_le_arquivo(rom, &tam);
    e = d ? compila_jogo(d + (tam % 0x8000 == 512 ? 512 : 0), anda) : "NAO_ABRIU";
    free(d);
    if(e) return e;
    if(!rt_abre_modulo(NULL)) { strcpy(compila_motivo, "a jogo.dll nao abriu"); return "MONTAGEM"; }
    rt_inicia();
    if(!confere_jogo(rom)) { rt_recusa_modulo(); strcpy(compila_motivo, "a conferencia do jogo compilado falhou ou foi interrompida"); return "MONTAGEM"; }
  }
  rt_inicia();
  if(arte_le("menu.dat")) return NULL;
  Snes* s = snes_init();
  bool ok = rt_carrega_rom(s, rom) && arte_faz(s, "menu.dat", parte_menu);
  snes_free(s);
  return ok ? NULL : "MONTAGEM";
}

static void anota(const char* e) {                   // montador.log: o que aconteceu, e por quê
  FILE* f = fopen("montador.log", "w");
  if(f) { fprintf(f, "%s\n", e ? e : "PRONTO"); if(e && compila_motivo[0]) fprintf(f, "%s\n", compila_motivo); fclose(f); }
}

static void guarda_rom(const char* arq, const char* rom);

int montador_monta(const char* rom) {
  const char* e = prepara(rom, NULL);
  if(!e) guarda_rom("config.ini", rom);
  anota(e);
  return e != NULL;
}

// ------------------------------------------------------------------ config.ini: guarda onde está a ROM (ela não é copiada)
static void guarda_rom(const char* arq, const char* rom) {
  static char novo[65536];
  char l[1200];
  int n = 0;
  bool feita = false;
  FILE* f = fopen(arq, "r");
  if(!f) f = fopen("dados/config_padrao.ini", "r");
  while(f && fgets(l, sizeof l, f) && n < (int) sizeof novo - 2400) {
    if(strncmp(l, "rom=", 4)) n += sprintf(novo + n, "%s", l);
    else if(!feita) { n += sprintf(novo + n, "rom=%s\n", rom); feita = true; }
  }
  if(!feita) n += sprintf(novo + n, "rom=%s\n", rom);
  if(f) fclose(f);
  f = fopen(arq, "w");
  if(f) { fwrite(novo, 1, n, f); fclose(f); }
}

static bool pede_arquivo(SDL_Window* jan, char* rom, int tam) {
  wchar_t nome[1024] = L"";
  SDL_SysWMinfo wm;
  SDL_VERSION(&wm.version);
  OPENFILENAMEW o = {.lStructSize = sizeof o, .hwndOwner = SDL_GetWindowWMInfo(jan, &wm) ? wm.info.win.window : NULL, .lpstrFile = nome, .nMaxFile = 1024,
    .lpstrFilter = ingles ? L"SNES ROM (*.sfc, *.smc)\0*.sfc;*.smc\0All files\0*.*\0" : L"ROM de SNES (*.sfc, *.smc)\0*.sfc;*.smc\0Todos os arquivos\0*.*\0",
    .Flags = OFN_FILEMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR};
  return GetOpenFileNameW(&o) && WideCharToMultiByte(CP_UTF8, 0, nome, -1, rom, tam, NULL, NULL) > 0;
}

static SDL_Window* jan;
static SDL_Surface* minha;
static bool fecha;
static void mostra(Tela tela, bool aceso, int mil, const char* etapa, const char* codigo) {
  desenha(tela, aceso, mil, etapa, codigo);
  SDL_Surface* s = SDL_GetWindowSurface(jan);
  if(s) { SDL_BlitSurface(minha, NULL, s, NULL); SDL_UpdateWindowSurface(jan); }
}
static bool andamento(int mil, const char* etapa) {   // de tempo em tempo, no meio da montagem: a janela continua viva
  static Uint32 antes;
  SDL_Event e;
  if(SDL_GetTicks() - antes < 40) return true;
  antes = SDL_GetTicks();
  while(SDL_PollEvent(&e)) {
    if(e.type == SDL_QUIT) fecha = true;
    if(e.type == SDL_DROPFILE) SDL_free(e.drop.file);
  }
  mostra(T_MONTA, false, mil, etapa, "");
  return !fecha;
}

bool montador_prepara(char* rom, int tam, int en, const char* arq_config, bool oculta) {
  bool tem_rom = rom[0] && !confere(rom);
  if(tem_rom && rt_abre_modulo(NULL) && arte_le("menu.dat")) return true;
  ingles = en == 1;
  if((oculta && !tem_rom) || !prepara_desenho()) return false;                  // escondida, só prepara com a ROM que já conhece
  jan = SDL_CreateWindow("Demon's Crest", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, L, A, oculta ? SDL_WINDOW_HIDDEN : 0);
  minha = jan ? SDL_CreateRGBSurfaceWithFormatFrom(px, L, A, 32, L * 4, SDL_PIXELFORMAT_XRGB8888) : NULL;
  if(!minha) return false;
  SDL_Cursor *seta = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_ARROW), *mao = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_HAND);
  Tela tela = T_ESCOLHE;
  const char* codigo = "";
  char escolhida[1024] = "";
  bool pronto = false, aceso = false;
  if(tem_rom) snprintf(escolhida, sizeof escolhida, "%s", rom);                // programa atualizado, ou arquivo que faltou: refaz sem perguntar
  while(!pronto && !fecha) {
    SDL_Event e;
    bool pede = false;
    while(SDL_PollEvent(&e)) {
      if(e.type == SDL_QUIT || (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_ESCAPE)) fecha = true;
      if(e.type == SDL_DROPFILE) { snprintf(escolhida, sizeof escolhida, "%s", e.drop.file); SDL_free(e.drop.file); }
      if(e.type == SDL_MOUSEMOTION) aceso = SDL_PointInRect(&(SDL_Point) {e.motion.x, e.motion.y}, &botao);
      if(e.type == SDL_MOUSEBUTTONUP && e.button.button == SDL_BUTTON_LEFT && SDL_PointInRect(&(SDL_Point) {e.button.x, e.button.y}, &botao)) pede = true;
      if(e.type == SDL_KEYDOWN && !e.key.repeat && (e.key.keysym.sym == SDLK_RETURN || e.key.keysym.sym == SDLK_SPACE || e.key.keysym.sym == SDLK_KP_ENTER)) pede = true;
    }
    if(fecha) break;
    if(pede) { aceso = false; if(tela == T_ERRO && !culpa_da_rom(codigo)) snprintf(escolhida, sizeof escolhida, "%s", rom); else pede_arquivo(jan, escolhida, sizeof escolhida); }
    if(escolhida[0]) {
      SDL_SetCursor(seta);
      mostra(T_MONTA, false, 5, "ROM", "");
      const char* erro = strlen(escolhida) + 1 >= (size_t) tam ? "NAO_ABRIU" : NULL;
      if(!erro) { snprintf(rom, tam, "%s", escolhida); erro = prepara(rom, andamento); }
      escolhida[0] = 0;
      if(!erro) { pronto = true; break; }
      if(fecha) break;
      tela = T_ERRO;
      codigo = erro;
      if(!culpa_da_rom(erro)) anota(erro);
      if(oculta) break;
    }
    SDL_SetCursor(aceso ? mao : seta);
    mostra(tela, aceso, 0, "", codigo);
    SDL_Delay(30);
  }
  if(pronto) guarda_rom(arq_config, rom);
  SDL_SetCursor(SDL_GetDefaultCursor());
  SDL_FreeCursor(seta);
  SDL_FreeCursor(mao);
  SDL_FreeSurface(minha);
  SDL_DestroyWindow(jan);
  SDL_FlushEvent(SDL_QUIT);                          // fechar a janela do montador não é pedir pra fechar o jogo
  return pronto;
}

bool montador_previa(const char* pasta) {
  static const char* erros[] = {"MODIFICADA", "OUTRA_REGIAO", "NAO_ROM", "COMPACTADA", "NAO_ABRIU", "SEM_ESCRITA", "SEM_ESPACO", "MONTAGEM"};
  char nome[1200];
  if(!prepara_desenho()) return false;
  SDL_Surface* s = SDL_CreateRGBSurfaceWithFormatFrom(px, L, A, 32, L * 4, SDL_PIXELFORMAT_XRGB8888);
  for(ingles = 0; ingles < 2; ingles++) for(int i = 0; i < 10; i++) {
    if(i < 2) desenha(i ? T_MONTA : T_ESCOLHE, false, 640, "COMPILA", "");
    else desenha(T_ERRO, false, 0, "", erros[i - 2]);
    snprintf(nome, sizeof nome, "%s/%s_%02d.bmp", pasta, ingles ? "en" : "pt", i);
    if(SDL_SaveBMP(s, nome)) return false;
  }
  return true;
}
