#pragma once
#include "rt.h"

typedef struct { int fase; uint8_t area, entrada, transicao; } Troca;   // fase: 1 = pedida, 3 = feita; vai em snes->extra
enum { QS_PASSO = 0x1F9B, QS_TROCOU = 0xFF };         // passo da troca de crest; TROCOU = a crest já foi vista neste quadro
bool crest_troca(Snes* snes, int arma);               // só em 82:86A7: começa a trocar de crest; o gancho_crest segue até o fim
