// ============================================================================
// EVSE_Mega — Firmware unificado do carregador VE (IEC 61851-1, modo 3)
// Arduino Mega 2560 + Arduino_FreeRTOS. Placa: Sheet_PCBCharger REV 1.0.
// Bases: Leitura_e_conversoes.ino (usuário, FreeRTOS) + código do colega
// (PWM do CP, PP, EEPROM, LCD). Fonte de verdade: auditoria
// 2026-12-03_relatorio_esquematico_carregador-VE.md.
//
// Módulos:
//   pinos.h / config.h        mapa de pinos e constantes
//   iec61851.*                regras da norma (puro)
//   conversoes.*              ADC -> grandezas (puro)
//   maquina_estados.*         A/B/C/D/falha (puro, testado em teste_nativo/)
//   interpretador_comandos.*  SET_I / STATUS (puro, testado em teste_nativo/)
//   cp_pwm.*                  Timer1 OC1A (D11) e relé (D2)
//   medicoes.*                ADC: CP máx/mín, PP, +14 V, RMS rede/TCs
//   painel.*                  dados compartilhados (mutex)
//   encoder.*, persistencia.* encoder PEC11R e EEPROM
//   comandos.*                Serial (USB) e Serial1 (BT, só com USAR_BLUETOOTH 1)
//   saida_serial.*            TX das UARTs por polling do UDRE (SimulIDE + FreeRTOS)
//   tarefas.*                 tasks leitura / controle / comunicação
//   lcd_colega.cpp            LCD do colega, todo comentado
//
// ---------------------------------------------------------------------------
// PENDÊNCIAS
// PENDENTE: polaridade do CP nunca medida — medir com osciloscópio se D11 alto
//           dá +12 V ou −12 V e ajustar CP_PWM_INVERTIDO (config.h).
// DECIDIDO (usuário, 2026-12-03): C18 fica 1 nF/2 kV como no esquemático
//           (a nota cita 300 pF; com 1 nF o cabo pode ter até ~2,1 nF).
// PENDENTE: FATOR_TRANSFORMADOR 8,89 — calibrar na bancada (config.h).
// PENDENTE: RELACAO_TC_IFASE / RELACAO_TC_IDIFF = 1000 — confirmar modelo e
//           relação dos TCs; conferir se fase e neutro passam pelo TC2 (config.h).
// DECIDIDO: MARGEM_SOBRECORRENTE 1,10 até calibrar o TC (config.h).
// DECIDIDO: rearme limitado — sobrecorrente/diodo rearmam 3 vezes; na 4ª trava
//           até REARMAR ou botão do encoder segurado 3 s (config.h).
// PENDENTE: ENCODER_SENTIDO — confirmar o sentido de giro (config.h).
// ---------------------------------------------------------------------------
#include <Arduino_FreeRTOS.h>
#include "pinos.h"
#include "config.h"
#include "cp_pwm.h"
#include "medicoes.h"
#include "painel.h"
#include "persistencia.h"
#include "encoder.h"
#include "comandos.h"
#include "tarefas.h"
#include "saida_serial.h"

static void parar_com_erro(const __FlashStringHelper *mensagem) {
  rele_definir(false);
  cp_pwm_aplicar(MODO_CP_MENOS_12V, 0.0f);
  SaidaUsb.println(mensagem);
  for (;;) {}
}

// Nota do esquemático: desligar o BT durante a calibração do ADC.
static void calibrar_vref_com_bt_desligado(Medicoes *m) {
  digitalWrite(PINO_BT_ENERGIA, LOW);
  pinMode(PINO_BT_ENERGIA, OUTPUT);
  medicoes_calibrar_vref(m);
#if USAR_BLUETOOTH
  digitalWrite(PINO_BT_ENERGIA, HIGH);  // liga o +5Vcomm do módulo BT
#endif
  // Sem BT (USAR_BLUETOOTH 0): D17 continua em LOW, módulo desligado.
}

void setup() {
  rele_iniciar();      // relé aberto antes de tudo
  cp_pwm_iniciar();    // CP em +12 V (estado A)
  Serial.begin(BAUD_USB);

  static Medicoes calibracao;
  calibracao.cp = CP_INVALIDO;
  calibrar_vref_com_bt_desligado(&calibracao);
#if USAR_BLUETOOTH
  Serial1.begin(BAUD_BLUETOOTH);
#endif

  const float i_evse = persistencia_carregar_i_evse();
  if (!painel_iniciar(i_evse)) parar_com_erro(F("ERRO: sem heap para o mutex"));
  painel_publicar_medicoes(&calibracao);
  encoder_iniciar();

  SaidaUsb.println(F("=================================================="));
  SaidaUsb.println(F("  EVSE MEGA - IEC 61851-1 modo 3 (FreeRTOS)"));
  SaidaUsb.println(F("=================================================="));
  SaidaUsb.print(F("  Vref ADC: ")); SaidaUsb.print(calibracao.volts_por_contagem * 1023.0f, 3);
  SaidaUsb.println(calibracao.vref_ok ? F(" V (TL431 OK)") : F(" V (TL431 fora; nominal)"));
  SaidaUsb.print(F("  I_evse: ")); SaidaUsb.print(i_evse, 0); SaidaUsb.println(F(" A"));
  comandos_anunciar(SaidaUsb);

  if (!tarefas_criar()) parar_com_erro(F("ERRO: sem heap para as tasks"));
  // O scheduler do Arduino_FreeRTOS inicia ao sair do setup().
}

void loop() {
  // Vazio: chamado pela idle task do FreeRTOS.
}
