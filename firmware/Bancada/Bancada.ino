/*
 * Bancada - emulador do veículo (CP) e do cabo (PP) para testar o EVSE.
 * Placa: Arduino Mega 2560. Biblioteca: FreeRTOS (Richard Barry). Serial: 9600.
 *
 * Comandos (terminar com Enter / '\n'):
 *   cabo 0..6      PP: 0 aberto, 1 4700R, 2 1500R (13 A), 3 680R (20 A),
 *                  4 220R (32 A), 5 100R (63 A), 6 47R (curto)
 *   cabo status
 *   estado ax | bx+ | bx | bx- | cx+ | cx | cx- | dx+ | dx | dx- | e
 *   estado a | b | c | d   (atalhos para o nominal)
 *   estado status
 *   help
 */

#include <Arduino_FreeRTOS.h>

// ---------------------------------------------------------------------------
// Pinos
// ---------------------------------------------------------------------------
const uint8_t PINO_LED = 13;

// PP: MOSFETs S1..S6 (cabo 1..6)
const uint8_t PINOS_CABO[6] = {4, 5, 6, 7, 8, 9};
const int     OHMS_CABO[7]  = {0, 4700, 1500, 680, 220, 100, 47};
const int     AMPS_CABO[7]  = {0, 0, 13, 20, 32, 63, 0};

// CP: 10 relés (ativos em HIGH). A ordem aqui é a ordem dos bits da tabela.
//                              PE  FALHA B_EN B_SEL CD_EN CD_SEL C_EN C_SEL D_EN D_SEL
const uint8_t PINOS_RELE[10] = {30, 31,   29,  28,   27,   26,    25,  24,   23,  22};

const uint16_t PE = 1 << 0, FALHA = 1 << 1, B_EN = 1 << 2, B_SEL = 1 << 3,
               CD_EN = 1 << 4, CD_SEL = 1 << 5, C_EN = 1 << 6, C_SEL = 1 << 7,
               D_EN = 1 << 8, D_SEL = 1 << 9;

// ---------------------------------------------------------------------------
// Estados do CP (Tabela II da IEC 61851-1): nome, descrição e relés fechados
// ---------------------------------------------------------------------------
const char *NOMES[11] = {"ax", "bx+", "bx", "bx-", "cx+", "cx", "cx-",
                         "dx+", "dx", "dx-", "e"};

const char *DESCRICOES[11] = {
  "AX | Vcp: 12 V | Veiculo nao conectado",
  "BX+ | Vcp: 10 V | Conectado, limite superior",
  "BX | Vcp: 9 V | Conectado, nominal",
  "BX- | Vcp: 8 V | Conectado, limite inferior",
  "CX+ | Vcp: 7 V | Carga sem ventilacao, limite superior",
  "CX | Vcp: 6 V | Carga sem ventilacao, nominal",
  "CX- | Vcp: 5 V | Carga sem ventilacao, limite inferior",
  "DX+ | Vcp: 4 V | Carga com ventilacao, limite superior",
  "DX | Vcp: 3 V | Carga com ventilacao, nominal",
  "DX- | Vcp: 2 V | Carga com ventilacao, limite inferior",
  "E | Vcp: 1 V | Falha / curto CP-PE"};

const uint16_t RELES[11] = {
  0,                                      // AX
  PE,                                     // BX+
  PE | B_EN,                              // BX
  PE | B_EN | B_SEL,                      // BX-
  PE | B_EN | CD_EN,                      // CX+
  PE | B_EN | CD_EN | C_EN,               // CX
  PE | B_EN | CD_EN | C_EN | C_SEL,       // CX-
  PE | B_EN | CD_EN | CD_SEL,             // DX+
  PE | B_EN | CD_EN | CD_SEL | D_EN,      // DX
  PE | B_EN | CD_EN | CD_SEL | D_EN | D_SEL, // DX-
  PE | FALHA};                            // E

int caboAtual = 0;
int estadoAtual = 0;

// ---------------------------------------------------------------------------
// Saída serial por polling: no SimulIDE, com FreeRTOS, a Serial.print trava
// em respostas com mais de 64 bytes. Escrever direto no registrador resolve
// e funciona igual na placa real.
// ---------------------------------------------------------------------------
class SaidaSerial : public Print {
public:
  size_t write(uint8_t c) override {
    while (!(UCSR0A & _BV(UDRE0))) {
      if (xTaskGetSchedulerState() == taskSCHEDULER_RUNNING) taskYIELD();
    }
    UDR0 = c;
    return 1;
  }
};
SaidaSerial Saida;

// ---------------------------------------------------------------------------
// Cabo (PP): desliga todos e liga só o escolhido
// ---------------------------------------------------------------------------
void ligarCabo(int n) {
  for (int i = 0; i < 6; i++) digitalWrite(PINOS_CABO[i], LOW);
  if (n > 0) digitalWrite(PINOS_CABO[n - 1], HIGH);
  caboAtual = n;
}

