// Base das instruções traduzidas: as mesmas funções auxiliares do cpu.c, com M, X, banco e operando constantes.
// Vale só com E = 0 (modo nativo); em emulação (as primeiras instruções do boot) quem roda é o interpretador.
#pragma once
#include "rt.h"
#ifdef DC_MODULO                                     // dentro da jogo.dll, o console é chamado pela tabela que o programa entregou
#include "modulo.h"
extern RtServicos rt_servicos __attribute__((visibility("hidden")));
#define snes_cpuBusca rt_servicos.busca
#define snes_cpuRead rt_servicos.le
#define snes_cpuWrite rt_servicos.escreve
#define snes_cpuIdle rt_servicos.ocioso
#define rt_gancho rt_servicos.gancho
#endif
#pragma inline_depth(255)
#pragma warning(disable : 4102 4101 4189 4100 4244 4146)

// M, XF: tamanho dos registradores; K: banco; OPR: bytes da instrução; BASE: endereço dela; IMM: o operando é a constante
#define CTXP Cpu* cpu, const bool M, const bool XF, const uint32_t K, const uint32_t OPR, const uint16_t BASE, const bool IMM, uint16_t* pc
#define CTX cpu, M, XF, K, OPR, BASE, IMM, pc

#define OP(cod, m, x, end, bytes, imm) \
  pc = (uint16_t) (end); op_##cod(cpu, m, x, (end) >> 16, bytes, (uint16_t) (end), imm, &pc);
#define PARE (cpu->intWanted | snes->pare)
#define SAI(end) { cpu->pc = (uint16_t) (end); return; }
#define CONFERE(end) if(PARE) SAI(end)
#define CONFERE_K(end) if(PARE) SAI(end)
#define VOLTA { cpu->pc = pc; return; }
#define GANCHO(end) cpu->pc = (uint16_t) (end); if(rt_gancho(snes, end)) return;

static __forceinline uint8_t cpu_readOpcode(CTXP) {
  uint8_t v = (uint8_t) (OPR >> (8 * (uint16_t) (*pc - BASE)));
  snes_cpuBusca((Snes*) cpu->mem, K, v);
  (*pc)++;
  return v;
}
static __forceinline uint8_t cpu_read(CTXP, uint32_t adr) {
  if(IMM) {
    uint8_t v = (uint8_t) (OPR >> (8 * (uint16_t) (adr - BASE)));
    snes_cpuBusca((Snes*) cpu->mem, K, v);
    return v;
  }
  return snes_cpuRead(cpu->mem, adr);
}
static __forceinline void cpu_write(CTXP, uint32_t adr, uint8_t val) { snes_cpuWrite(cpu->mem, adr, val); }
static __forceinline void cpu_idle(CTXP) { snes_cpuIdle(cpu->mem, false); }
static __forceinline void cpu_checkInt(CTXP) { cpu->intWanted = cpu->nmiWanted | (cpu->irqWanted & !cpu->i); }

static __forceinline uint16_t cpu_readOpcodeWord(CTXP, bool intCheck) {
  uint8_t low = cpu_readOpcode(CTX);
  if(intCheck) cpu_checkInt(CTX);
  return low | (cpu_readOpcode(CTX) << 8);
}
static __forceinline uint8_t cpu_getFlags(CTXP) {
  return cpu->n << 7 | cpu->v << 6 | cpu->mf << 5 | cpu->xf << 4 | cpu->d << 3 | cpu->i << 2 | cpu->z << 1 | cpu->c;
}
static __forceinline void cpu_setFlags(CTXP, uint8_t val) {
  cpu->n = val & 0x80; cpu->v = val & 0x40; cpu->mf = val & 0x20; cpu->xf = val & 0x10;
  cpu->d = val & 8; cpu->i = val & 4; cpu->z = val & 2; cpu->c = val & 1;
  if(cpu->e) { cpu->mf = true; cpu->xf = true; cpu->sp = (cpu->sp & 0xff) | 0x100; }
  if(cpu->xf) { cpu->x &= 0xff; cpu->y &= 0xff; }
}
static __forceinline void cpu_setZN(CTXP, uint16_t value, bool byte) {
  if(byte) { cpu->z = (value & 0xff) == 0; cpu->n = value & 0x80; }
  else { cpu->z = value == 0; cpu->n = value & 0x8000; }
}
static __forceinline void cpu_doBranch(CTXP, bool check) {
  if(!check) cpu_checkInt(CTX);
  uint8_t value = cpu_readOpcode(CTX);
  if(check) {
    cpu_checkInt(CTX);
    cpu_idle(CTX);
    *pc += (int8_t) value;
  }
}
static __forceinline uint8_t cpu_pullByte(CTXP) { cpu->sp++; return snes_cpuRead(cpu->mem, cpu->sp); }
static __forceinline void cpu_pushByte(CTXP, uint8_t value) { snes_cpuWrite(cpu->mem, cpu->sp, value); cpu->sp--; }
static __forceinline uint16_t cpu_pullWord(CTXP, bool intCheck) {
  uint8_t value = cpu_pullByte(CTX);
  if(intCheck) cpu_checkInt(CTX);
  return value | (cpu_pullByte(CTX) << 8);
}
static __forceinline void cpu_pushWord(CTXP, uint16_t value, bool intCheck) {
  cpu_pushByte(CTX, value >> 8);
  if(intCheck) cpu_checkInt(CTX);
  cpu_pushByte(CTX, value & 0xff);
}
static __forceinline uint16_t cpu_readWord(CTXP, uint32_t adrl, uint32_t adrh, bool intCheck) {
  uint8_t value = cpu_read(CTX, adrl);
  if(intCheck) cpu_checkInt(CTX);
  return value | (cpu_read(CTX, adrh) << 8);
}
static __forceinline void cpu_writeWord(CTXP, uint32_t adrl, uint32_t adrh, uint16_t value, bool reversed, bool intCheck) {
  if(reversed) {
    cpu_write(CTX, adrh, value >> 8);
    if(intCheck) cpu_checkInt(CTX);
    cpu_write(CTX, adrl, value & 0xff);
  } else {
    cpu_write(CTX, adrl, value & 0xff);
    if(intCheck) cpu_checkInt(CTX);
    cpu_write(CTX, adrh, value >> 8);
  }
}
