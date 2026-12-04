// ============================================================================
// comandos.h — Comandos no Serial (USB) e no Serial1 (Bluetooth), encoder e
// relato de eventos. Usado só pela task de comunicação.
//   SET_I=xx  -> corrente da estação, 6-63 A (grava na EEPROM)
//   STATUS    -> medições, estado, saídas e folga das stacks
// ============================================================================
#ifndef COMANDOS_H
#define COMANDOS_H

#include <Arduino.h>

void comandos_anunciar(Print &saida);   // texto de ajuda (também no setup)
void comandos_iniciar();
void comandos_atender_portas();
void comandos_atender_encoder(uint32_t agora_ms);
void comandos_relatar_eventos();        // mudança de estado/relé/falha

#endif // COMANDOS_H