// ---------------------------------------------------------------------------
// Veículo (CP): break-before-make. Abre os relés que saem, espera e só então
// fecha os que entram (mantém os comuns aos dois estados).
// ---------------------------------------------------------------------------
void escreverReles(uint16_t mascara) {
  for (int i = 0; i < 10; i++) digitalWrite(PINOS_RELE[i], (mascara >> i) & 1);
}

void mudarEstado(int novo) {
  uint16_t comuns = RELES[estadoAtual] & RELES[novo];
  bool algumSai   = comuns != RELES[estadoAtual];
  bool algumEntra = comuns != RELES[novo];
  escreverReles(comuns);
  if (algumSai && algumEntra) vTaskDelay(pdMS_TO_TICKS(20) + 2);  // >= 20 ms
  escreverReles(RELES[novo]);
  estadoAtual = novo;
}

// "a" -> "ax", "b" -> "bx" etc.; devolve o índice do estado ou -1
int acharEstado(String s) {
  if (s == "a" || s == "b" || s == "c" || s == "d") s += "x";
  for (int i = 0; i < 11; i++) if (s == NOMES[i]) return i;
  return -1;
}

// ---------------------------------------------------------------------------
// Comandos
// ---------------------------------------------------------------------------
void mostrarAjuda() {
  Saida.println(F("cabo 0..6     0 aberto, 1 4700R, 2 13 A, 3 20 A, 4 32 A, 5 63 A, 6 curto 47R"));
  Saida.println(F("cabo status"));
  Saida.println(F("estado ax | bx+ | bx | bx- | cx+ | cx | cx- | dx+ | dx | dx- | e"));
  Saida.println(F("estado a | b | c | d  (nominal)"));
  Saida.println(F("estado status"));
}

void statusCabo() {
  Saida.print(F("[STATUS CABO] Canal: "));
  Saida.print(caboAtual);
  Saida.print(F(" | R: "));
  Saida.print(OHMS_CABO[caboAtual]);
  Saida.print(F(" Ohms | Imax: "));
  Saida.print(AMPS_CABO[caboAtual]);
  Saida.println(F(" A"));
}

void statusCP() {
  Saida.print(F("[STATUS CP] Estado: "));
  Saida.print(DESCRICOES[estadoAtual]);
  Saida.print(F(" | Reles:"));
  if (RELES[estadoAtual] == 0) Saida.print(F(" nenhum"));
  for (int i = 0; i < 10; i++) {
    if ((RELES[estadoAtual] >> i) & 1) {
      Saida.print(F(" D"));
      Saida.print(PINOS_RELE[i]);
    }
  }
  Saida.println();
}

void executar(String cmd) {
  cmd.trim();
  cmd.toLowerCase();
  if (cmd.length() == 0) return;

  if (cmd == "help" || cmd == "?") {
    mostrarAjuda();
  } else if (cmd == "cabo status") {
    statusCabo();
  } else if (cmd.startsWith("cabo ") && cmd.length() == 6 && cmd[5] >= '0' && cmd[5] <= '6') {
    ligarCabo(cmd[5] - '0');
    Saida.println(F("OK"));
  } else if (cmd == "estado status") {
    statusCP();
  } else if (cmd.startsWith("estado ")) {
    String nome = cmd.substring(7);
    nome.trim();
    int n = acharEstado(nome);
    if (n < 0) {
      Saida.println(F("ERRO: Estado"));
    } else {
      mudarEstado(n);
      Saida.println(F("OK"));
    }
  } else {
    Saida.println(F("ERRO"));
  }
}

// ---------------------------------------------------------------------------
// Tasks
// ---------------------------------------------------------------------------
void tarefaLed(void *) {
  pinMode(PINO_LED, OUTPUT);
  for (;;) {
    digitalWrite(PINO_LED, !digitalRead(PINO_LED));
    vTaskDelay(pdMS_TO_TICKS(500));
  }
}

void tarefaSerial(void *) {
  String linha;
  for (;;) {
    while (Serial.available()) {
      char c = Serial.read();
      if (c == '\n') {
        executar(linha);
        linha = "";
      } else if (c != '\r' && linha.length() < 31) {
        linha += c;
      }
    }
    vTaskDelay(pdMS_TO_TICKS(20));
  }
}

void setup() {
  // Tudo desligado antes de qualquer coisa (relés abertos = estado AX)
  for (int i = 0; i < 10; i++) {
    digitalWrite(PINOS_RELE[i], LOW);
    pinMode(PINOS_RELE[i], OUTPUT);
  }
  for (int i = 0; i < 6; i++) pinMode(PINOS_CABO[i], OUTPUT);
  ligarCabo(0);

  Serial.begin(9600);
  Saida.println(F("Bancada pronta (Mega 2560, 9600). Digite 'help'."));

  xTaskCreate(tarefaLed, "Led", 128, NULL, 1, NULL);
  xTaskCreate(tarefaSerial, "Serial", 384, NULL, 1, NULL);
}

void loop() {}
