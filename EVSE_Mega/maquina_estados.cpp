// ============================================================================
// maquina_estados.cpp — Máquina de estados do EVSE (lógica pura).
//
// A  (+12 V)      : CP +12 V contínuo, relé aberto.
// B  (+9 V)       : PWM com I_efetiva = min(I_evse, I_cabo) se o PP é válido;
//                   senão +12 V contínuo (B1). Relé aberto.
// C/D (+6/+3 V)   : relé fecha só com PWM ativo, C/D confirmado, rede OK,
//                   +14 V OK e PP válido. Sair de C/D abre o relé no mesmo passo.
// E/F/inválido/diodo/sobrecorrente : FALHA -> relé aberto e CP em -12 V,
//                   rearme em A após TEMPO_FALHA_MS.
// Sobrecorrente/diodo: até LIMITE_REARMES_AUTOMATICOS rearmes; na seguinte a
//                   falha trava até maquina_rearmar_manual(). Estado A
//                   confirmado (veículo desconectado) zera o contador.
// ============================================================================
#include "maquina_estados.h"
#include "config.h"

// Grupos de contagem: C e D contam juntos para o relé não piscar entre eles.
static uint8_t grupo_cp(EstadoCP cp) {
  return (cp == CP_D) ? (uint8_t)CP_C : (uint8_t)cp;
}

static bool pede_carga(EstadoCP cp) {
  return (cp == CP_C) || (cp == CP_D);
}

static bool veiculo_presente(EstadoCP cp) {
  return (cp == CP_B) || pede_carga(cp);
}

static void saida_segura(SaidasMaquina *s, ModoCP modo) {
  s->modo = modo;
  s->duty = 0.0f;
  s->i_efetiva = 0.0f;
  s->rele = false;
}

void maquina_iniciar(MaquinaEstados *m) {
  m->estado = EVSE_A;
  m->motivo = FALHA_NENHUMA;
  saida_segura(&m->saida, MODO_CP_MAIS_12V);
  m->grupo_anterior = (uint8_t)CP_A;
  m->repeticoes = 0;
  m->repeticoes_diodo = 0;
  m->sobrecorrente = false;
  m->t_falha_ms = 0;
  m->t_sobrecorrente_ms = 0;
  m->t_reducao_ms = 0;
  m->falhas_graves = 0;
  m->travada = false;
}

static bool falha_grave(MotivoFalha motivo) {
  return (motivo == FALHA_SOBRECORRENTE) || (motivo == FALHA_DIODO);
}

void maquina_forcar_falha(MaquinaEstados *m, MotivoFalha motivo, uint32_t agora_ms) {
  if (m->travada) {  // já travada: mantém o motivo original e a saída segura
    saida_segura(&m->saida, MODO_CP_MENOS_12V);
    return;
  }
  if (falha_grave(motivo)) {
    if (m->falhas_graves < 255u) m->falhas_graves++;
    m->travada = m->falhas_graves > LIMITE_REARMES_AUTOMATICOS;
  }
  m->estado = EVSE_FALHA;
  m->motivo = motivo;
  m->t_falha_ms = agora_ms;
  m->repeticoes = 0;
  m->repeticoes_diodo = 0;
  m->sobrecorrente = false;
  saida_segura(&m->saida, MODO_CP_MENOS_12V);
}

static void tratar_falha(MaquinaEstados *m, uint32_t agora_ms) {
  if (m->travada || (uint32_t)(agora_ms - m->t_falha_ms) < TEMPO_FALHA_MS) {
    saida_segura(&m->saida, MODO_CP_MENOS_12V);
    return;
  }
  // Rearme automático: volta a A com CP em +12 V, mas guarda o contador.
  const uint8_t graves = m->falhas_graves;
  maquina_iniciar(m);
  m->falhas_graves = graves;
}

bool maquina_rearmar_manual(MaquinaEstados *m) {
  const bool estava_em_falha = (m->estado == EVSE_FALHA);
  if (estava_em_falha) {
    maquina_iniciar(m);
  } else {
    m->falhas_graves = 0;
  }
  return estava_em_falha;
}

static void atualizar_contagem(MaquinaEstados *m, EstadoCP cp) {
  const uint8_t grupo = grupo_cp(cp);
  if (grupo != m->grupo_anterior) {
    m->grupo_anterior = grupo;
    m->repeticoes = 1;
    return;
  }
  if (m->repeticoes < 255u) m->repeticoes++;
}

