// ============================================================================
// interpretador_comandos.cpp — Linhas e comandos (lógica pura).
// ============================================================================
#include "interpretador_comandos.h"
#include "config.h"

void linha_iniciar(BufferLinha *b) {
  b->tamanho = 0;
  b->estourou = false;
  b->texto[0] = '\0';
}

bool linha_adicionar(BufferLinha *b, char c) {
  if (c == '\r' || c == '\n') {
    b->texto[b->tamanho] = '\0';
    return true;
  }
  if (b->tamanho >= (uint8_t)(TAMANHO_LINHA - 1u)) {
    b->estourou = true;  // descarta o excesso até o fim da linha
    return false;
  }
  b->texto[b->tamanho++] = c;
  return false;
}

static char maiuscula(char c) {
  return (c >= 'a' && c <= 'z') ? (char)(c - 'a' + 'A') : c;
}

static const char *pular_espacos(const char *p) {
  while (*p == ' ' || *p == '\t') p++;
  return p;
}

// Compara o prefixo sem diferenciar maiúsculas; retorna o resto ou 0.
static const char *casar_prefixo(const char *p, const char *prefixo) {
  while (*prefixo != '\0') {
    if (maiuscula(*p) != *prefixo) return 0;
    p++;
    prefixo++;
  }
  return p;
}

static Comando interpretar_set_i(const char *p) {
  Comando cmd = {CMD_DESCONHECIDO, 0};
  uint16_t valor = 0;
  uint8_t digitos = 0;
  p = pular_espacos(p);
  while (*p >= '0' && *p <= '9') {
    if (digitos >= 3u) return cmd;
    valor = (uint16_t)(valor * 10u + (uint16_t)(*p - '0'));
    digitos++;
    p++;
  }
  if (digitos == 0u || *pular_espacos(p) != '\0') return cmd;
  if (valor < I_EVSE_MINIMA || valor > I_EVSE_MAXIMA) {
    cmd.tipo = CMD_SET_I_FORA_FAIXA;
    return cmd;
  }
  cmd.tipo = CMD_SET_I;
  cmd.valor = (uint8_t)valor;
  return cmd;
}

Comando comando_interpretar(const char *linha) {
  Comando cmd = {CMD_DESCONHECIDO, 0};
  const char *p = pular_espacos(linha);
  if (*p == '\0') {
    cmd.tipo = CMD_NENHUM;
    return cmd;
  }
  const char *resto = casar_prefixo(p, "STATUS");
  if (resto != 0 && *pular_espacos(resto) == '\0') {
    cmd.tipo = CMD_STATUS;
    return cmd;
  }
  resto = casar_prefixo(p, "REARMAR");
  if (resto != 0 && *pular_espacos(resto) == '\0') {
    cmd.tipo = CMD_REARMAR;
    return cmd;
  }
  resto = casar_prefixo(p, "SET_I");
  if (resto == 0) return cmd;
  resto = pular_espacos(resto);
  if (*resto != '=') return cmd;
  return interpretar_set_i(resto + 1);
}
