// ============================================================================
// config.h — Constantes de calibração, limites e tempos do EVSE.
// Sem dependência do Arduino: também é usado pelo teste nativo (g++).
// ============================================================================
#ifndef CONFIG_H
#define CONFIG_H

#include <stdint.h>

// --- Bluetooth (módulo externo HC no conector P19) -----------------------------
// Decisão do usuário (2026-12-03): por enquanto a montagem NÃO terá Bluetooth.
//
// COMO ATIVAR:
//   1. Encaixe o módulo HC (HC-05/HC-06) no conector P19 da placa.
//   2. Deixe o módulo em MODO DADOS: retire o resistor/jumper SB11 (BT_EN)
//      — nota do esquemático (com BT_EN alto ele entra em modo AT, 38400).
//   3. Confirme que o módulo está em 9600 bps (padrão de fábrica do HC-06 e do
//      HC-05 em modo dados; se foi alterado, no HC-05: AT+UART=9600,0,0).
//   4. Troque abaixo para:  #define USAR_BLUETOOTH 1   e regrave o Mega.
//
// O QUE O BLUETOOTH FAZ COM 1 (Serial1: D18 TX1 / D19 RX1, BAUD_BLUETOOTH):
//   - Liga o módulo pelo D17 (BT_PWR) depois da calibração do Vref
//     (o BT fica desligado durante a medição do A9, nota do esquemático).
//   - Aceita os mesmos comandos da USB: SET_I=xx (6-63 A, grava na EEPROM)
//     e STATUS; a resposta volta pelo próprio Bluetooth.
//   - Envia sozinho uma linha a cada mudança de estado, igual à USB:
//     [EVSE] Estado X | CP ... | Rele ABERTO/FECHADO | Falha: ...
//   - Não envia o banner de inicialização nem as mensagens do encoder
//     (essas só vão para a USB).
//
// 0 = código do BT fica no projeto, mas não é compilado; D17 fica em LOW
//     (módulo desligado) e SET_I/STATUS só pela USB.
#define USAR_BLUETOOTH 0

const uint32_t BAUD_BLUETOOTH = 9600;  // escolha do usuário (padrão do módulo HC)

// --- Serial USB ----------------------------------------------------------------
// 9600 bps por escolha do usuário (padrão mais usado). Abra o Monitor Serial
// em 9600. O STATUS (~600 caracteres) leva ~0,6 s para sair nessa velocidade.
const uint32_t BAUD_USB = 9600;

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
// ACHADO (simulação 2026-12-03): com 1000:1 e 448,9 R o A1 satura em ~3,9 A RMS
// (2,5 V de pico sobre o offset), incompatível com 6-63 A: precisa outro TC/burden.
// A simulação no SimulIDE compila com -DRELACAO_TC_IFASE=4000 (só o .hex da simulação).
#ifndef RELACAO_TC_IFASE
#define RELACAO_TC_IFASE 1000.0f
#endif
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
const float MARGEM_SOBRECORRENTE     = 1.10f; // DECIDIDO (usuário, 2026-12-03): 110 % até calibrar o TC; depois avaliar 105 %
const uint32_t TEMPO_SOBRECORRENTE_MS = 2500; // < 3 s, contando a latência da leitura
const uint32_t TEMPO_ADAPTACAO_VE_MS = 5000;  // IEC 61851-1: o VE tem 5 s para seguir um duty menor
const uint32_t TEMPO_FALHA_MS        = 5000;  // CP em -12 V antes de rearmar em A
// Rearme limitado (decisão do usuário, 2026-12-03): sobrecorrente e diodo ausente
// rearmam sozinhos até 3 vezes; na 4ª a falha TRAVA (CP -12 V, relé aberto) até
// rearme manual: botão do encoder segurado 3 s, comando REARMAR ou reinício.
// Falhas de leitura do CP (E, F, inválido, leitura parada) rearmam sem limite.
// O contador zera quando o veículo é desconectado (estado A confirmado).
const uint8_t LIMITE_REARMES_AUTOMATICOS = 3;
const uint32_t TEMPO_BOTAO_REARME_MS = 3000;  // botão do encoder segurado
const uint32_t TIMEOUT_LEITURA_MS    = 300;   // sem medição nova: falha e relé aberto

// --- Encoder -------------------------------------------------------------------
// PENDENTE: confirmar o sentido de giro (1 ou -1) na placa montada
const int8_t ENCODER_SENTIDO   = 1;

#endif // CONFIG_H
