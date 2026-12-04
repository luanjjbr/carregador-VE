// ============================================================================
// teste_logica.cpp — Teste nativo (PC) da lógica pura do EVSE_Mega.
// Não é compilado pelo Arduino (fora de src/). Build:
//   g++ -std=c++11 -Wall -Wextra -I.. teste_logica.cpp ../maquina_estados.cpp
//       ../iec61851.cpp ../conversoes.cpp ../interpretador_comandos.cpp -o teste
// ============================================================================
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "maquina_estados.h"
#include "iec61851.h"
#include "conversoes.h"
#include "interpretador_comandos.h"
#include "config.h"

static int falhas = 0;
static int verificacoes = 0;

#define VERIFICA(cond) do { verificacoes++; if (!(cond)) { falhas++; \
  printf("FALHOU %s:%d  %s\n", __FILE__, __LINE__, #cond); } } while (0)

static bool perto(float a, float b, float tol) { return fabsf(a - b) <= tol; }

// --- Simulação de medições ------------------------------------------------
static EntradasMaquina base(uint32_t t) {
  EntradasMaquina e;
  e.cp = CP_A; e.cp_v_min = 12.0f; e.cp_valido = true;
  e.modo_na_medicao = MODO_CP_MAIS_12V; e.i_cabo = 32.0f; e.i_evse = 16.0f;
  e.i_fase = 0.0f; e.rede_ok = true; e.fonte_ok = true; e.agora_ms = t;
  return e;
}

// Um passo "realista": a medição foi feita com a saída atual da máquina.
static void passo(MaquinaEstados *m, EntradasMaquina e) {
  e.modo_na_medicao = m->saida.modo;
  if (m->saida.modo == MODO_CP_PWM && e.cp != CP_A && e.cp_v_min > 0.0f) e.cp_v_min = -12.0f;
  maquina_passo(m, &e);
}

static void ate_carregando(MaquinaEstados *m, uint32_t *t) {
  maquina_iniciar(m);
  EntradasMaquina e = base(*t);
  passo(m, e);
  e.cp = CP_B; e.agora_ms = (*t += 50); passo(m, e);
  e.cp = CP_B; e.agora_ms = (*t += 50); passo(m, e);
  e.cp = CP_C; e.agora_ms = (*t += 50); passo(m, e);
  e.cp = CP_C; e.agora_ms = (*t += 50); passo(m, e);
}

static void teste_fluxo_normal() {
  MaquinaEstados m; uint32_t t = 0;
  maquina_iniciar(&m);
  VERIFICA(m.saida.modo == MODO_CP_MAIS_12V && !m.saida.rele);

  EntradasMaquina e = base(t);
  e.cp = CP_B; e.agora_ms = (t += 50); passo(&m, e);
  VERIFICA(m.estado == EVSE_B && m.saida.modo == MODO_CP_PWM);
  VERIFICA(perto(m.saida.i_efetiva, 16.0f, 0.01f));
  VERIFICA(perto(m.saida.duty, 26.67f, 0.01f));
  VERIFICA(!m.saida.rele);

  e.cp = CP_C; e.agora_ms = (t += 50); passo(&m, e);
  VERIFICA(m.estado == EVSE_C && !m.saida.rele);  // 1ª leitura de C: ainda não fecha
  e.agora_ms = (t += 50); passo(&m, e);
  VERIFICA(m.saida.rele);                          // C confirmado

  e.cp = CP_D; e.agora_ms = (t += 50); passo(&m, e);
  VERIFICA(m.saida.rele);                          // C <-> D não abre o relé

  e.cp = CP_B; e.agora_ms = (t += 50); passo(&m, e);
  VERIFICA(!m.saida.rele && m.estado == EVSE_B);   // abre no mesmo passo (<= 100 ms)
  VERIFICA(m.saida.modo == MODO_CP_PWM);

  e.cp = CP_A; e.agora_ms = (t += 50); passo(&m, e);
  VERIFICA(m.estado == EVSE_A && m.saida.modo == MODO_CP_MAIS_12V && !m.saida.rele);
}

static void teste_corrente_efetiva_e_pp() {
  MaquinaEstados m; uint32_t t = 0;
  maquina_iniciar(&m);
  EntradasMaquina e = base(t);
  e.cp = CP_B; e.i_evse = 32.0f; e.i_cabo = 13.0f; e.agora_ms = (t += 50); passo(&m, e);
  VERIFICA(perto(m.saida.i_efetiva, 13.0f, 0.01f));   // limitado pelo cabo

  e.i_cabo = 0.0f; e.agora_ms = (t += 50); passo(&m, e);  // sem cabo: B1 (+12 V)
  VERIFICA(m.saida.modo == MODO_CP_MAIS_12V && !m.saida.rele);

  e.i_cabo = -1.0f; e.cp = CP_C; e.agora_ms = (t += 50); passo(&m, e);
  e.agora_ms = (t += 50); passo(&m, e);
  VERIFICA(!m.saida.rele);                             // PP inválido: nunca fecha
}

static void teste_rede_e_fonte() {
  MaquinaEstados m; uint32_t t = 0;
  ate_carregando(&m, &t);
  VERIFICA(m.saida.rele);
  EntradasMaquina e = base(t); e.cp = CP_C;
  e.rede_ok = false; e.agora_ms = (t += 50); passo(&m, e);
  VERIFICA(!m.saida.rele && m.estado == EVSE_C);
  e.rede_ok = true; e.fonte_ok = false; e.agora_ms = (t += 50); passo(&m, e);
  VERIFICA(!m.saida.rele);
  e.fonte_ok = true; e.agora_ms = (t += 50); passo(&m, e);
  VERIFICA(m.saida.rele);
}

static void teste_falhas_cp_e_rearme() {
  MaquinaEstados m; uint32_t t = 0;
  ate_carregando(&m, &t);
  EntradasMaquina e = base(t); e.cp = CP_E;
  e.agora_ms = (t += 50); passo(&m, e);
  VERIFICA(!m.saida.rele && m.estado != EVSE_FALHA);   // 1ª leitura: abre, não confirma
  e.agora_ms = (t += 50); passo(&m, e);
  VERIFICA(m.estado == EVSE_FALHA && m.motivo == FALHA_CP_E);
  VERIFICA(m.saida.modo == MODO_CP_MENOS_12V && !m.saida.rele);

  // Em falha, a leitura vê -12 V (F): fica em falha até o tempo acabar.
  e.cp = CP_F; e.agora_ms = (t += TEMPO_FALHA_MS - 100); passo(&m, e);
  VERIFICA(m.estado == EVSE_FALHA);
  e.agora_ms = (t += 200); passo(&m, e);
  VERIFICA(m.estado == EVSE_A && m.saida.modo == MODO_CP_MAIS_12V);

  // Leitura atrasada, feita ainda com -12 V: ignorada (não refaz a falha).
  e.cp = CP_F; e.modo_na_medicao = MODO_CP_MENOS_12V; e.agora_ms = (t += 50);
  maquina_passo(&m, &e); maquina_passo(&m, &e);
  VERIFICA(m.estado == EVSE_A);

  // F com saída em +12 V, confirmado: falha.
  e = base(t); e.cp = CP_F;
  e.agora_ms = (t += 50); passo(&m, e); e.agora_ms = (t += 50); passo(&m, e);
  VERIFICA(m.estado == EVSE_FALHA && m.motivo == FALHA_CP_F);

  maquina_iniciar(&m);
  e = base(t); e.cp = CP_INVALIDO;
  e.agora_ms = (t += 50); passo(&m, e); e.agora_ms = (t += 50); passo(&m, e);
  VERIFICA(m.estado == EVSE_FALHA && m.motivo == FALHA_CP_INVALIDO);
}

static void teste_diodo() {
  MaquinaEstados m; uint32_t t = 0;
  maquina_iniciar(&m);
  EntradasMaquina e = base(t); e.cp = CP_B;
  e.agora_ms = (t += 50); passo(&m, e);              // liga o PWM
  e.modo_na_medicao = MODO_CP_PWM; e.cp_v_min = -8.8f;  // sem diodo
  e.agora_ms = (t += 50); maquina_passo(&m, &e);
  VERIFICA(m.estado == EVSE_B);
  e.agora_ms = (t += 50); maquina_passo(&m, &e);
  VERIFICA(m.estado == EVSE_FALHA && m.motivo == FALHA_DIODO);
}

static void teste_medicao_invalida() {
  MaquinaEstados m; uint32_t t = 0;
  ate_carregando(&m, &t);
  EntradasMaquina e = base(t); e.cp = CP_E; e.cp_valido = false;
  e.modo_na_medicao = MODO_CP_PWM;
  e.agora_ms = (t += 50); maquina_passo(&m, &e); maquina_passo(&m, &e);
  VERIFICA(m.saida.rele && m.estado == EVSE_C);      // descartada
}

static void teste_sobrecorrente() {
  MaquinaEstados m; uint32_t t = 0;
  ate_carregando(&m, &t);
  EntradasMaquina e = base(t); e.cp = CP_C;
  t += TEMPO_ADAPTACAO_VE_MS;                         // passa a janela de adaptação
  e.i_fase = 16.0f * 1.05f; e.agora_ms = t; passo(&m, e);
  e.agora_ms = (t += 3000); passo(&m, e);
  VERIFICA(m.saida.rele);                             // dentro da margem de 10 %
  e.i_fase = 20.0f;
  uint32_t inicio = t + 50;
  while (m.estado != EVSE_FALHA && t < inicio + 5000) { e.agora_ms = (t += 50); passo(&m, e); }
  VERIFICA(m.motivo == FALHA_SOBRECORRENTE);
  VERIFICA(t - inicio <= 3000);                       // abre em <= 3 s
  printf("  sobrecorrente abriu em %lu ms\n", (unsigned long)(t - inicio));

  // Redução de I_evse: o VE tem 5 s para se adaptar.
  ate_carregando(&m, &t);
  e = base(t); e.cp = CP_C; e.i_fase = 16.0f;
  e.agora_ms = (t += TEMPO_ADAPTACAO_VE_MS); passo(&m, e);
  e.i_evse = 10.0f; e.agora_ms = (t += 50); passo(&m, e);
  uint32_t reducao = t;
  while (m.estado != EVSE_FALHA && t < reducao + 20000) { e.agora_ms = (t += 50); passo(&m, e); }
  VERIFICA(m.motivo == FALHA_SOBRECORRENTE);
  VERIFICA(t - reducao >= TEMPO_ADAPTACAO_VE_MS);
}

// Leva ao carregamento a partir de A SEM maquina_iniciar (guarda o contador).
static void reconectar_e_carregar(MaquinaEstados *m, uint32_t *t) {
  EntradasMaquina e = base(*t);
  e.cp = CP_B; e.agora_ms = (*t += 50); passo(m, e);
  e.agora_ms = (*t += 50); passo(m, e);
  e.cp = CP_C; e.agora_ms = (*t += 50); passo(m, e);
  e.agora_ms = (*t += 50); passo(m, e);
}

static void provocar_sobrecorrente(MaquinaEstados *m, uint32_t *t) {
  EntradasMaquina e = base(*t); e.cp = CP_C; e.i_fase = 30.0f;
  *t += TEMPO_ADAPTACAO_VE_MS;
  const uint32_t limite = *t + 10000;
  while (m->estado != EVSE_FALHA && *t < limite) { e.agora_ms = (*t += 50); passo(m, e); }
}

// Passa o tempo de falha; com o VE ainda conectado a leitura seria F (-12 V).
static void esperar_rearme(MaquinaEstados *m, uint32_t *t) {
  EntradasMaquina e = base(*t); e.cp = CP_F;
  e.agora_ms = (*t += TEMPO_FALHA_MS + 50); passo(m, e);
}

static void teste_rearme_limitado() {
  MaquinaEstados m; uint32_t t = 0;
  ate_carregando(&m, &t);
  for (uint8_t i = 1; i <= LIMITE_REARMES_AUTOMATICOS; i++) {
    provocar_sobrecorrente(&m, &t);
    VERIFICA(m.estado == EVSE_FALHA && m.motivo == FALHA_SOBRECORRENTE && !m.travada);
    VERIFICA(m.falhas_graves == i);
    esperar_rearme(&m, &t);
    VERIFICA(m.estado == EVSE_A && m.falhas_graves == i);   // rearme automático
    reconectar_e_carregar(&m, &t);
    VERIFICA(m.saida.rele);
  }
  provocar_sobrecorrente(&m, &t);                            // 4ª: trava
  VERIFICA(m.estado == EVSE_FALHA && m.travada);
  esperar_rearme(&m, &t);
  t += 60000; esperar_rearme(&m, &t);
  VERIFICA(m.estado == EVSE_FALHA && m.travada && !m.saida.rele);
  VERIFICA(m.saida.modo == MODO_CP_MENOS_12V);

  // Leitura parada enquanto travada: continua travada e com o motivo original.
  maquina_forcar_falha(&m, FALHA_LEITURA_PARADA, t);
  VERIFICA(m.travada && m.motivo == FALHA_SOBRECORRENTE);

  VERIFICA(maquina_rearmar_manual(&m));                      // botão 3 s / REARMAR
  VERIFICA(m.estado == EVSE_A && !m.travada && m.falhas_graves == 0);
  VERIFICA(m.saida.modo == MODO_CP_MAIS_12V);
}

static void teste_falhas_leves_nao_travam() {
  MaquinaEstados m; uint32_t t = 0;
  maquina_iniciar(&m);
  for (int i = 0; i < 6; i++) {
    EntradasMaquina e = base(t); e.cp = CP_E;
    e.agora_ms = (t += 50); passo(&m, e); e.agora_ms = (t += 50); passo(&m, e);
    VERIFICA(m.estado == EVSE_FALHA && m.motivo == FALHA_CP_E && !m.travada);
    esperar_rearme(&m, &t);
    VERIFICA(m.estado == EVSE_A);
  }
  VERIFICA(m.falhas_graves == 0);
}

static void teste_desconexao_zera_contador() {
  MaquinaEstados m; uint32_t t = 0;
  ate_carregando(&m, &t);
  provocar_sobrecorrente(&m, &t);
  esperar_rearme(&m, &t);
  VERIFICA(m.falhas_graves == 1);
  EntradasMaquina e = base(t); e.cp = CP_A;                  // VE desconectado
  e.agora_ms = (t += 50); passo(&m, e); e.agora_ms = (t += 50); passo(&m, e);
  VERIFICA(m.falhas_graves == 0);

  // Diodo ausente também conta como falha grave.
  e = base(t); e.cp = CP_B; e.agora_ms = (t += 50); passo(&m, e);
  e.modo_na_medicao = MODO_CP_PWM; e.cp_v_min = -8.8f;
  e.agora_ms = (t += 50); maquina_passo(&m, &e); e.agora_ms = (t += 50); maquina_passo(&m, &e);
  VERIFICA(m.motivo == FALHA_DIODO && m.falhas_graves == 1);

  // Rearme manual fora de falha só zera o contador.
  maquina_iniciar(&m); m.falhas_graves = 2;
  VERIFICA(!maquina_rearmar_manual(&m) && m.falhas_graves == 0);
}

static void teste_iec_e_conversoes() {
  VERIFICA(perto(iec_duty_por_corrente(6.0f), 10.0f, 0.01f));
  VERIFICA(perto(iec_duty_por_corrente(51.0f), 85.0f, 0.01f));
  VERIFICA(perto(iec_duty_por_corrente(63.0f), 89.2f, 0.01f));
  VERIFICA(iec_duty_por_corrente(5.9f) == 0.0f);
  VERIFICA(iec_ocr_por_duty(10.0f, TIMER1_TOP) == 1599);
  VERIFICA(iec_ocr_por_duty(100.0f, TIMER1_TOP) == TIMER1_TOP);
  VERIFICA(iec_classificar_cp(12.2f) == CP_A && iec_classificar_cp(9.0f) == CP_B);
  VERIFICA(iec_classificar_cp(6.0f) == CP_C && iec_classificar_cp(3.0f) == CP_D);
  VERIFICA(iec_classificar_cp(0.3f) == CP_E && iec_classificar_cp(-12.0f) == CP_F);
  VERIFICA(iec_classificar_cp(10.5f) == CP_INVALIDO);
  // PP: 1,5k -> 781; 680 R -> 605; 220 R -> 326; 100 R -> 179 (raw esperado)
  VERIFICA(iec_corrente_cabo_pp(781) == 13.0f && iec_corrente_cabo_pp(605) == 20.0f);
  VERIFICA(iec_corrente_cabo_pp(326) == 32.0f && iec_corrente_cabo_pp(179) == 63.0f);
  VERIFICA(iec_corrente_cabo_pp(1023) == 0.0f && iec_corrente_cabo_pp(700) == -1.0f);
  bool ok = false;
  const float k = conv_volts_por_contagem(510.0f, &ok);
  VERIFICA(ok && perto(k * 1023.0f, 5.005f, 0.01f));
  conv_volts_por_contagem(100.0f, &ok);
  VERIFICA(!ok);
  // CP em 6 V: ADC_VA = 2,5 + 0,206 x 6 = 3,736 V (o código antigo dava 8,97 V = B)
  const float knom = 5.0f / 1023.0f;
  VERIFICA(perto(conv_tensao_cp(3.736f / knom, 2.5f / knom, knom), 6.0f, 0.05f));
}

static Comando cmd(const char *s) { return comando_interpretar(s); }

static void teste_comandos() {
  VERIFICA(cmd("STATUS").tipo == CMD_STATUS && cmd("  status ").tipo == CMD_STATUS);
  VERIFICA(cmd("SET_I=16").tipo == CMD_SET_I && cmd("SET_I=16").valor == 16);
  VERIFICA(cmd("set_i = 63").tipo == CMD_SET_I && cmd("set_i = 63").valor == 63);
  VERIFICA(cmd("SET_I=5").tipo == CMD_SET_I_FORA_FAIXA);
  VERIFICA(cmd("SET_I=64").tipo == CMD_SET_I_FORA_FAIXA);
  VERIFICA(cmd("SET_I=").tipo == CMD_DESCONHECIDO && cmd("SET_I=1a").tipo == CMD_DESCONHECIDO);
  VERIFICA(cmd("SET_I=1000").tipo == CMD_DESCONHECIDO && cmd("STATUSX").tipo == CMD_DESCONHECIDO);
  VERIFICA(cmd("").tipo == CMD_NENHUM);
  VERIFICA(cmd("REARMAR").tipo == CMD_REARMAR && cmd(" rearmar ").tipo == CMD_REARMAR);
  VERIFICA(cmd("REARMARX").tipo == CMD_DESCONHECIDO);

  BufferLinha b; linha_iniciar(&b);
  const char *entrada = "SET_I=20\r\n";
  bool terminou = false;
  for (const char *p = entrada; *p && !terminou; p++) terminou = linha_adicionar(&b, *p);
  VERIFICA(terminou && strcmp(b.texto, "SET_I=20") == 0 && !b.estourou);
  linha_iniciar(&b);
  for (int i = 0; i < 40; i++) linha_adicionar(&b, 'X');
  VERIFICA(linha_adicionar(&b, '\n') && b.estourou);
}

int main() {
  teste_fluxo_normal();
  teste_corrente_efetiva_e_pp();
  teste_rede_e_fonte();
  teste_falhas_cp_e_rearme();
  teste_diodo();
  teste_medicao_invalida();
  teste_sobrecorrente();
  teste_rearme_limitado();
  teste_falhas_leves_nao_travam();
  teste_desconexao_zera_contador();
  teste_iec_e_conversoes();
  teste_comandos();
  printf("%d verificacoes, %d falhas\n", verificacoes, falhas);
  return falhas == 0 ? 0 : 1;
}
