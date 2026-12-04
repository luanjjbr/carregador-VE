// ============================================================================
// rx_adc.ino — Diagnóstico E1 (2026-12-03): o SimulIDE perde bytes de RX
// quando uma task FreeRTOS faz analogRead em laço?
//
// Imita o EVSE_Mega: task "adc" (prioridade 2) faz ~35 ms de analogRead com o
// prescaler /32 e cede 1 tick; task "eco" (prioridade 1) devolve cada byte
// recebido (RX pela HardwareSerial) por polling do UDRE0 + taskYIELD.
// Compile com -DSEM_ADC para a task "adc" só esperar o mesmo tempo, sem ADC,
// ou com -DSEM_CARGA para ela só dormir (controle: RX sem carga nenhuma).
// Circuito: ../circuito_diag_rx_adc.sim1 (Mega + BRIDGE_COM1). Teste na COM2.
// ============================================================================
#include <Arduino_FreeRTOS.h>
#include <task.h>

static void tx(uint8_t c) {
  while ((UCSR0A & _BV(UDRE0)) == 0U) {
    if (xTaskGetSchedulerState() == taskSCHEDULER_RUNNING) taskYIELD();
  }
  UDR0 = c;
}

static void tx_texto(const char *s) {
  while (*s != '\0') tx((uint8_t)*s++);
}

static void tarefa_adc(void *) {
  // ADPS2:0 = 101 -> /32, como medicoes_ler_cp() do EVSE
  ADCSRA = (uint8_t)((ADCSRA & ~(_BV(ADPS2) | _BV(ADPS1) | _BV(ADPS0))) | _BV(ADPS2) | _BV(ADPS0));
  for (;;) {
#ifdef SEM_CARGA
    vTaskDelay(3);
    continue;
#endif
    const uint32_t inicio = micros();
    do {
#ifndef SEM_ADC
      (void)analogRead(A0);
      (void)analogRead(A1);
#endif
    } while ((uint32_t)(micros() - inicio) < 35000UL);
    vTaskDelay(1);
  }
}

static void tarefa_eco(void *) {
  for (;;) {
    while (Serial.available() > 0) tx((uint8_t)Serial.read());
    vTaskDelay(1);
  }
}

void setup() {
  Serial.begin(9600);
#if defined(SEM_CARGA)
  tx_texto("DIAG E1 pronto (SEM_CARGA)\r\n");
#elif defined(SEM_ADC)
  tx_texto("DIAG E1 pronto (SEM_ADC)\r\n");
#else
  tx_texto("DIAG E1 pronto (com analogRead)\r\n");
#endif
  xTaskCreate(tarefa_adc, "adc", 192, NULL, 2, NULL);
  xTaskCreate(tarefa_eco, "eco", 192, NULL, 1, NULL);
}

void loop() {}
