// ============================================================================
// cp_pwm.h — Geração do Control Pilot no D11/OC1A (Timer1, modo 14, 1 kHz).
// Só a task de controle escreve; a de leitura consulta o modo e o contador
// de mudanças para saber se a saída mudou durante a amostragem do CP.
// ============================================================================
#ifndef CP_PWM_H
#define CP_PWM_H

#include <stdint.h>
#include "maquina_estados.h"

void cp_pwm_iniciar();                         // configura o Timer1 e deixa +12 V
void cp_pwm_aplicar(ModoCP modo, float duty);  // só reprograma se algo mudou
ModoCP cp_pwm_modo_atual();
uint8_t cp_pwm_contador_mudancas();

void rele_iniciar();                           // relé aberto
void rele_definir(bool fechado);
bool rele_fechado();

#endif // CP_PWM_H
