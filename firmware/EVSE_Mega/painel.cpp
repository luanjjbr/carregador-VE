// ============================================================================
// painel.cpp — Dados compartilhados (mutex FreeRTOS).
// ============================================================================
#include <Arduino_FreeRTOS.h>
#include <semphr.h>
#include <string.h>
#include "painel.h"

static SemaphoreHandle_t mutex_painel = NULL;
static Medicoes medicoes;
static EstadoControle controle;
static float i_evse = 0.0f;
static bool pedido_rearme = false;

bool painel_iniciar(float i_evse_inicial) {
  memset(&medicoes, 0, sizeof(medicoes));
  memset(&controle, 0, sizeof(controle));
  medicoes.cp = CP_INVALIDO;
  i_evse = i_evse_inicial;
  mutex_painel = xSemaphoreCreateMutex();
  return mutex_painel != NULL;
}

static void travar() { xSemaphoreTake(mutex_painel, portMAX_DELAY); }
static void liberar() { xSemaphoreGive(mutex_painel); }

void painel_publicar_medicoes(const Medicoes *m) {
  travar();
  medicoes = *m;
  liberar();
}

void painel_ler_medicoes(Medicoes *m) {
  travar();
  *m = medicoes;
  liberar();
}

void painel_publicar_controle(const EstadoControle *c) {
  travar();
  controle = *c;
  liberar();
}

void painel_ler_controle(EstadoControle *c) {
  travar();
  *c = controle;
  liberar();
}

void painel_definir_i_evse(float corrente_a) {
  travar();
  i_evse = corrente_a;
  liberar();
}

float painel_i_evse() {
  travar();
  const float valor = i_evse;
  liberar();
  return valor;
}

void painel_pedir_rearme() {
  travar();
  pedido_rearme = true;
  liberar();
}

bool painel_consumir_pedido_rearme() {
  travar();
  const bool havia = pedido_rearme;
  pedido_rearme = false;
  liberar();
  return havia;
}
