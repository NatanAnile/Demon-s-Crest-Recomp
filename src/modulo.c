// Porta de entrada da jogo.dll: recebe os serviços do programa e entrega o código traduzido e a arte do menu.
#include "modulo.h"
#include "../gerado/arte.h"

RtServicos rt_servicos;
#define FIG(n) {n##_px, n##_l, n##_a}

__declspec(dllexport) const RtModulo* dc_abre(const RtServicos* s) {
  static RtModulo m = {DC_VERSAO, sizeof(Snes), sizeof(Cpu), 0, rt_funcoes, rt_entradas, {FIG(placa), FIG(painel), FIG(brasao), FIG(cursor), fonte_px, fonte_cor, 0}};
  rt_servicos = *s;
  m.n_entradas = rt_n_entradas;
  m.arte.marrom = marrom;
  return &m;
}

int entrada(void* dll, unsigned motivo, void* nada) { (void) dll; (void) motivo; (void) nada; return 1; }
