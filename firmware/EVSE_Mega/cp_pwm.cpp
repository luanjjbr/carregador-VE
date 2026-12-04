// ============================================================================
// cp_pwm.cpp — Timer1 (OC1A/D11) para o CP e comando do relé (D2).
// Base: setupPWM1kHz() do colega, corrigido para OC1A/D11 (o esquemático liga
// GPIO_PWM_D11) e com -12 V contínuo de verdade (OCR = 0 ainda gera um pulso).
// ============================================================================
#include <Arduino.h>
#include <util/atomic.h>
#include "cp_pwm.h"
#include "config.h"
#include "pinos.h"

// Nível de D11 que gera +12 V no CP (depende da polaridade do comparador U11.1).
#if CP_PWM_INVERTIDO
static const bool NIVEL_D11_MAIS_12V = false;
#else
static const bool NIVEL_D11_MAIS_12V = true;
#endif

static volatile uint8_t modo_atual = MODO_CP_MAIS_12V;
static volatile uint8_t contador_mudancas = 0;
static uint16_t ocr_atual = 0;

// D11 = PB5. Com o OC1A desligado do pino, o nível vem do PORTB.
static void forcar_nivel_d11(bool alto) {
  ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
    // TCCR1A: COM1A1:0 = 00 -> OC1A desconectado (D11 volta a ser GPIO).
    //         WGM11 = 1 mantém o modo 14 (Fast PWM, TOP = ICR1).
    TCCR1A = _BV(WGM11);
    if (alto) PORTB |= _BV(PB5); else PORTB &= (uint8_t)~_BV(PB5);
  }
}

static void ligar_pwm(uint16_t ocr) {
  ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
    OCR1A = ocr;  // duplo buffer: vale a partir do próximo BOTTOM
#if CP_PWM_INVERTIDO
    // COM1A1:0 = 11 -> modo invertido: D11 BAIXO por (OCR1A+1) contagens = CP +12 V.
    TCCR1A = _BV(COM1A1) | _BV(COM1A0) | _BV(WGM11);
#else
    // COM1A1:0 = 10 -> não invertido: D11 ALTO por (OCR1A+1) contagens = CP +12 V.
    TCCR1A = _BV(COM1A1) | _BV(WGM11);
#endif
  }
}

void cp_pwm_iniciar() {
  pinMode(PINO_PWM_CP, OUTPUT);  // DDRB5 = 1
  forcar_nivel_d11(NIVEL_D11_MAIS_12V);
  ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
    // TCCR1B: WGM13:12 = 11 (com WGM11 = 1 -> modo 14, Fast PWM, TOP = ICR1);
    //         CS12:10 = 001 -> prescaler 1 (16 MHz).
    TCCR1B = _BV(WGM13) | _BV(WGM12) | _BV(CS10);
    ICR1 = TIMER1_TOP;   // 16 MHz / 16000 = 1 kHz
    OCR1A = TIMER1_TOP;
    TCNT1 = 0;
  }
  modo_atual = MODO_CP_MAIS_12V;
}

void cp_pwm_aplicar(ModoCP modo, float duty) {
  const uint16_t ocr = iec_ocr_por_duty(duty, TIMER1_TOP);
  const bool mesmo_modo = (modo == (ModoCP)modo_atual);
  if (mesmo_modo && (modo != MODO_CP_PWM || ocr == ocr_atual)) return;

  if (modo == MODO_CP_PWM) {
    ligar_pwm(ocr);
    ocr_atual = ocr;
  } else {
    const bool mais_12 = (modo == MODO_CP_MAIS_12V);
    forcar_nivel_d11(mais_12 ? NIVEL_D11_MAIS_12V : !NIVEL_D11_MAIS_12V);
  }
  modo_atual = (uint8_t)modo;
  contador_mudancas = (uint8_t)(contador_mudancas + 1u);
}

ModoCP cp_pwm_modo_atual() { return (ModoCP)modo_atual; }

uint8_t cp_pwm_contador_mudancas() { return contador_mudancas; }

// --- Relé (D2 -> Q1 D882 -> RLY1 + RLY2) ---------------------------------------
static volatile bool estado_rele = false;

void rele_iniciar() {
  digitalWrite(PINO_RELE, LOW);
  pinMode(PINO_RELE, OUTPUT);
  estado_rele = false;
}

void rele_definir(bool fechado) {
  if (fechado == estado_rele) return;
  digitalWrite(PINO_RELE, fechado ? HIGH : LOW);
  estado_rele = fechado;
}

bool rele_fechado() { return estado_rele; }
