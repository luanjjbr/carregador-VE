// ============================================================================
// comandos.cpp — SET_I / STATUS no Serial e no Serial1, encoder e eventos.
// Saída por polling (saida_serial.h); recepção pela HardwareSerial.
// Sem String: textos em F() (flash) e buffers estáticos.
// ============================================================================
#include "comandos.h"
#include "interpretador_comandos.h"
#include "painel.h"
#include "persistencia.h"
#include "encoder.h"
#include "tarefas.h"
#include "config.h"
#include "saida_serial.h"

static BufferLinha linha_usb;
#if USAR_BLUETOOTH
static BufferLinha linha_bt;
#endif
static EstadoControle ultimo_relatado;
static bool relatou_algum = false;

// --- Nomes ------------------------------------------------------------------
static const __FlashStringHelper *nome_estado(EstadoEvse e) {
  switch (e) {
    case EVSE_A: return F("A (sem veiculo)");
    case EVSE_B: return F("B (conectado)");
    case EVSE_C: return F("C/D (carregando)");
    default:     return F("FALHA");
  }
}

static const __FlashStringHelper *nome_falha(MotivoFalha m) {
  switch (m) {
    case FALHA_NENHUMA:        return F("nenhuma");
    case FALHA_CP_E:           return F("CP em 0 V (estado E)");
    case FALHA_CP_F:           return F("CP em -12 V (estado F)");
    case FALHA_CP_INVALIDO:    return F("CP fora das faixas");
    case FALHA_DIODO:          return F("diodo do veiculo ausente");
    case FALHA_SOBRECORRENTE:  return F("sobrecorrente");
    default:                   return F("leitura parada");
  }
}

static void imprimir_modo_cp(Print &p, const SaidasMaquina *s) {
  if (s->modo == MODO_CP_PWM) {
    p.print(F("PWM "));
    p.print(s->duty, 1);
    p.print(F(" %"));
  } else if (s->modo == MODO_CP_MAIS_12V) {
    p.print(F("+12 V continuo"));
  } else {
    p.print(F("-12 V continuo"));
  }
}

static const __FlashStringHelper *ok_ou_falha(bool ok) {
  return ok ? F("OK") : F("FORA");
}

// --- STATUS -----------------------------------------------------------------
static void imprimir_cp_e_saidas(Print &p, const Medicoes *m, const EstadoControle *c) {
  p.print(F("Estado: ")); p.print(nome_estado(c->estado));
  p.print(F(" | Falha: ")); p.print(nome_falha(c->motivo));
  p.println(c->travada ? F(" [TRAVADA: REARMAR ou botao 3 s]") : F(""));
  p.print(F("CP: ")); p.print(m->cp_v_max, 1);
  p.print(F(" V (")); p.print(iec_letra_cp(m->cp));
  p.print(F(") min ")); p.print(m->cp_v_min, 1);
  p.print(F(" V | Saida CP: ")); imprimir_modo_cp(p, &c->saida);
  p.print(F(" | Rele: ")); p.println(c->saida.rele ? F("FECHADO") : F("ABERTO"));
}

static void imprimir_correntes(Print &p, const Medicoes *m, const EstadoControle *c) {
  p.print(F("I_evse: ")); p.print(painel_i_evse(), 0);
  p.print(F(" A | I_cabo (PP): "));
  if (m->i_cabo > 0.0f) { p.print(m->i_cabo, 0); p.print(F(" A")); }
  else if (m->i_cabo == 0.0f) p.print(F("sem cabo"));
  else p.print(F("invalido"));
  p.print(F(" (raw ")); p.print(m->pp_raw);
  p.print(F(") | I_efetiva: ")); p.print(c->saida.i_efetiva, 1); p.println(F(" A"));
}

static void imprimir_rede(Print &p, const Medicoes *m) {
  p.print(F("Rede: ")); p.print(m->v_rede, 1); p.print(F(" V ("));
  p.print(ok_ou_falha(m->rede_ok)); p.print(F(") | I_fase: "));
  p.print(m->i_fase, 2); p.print(F(" A | I_diff: ")); p.print(m->i_diff_ma, 1);
  p.print(F(" mA (monitor; protecao = DR fisico) | +14V: "));
  p.print(m->v_14, 2); p.print(F(" V (")); p.print(ok_ou_falha(m->fonte_ok));
  p.println(F(")"));
}

static void imprimir_calibracao_e_stack(Print &p, const Medicoes *m) {
  p.print(F("Vref ADC: ")); p.print(m->volts_por_contagem * 1023.0f, 3);
  p.print(m->vref_ok ? F(" V (TL431 OK)") : F(" V (TL431 fora; nominal)"));
  p.print(F(" | Leituras: ")); p.println(m->sequencia);
  p.print(F("Stack livre/total (bytes): leitura "));
  p.print(tarefas_stack_livre(TAREFA_LEITURA)); p.print('/');
  p.print(tarefas_stack_total(TAREFA_LEITURA));
  p.print(F(" | controle ")); p.print(tarefas_stack_livre(TAREFA_CONTROLE));
  p.print('/'); p.print(tarefas_stack_total(TAREFA_CONTROLE));
  p.print(F(" | comunicacao ")); p.print(tarefas_stack_livre(TAREFA_COMUNICACAO));
  p.print('/'); p.println(tarefas_stack_total(TAREFA_COMUNICACAO));
}

