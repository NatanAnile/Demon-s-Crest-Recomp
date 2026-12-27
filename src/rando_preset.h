// Presets da guia Avançado: um .json por preset, no mesmo formato do DCOR (abre aqui o que foi salvo lá, e o contrário). Ficam na pasta presets/, ao lado do programa.
#pragma once
#include "sorteio.h"

enum { MAX_PRESETS = 15, TAM_PRESET = 64 };          // os que cabem na lista aberta; letras do nome, em UTF-8
#define PASTA_PRESETS "presets"

bool preset_le(const char* arquivo, SorteioAvancado* a, int* dif, char* nome);          // o que faltar ou vier errado fica no padrão; dif 0 = Custom. false = não é um preset
bool preset_grava(const char* arquivo, const SorteioAvancado* a, int dif, const char* nome);
int preset_lista(char nomes[MAX_PRESETS][TAM_PRESET]);                                   // os da pasta, em ordem alfabética
void preset_nome(const char* arquivo, char* nome);   // o nome do arquivo, sem a pasta e sem o .json
void preset_arquivo(const char* nome, char* arquivo, int tam);
