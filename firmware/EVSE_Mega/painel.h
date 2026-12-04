// ============================================================================
// painel.h — Dados compartilhados entre as tasks, protegidos por mutex.
// Toda leitura/escrita copia a estrutura inteira dentro do mutex.
// ============================================================================
#ifndef PAINEL_H
#define PAINEL_H

#include <stdint.h>
#include "medicoes.h"
#include "maquina_estados.h"

struct EstadoControle {
  EstadoEvse estado;
  MotivoFalha motivo;
  SaidasMaquina saida;
  bool travada;          // falha travada: precisa de rearme manual
};

bool painel_iniciar(float i_evse_inicial);  // false se o mutex não foi criado

void painel_publicar_medicoes(const Medicoes *m);
void painel_ler_medicoes(Medicoes *m);

void painel_publicar_controle(const EstadoControle *c);
void painel_ler_controle(EstadoControle *c);

void painel_definir_i_evse(float corrente_a);
float painel_i_evse();

// Pedido de rearme manual (comunicação -> controle).
void painel_pedir_rearme();
bool painel_consumir_pedido_rearme();  // true uma vez por pedido

#endif // PAINEL_H
