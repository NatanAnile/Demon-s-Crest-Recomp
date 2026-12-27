// Abre a jogo.dll montada no PC da pessoa (só no pacote: ver modulo.h).
#include "modulo.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <string.h>

const RtModulo* rt_modulo;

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
  HMODULE d = LoadLibraryExA(nome, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
  RtAbre abre = d ? (RtAbre) (void*) GetProcAddress(d, "dc_abre") : NULL;
  const RtModulo* m = abre ? abre(&s) : NULL;
  if(m && m->versao == DC_VERSAO && m->tam_snes == sizeof(Snes) && m->tam_cpu == sizeof(Cpu)) rt_modulo = m;
  else if(d) FreeLibrary(d);                         // de outra versão: o montador faz de novo
  return rt_modulo != NULL;
}
