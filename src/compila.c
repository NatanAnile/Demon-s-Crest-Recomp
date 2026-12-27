// Compila o jogo no PC da pessoa e abre a jogo.dll que sai.
// Regra do Neitan (27/12/2026): nada de rajada de arquivos. O C sai da memória direto pro Clang e o código de máquina volta direto pra memória, por canos.
// Pelo disco passam só dois arquivos, um de cada vez e devagar: o jogo.a (o que o ligador precisa ler; apagado em seguida) e a jogo.dll.
#include "modulo.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { LOTES = 25, JUNTOS = 4, PEDACO = 64 << 10, PAUSA = 30 };              // 64 KB a cada 30 ms: uns 2 MB por segundo
typedef struct { uint8_t* p; size_t n; } Bytes;
typedef struct { uint32_t marca, versao, tam; uint32_t soma; } Rodape;       // no fim da jogo.dll: arquivo cortado, estragado ou de outra versão é refeito
enum { MARCA = 0x314A4344 };                         // "DCJ1"
const RtModulo* rt_modulo;
char compila_motivo[2000];
static HMODULE aberta;

static uint32_t soma(const uint8_t* p, size_t n) {   // FNV de 8 em 8 bytes
  uint64_t s = 14695981039346656037u, v;
  for(; n >= 8; p += 8, n -= 8) { memcpy(&v, p, 8); s = (s ^ v) * 1099511628211u; s ^= s >> 32; }
  while(n--) s = (s ^ *p++) * 1099511628211u;
  return (uint32_t) (s ^ s >> 32);
}

