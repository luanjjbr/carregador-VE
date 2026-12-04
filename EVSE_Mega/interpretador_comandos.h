// ============================================================================
// interpretador_comandos.h — Montagem de linhas e interpretação dos comandos
// "SET_I=xx", "STATUS" e "REARMAR" (lógica pura, testável no PC).
// ============================================================================
#ifndef INTERPRETADOR_COMANDOS_H
#define INTERPRETADOR_COMANDOS_H

#include <stdint.h>

enum TipoComando : uint8_t {
  CMD_NENHUM = 0,         // linha vazia
  CMD_STATUS,
  CMD_SET_I,              // valor em Comando::valor (6-63 A)
  CMD_SET_I_FORA_FAIXA,
  CMD_REARMAR,            // rearme manual de falha travada
  CMD_DESCONHECIDO
};

struct Comando {
  TipoComando tipo;
  uint8_t valor;
};

const uint8_t TAMANHO_LINHA = 24;

struct BufferLinha {
  char texto[TAMANHO_LINHA];
  uint8_t tamanho;
  bool estourou;          // linha maior que o buffer: descartada no fim
};

void linha_iniciar(BufferLinha *b);

// Acrescenta um caractere. Retorna true quando a linha terminou (CR ou LF);
// o texto fica em b->texto (terminado em '\0'). Chamar linha_iniciar depois.
bool linha_adicionar(BufferLinha *b, char c);

// Interpreta uma linha (maiúsculas ou minúsculas, espaços nas pontas).
Comando comando_interpretar(const char *linha);

#endif // INTERPRETADOR_COMANDOS_H
