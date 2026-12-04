// ============================================================================
// tarefas.cpp — Tasks FreeRTOS.
//
// Prioridades: controle (3) > leitura (2) > comunicação (1).
// - leitura: RMS da rede (~33 ms), PP/+14 V e, por último, o CP (~1,2 ms);
//   publica no painel e acorda o controle por task notification (~50 ms/ciclo).
// - controle: máquina de estados a cada medição nova; sem medição em
//   TIMEOUT_LEITURA_MS -> falha (relé aberto, CP em -12 V).
// - comunicação: única task que usa Serial e Serial1 (dispensa mutex da serial).
// ============================================================================
#include <Arduino.h>
#include <Arduino_FreeRTOS.h>
#include <task.h>
#include "tarefas.h"
#include "painel.h"
#include "medicoes.h"
#include "cp_pwm.h"
#include "comandos.h"
#include "config.h"

// Stacks em bytes (StackType_t = uint8_t no port AVR). Folga conferida no
// STATUS por uxTaskGetStackHighWaterMark.
// Comunicação 320 -> 512 (simulação 2026-12-03): no SimulIDE, com 320 a task
// parava no meio da 1ª linha de evento, embora o STATUS indique ~200 bytes
// livres; com 512 (e 768) roda normal. Causa raiz não isolada (ver
// simulacao/EVSE/GUIA_SIMULACAO_EVSE.md). Sobra RAM (~7,3 KB livres).
static const uint16_t STACK_TAREFA[TOTAL_TAREFAS] = {256, 256, 512};
static TaskHandle_t handle_tarefa[TOTAL_TAREFAS] = {NULL, NULL, NULL};

static void tarefa_leitura(void *parametro) {
  (void)parametro;
  static Medicoes med;  // estático: fora da stack
  painel_ler_medicoes(&med);  // herda a calibração do Vref feita no setup()
  for (;;) {
    medicoes_ler_rede(&med);
    medicoes_ler_auxiliares(&med);
    medicoes_ler_cp(&med);      // por último: a mais nova ao publicar
    med.sequencia++;
    painel_publicar_medicoes(&med);
    xTaskNotifyGive(handle_tarefa[TAREFA_CONTROLE]);
    vTaskDelay(1);              // libera a comunicação (1 tick ~16 ms)
  }
}

static void preencher_entradas(EntradasMaquina *e, const Medicoes *med) {
  e->cp = med->cp;
  e->cp_v_min = med->cp_v_min;
  e->cp_valido = med->cp_valido;
  e->modo_na_medicao = med->modo_cp;
  e->i_cabo = med->i_cabo;
  e->i_evse = painel_i_evse();
  e->i_fase = med->i_fase;
  e->rede_ok = med->rede_ok;
  e->fonte_ok = med->fonte_ok;
  e->agora_ms = millis();
}

// Ao abrir: relé primeiro, depois o CP. Ao fechar: CP primeiro, depois o relé.
static void aplicar_saidas(const SaidasMaquina *s) {
  if (!s->rele) rele_definir(false);
  cp_pwm_aplicar(s->modo, s->duty);
  if (s->rele) rele_definir(true);
}

static void tarefa_controle(void *parametro) {
  (void)parametro;
  static MaquinaEstados maquina;
  static Medicoes med;
  static EntradasMaquina entradas;
  static EstadoControle publicado;
  maquina_iniciar(&maquina);
  for (;;) {
    const uint32_t chegou = ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(TIMEOUT_LEITURA_MS));
    if (painel_consumir_pedido_rearme()) maquina_rearmar_manual(&maquina);
    if (chegou == 0u) {
      maquina_forcar_falha(&maquina, FALHA_LEITURA_PARADA, millis());
    } else {
      painel_ler_medicoes(&med);
      preencher_entradas(&entradas, &med);
      maquina_passo(&maquina, &entradas);
    }
    aplicar_saidas(&maquina.saida);
    publicado.estado = maquina.estado;
    publicado.motivo = maquina.motivo;
    publicado.saida = maquina.saida;
    publicado.travada = maquina.travada;
    painel_publicar_controle(&publicado);
  }
}

static void tarefa_comunicacao(void *parametro) {
  (void)parametro;
  comandos_iniciar();
  for (;;) {
    comandos_atender_portas();
    comandos_atender_encoder(millis());
    comandos_relatar_eventos();
    vTaskDelay(1);
  }
}

bool tarefas_criar() {
  TaskFunction_t funcoes[TOTAL_TAREFAS] = {tarefa_leitura, tarefa_controle, tarefa_comunicacao};
  const char *nomes[TOTAL_TAREFAS] = {"Leitura", "Controle", "Comunic"};
  const UBaseType_t prioridades[TOTAL_TAREFAS] = {2, 3, 1};
  for (uint8_t i = 0; i < TOTAL_TAREFAS; i++) {
    const BaseType_t ok = xTaskCreate(funcoes[i], nomes[i], STACK_TAREFA[i], NULL,
                                      prioridades[i], &handle_tarefa[i]);
    if (ok != pdPASS) return false;
  }
  return true;
}

uint16_t tarefas_stack_livre(IdTarefa id) {
  if (id >= TOTAL_TAREFAS || handle_tarefa[id] == NULL) return 0;
  return (uint16_t)uxTaskGetStackHighWaterMark(handle_tarefa[id]);
}

uint16_t tarefas_stack_total(IdTarefa id) {
  return (id < TOTAL_TAREFAS) ? STACK_TAREFA[id] : 0;
}
