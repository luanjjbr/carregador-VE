// ============================================================================
// saida_serial.h — Saída de texto das UARTs por polling do UDRE (sem a ISR de
// TX da HardwareSerial), cedendo a CPU às outras tasks entre os bytes.
// Mesmo padrão da lib/SaidaSerial da Bancada (firmware/Bancada).
//
// Por que existe (2026-12-03): no SimulIDE 1.1.0-SR2, com FreeRTOS, o MCU
// simulado trava quando uma resposta passa dos 64 bytes do buffer de TX da
// HardwareSerial (o STATUS tem ~600 bytes): o laço "buffer cheio" espera uma
// interrupção UDRE que o simulador não volta a gerar. No AVR real os dois
// jeitos funcionam; o polling mantém os 9600 bps e cede a CPU (taskYIELD).
//
// Uso: SaidaUsb.print(...) / SaidaBt.println(...). A RECEPÇÃO continua na
// Serial / Serial1 (begin/available/read).
// ============================================================================
#ifndef SAIDA_SERIAL_H
#define SAIDA_SERIAL_H

#include <Arduino.h>
#include "config.h"

class SaidaUart : public Print {
public:
  SaidaUart(volatile uint8_t *ucsra, volatile uint8_t *udr) : ucsra_(ucsra), udr_(udr) {}
  size_t write(uint8_t c) override;
  using Print::write;

private:
  volatile uint8_t *const ucsra_;
  volatile uint8_t *const udr_;
};

extern SaidaUart SaidaUsb;  // UART0 (Serial, USB)
#if USAR_BLUETOOTH
extern SaidaUart SaidaBt;   // UART1 (Serial1, Bluetooth)
#endif

#endif  // SAIDA_SERIAL_H
