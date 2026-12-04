// ============================================================================
// persistencia.cpp — EEPROM (EEPROM.put só regrava os bytes que mudaram).
// ============================================================================
#include <Arduino.h>
#include <EEPROM.h>
#include "persistencia.h"
#include "config.h"

float persistencia_carregar_i_evse() {
  float valor = 0.0f;
  EEPROM.get(EEPROM_ENDERECO_I, valor);
  // NaN (EEPROM virgem = 0xFF) falha nas duas comparações -> padrão.
  if (valor >= (float)I_EVSE_MINIMA && valor <= (float)I_EVSE_MAXIMA) return valor;
  return (float)I_EVSE_PADRAO;
}

void persistencia_gravar_i_evse(uint8_t corrente_a) {
  const float valor = (float)corrente_a;
  EEPROM.put(EEPROM_ENDERECO_I, valor);
}
