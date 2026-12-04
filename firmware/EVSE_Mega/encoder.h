// ============================================================================
// encoder.h — Encoder PEC11R (24 pulsos/24 detents) com botão.
// CLK (D10/PCINT4) por interrupção; DT (D9) lido na ISR; SW (D8) por polling.
// ============================================================================
#ifndef ENCODER_H
#define ENCODER_H

#include <stdint.h>

void encoder_iniciar();

// Passos acumulados desde a última chamada (sinal = sentido), já zerados.
int8_t encoder_ler_passos();

// true uma vez por toque (borda de descida estável por >= 30 ms).
bool encoder_botao_pressionado(uint32_t agora_ms);

// true uma vez quando o botão fica pressionado por >= tempo_ms (chamar
// logo depois de encoder_botao_pressionado, que atualiza o estado do botão).
bool encoder_botao_segurado(uint32_t agora_ms, uint32_t tempo_ms);

#endif // ENCODER_H
