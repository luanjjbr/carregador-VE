// ============================================================================
// iec61851.cpp — Regras puras da IEC 61851-1.
// ============================================================================
#include "iec61851.h"

static bool dentro(float v, float centro) {
  return (v >= centro - 1.0f) && (v <= centro + 1.0f);
}

EstadoCP iec_classificar_cp(float tensao_v) {
  if (dentro(tensao_v, 12.0f))  return CP_A;
  if (dentro(tensao_v, 9.0f))   return CP_B;
  if (dentro(tensao_v, 6.0f))   return CP_C;
  if (dentro(tensao_v, 3.0f))   return CP_D;
  if (dentro(tensao_v, 0.0f))   return CP_E;
  if (dentro(tensao_v, -12.0f)) return CP_F;
  return CP_INVALIDO;
}

bool iec_patamar_negativo_ok(float tensao_min_v) {
  return dentro(tensao_min_v, -12.0f);
}

float iec_duty_por_corrente(float corrente_a) {
  if (corrente_a < 6.0f)   return 0.0f;
  if (corrente_a <= 51.0f) return corrente_a / 0.6f;
  if (corrente_a <= 80.0f) return (corrente_a / 2.5f) + 64.0f;
  return 0.0f;
}

uint16_t iec_ocr_por_duty(float duty_pct, uint16_t top) {
  if (duty_pct <= 0.0f)   return 0;
  if (duty_pct >= 100.0f) return top;
  const float contagens = (duty_pct / 100.0f) * ((float)top + 1.0f);
  const uint16_t arredondado = (uint16_t)(contagens + 0.5f);
  if (arredondado == 0) return 0;
  return (uint16_t)(arredondado - 1u);
}

float iec_corrente_cabo_pp(uint16_t raw_pp) {
  if (raw_pp >= 920u) return 0.0f;  // ~4,5 V: sem cabo (e evita divisão por zero)
  const float r = 470.0f * ((float)raw_pp / (1023.0f - (float)raw_pp));
  if (r >= 1100.0f && r <= 2460.0f) return 13.0f;  // 1,5 k
  if (r >= 400.0f  && r <= 936.0f)  return 20.0f;  // 680 R
  if (r >= 164.0f  && r <= 308.0f)  return 32.0f;  // 220 R
  if (r >= 80.0f   && r <= 140.0f)  return 63.0f;  // 100 R
  return -1.0f;
}

char iec_letra_cp(EstadoCP estado) {
  static const char letras[] = "ABCDEF?";
  return (estado <= CP_INVALIDO) ? letras[estado] : '?';
}
