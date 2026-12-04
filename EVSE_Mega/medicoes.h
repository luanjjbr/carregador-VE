// ============================================================================
// medicoes.h — Leituras do ADC (somente a task de leitura usa o ADC).
// ============================================================================
#ifndef MEDICOES_H
#define MEDICOES_H

#include <stdint.h>
#include "iec61851.h"
#include "maquina_estados.h"

struct Medicoes {
  // CP
  EstadoCP cp;
  float cp_v_max;          // patamar alto (V)
  float cp_v_min;          // patamar baixo (V)
  bool cp_valido;          // saída do CP estável durante a amostragem
  ModoCP modo_cp;          // saída do CP durante a amostragem
  // PP
  uint16_t pp_raw;
  float i_cabo;            // 0 sem cabo, -1 inválido
  // Rede, TCs e fonte
  float v_rede;            // V RMS
  float i_fase;            // A RMS
  float i_diff_ma;         // mA RMS (só monitor)
  float v_14;              // V
  bool rede_ok;
  bool fonte_ok;
  // Calibração
  float volts_por_contagem;
  bool vref_ok;
  uint16_t sequencia;
};

// Chamar com o BT desligado (nota do esquemático): mede A9 (TL431).
void medicoes_calibrar_vref(Medicoes *m);

void medicoes_ler_cp(Medicoes *m);          // ~1,2 ms
void medicoes_ler_auxiliares(Medicoes *m);  // PP e +14 V
void medicoes_ler_rede(Medicoes *m);        // ~33 ms (RMS de 2 ciclos)

#endif // MEDICOES_H