// ------------------------------------------------------------------ abrir
bool rt_abre_modulo(const char* arquivo) {
  static const RtServicos s = {snes_cpuBusca, snes_cpuRead, snes_cpuWrite, snes_cpuIdle, rt_gancho};
  char nome[1100];
  if(rt_modulo) return true;
  if(arquivo) snprintf(nome, sizeof nome, "%s", arquivo);
  else {
    DWORD n = GetModuleFileNameA(NULL, nome, 1024);
    char* b = n && n < 1024 ? strrchr(nome, '\\') : NULL;
    if(!b) return false;
    strcpy(b + 1, "jogo.dll");
  }
  int tam = 0;
  uint8_t* d = rt_le_arquivo(nome, &tam);
  Rodape r = {0};
  if(d && tam > (int) sizeof r) memcpy(&r, d + tam - sizeof r, sizeof r);
  bool ok = r.marca == MARCA && r.versao == rt_versao && r.tam == tam - sizeof r && r.soma == soma(d, r.tam);
  free(d);
  if(!ok) return false;
  HMODULE h = aberta = LoadLibraryExA(nome, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
  RtAbre abre = h ? (RtAbre) (void*) GetProcAddress(h, "dc_abre") : NULL;
  const RtModulo* m = abre ? abre(&s) : NULL;
  if(m && m->versao == rt_versao && m->tam_snes == sizeof(Snes) && m->tam_cpu == sizeof(Cpu)) rt_modulo = m;
  else if(h) FreeLibrary(h);
  return rt_modulo != NULL;
}
void rt_recusa_modulo(void) {                        // a conferência não passou: ela não pode ficar lá, senão a próxima abertura a aceita
  if(rt_modulo) FreeLibrary(aberta);
  rt_modulo = NULL;
  remove("jogo.dll");
}

// ------------------------------------------------------------------ rodar o compilador e o ligador, conversando só pela memória
static HANDLE grupo;                                 // fechou a janela no meio: o que estiver rodando para junto
static CRITICAL_SECTION criando;
static wchar_t base[1100];

static bool ponta(HANDLE* minha, HANDLE* dele, bool eu_escrevo) {
  HANDLE le, escreve;
  if(!CreatePipe(&le, &escreve, NULL, 1 << 20)) return false;
  *minha = eu_escrevo ? escreve : le;
  *dele = eu_escrevo ? le : escreve;
  SetHandleInformation(*dele, HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT);
  return true;
}

static bool roda(const wchar_t* programa, const wchar_t* opcoes, const Texto* entra, int n_entra, Bytes* sai) {
  HANDLE manda = NULL, recebe = NULL, dele_in = NULL, dele_out = NULL;
  PROCESS_INFORMATION pi = {0};
  static const size_t TAM_CMD = 3000;
  wchar_t* cmd = malloc(TAM_CMD * sizeof *cmd);
  memset(sai, 0, sizeof *sai);
  if(!cmd) return false;
  swprintf(cmd, TAM_CMD, L"\"%lscompilador\\%ls\" %ls", base, programa, opcoes);
  // já nasce no grupo: criar congelado, prender e soltar é a sequência que malware usa
  union { char bytes[256]; void* alinha; } lista;
  STARTUPINFOEXW si = {.StartupInfo = {.cb = sizeof si, .dwFlags = STARTF_USESTDHANDLES}};
  SIZE_T tam = sizeof lista;
  si.lpAttributeList = (LPPROC_THREAD_ATTRIBUTE_LIST) &lista;
  EnterCriticalSection(&criando);                    // as pontas dele só existem aqui dentro: outro processo criado junto não as herda
  bool ok = ponta(&manda, &dele_in, true) && ponta(&recebe, &dele_out, false);
  si.StartupInfo.hStdInput = dele_in;
  si.StartupInfo.hStdOutput = si.StartupInfo.hStdError = dele_out;           // se falhar, o motivo vem pelo mesmo cano
  ok = ok && InitializeProcThreadAttributeList(si.lpAttributeList, 1, 0, &tam) && UpdateProcThreadAttribute(si.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_JOB_LIST, &grupo, sizeof grupo, NULL, NULL)
    && CreateProcessW(NULL, cmd, NULL, NULL, TRUE, CREATE_NO_WINDOW | BELOW_NORMAL_PRIORITY_CLASS | EXTENDED_STARTUPINFO_PRESENT, NULL, base, &si.StartupInfo, &pi);
  DWORD erro = ok ? 0 : GetLastError();
  if(dele_in) CloseHandle(dele_in);
  if(dele_out) CloseHandle(dele_out);
  LeaveCriticalSection(&criando);
  free(cmd);
  DWORD n;
  if(ok) for(int i = 0; i < n_entra; i++) for(size_t k = 0; k < entra[i].n; k += n) {        // o Clang lê tudo antes de responder, então não há como os dois ficarem se esperando
    DWORD quer = entra[i].n - k > 1 << 20 ? 1 << 20 : (DWORD) (entra[i].n - k);
    if(!WriteFile(manda, entra[i].p + k, quer, &n, NULL) || !n) { i = n_entra; break; }
  }
  if(manda) CloseHandle(manda);
  size_t cabe = 0;
  while(ok) {
    if(sai->n + 65536 > cabe) {
      uint8_t* p = realloc(sai->p, cabe = cabe * 2 + (1 << 20));
      if(!p) { ok = false; break; }
      sai->p = p;
    }
    if(!ReadFile(recebe, sai->p + sai->n, (DWORD) (cabe - sai->n - 1), &n, NULL) || !n) break;
    sai->n += n;
  }
  if(recebe) CloseHandle(recebe);
  DWORD codigo = 1;
  if(pi.hProcess) { WaitForSingleObject(pi.hProcess, INFINITE); GetExitCodeProcess(pi.hProcess, &codigo); CloseHandle(pi.hThread); CloseHandle(pi.hProcess); }
  if(ok && !codigo && sai->n) return true;
  EnterCriticalSection(&criando);
  if(!compila_motivo[0]) {
    if(sai->p) sai->p[sai->n] = 0;
    snprintf(compila_motivo, sizeof compila_motivo, "%ls: codigo %lu, erro do Windows %lu\n%.1500s", programa, codigo, erro, sai->p ? (char*) sai->p : "");
  }
  LeaveCriticalSection(&criando);
  return false;
}

// ------------------------------------------------------------------ compilar em paralelo, no máximo JUNTOS de cada vez
static Texto* textos;
static Bytes objetos[LOTES + 1];
static volatile LONG proximo, prontos, falhou, vivos;
static const char modulo[] =                         // a porta de entrada da jogo.dll
  "RtServicos rt_servicos;\n"
  "static RtModulo m;\n"
  "__declspec(dllexport) const RtModulo* dc_abre(const RtServicos* s) {\n"
  "  rt_servicos = *s;\n"
  "  m = (RtModulo) {%uu, sizeof(Snes), sizeof(Cpu), rt_n_entradas, rt_funcoes, rt_entradas};\n"
  "  return &m;\n"
  "}\n"
  "int entrada(void* dll, unsigned motivo, void* nada) { return 1; }\n";

static DWORD WINAPI operario(void* nada) {
  static const wchar_t opcoes[] = L"--target=x86_64-w64-mingw32 -O2 -std=c11 -ffreestanding -nostdinc -fms-extensions -fvisibility=hidden -fno-strict-aliasing -fwrapv -mno-stack-arg-probe "
    L"-fno-crash-diagnostics -w -c -x c - -o -";
  (void) nada;
  for(LONG i; !falhou && (i = InterlockedIncrement(&proximo) - 1) <= LOTES;) {
    char porta[sizeof modulo + 20];
    Texto t[2] = {{(char*) rt_cabecalho, strlen(rt_cabecalho)}};
    if(i < LOTES) t[1] = textos[i];
    else { snprintf(porta, sizeof porta, modulo, rt_versao); t[1] = (Texto) {porta, strlen(porta)}; }
    if(!roda(L"clang.exe", opcoes, t, 2, &objetos[i])) falhou = 1;
    InterlockedIncrement(&prontos);
  }
  InterlockedDecrement(&vivos);
  return 0;
}

// ------------------------------------------------------------------ gravar devagar
static const char* grava(const char* nome, const Bytes* partes, int n, Anda anda, int de, int ate, const char* etapa) {
  size_t total = 0, feito = 0;
  for(int i = 0; i < n; i++) total += partes[i].n;
  FILE* f = fopen(nome, "wb");
  if(!f) return "SEM_ESCRITA";
  static char junta[PEDACO];                         // cada toque no disco leva um pedaço inteiro
  setvbuf(f, NULL, _IONBF, 0);
  size_t cheio = 0;
  const char* erro = NULL;
  for(int i = 0; i < n && !erro; i++) for(size_t k = 0; k < partes[i].n && !erro;) {
    size_t q = partes[i].n - k < PEDACO - cheio ? partes[i].n - k : PEDACO - cheio;
    memcpy(junta + cheio, partes[i].p + k, q);
    cheio += q;
    k += q;
    feito += q;
    if(cheio < PEDACO && feito < total) continue;
    if(fwrite(junta, 1, cheio, f) != cheio) erro = "SEM_ESCRITA";
    cheio = 0;
    Sleep(PAUSA);
    if(anda && !anda(de + (int) ((ate - de) * (feito / 1024) / (total / 1024 + 1)), etapa)) erro = "PAROU";
  }
  if(fclose(f) && !erro) erro = "SEM_ESCRITA";
  if(erro) remove(nome);
  return erro;
}

const char* compila_jogo(const uint8_t* rom, Anda anda) {
  static bool primeira = true;
  const char* erro = NULL;
  Bytes dll = {0};
  ULARGE_INTEGER livre;
  compila_motivo[0] = 0;
  DWORD nb = GetModuleFileNameW(NULL, base, 1024);
  wchar_t* b = nb && nb < 1024 ? wcsrchr(base, L'\\') : NULL;
  if(!b) return "MONTAGEM";
  b[1] = 0;
  if(GetDiskFreeSpaceExW(base, &livre, NULL, NULL) && livre.QuadPart < 60u << 20) return "SEM_ESPACO";
  if(anda && !anda(20, "TRADUZ")) return "PAROU";
  rt_inicia();                                       // a lista de ganchos
  textos = traduz_rom(rom, LOTES);
  if(!textos) return "MONTAGEM";
  if(primeira) InitializeCriticalSection(&criando);
  primeira = false;
  grupo = CreateJobObjectW(NULL, NULL);
  JOBOBJECT_EXTENDED_LIMIT_INFORMATION lim = {.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE};
  SetInformationJobObject(grupo, JobObjectExtendedLimitInformation, &lim, sizeof lim);

  SYSTEM_INFO pc;
  GetSystemInfo(&pc);
  int n = (int) pc.dwNumberOfProcessors / 2;
  n = n < 1 ? 1 : n > JUNTOS ? JUNTOS : n;
  proximo = prontos = falhou = 0;
  vivos = n;
  memset(objetos, 0, sizeof objetos);
  HANDLE fio[JUNTOS];
  for(int i = 0; i < n; i++) if(!(fio[i] = CreateThread(NULL, 0, operario, NULL, 0, NULL))) { falhou = 1; InterlockedDecrement(&vivos); }
  while(vivos) {
    Sleep(30);
    if(!erro && anda && !anda(30 + 720 * prontos / (LOTES + 1), "COMPILA")) { erro = "PAROU"; falhou = 1; TerminateJobObject(grupo, 1); }
  }
  for(int i = 0; i < n; i++) if(fio[i]) { WaitForSingleObject(fio[i], INFINITE); CloseHandle(fio[i]); }
  if(!erro && falhou) erro = "MONTAGEM";

  if(!erro) {                                        // o jogo.a é só os pedaços um atrás do outro, no formato que o ligador lê
    static Bytes partes[1 + 3 * (LOTES + 1)];
    static char cab[LOTES + 1][64];
    int k = 0;
    partes[k++] = (Bytes) {(uint8_t*) "!<arch>\n", 8};
    for(int i = 0; i <= LOTES; i++) {
      char nome[16];
      snprintf(nome, sizeof nome, "p%d.o/", i);
      snprintf(cab[i], sizeof cab[i], "%-16s%-12d%-6d%-6d%-8s%-10u`\n", nome, 0, 0, 0, "100644", (unsigned) objetos[i].n);
      partes[k++] = (Bytes) {(uint8_t*) cab[i], 60};
      partes[k++] = objetos[i];
      partes[k++] = (Bytes) {(uint8_t*) "\n", objetos[i].n & 1};
    }
    erro = grava("jogo.a", partes, k, anda, 750, 840, "LIGA");
  }
  if(!erro && !roda(L"ld.lld.exe", L"-m i386pep -shared -s --no-insert-timestamp --entry=entrada -o - --whole-archive jogo.a", NULL, 0, &dll)) erro = "MONTAGEM";
  remove("jogo.a");
  if(!erro) {
    Rodape r = {MARCA, rt_versao, (uint32_t) dll.n, soma(dll.p, dll.n)};
    Bytes partes[2] = {dll, {(uint8_t*) &r, sizeof r}};
    erro = grava("jogo.dll", partes, 2, anda, 840, 910, "LIGA");
  }
  CloseHandle(grupo);
  free(dll.p);
  for(int i = 0; i <= LOTES; i++) free(objetos[i].p);
  for(int i = 0; i < LOTES; i++) free(textos[i].p);
  free(textos);
  return erro;
}
