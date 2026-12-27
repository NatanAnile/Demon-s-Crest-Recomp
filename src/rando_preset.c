#include "rando_preset.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Como cada opção se chama no arquivo, na ordem dos valores daqui
static const char* const v_nivel[] = {"1", "2", "3", "4", "5", NULL};
static const char* const v_dif[] = {"custom", "1", "2", "3", "4", "5", NULL};
static const char* const v_acesso[] = {"all", "vanilla", "rando", NULL};
static const char* const v_remocao[] = {"none", "", "2", "3", "4", "rando", NULL};
static const char* const v_hp[] = {"sparse", "medium", "full", "rando", NULL};
static const char* const v_objetivo[] = {"vellum", "bosses", "crests", "hp", "rando", "talismans", "random_bosses", NULL}, *const v_final[] = {"phalanx", "heaven_crest", "dark_demon", NULL};      // os dois últimos objetivos e o "final" são só do recomp
static const char* const v_crest[] = {"vanilla", "earth", "buster", "claw", "rando", NULL};
static const int crests[] = {CREST_ORIGINAL, I_EARTH, I_BUSTER, I_CLAW, CREST_SORTEIA};
static const char* const v_simnao[] = {"no", "yes", "rando", NULL};              // com "rando" só na cabeçada e na loja
static const char* const v_ritmo[] = {"slow", "uniform", "fast", NULL};
static const char* const v_chave[] = {"neutral", "forced", "local", NULL};
static const char* const v_forca[] = {"moderate", "strong", NULL};
static const char* const v_preco[] = {"cheap", "moderate", "expensive", "insane", "rando", NULL};
static const char* const v_pool[] = {"crests", "vellum", "potion", "talisman", "hp", "refill", "coins", "insanity", NULL};             // na ordem dos bits C_*; o DCOR 0.3.5 ignora o último
static const uint8_t prios[] = {I_FIRE, I_BUSTER, I_TORNADO, I_CLAW, I_DEMON, I_EARTH, I_AIR, I_WATER, I_TIME, I_CROWN, I_SKULL, I_ARMOR, I_FANG, I_HAND};
static const uint8_t cedo[] = {I_HP, I_POTION, I_VELLUM, I_CROWN, I_SKULL, I_HAND, I_RECARGA, I_20G};

static wchar_t* largo(const char* s, wchar_t* b, int tam) {
  if(!MultiByteToWideChar(CP_UTF8, 0, s, -1, b, tam)) b[0] = 0;
  return b;
}

// --- JSON: só o que um preset tem. Cada função recebe onde começa um valor -------------------------------------------------------------------------------

