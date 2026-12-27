// Ganchos: funções em C chamadas em endereços do jogo (dados/ganchos.txt), iguais no modo traduzido e no interpretado.
// É por aqui que entra código nativo novo: ler e escrever snes->ram, mudar cpu->pc e devolver true.
#include "ganchos.h"
#include "rando.h"

// Troca de área pro teste e pro menu de depuração: os mesmos dois pontos que o validador do decomp usa.
bool gancho_desvio(Snes* snes) {
  Troca* t = snes->extra;
  if(!t || t->fase != 1) return false;
  t->fase = 2;
  snes->ram[0x8D] = 2;
  snes->cpu->pc = 0xBB58;
  return true;
}

bool gancho_area(Snes* snes) {
  Troca* t = snes->extra;
  if(!t || t->fase != 2) return false;
  t->fase = 3;
  snes->ram[0x8D] = (uint8_t) (t->area * 2);
  snes->ram[0x9F7] = t->entrada;
  snes->ram[0xEA7] = t->transicao;
  return false;
}

// Somulo da 1ª luta como na ROM japonesa (Demon's Blazon). Endereços e comparação: nota "Versao japonesa x americana" do decomp.
bool gancho_jp_somulo_vida(Snes* snes) {              // 83:8A3E, STA $36: vida 4 em vez de 7 (morre com 1: 3 acertos em vez de 6). O randomizer também usa
  if(snes->versaoJaponesa || snes->rando) snes->cpu->a = (snes->cpu->a & 0xFF00) | 4;
  return false;
}

bool gancho_jp_somulo_mira(Snes* snes) {              // 83:8A7A, BCC depois do CMP #$78: bote alto só com o Firebrand acima de $60
  if(snes->versaoJaponesa) snes->cpu->c = (snes->cpu->a & 0xFF) >= 0x60;
  return false;
}

bool gancho_jp_somulo_fogo(Snes* snes) {              // 83:8B00 e 83:8B06, STA da velocidade Y e X: sempre 45 graus
  if(snes->versaoJaponesa) snes->cpu->a = 0x00E2;
  return false;
}

bool gancho_jp_somulo_parede(Snes* snes) {            // 83:8E51: a bola anda sem testar parede. Faz o JSL $80:8C83 da ROM japonesa e volta no RTL de 83:8E6A
  if(!snes->versaoJaponesa) return false;
  Cpu* cpu = snes->cpu;
  static const uint8_t volta[3] = {0x83, 0x8E, 0x69};
  for(int i = 0; i < 3; i++) snes->ram[cpu->sp--] = volta[i];
  cpu->k = 0x80;
  cpu->pc = 0x8C83;
  return true;
}

// Quick Swap: troca de crest sem abrir a pausa, só entre as que o jogador tem, na ordem do menu. Adaptado do Randomizer (DCOR, crest_swap).
// O pedido vem nos bits 12 (anterior) e 13 (próxima) dos botões, que a gravação guarda e o console não vê. O gancho grava a crest como o
// menu (84:8DBE) e chama as rotinas que o menu chama ao fechar, uma por vez: cada uma volta pra este mesmo endereço. O passo fica na RAM,
// numa parte que o jogo não usa ($1F9A em diante), pra valer também em estado salvo e na repetição de uma partida.
enum { QS_ANTES = 0x1F9A, QS_ARMA = 0x1F9C, QS_FORMA, QS_FORMA_ANTES, QS_DB, QS_ICONE, QS_HUD = 0x1FA4, QS_VOLTA = 0x86A7 };

static bool crest_chama(Snes* snes, uint32_t rotina, bool jsr) {       // jsr: rotina do banco 84 que acaba em RTS; volta pelo RTL de 84:8DE5
  Cpu* c = snes->cpu;
  uint8_t p[5] = {0x82, (QS_VOLTA - 1) >> 8, (QS_VOLTA - 1) & 0xFF, 0x8D, 0xE4};
  for(int i = 0; i < (jsr ? 5 : 3); i++) snes->ram[c->sp--] = p[i];
  c->mf = c->xf = true;
  c->x &= 0xFF;
  c->y &= 0xFF;
  c->d = false;
  c->dp = 0;
  c->db = 0x81;
  c->k = (uint8_t) (rotina >> 16);
  c->pc = (uint16_t) rotina;
  snes->ram[QS_PASSO]++;
  return true;
}

static bool crest_pode(const uint8_t* r) {           // Firebrand em cena, num estado que aceita a troca, e o jogo deixaria pausar (84:8A46)
  int e = r[0x1005];
  return r[0x1000] && (e == 2 || e == 4 || e == 6 || e == 8 || e == 0x14) && r[0x9EA] != 2 && !r[0xEA8] && (r[0x1061] | r[0x1062]) && !r[0x1042] && !r[0x50] &&
    !r[0xFF] && !r[0xE5C];
}

