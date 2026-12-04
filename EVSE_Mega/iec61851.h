// ============================================================================
// iec61851.h — Regras puras da IEC 61851-1 (sem hardware, testáveis no PC).
// ============================================================================
#ifndef IEC61851_H
#define IEC61851_H

#include <stdint.h>

enum EstadoCP : uint8_t {
  CP_A = 0,      // +12 V: sem veículo
  CP_B,          // +9 V: veículo conectado
  CP_C,          // +6 V: pede carga
  CP_D,          // +3 V: pede carga com ventilação
  CP_E,          //  0 V: curto CP-PE / sem alimentação
  CP_F,          // -12 V: EVSE indisponível
  CP_INVALIDO    // fora de todas as faixas
};

// Classifica o patamar alto do CP (faixas de +/-1 V).
EstadoCP iec_classificar_cp(float tensao_v);

// true se o patamar baixo está em -12 V +/-1 V (diodo do veículo presente).
bool iec_patamar_negativo_ok(float tensao_min_v);

// Duty (%) para a corrente informada: I/0,6 (6-51 A), I/2,5+64 (51-80 A); 0 fora.
float iec_duty_por_corrente(float corrente_a);

// Valor de OCR1A (modo 14, TOP) para o duty: nível ativo por (OCR+1) contagens.
uint16_t iec_ocr_por_duty(float duty_pct, uint16_t top);

// Corrente do cabo pelo PP: R = 470 x raw / (1023 - raw).
// Retorna 0 sem cabo, -1 resistência fora das faixas da norma.
float iec_corrente_cabo_pp(uint16_t raw_pp);

char iec_letra_cp(EstadoCP estado);

#endif // IEC61851_H