static const char* branco(const char* p) { while(*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++; return p; }

static const char* texto(const char* p, char* d, int tam) {  // p nas aspas; devolve depois da última, ou NULL
  int n = 0;
  if(*p++ != '"') return NULL;
  for(; *p && *p != '"'; p++) {
    int c = (unsigned char) *p;
    if(c == '\\') {
      c = (unsigned char) *++p;
      if(!c) return NULL;
      if(c == 'u') {                                 // letra fora do ASCII escrita como \uXXXX
        char h[5] = {0};
        for(int i = 0; i < 4; i++) { if(!p[1]) return NULL; h[i] = *++p; }
        wchar_t w = (wchar_t) strtoul(h, NULL, 16);
        char u[8];
        int k = WideCharToMultiByte(CP_UTF8, 0, &w, 1, u, sizeof u, NULL, NULL);
        for(int i = 0; i < k; i++) if(d && n < tam - 1) d[n++] = u[i];
        continue;
      }
      if(c == 'n' || c == 't' || c == 'r' || c == 'b' || c == 'f') c = ' ';
    }
    if(d && n < tam - 1) d[n++] = (char) c;
  }
  if(d) d[n] = 0;
  return *p ? p + 1 : NULL;
}

static const char* pula(const char* p, int fundo) {          // depois do valor, ou NULL
  p = branco(p);
  if(*p == '"') return texto(p, NULL, 0);
  if(*p == '{' || *p == '[') {
    char fecha = *p == '{' ? '}' : ']';
    if(fundo > 20) return NULL;
    p = branco(p + 1);
    if(*p == fecha) return p + 1;
    for(;;) {
      if(fecha == '}') { p = texto(branco(p), NULL, 0); if(!p) return NULL; p = branco(p); if(*p++ != ':') return NULL; }
      p = pula(p, fundo + 1);
      if(!p) return NULL;
      p = branco(p);
      if(*p == fecha) return p + 1;
      if(*p++ != ',') return NULL;
    }
  }
  const char* i = p;
  while((*p >= '0' && *p <= '9') || (*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || *p == '-' || *p == '+' || *p == '.') p++;
  return p > i ? p : NULL;
}

static const char* campo(const char* obj, const char* chave) {       // o valor dessa chave no objeto, ou NULL
  const char *p = branco(obj), *achado = NULL;
  char k[80];
  if(*p != '{') return NULL;
  p = branco(p + 1);
  while(*p == '"') {
    p = branco(texto(p, k, sizeof k));               // o arquivo inteiro já passou pelo pula: não dá NULL
    if(*p == ':') p = branco(p + 1);
    if(!strcmp(k, chave)) achado = p;                // repetida: vale a última
    p = branco(pula(p, 0));
    if(*p == ',') p = branco(p + 1);
  }
  return achado;
}

static void palavra(const char* p, char* d, int tam) {       // texto, número ou true/false, em minúsculas
  d[0] = 0;
  if(!p) return;
  if(*p == '"') texto(p, d, tam);
  else if(*p != '{' && *p != '[') snprintf(d, tam, "%.*s", (int) (pula(p, 0) - p), p);
  for(char* c = d; *c; c++) if(*c >= 'A' && *c <= 'Z') *c += 32;
}

static int um_de(const char* obj, const char* chave, const char* const* v, int padrao) {
  char s[80];
  palavra(campo(obj, chave), s, sizeof s);
  for(int i = 0; *s && v[i]; i++) if(!strcmp(s, v[i])) return i;
  return padrao;
}

static const char* proximo(const char* p, char* d, int tam) {        // próximo texto de uma lista; d vazio = não era texto. NULL = acabou
  p = branco(p);
  if(*p == ',' || *p == '[') p = branco(p + 1);
  if(!*p || *p == ']') return NULL;
  d[0] = 0;
  return *p == '"' ? texto(p, d, tam) : pula(p, 0);
}

// ----------------------------------------------------------------------------------------------------------------------------------------------------------

static bool verdade(const char* p, bool padrao) {    // como o bool() do Python
  char s[80];
  if(!p) return padrao;
  if(*p == '{' || *p == '[') return *branco(p + 1) != (*p == '{' ? '}' : ']');
  palavra(p, s, sizeof s);
  return *p == '"' ? *s != 0 : strcmp(s, "false") && strcmp(s, "null") && strcmp(s, "0");
}

static bool entende(const char* j, SorteioAvancado* a, int* dif, char* nome) {
  const char *fim = pula(j, 0), *d, *p;
  char s[80];
  j = branco(j);
  if(!fim || *branco(fim) || *j != '{') return false;
  p = campo(j, "name");
  if(p && *p == '"') { texto(p, s, sizeof s); if(*s) { snprintf(nome, TAM_PRESET, "%s", s); } }
  d = campo(j, "advanced");
  if(d && *d != '{') return false;
  if(!d) d = j;                                      // as opções podem vir soltas
  *a = (SorteioAvancado) {.nivel = 3, .densidade = 50, .categorias = C_TUDO, .objetivo = OBJ_VELLUMS, .hp = 2, .valor = 1};
  *dif = um_de(d, "diff", v_dif, 3);
  a->nivel = um_de(d, "level", v_nivel, 2) + 1;
  a->acesso = um_de(d, "access", v_acesso, 0);
  a->remocao = um_de(d, "removal", v_remocao, 0);
  a->hp = um_de(d, "hp", v_hp, 2);
  a->objetivo = um_de(d, "goal", v_objetivo, OBJ_VELLUMS);
  a->fim = um_de(d, "final", v_final, FIM_PHALANX);
  a->nChefes = CHEFES_PADRAO;
  a->castelo = um_de(d, "open_phalanx", v_simnao, 0) == 1;
  p = campo(d, "boss_count");
  if(p && *p >= '0' && *p <= '9') { int v = atoi(p); a->nChefes = v < MIN_CHEFES ? MIN_CHEFES : v > MAX_CHEFES ? MAX_CHEFES : v; }
  a->crest = crests[um_de(d, "starter", v_crest, 0)];
  a->cabecada = um_de(d, "head", v_simnao, 0);
  a->loja = um_de(d, "shop", v_simnao, 0);
  a->valor = um_de(d, "value", v_preco, 1);
  a->puloSomulo = um_de(d, "somulo", v_simnao, 0) == 1;
  a->antiSoftlock = um_de(d, "anti", v_simnao, 0) == 1;
  a->ritmo = um_de(d, "pace", v_ritmo, RITMO_UNIFORME);
  a->chave = um_de(d, "placement", v_chave, CHAVE_NEUTRA);
  a->prioForte = um_de(d, "prio_strength", v_forca, 0) == 1;
  a->sorteiaCategorias = verdade(campo(d, "pool_rando"), false);
  p = campo(d, "density");
  if(p && *p != '{' && *p != '[') {
    char* resto;
    palavra(p, s, sizeof s);
    long v = !strcmp(s, "true") ? 1 : !strcmp(s, "false") ? 0 : strtol(s, &resto, 10);
    if(!strcmp(s, "true") || !strcmp(s, "false") || (resto != s && (!*resto || (*resto == '.' && *p != '"')))) a->densidade = v < 0 ? 0 : v > 100 ? 100 : (int) v;
  }
  p = campo(d, "pool");
  if(p && *p == '[') {
    int tem = 0;
    while((p = proximo(p, s, sizeof s)) != NULL) for(int i = 0; v_pool[i]; i++) if(!strcmp(s, v_pool[i])) tem |= 1 << i;
    if(tem & C_TUDO) a->categorias = tem;                     // na ordem dos bits C_*
  }
  p = campo(d, "early");
  if(p && *p == '[') while((p = proximo(p, s, sizeof s)) != NULL) for(int i = 0; i < (int) sizeof cedo; i++) if(!strcmp(s, sorteio_item(cedo[i], false))) a->inicio |= 1u << cedo[i];
  p = campo(d, "prio");
  if(p && *p == '{') for(int i = 0; i < (int) sizeof prios; i++) {
    const char* q = campo(p, sorteio_item(prios[i], false));
    if(!q || *q != '"') continue;
    texto(q, s, sizeof s);
    a->prio[prios[i]] = !strcmp(s, "early") ? 1 : !strcmp(s, "late") ? -1 : 0;
  }
  return true;
}

void preset_nome(const char* arquivo, char* nome) {
  const char* i = arquivo;
  for(const char* c = arquivo; *c; c++) if(*c == '/' || *c == '\\') i = c + 1;
  size_t n = strlen(i);
  if(n > 5 && !_stricmp(i + n - 5, ".json")) n -= 5;
  if(n > TAM_PRESET - 1) { n = TAM_PRESET - 1; while(n && (i[n] & 0xC0) == 0x80) n--; }
  memcpy(nome, i, n);
  nome[n] = 0;
}
void preset_arquivo(const char* nome, char* arquivo, int tam) { snprintf(arquivo, tam, PASTA_PRESETS "/%s.json", nome); }

static FILE* abre(const char* arquivo, const wchar_t* modo) { wchar_t w[1100]; return _wfopen(largo(arquivo, w, 1100), modo); }

bool preset_le(const char* arquivo, SorteioAvancado* a, int* dif, char* nome) {
  static char b[1 << 16];
  FILE* f = abre(arquivo, L"rb");
  if(!f) return false;
  size_t n = fread(b, 1, sizeof b - 1, f);
  fclose(f);
  if(n == sizeof b - 1) return false;                // grande demais pra ser um preset
  b[n] = 0;
  preset_nome(arquivo, nome);
  return entende(!memcmp(b, "\xEF\xBB\xBF", 3) ? b + 3 : b, a, dif, nome);
}

bool preset_grava(const char* arquivo, const SorteioAvancado* a, int dif, const char* nome) {
  int c = 0, n = 0;
  FILE* f = abre(arquivo, L"wb");
  if(!f) return false;
  while(c < 4 && crests[c] != a->crest) c++;
  fputs("{\n  \"name\": \"", f);
  for(const char* s = nome; *s; s++) { if(*s == '"' || *s == '\\') fputc('\\', f); fputc(*s, f); }
  fprintf(f, "\",\n  \"advanced\": {\n    \"diff\": \"%s\",\n    \"level\": \"%s\",\n    \"access\": \"%s\",\n    \"pool\": [", v_dif[dif], v_nivel[a->nivel - 1], v_acesso[a->acesso]);
  for(int i = 0; v_pool[i]; i++) if(a->categorias >> i & 1) fprintf(f, "%s\"%s\"", n++ ? ", " : "", v_pool[i]);
  fprintf(f, "],\n    \"pool_rando\": %s,\n    \"density\": %d,\n    \"removal\": \"%s\",\n    \"hp\": \"%s\",\n    \"goal\": \"%s\",\n    \"starter\": \"%s\",\n    \"head\": \"%s\",\n", a->sorteiaCategorias ? "true" : "false",
    a->densidade, v_remocao[a->remocao], v_hp[a->hp], v_objetivo[a->objetivo], v_crest[c], v_simnao[a->cabecada]);
  fprintf(f, "    \"swap\": \"yes\",\n    \"somulo\": \"%s\",\n    \"anti\": \"%s\",\n    \"pace\": \"%s\",\n    \"placement\": \"%s\",\n    \"prio_strength\": \"%s\",\n    \"prio\": {", v_simnao[a->puloSomulo], v_simnao[a->antiSoftlock],
    v_ritmo[a->ritmo], v_chave[a->chave], v_forca[a->prioForte]);          // swap: o Quick Swap é das opções do jogo; no DCOR ele vem ligado
  n = 0;
  for(int i = 0; i < (int) sizeof prios; i++) if(a->prio[prios[i]]) fprintf(f, "%s\"%s\": \"%s\"", n++ ? ", " : "", sorteio_item(prios[i], false), a->prio[prios[i]] > 0 ? "early" : "late");
  fputs("},\n    \"early\": [", f);
  n = 0;
  for(int i = 0; i < (int) sizeof cedo; i++) if(a->inicio >> cedo[i] & 1) fprintf(f, "%s\"%s\"", n++ ? ", " : "", sorteio_item(cedo[i], false));
  fprintf(f, "],\n    \"shop\": \"%s\",\n    \"value\": \"%s\"", v_simnao[a->loja], v_preco[a->valor]);
  if(a->fim != FIM_PHALANX) fprintf(f, ",\n    \"final\": \"%s\"", v_final[a->fim]);                   // só quando usados: sem eles o arquivo continua igual ao do DCOR
  if(a->objetivo == OBJ_SORTEADOS) fprintf(f, ",\n    \"boss_count\": %d", a->nChefes);
  if(a->castelo) fputs(",\n    \"open_phalanx\": \"yes\"", f);
  fputs("\n  }\n}\n", f);
  bool ok = !ferror(f);
  return !fclose(f) && ok;
}

static int ordem(const void* a, const void* b) { return _stricmp(a, b); }
int preset_lista(char nomes[MAX_PRESETS][TAM_PRESET]) {
  static char todos[200][TAM_PRESET];
  WIN32_FIND_DATAW d;
  char u[600];
  int n = 0;
  HANDLE h = FindFirstFileW(L"" PASTA_PRESETS "/*.json", &d);
  if(h == INVALID_HANDLE_VALUE) return 0;
  do {
    if(d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY || !WideCharToMultiByte(CP_UTF8, 0, d.cFileName, -1, u, sizeof u, NULL, NULL)) continue;
    if(strlen(u) - 5 >= TAM_PRESET) continue;        // nome que não caberia inteiro: só pelo Carregar
    preset_nome(u, todos[n++]);
  } while(n < 200 && FindNextFileW(h, &d));
  FindClose(h);
  qsort(todos, n, TAM_PRESET, ordem);
  if(n > MAX_PRESETS) n = MAX_PRESETS;
  memcpy(nomes, todos, n * TAM_PRESET);
  return n;
}
