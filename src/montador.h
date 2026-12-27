// Tela da primeira vez, no pacote pra outras pessoas: escolher a ROM e montar o jogo (ver modulo.h).
#pragma once
#include <stdbool.h>

// Volta na hora se o menu.dat existe e a ROM continua no lugar; senão, abre a tela. false = a pessoa fechou.
bool montador_prepara(char* rom, int tam, int en, const char* arq_config, bool oculta);
int montador_monta(const char* rom);                 // sem tela (--monta): 0 = pronto
bool montador_previa(const char* pasta);             // sem abrir janela (--previa): um BMP de cada tela, nos dois idiomas