static void imprimir_status(Print &p) {
  static Medicoes m;
  static EstadoControle c;
  painel_ler_medicoes(&m);
  painel_ler_controle(&c);
  p.println(F("=== STATUS EVSE ==="));
  imprimir_cp_e_saidas(p, &m, &c);
  imprimir_correntes(p, &m, &c);
  imprimir_rede(p, &m);
  imprimir_calibracao_e_stack(p, &m);
}

// --- Comandos -----------------------------------------------------------------
static void definir_corrente(Print &p, uint8_t corrente_a) {
  painel_definir_i_evse((float)corrente_a);
  persistencia_gravar_i_evse(corrente_a);
  p.print(F("OK: I_evse = ")); p.print(corrente_a); p.println(F(" A (gravado na EEPROM)"));
}

static void executar(Print &p, const BufferLinha *b) {
  const Comando cmd = b->estourou ? Comando{CMD_DESCONHECIDO, 0}
                                  : comando_interpretar(b->texto);
  switch (cmd.tipo) {
    case CMD_NENHUM: return;
    case CMD_STATUS: imprimir_status(p); return;
    case CMD_SET_I:  definir_corrente(p, cmd.valor); return;
    case CMD_REARMAR:
      painel_pedir_rearme();
      p.println(F("OK: rearme solicitado"));
      return;
    case CMD_SET_I_FORA_FAIXA:
      p.println(F("ERRO: SET_I aceita 6 a 63 A"));
      return;
    default:
      p.println(F("ERRO: comando desconhecido"));
      comandos_anunciar(p);
      return;
  }
}

// Lê da HardwareSerial e responde pela saída por polling (saida_serial.h).
static void atender(Stream &entrada, Print &saida, BufferLinha *b) {
  while (entrada.available() > 0) {
    const char c = (char)entrada.read();
    if (!linha_adicionar(b, c)) continue;
    executar(saida, b);
    linha_iniciar(b);
  }
}

void comandos_anunciar(Print &saida) {
  saida.println(F("  SET_I=XX  -> Configura a corrente nominal da estacao, 6-63 A (Ex: SET_I=16)"));
  saida.println(F("  STATUS    -> Exibe medicoes, estado e folga das stacks"));
  saida.println(F("  REARMAR   -> Libera falha travada (ou segure o botao do encoder 3 s)"));
}

void comandos_iniciar() {
  linha_iniciar(&linha_usb);
#if USAR_BLUETOOTH
  linha_iniciar(&linha_bt);
#endif
}

void comandos_atender_portas() {
  atender(Serial, SaidaUsb, &linha_usb);
#if USAR_BLUETOOTH
  atender(Serial1, SaidaBt, &linha_bt);
#endif
}

// Giro ajusta I_evse na hora; o botão grava na EEPROM (poupa a EEPROM).
void comandos_atender_encoder(uint32_t agora_ms) {
  const int8_t passos = encoder_ler_passos();
  if (passos != 0) {
    int16_t nova = (int16_t)(painel_i_evse() + 0.5f) + passos;
    if (nova < I_EVSE_MINIMA) nova = I_EVSE_MINIMA;
    if (nova > I_EVSE_MAXIMA) nova = I_EVSE_MAXIMA;
    painel_definir_i_evse((float)nova);
    SaidaUsb.print(F("[ENC] I_evse = ")); SaidaUsb.print(nova);
    SaidaUsb.println(F(" A (aperte o botao para gravar)"));
  }
  if (encoder_botao_pressionado(agora_ms)) {
    const uint8_t atual = (uint8_t)(painel_i_evse() + 0.5f);
    definir_corrente(SaidaUsb, atual);
  }
  if (encoder_botao_segurado(agora_ms, TEMPO_BOTAO_REARME_MS)) {
    painel_pedir_rearme();
    SaidaUsb.println(F("[ENC] Botao segurado 3 s: rearme solicitado"));
  }
}

void comandos_relatar_eventos() {
  static EstadoControle atual;
  painel_ler_controle(&atual);
  const bool mudou = !relatou_algum || atual.estado != ultimo_relatado.estado ||
                     atual.motivo != ultimo_relatado.motivo ||
                     atual.travada != ultimo_relatado.travada ||
                     atual.saida.rele != ultimo_relatado.saida.rele;
  if (!mudou) return;
  ultimo_relatado = atual;
  relatou_algum = true;
#if USAR_BLUETOOTH
  Print *portas[] = {&SaidaUsb, &SaidaBt};
#else
  Print *portas[] = {&SaidaUsb};
#endif
  for (uint8_t i = 0; i < sizeof(portas) / sizeof(portas[0]); i++) {
    Print &p = *portas[i];
    p.print(F("[EVSE] Estado ")); p.print(nome_estado(atual.estado));
    p.print(F(" | CP ")); imprimir_modo_cp(p, &atual.saida);
    p.print(F(" | Rele ")); p.print(atual.saida.rele ? F("FECHADO") : F("ABERTO"));
    p.print(F(" | Falha: ")); p.print(nome_falha(atual.motivo));
    p.println(atual.travada ? F(" [TRAVADA: REARMAR ou botao 3 s]") : F(""));
  }
}
