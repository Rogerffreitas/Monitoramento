#ifndef POWER_HISTORY_H
#define POWER_HISTORY_H

#include <Arduino.h>
#include "firebase.h"

extern float PKW;
extern float U;
extern float I;
extern float PF;
extern void logErro(const char* origem, const String& detalhe, int codigo);

// Envia potencia e last_update (DD/MM/AAAA HH:MM) no ciclo atual do loop
void enviarHistoricoPotencia();

#endif
