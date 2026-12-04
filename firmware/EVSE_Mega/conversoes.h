// ============================================================================
// conversoes.h — Conversões puras ADC -> grandezas físicas (testáveis no PC).
// Correção do Vref: o TL431 (A9, 2,495 V) dá o fator volts/contagem real do
// ADC, independente do +5 V. Aplica-se às medições absolutas (CP, rede, TCs,
// +14 V). O PP é ratiométrico (pull-up no mesmo +5 V do ADC): o Vref se cancela.
// ============================================================================
#ifndef CONVERSOES_H
#define CONVERSOES_H

#include <stdint.h>

// Fator V/contagem a partir da média de A9. *valido = false se fora da faixa
// esperada (usa então o nominal 5/1023).
float conv_volts_por_contagem(float media_a9, bool *valido);

// V_CP = 4,854 x (ADC_VA - V_A7)
float conv_tensao_cp(float raw_va, float raw_a7, float volts_por_contagem);

// Rede: VtrAC_rms = 14 x Vrms_adc; Vrede = VtrAC_rms x FATOR_TRANSFORMADOR.
float conv_tensao_rede(float rms_contagens, float volts_por_contagem);

// TC: I = (Vrms_adc / R_BURDEN) x relação.
float conv_corrente_tc(float rms_contagens, float volts_por_contagem, float relacao);

// +14 V = ADC x 11.
float conv_tensao_14v(float raw_media, float volts_por_contagem);

#endif // CONVERSOES_H
