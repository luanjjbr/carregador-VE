// ============================================================================
// tarefas.h — Tasks FreeRTOS: leitura, controle e comunicação.
// ============================================================================
#ifndef TAREFAS_H
#define TAREFAS_H

#include <stdint.h>

enum IdTarefa : uint8_t { TAREFA_LEITURA = 0, TAREFA_CONTROLE, TAREFA_COMUNICACAO, TOTAL_TAREFAS };

bool tarefas_criar();                       // false se faltou heap
uint16_t tarefas_stack_livre(IdTarefa id);  // uxTaskGetStackHighWaterMark (bytes no AVR)
uint16_t tarefas_stack_total(IdTarefa id);

#endif // TAREFAS_H