bool crest_troca(Snes* snes, int arma) {             // começa a trocar pra esta: 0 Fire, 1 Buster, 2 Tornado, 3 Claw, 4 Demon Fire, 5 Earth, 6 Air, 7 Water, 8 Time, 9 Ultimate
  static const uint8_t formas[10] = {0, 0, 0, 0, 0, 6, 4, 2, 8, 0x0A};          // $1002
  uint8_t* r = snes->ram;
  r[QS_ARMA] = (uint8_t) (arma * 2);
  r[QS_FORMA] = formas[arma];
  r[QS_FORMA_ANTES] = r[0x1002];
  r[QS_DB] = snes->cpu->db;
  return crest_chama(snes, 0x809AAA, false);         // apaga os tiros
}

bool gancho_crest(Snes* snes) {
  static const uint8_t icone_forma[6] = {0, 4, 2, 0, 6, 8}, paleta[10] = {0x08, 0x0C, 0x1C, 0x14, 0x04, 0x04, 0x0C, 0x1C, 0x14, 0x08};      // $81:9C5A e $81:9FBA
  uint8_t* r = snes->ram;
  Cpu* c = snes->cpu;
  switch(r[QS_PASSO]) {
    case 0: {
      int b = snes->input1->currentState >> 12 & 3, novo = b & ~r[QS_ANTES];
      if(r[QS_ANTES] != b) r[QS_ANTES] = (uint8_t) b;
      if(!novo || !crest_pode(r)) return rando_fim_dos_objetos(snes, false);
      int tem = !rando_sem_fire(snes) | (r[0x1E51] | (r[0x1E52] & 1) << 8) << 1, atual = r[0x1054] / 2, a = atual;     // a Fire todo mundo tem, menos no randomizer com crest inicial
      if(atual > 9) return rando_fim_dos_objetos(snes, false);
      do a = (a + (novo & 2 ? 1 : 9)) % 10; while(!(tem >> a & 1) && a != atual);
      if(a == atual) return rando_fim_dos_objetos(snes, false);                          // só tem esta
      return crest_troca(snes, a);
    }
    case 1:
      r[0x1002] = r[QS_FORMA];
      r[0x1054] = r[QS_ARMA];
      r[0x1038] = r[QS_ARMA] / 2;
      return crest_chama(snes, 0x80DF94, false);     // poderes da forma
    case 2: return crest_chama(snes, 0x80F9B2, false);                          // gráfico do tiro
    case 3:
      r[QS_ICONE] = r[0x12E8];                       // o ícone do HUD sai do cursor da pausa: põe o certo e devolve depois
      r[0x12E8] = r[QS_FORMA] ? 10 + icone_forma[r[QS_FORMA] / 2] : r[QS_ARMA];
      return crest_chama(snes, 0x8483FD, false);
    case 4: {
      static const uint8_t tile[4] = {0x62, 0x63, 0x72, 0x73};                  // a cor do ícone, como em 80:C9A6
      int cor = paleta[r[0x12E8] / 2] | 0x20, f = r[0x81];
      r[0x12E8] = r[QS_ICONE];
      for(int i = 0; i < 4; i++) { r[QS_HUD + i * 2] = tile[i]; r[QS_HUD + i * 2 + 1] = (uint8_t) cor; }
      for(int i = 0; i < 2; i++, f += 8) {           // fila de envio à VRAM: modo, destino, tamanho, origem
        int vram = i ? 0x5893 : 0x5873, org = QS_HUD + i * 4;
        uint8_t e[8] = {0x80, (uint8_t) vram, (uint8_t) (vram >> 8), 4, 0, (uint8_t) org, (uint8_t) (org >> 8), 0x7E};
        for(int k = 0; k < 8; k++) r[0x500 + f + k] = e[k];
      }
      r[0x81] = (uint8_t) f;
      return crest_chama(snes, 0x848F2F, true);      // estado do Firebrand que a forma nova não tem vira queda
    }
    case 5: return crest_chama(snes, 0x80A579, false);                          // paletas
    case 6:
      if(r[QS_FORMA] == r[QS_FORMA_ANTES]) { r[QS_PASSO] = 8; return crest_chama(snes, 0x8482C8, false); }
      crest_chama(snes, 0x80D973, false);            // gráficos da forma
      c->y = r[0x8D];
      return true;
    case 7: return crest_chama(snes, 0x848FD4, true);                           // animação da forma
    case 8: return crest_chama(snes, 0x8482C8, false);                          // barra de vida: a cor depende da forma
    case 9:
      crest_chama(snes, 0x80BD51, false);            // som do menu
      c->a = 0x1B;
      return true;
    case QS_TROCOU: r[QS_PASSO] = 0; return rando_fim_dos_objetos(snes, true);
    default:                                         // acabou: volta pra instrução deste endereço, como se nada tivesse passado
      r[QS_PASSO] = QS_TROCOU;
      c->mf = c->xf = false;
      c->db = r[QS_DB];
      c->pc = QS_VOLTA;
      return true;
  }
}
