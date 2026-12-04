// ============================================================================
// conversoes.cpp — Conversões puras ADC -> grandezas físicas.
// ============================================================================
#include "conversoes.h"
#include "config.h"

float conv_volts_por_contagem(float media_a9, bool *valido) {
  const bool ok = (media_a9 >= ADC_A9_MIN) && (media_a9 <= ADC_A9_MAX);
  if (valido != 0) *valido = ok;
  if (!ok) return VOLTS_POR_CONTAGEM_NOMINAL;
  // Vref_real / 1023 = 2,495 / leitura_A9 (o 1023 se cancela)
  return REF_TL431_V / media_a9;
}

float conv_tensao_cp(float raw_va, float raw_a7, float volts_por_contagem) {
  return GANHO_CP_INVERSO * (raw_va - raw_a7) * volts_por_contagem;
}

float conv_tensao_rede(float rms_contagens, float volts_por_contagem) {
  const float vtrac_rms = GANHO_VTRAC * rms_contagens * volts_por_contagem;
  return vtrac_rms * FATOR_TRANSFORMADOR;
}

float conv_corrente_tc(float rms_contagens, float volts_por_contagem, float relacao) {
  const float v_burden = rms_contagens * volts_por_contagem;
  return (v_burden / R_BURDEN) * relacao;
}

float conv_tensao_14v(float raw_media, float volts_por_contagem) {
  return raw_media * volts_por_contagem * FATOR_DIVISOR_14V;
}
