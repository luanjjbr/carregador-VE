// ============================================================================
// pinos.h — Mapa de pinos do Arduino Mega 2560 conforme o esquemático
// Schematic_EVSEMode3_2026-09-24.pdf (Sheet_PCBCharger REV 1.0).
// Fonte: auditoria 2026-12-03_relatorio_esquematico_carregador-VE.md, seção 1.
// ============================================================================
#ifndef PINOS_H
#define PINOS_H

#include <Arduino.h>

// --- Entradas analógicas ---------------------------------------------------
const uint8_t PINO_ADC_VGRID    = A0; // ADC_VGRID: 2,5 V + (5/70) x VtrAC
const uint8_t PINO_ADC_IFASE    = A1; // ADC_IFASE: TC1 (burden contra +2V5BUFF2)
const uint8_t PINO_ADC_IDIFF    = A2; // ADC_IDIFF: TC2 (burden contra +2V5BUFF2)
const uint8_t PINO_ADC_14V      = A3; // ADC_+14V: divisor R7 100k / R8 10k (x11)
// A4: não ligado no esquemático.
const uint8_t PINO_ADC_VA       = A5; // ADC_VA: 2,5 V + 0,206 x V_CP
const uint8_t PINO_ADC_PP       = A6; // ADC_CondutorPP: pull-up R17 470 R para +5 V
const uint8_t PINO_ADC_2V5BUFF  = A7; // +2V5BUFF: offset do CP e da rede
const uint8_t PINO_ADC_2V5BUFF2 = A8; // +2V5BUFF2: offset dos dois TCs
const uint8_t PINO_ADC_2V495    = A9; // +2V495: TL431, correção do Vref do ADC

// --- Saídas digitais ---------------------------------------------------------
const uint8_t PINO_PWM_CP       = 11; // GPIO_PWM_D11 = OC1A (PB5), Timer1
const uint8_t PINO_RELE         = 2;  // GPIO_RLY: Q1 D882 -> RLY1 (fase) + RLY2 (neutro)
const uint8_t PINO_BT_ENERGIA   = 17; // D17_BTPWR: HIGH -> Q7 (NPN) conduz -> Q8 (PNP) liga o +5Vcomm do BT

// --- Encoder PEC11R-4015F-S0024 (pull-up 10k + RC 100 nF em cada linha) -----
const uint8_t PINO_ENC_CLK      = 10; // PB4 / PCINT4
const uint8_t PINO_ENC_DT       = 9;  // PH6 (sem PCINT: lido dentro da ISR do CLK)
const uint8_t PINO_ENC_SW       = 8;  // PH5 (botão, ativo em LOW)

// --- Bluetooth: Serial1 (D18 TX1 / D19 RX1), 9600 bps ------------------------

#endif // PINOS_H