static MotivoFalha falha_por_cp(MaquinaEstados *m, const EntradasMaquina *e) {
  const bool diodo_ausente = (e->modo_na_medicao == MODO_CP_PWM) &&
                             veiculo_presente(e->cp) &&
                             !iec_patamar_negativo_ok(e->cp_v_min);
  m->repeticoes_diodo = diodo_ausente ? (uint8_t)(m->repeticoes_diodo + 1u) : 0u;
  if (m->repeticoes_diodo >= CONFIRMACOES_CP) return FALHA_DIODO;

  if (m->repeticoes < CONFIRMACOES_CP) return FALHA_NENHUMA;
  if (e->cp == CP_E)        return FALHA_CP_E;
  if (e->cp == CP_F)        return FALHA_CP_F;
  if (e->cp == CP_INVALIDO) return FALHA_CP_INVALIDO;
  return FALHA_NENHUMA;
}

// Usa a saída do passo anterior: é o que o veículo estava vendo.
static bool sobrecorrente_estourou(MaquinaEstados *m, const EntradasMaquina *e) {
  const bool em_adaptacao =
      (uint32_t)(e->agora_ms - m->t_reducao_ms) < TEMPO_ADAPTACAO_VE_MS;
  const float limite = m->saida.i_efetiva * MARGEM_SOBRECORRENTE;
  if (!m->saida.rele || em_adaptacao || (e->i_fase <= limite)) {
    m->sobrecorrente = false;
    return false;
  }
  if (!m->sobrecorrente) {
    m->sobrecorrente = true;
    m->t_sobrecorrente_ms = e->agora_ms;
    return false;
  }
  return (uint32_t)(e->agora_ms - m->t_sobrecorrente_ms) >= TEMPO_SOBRECORRENTE_MS;
}

static EstadoEvse estado_por_cp(EstadoCP cp, EstadoEvse atual) {
  if (cp == CP_A) return EVSE_A;
  if (cp == CP_B) return EVSE_B;
  if (pede_carga(cp)) return EVSE_C;
  return atual;  // E/F/inválido ainda não confirmado: mantém (o relé abre abaixo)
}

static void calcular_saidas(MaquinaEstados *m, const EntradasMaquina *e) {
  const bool pp_ok = e->i_cabo > 0.0f;
  float i_ef = 0.0f;
  if (pp_ok) i_ef = (e->i_evse < e->i_cabo) ? e->i_evse : e->i_cabo;
  const float duty = iec_duty_por_corrente(i_ef);

  m->estado = estado_por_cp(e->cp, m->estado);
  const bool pwm = (m->estado == EVSE_B || m->estado == EVSE_C) && (duty > 0.0f);

  const bool rele = (m->estado == EVSE_C) && pede_carga(e->cp) &&
                    (m->repeticoes >= CONFIRMACOES_CP) &&
                    (e->modo_na_medicao == MODO_CP_PWM) && pwm && pp_ok &&
                    e->rede_ok && e->fonte_ok;

  if (!pwm || i_ef < m->saida.i_efetiva) m->t_reducao_ms = e->agora_ms;
  m->saida.modo = pwm ? MODO_CP_PWM : MODO_CP_MAIS_12V;
  m->saida.duty = pwm ? duty : 0.0f;
  m->saida.i_efetiva = pwm ? i_ef : 0.0f;
  m->saida.rele = rele;
}

void maquina_passo(MaquinaEstados *m, const EntradasMaquina *e) {
  if (m->estado == EVSE_FALHA) {
    tratar_falha(m, e->agora_ms);
    return;
  }
  // Medição que cruzou uma troca de saída, ou feita com o CP em -12 V
  // (logo após o rearme): não representa o veículo. Mantém as saídas.
  if (!e->cp_valido || e->modo_na_medicao == MODO_CP_MENOS_12V) return;

  atualizar_contagem(m, e->cp);
  if (e->cp == CP_A && m->repeticoes >= CONFIRMACOES_CP) m->falhas_graves = 0;
  const MotivoFalha falha = falha_por_cp(m, e);
  if (falha != FALHA_NENHUMA) {
    maquina_forcar_falha(m, falha, e->agora_ms);
    return;
  }
  if (sobrecorrente_estourou(m, e)) {
    maquina_forcar_falha(m, FALHA_SOBRECORRENTE, e->agora_ms);
    return;
  }
  calcular_saidas(m, e);
}
