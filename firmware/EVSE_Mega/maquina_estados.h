// ============================================================================
// maquina_estados.h — Máquina de estados do EVSE (IEC 61851-1, modo 3).
// Lógica pura: recebe medições e o tempo, devolve o comando do CP e do relé.
// Não acessa hardware nem FreeRTOS (testada no PC em teste_nativo/).
// ============================================================================
#ifndef MAQUINA_ESTADOS_H
#define MAQUINA_ESTADOS_H

#include <stdint.h>
#include "iec61851.h"

enum ModoCP : uint8_t {
  MODO_CP_MAIS_12V = 0,  // +12 V contínuo (A, ou B sem corrente disponível)
  MODO_CP_PWM,           // 1 kHz com o duty da corrente efetiva
  MODO_CP_MENOS_12V      // -12 V contínuo (falha / EVSE indisponível)
};

enum EstadoEvse : uint8_t { EVSE_A = 0, EVSE_B, EVSE_C, EVSE_FALHA };

enum MotivoFalha : uint8_t {
  FALHA_NENHUMA = 0,
  FALHA_CP_E,            // 0 V no CP (curto CP-PE)
  FALHA_CP_F,            // -12 V lido com a saída em +12 V/PWM
  FALHA_CP_INVALIDO,     // patamar alto fora de todas as faixas
  FALHA_DIODO,           // patamar baixo != -12 V com PWM (diodo do VE ausente)
  FALHA_SOBRECORRENTE,   // corrente acima da informada por > TEMPO_SOBRECORRENTE_MS
  FALHA_LEITURA_PARADA   // task de leitura sem publicar
};

struct EntradasMaquina {
  EstadoCP cp;             // patamar alto classificado
  float cp_v_min;          // patamar baixo (V)
  bool cp_valido;          // a saída do CP não mudou durante a amostragem
  ModoCP modo_na_medicao;  // saída do CP enquanto o CP foi amostrado
  float i_cabo;            // PP: 0 sem cabo, -1 inválido, senão A
  float i_evse;            // corrente configurada da estação (A)
  float i_fase;            // corrente RMS medida (A)
  bool rede_ok;
  bool fonte_ok;
  uint32_t agora_ms;
};

struct SaidasMaquina {
  ModoCP modo;
  float duty;              // % (só vale em MODO_CP_PWM)
  float i_efetiva;         // min(I_evse, I_cabo)
  bool rele;
};

struct MaquinaEstados {
  EstadoEvse estado;
  MotivoFalha motivo;
  SaidasMaquina saida;
  uint8_t grupo_anterior;
  uint8_t repeticoes;
  uint8_t repeticoes_diodo;
  bool sobrecorrente;
  uint32_t t_falha_ms;
  uint32_t t_sobrecorrente_ms;
  uint32_t t_reducao_ms;   // última redução da corrente informada
  uint8_t falhas_graves;   // sobrecorrente/diodo desde a última desconexão
  bool travada;            // falha grave acima do limite: só rearme manual
};

void maquina_iniciar(MaquinaEstados *m);
void maquina_passo(MaquinaEstados *m, const EntradasMaquina *e);
void maquina_forcar_falha(MaquinaEstados *m, MotivoFalha motivo, uint32_t agora_ms);

// Rearme manual (botão 3 s ou REARMAR): sai da falha (travada ou não) para A
// e zera o contador de falhas graves. Retorna false se não estava em falha.
bool maquina_rearmar_manual(MaquinaEstados *m);

#endif // MAQUINA_ESTADOS_H
