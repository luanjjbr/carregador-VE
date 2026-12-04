// ============================================================================
// medicoes.cpp — Amostragem do ADC: CP (máx/mín), PP, +14 V, RMS da rede/TCs.
// ============================================================================
#include <Arduino.h>
#include <math.h>
#include "medicoes.h"
#include "conversoes.h"
#include "config.h"
#include "pinos.h"
#include "cp_pwm.h"

static float media_adc(uint8_t pino, uint8_t amostras) {
  uint32_t soma = 0;
  for (uint8_t i = 0; i < amostras; i++) soma += (uint32_t)analogRead(pino);
  return (float)soma / (float)amostras;
}

// ADCSRA ADPS2:0 = 101 -> clock do ADC = 16 MHz / 32 = 500 kHz (~26 us por
// conversão, ~45 amostras por ms). Precisão suficiente para as faixas de
// +/-1 V do CP e garante amostras dentro do pulso de 100 us do duty de 10 %.
static void adc_prescaler_rapido() {
  ADCSRA = (uint8_t)((ADCSRA & ~(_BV(ADPS2) | _BV(ADPS1) | _BV(ADPS0))) |
                     _BV(ADPS2) | _BV(ADPS0));
}

// ADPS2:0 = 111 -> 16 MHz / 128 = 125 kHz (padrão do Arduino, 10 bits plenos).
static void adc_prescaler_padrao() {
  ADCSRA |= (uint8_t)(_BV(ADPS2) | _BV(ADPS1) | _BV(ADPS0));
}

void medicoes_calibrar_vref(Medicoes *m) {
  const float media_a9 = media_adc(PINO_ADC_2V495, 64);
  bool ok = false;
  m->volts_por_contagem = conv_volts_por_contagem(media_a9, &ok);
  m->vref_ok = ok;
}

void medicoes_ler_cp(Medicoes *m) {
  const float raw_a7 = media_adc(PINO_ADC_2V5BUFF, 8);
  const uint8_t mudancas_antes = cp_pwm_contador_mudancas();
  const ModoCP modo = cp_pwm_modo_atual();

  uint16_t raw_max = 0;
  uint16_t raw_min = 1023;
  adc_prescaler_rapido();
  const uint32_t inicio = micros();
  do {
    const uint16_t raw = (uint16_t)analogRead(PINO_ADC_VA);
    if (raw > raw_max) raw_max = raw;
    if (raw < raw_min) raw_min = raw;
  } while ((uint32_t)(micros() - inicio) < JANELA_CP_US);
  adc_prescaler_padrao();

  m->cp_valido = (mudancas_antes == cp_pwm_contador_mudancas());
  m->modo_cp = modo;
  m->cp_v_max = conv_tensao_cp((float)raw_max, raw_a7, m->volts_por_contagem);
  m->cp_v_min = conv_tensao_cp((float)raw_min, raw_a7, m->volts_por_contagem);
  m->cp = iec_classificar_cp(m->cp_v_max);
}

void medicoes_ler_auxiliares(Medicoes *m) {
  m->pp_raw = (uint16_t)(media_adc(PINO_ADC_PP, 8) + 0.5f);
  m->i_cabo = iec_corrente_cabo_pp(m->pp_raw);

  m->v_14 = conv_tensao_14v(media_adc(PINO_ADC_14V, 8), m->volts_por_contagem);
  m->fonte_ok = (m->v_14 >= FONTE_14V_MINIMA) && (m->v_14 <= FONTE_14V_MAXIMA);
}

// RMS real: sqrt(média de (x - offset)^2) em ~2 ciclos de 60 Hz, com os três
// canais intercalados (~3 kHz por canal).
void medicoes_ler_rede(Medicoes *m) {
  const float off_rede = media_adc(PINO_ADC_2V5BUFF, 16);   // A7
  const float off_tc   = media_adc(PINO_ADC_2V5BUFF2, 16);  // A8

  float soma_v = 0.0f, soma_i = 0.0f, soma_d = 0.0f;
  uint16_t n = 0;
  const uint32_t inicio = micros();
  do {
    const float dv = (float)analogRead(PINO_ADC_VGRID) - off_rede;
    const float di = (float)analogRead(PINO_ADC_IFASE) - off_tc;
    const float dd = (float)analogRead(PINO_ADC_IDIFF) - off_tc;
    soma_v += dv * dv;
    soma_i += di * di;
    soma_d += dd * dd;
    n++;
  } while ((uint32_t)(micros() - inicio) < JANELA_RMS_US);

  const float k = m->volts_por_contagem;
  m->v_rede = conv_tensao_rede(sqrtf(soma_v / (float)n), k);
  m->i_fase = conv_corrente_tc(sqrtf(soma_i / (float)n), k, RELACAO_TC_IFASE);
  // IDIFF: resolução de ~4 contagens a 30 mA (TC 1000:1, 448,9 R) -> só monitor;
  // a proteção de 30 mA é o DR físico.
  m->i_diff_ma = conv_corrente_tc(sqrtf(soma_d / (float)n), k, RELACAO_TC_IDIFF) * 1000.0f;

  const float v_min = TENSAO_NOMINAL_REDE * (1.0f - TOLERANCIA_REDE);
  const float v_max = TENSAO_NOMINAL_REDE * (1.0f + TOLERANCIA_REDE);
  m->rede_ok = (m->v_rede >= v_min) && (m->v_rede <= v_max);
}
