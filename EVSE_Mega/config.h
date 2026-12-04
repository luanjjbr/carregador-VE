// ============================================================================
// config.h — Constantes de calibração, limites e tempos do EVSE.
// Sem dependência do Arduino: também é usado pelo teste nativo (g++).
// ============================================================================
#ifndef CONFIG_H
#define CONFIG_H

#include <stdint.h>

// --- Bluetooth -----------------------------------------------------------------
// Decisão do usuário (2026-12-03): por enquanto a montagem NÃO terá Bluetooth.
// 0 = código do BT fica no projeto, mas não é compilado; D17 fica em LOW
//     (módulo desligado) e SET_I/STATUS só pela USB. 1 = religa o BT (Serial1).
#define USAR_BLUETOOTH 0

// --- Geração do CP -----------------------------------------------------------
// PENDENTE: polaridade nunca medida — medir com osciloscópio se D11 alto dá +12 V ou −12 V
// 0 = D11 alto -> CP +12 V | 1 = D11 alto -> CP -12 V (comparador U11.1 inversor)
#define CP_PWM_INVERTIDO 0

const uint16_t TIMER1_TOP = 15999;          // ICR1: 16 MHz / (1 x 16000) = 1 kHz

// --- Referência do ADC (TL431 em A9) -----------------------------------------
const float REF_TL431_V        = 2.495f;    // +2V495
const float ADC_A9_MIN         = 450.0f;    // leitura esperada ~510 (2,495 / 5 x 1023)
const float ADC_A9_MAX         = 570.0f;    // fora disto: usa o fator nominal
const float VOLTS_POR_CONTAGEM_NOMINAL = 5.0f / 1023.0f;

// --- CP: V_CP = 4,854 x (ADC_VA - V_A7) --------------------------------------
const float GANHO_CP_INVERSO   = 4.854f;    // 1 / 0,206 (R14+R15 / R18, ganho 2 do U13.1)
const uint32_t JANELA_CP_US    = 1200;      // >= 1 ms: pega os dois patamares do PWM

// --- Rede (VGRID): VtrAC = 14 x (ADC - offset) --------------------------------
const float GANHO_VTRAC        = 14.0f;     // 70 / 5 (nota do esquemático)
const float FATOR_TRANSFORMADOR = 8.89f;    // PENDENTE: calibrar na bancada (311 V / 35 V pico, trafo carregado pela ponte)
const float TENSAO_NOMINAL_REDE = 220.0f;
const float TOLERANCIA_REDE    = 0.15f;     // +/-15 %
const uint32_t JANELA_RMS_US   = 33333;     // ~2 ciclos de 60 Hz

// --- TCs (IFASE e IDIFF), offset em A8 (+2V5BUFF2) -----------------------------
// Burden: R36/R41 470 R // trimpot R34/R39 10k = 448,9 R
const float R_BURDEN           = 448.9f;
// PENDENTE: confirmar modelo/relação do TC (decisão do usuário: fica para depois)
const float RELACAO_TC_IFASE   = 1000.0f;
// PENDENTE: confirmar modelo/relação do TC (decisão do usuário: fica para depois)
const float RELACAO_TC_IDIFF   = 1000.0f;
// IDIFF: com TC 1000:1 e 448,9 R, 30 mA de fuga = ~4 contagens do ADC.
// É só monitor: a proteção de 30 mA é o DR/RCD físico.
const float LIMITE_FUGA_MA     = 30.0f;

// --- Fonte +14 V (A3, divisor x11) --------------------------------------------
const float FATOR_DIVISOR_14V  = 11.0f;
const float FONTE_14V_MINIMA   = 11.5f;
const float FONTE_14V_MAXIMA   = 15.5f;

// --- Corrente da estação (SET_I / encoder / EEPROM) ---------------------------
const uint8_t I_EVSE_MINIMA    = 6;
const uint8_t I_EVSE_MAXIMA    = 63;
const uint8_t I_EVSE_PADRAO    = 32;
const int EEPROM_ENDERECO_I    = 0;         // float, mesmo layout do código do colega

// --- Máquina de estados --------------------------------------------------------
const uint8_t CONFIRMACOES_CP        = 2;     // leituras iguais para fechar o relé ou declarar falha
const float MARGEM_SOBRECORRENTE     = 1.10f; // PENDENTE: confirmar margem (corrente > 110 % da informada)
const uint32_t TEMPO_SOBRECORRENTE_MS = 2500; // < 3 s, contando a latência da leitura
const uint32_t TEMPO_ADAPTACAO_VE_MS = 5000;  // IEC 61851-1: o VE tem 5 s para seguir um duty menor
const uint32_t TEMPO_FALHA_MS        = 5000;  // CP em -12 V antes de rearmar em A
const uint32_t TIMEOUT_LEITURA_MS    = 300;   // sem medição nova: falha e relé aberto

// --- Encoder -------------------------------------------------------------------
// PENDENTE: confirmar o sentido de giro (1 ou -1) na placa montada
const int8_t ENCODER_SENTIDO   = 1;

#endif // CONFIG_H
