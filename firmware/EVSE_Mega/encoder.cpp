// ============================================================================
// encoder.cpp — Leitura do encoder por PCINT4 (D10) e do botão por polling.
// O RC de 100 nF x 10k (~1 ms) em cada linha já filtra o bounce mecânico.
// ============================================================================
#include <Arduino.h>
#include <util/atomic.h>
#include "encoder.h"
#include "config.h"
#include "pinos.h"

static volatile int8_t passos = 0;
static volatile uint8_t clk_anterior = 1;

static const uint32_t DEBOUNCE_BOTAO_MS = 30;
static bool botao_estavel = false;     // true = pressionado
static bool botao_bruto = false;
static uint32_t t_mudanca_botao = 0;
static uint32_t t_pressionado = 0;     // início do toque estável
static bool longo_relatado = false;

void encoder_iniciar() {
  pinMode(PINO_ENC_CLK, INPUT);  // pull-up externo R44 10k
  pinMode(PINO_ENC_DT, INPUT);   // pull-up externo R43 10k
  pinMode(PINO_ENC_SW, INPUT);   // pull-up externo R42 10k, ativo em LOW
  clk_anterior = (PINB & _BV(PB4)) ? 1u : 0u;
  ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
    PCMSK0 |= _BV(PCINT4);  // PCMSK0 bit 4: habilita a interrupção do D10 (PB4)
    PCIFR = _BV(PCIF0);     // limpa um pedido pendente do grupo 0 (escrever 1 limpa)
    PCICR |= _BV(PCIE0);    // PCICR bit 0: habilita o grupo PCINT7:0
  }
}

// PCINT0 atende PB0..PB7; só o PB4 (CLK) está habilitado em PCMSK0.
ISR(PCINT0_vect) {
  const uint8_t clk = (PINB & _BV(PB4)) ? 1u : 0u;  // D10 = PB4
  if (clk == clk_anterior) return;
  clk_anterior = clk;
  if (clk != 0u) return;                           // conta só a borda de descida
  const bool dt = (PINH & _BV(PH6)) != 0;          // D9 = PH6
  const int8_t passo = dt ? ENCODER_SENTIDO : (int8_t)(-ENCODER_SENTIDO);
  if (passos > -100 && passos < 100) passos = (int8_t)(passos + passo);
}

int8_t encoder_ler_passos() {
  int8_t valor;
  ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
    valor = passos;
    passos = 0;
  }
  return valor;
}

bool encoder_botao_pressionado(uint32_t agora_ms) {
  const bool bruto = digitalRead(PINO_ENC_SW) == LOW;
  if (bruto != botao_bruto) {
    botao_bruto = bruto;
    t_mudanca_botao = agora_ms;
    return false;
  }
  if ((uint32_t)(agora_ms - t_mudanca_botao) < DEBOUNCE_BOTAO_MS) return false;
  if (bruto == botao_estavel) return false;
  botao_estavel = bruto;
  if (bruto) {
    t_pressionado = agora_ms;
    longo_relatado = false;
  }
  return bruto;  // só a transição para "pressionado"
}

bool encoder_botao_segurado(uint32_t agora_ms, uint32_t tempo_ms) {
  if (!botao_estavel || longo_relatado) return false;
  if ((uint32_t)(agora_ms - t_pressionado) < tempo_ms) return false;
  longo_relatado = true;
  return true;
}
