// ============================================================================
// diag_status.cpp — Diagnóstico E2 (2026-12-03). NÃO faz parte do firmware:
// montar_evse_diag.py copia firmware/EVSE_Mega + este arquivo para
// diag/evse_status/build/EVSE_Mega/ e compila lá.
//
// Cria (num construtor estático, antes do setup) uma task que, a cada 2 s,
// imprime um STATUS curto pela saida_serial, sem depender da RX:
//   #D t=<s> E=<A|B|C|F> m=<motivo> cp=<max>/<min> <L> o=<modo> d=<duty> r=<rele>
//      ie=<I_efetiva> Vr=<rede> If=<I_fase> pp=<raw> Ic=<I_cabo> n=<leituras>
// ============================================================================
#include <Arduino.h>
#include <Arduino_FreeRTOS.h>
#include <task.h>
#include "painel.h"
#include "iec61851.h"
#include "saida_serial.h"

static void tarefa_diag(void *) {
  static Medicoes m;
  static EstadoControle c;
  static const char letras[] = {'A', 'B', 'C', 'F'};
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(2000));
    painel_ler_medicoes(&m);
    painel_ler_controle(&c);
    Print &p = SaidaUsb;
    p.print(F("#D t=")); p.print(millis() / 1000UL);
    p.print(F(" E=")); p.print(letras[c.estado & 3u]);
    p.print(F(" m=")); p.print((int)c.motivo); if (c.travada) p.print('T');
    p.print(F(" cp=")); p.print(m.cp_v_max, 1); p.print('/'); p.print(m.cp_v_min, 1);
    p.print(' '); p.print(iec_letra_cp(m.cp));
    p.print(F(" o=")); p.print((int)c.saida.modo);
    p.print(F(" d=")); p.print(c.saida.duty, 1);
    p.print(F(" r=")); p.print(c.saida.rele ? 1 : 0);
    p.print(F(" ie=")); p.print(c.saida.i_efetiva, 1);
    p.print(F(" Vr=")); p.print(m.v_rede, 1);
    p.print(F(" If=")); p.print(m.i_fase, 2);
    p.print(F(" pp=")); p.print(m.pp_raw);
    p.print(F(" Ic=")); p.print(m.i_cabo, 0);
    p.print(F(" n=")); p.println(m.sequencia);
  }
}

namespace {
struct CriadorDiag {
  CriadorDiag() { xTaskCreate(tarefa_diag, "Diag", 512, NULL, 1, NULL); }
};
CriadorDiag criador_diag;
}  // namespace
