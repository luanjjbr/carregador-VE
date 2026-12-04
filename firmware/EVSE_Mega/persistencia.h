// ============================================================================
// persistencia.h — Corrente da estação (I_evse) na EEPROM.
// Layout do código do colega: float no endereço 0.
// ============================================================================
#ifndef PERSISTENCIA_H
#define PERSISTENCIA_H

#include <stdint.h>

float persistencia_carregar_i_evse();       // I_EVSE_PADRAO se inválido
void persistencia_gravar_i_evse(uint8_t corrente_a);

#endif // PERSISTENCIA_H
