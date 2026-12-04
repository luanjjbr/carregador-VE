// ============================================================================
// saida_serial.cpp — Saída das UARTs por polling (ver saida_serial.h).
// ============================================================================
#include "saida_serial.h"
#include <Arduino_FreeRTOS.h>
#include <task.h>

SaidaUart SaidaUsb(&UCSR0A, &UDR0);
#if USAR_BLUETOOTH
SaidaUart SaidaBt(&UCSR1A, &UDR1);
#endif

size_t SaidaUart::write(uint8_t c) {
  // UDREn = bit 5 em UCSR0A e UCSR1A. Com o escalonador rodando, cede a CPU
  // (~1 ms por byte a 9600 bps); antes dele (setup), apenas espera.
  while ((*ucsra_ & _BV(UDRE0)) == 0U) {
    if (xTaskGetSchedulerState() == taskSCHEDULER_RUNNING) taskYIELD();
  }
  *udr_ = c;
  return 1;
}
