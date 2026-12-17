// =============================================================================
// EVSE Modo 3 - Arduino Mega 2560 + FreeRTOS
// =============================================================================
// TASKS
//   TaskCP       (prio 3)  burst do CP (A5) + estado A..F + PWM do CP (D11), a cada 40 ms (seguranca)
//   TaskBlink    (prio 2)  LED da placa (pino 13) a cada 500 ms
//   TaskRefs     (prio 2)  TL431 (A9), +2V5BUFF (A7/A8), PP (A6), +14V (A3), 250 ms
//   TaskRede     (prio 2)  tensao (A0) e corrente (A1) da rede em RMS, 1x/s, sempre logo depois da leitura do CP
//   TaskDisplay  (prio 1)  LCD 16x2 + botoes KEY1..KEY3, 10x/s
//   TaskSerial   (prio 1)  comandos (Aula 6) + relatorio de medicoes 1x/s ("med" liga/desliga; pausa 5 s ao digitar)
//   Pilhas (bytes) com folga: ver STACK_xxx e o comando "stack"
//
// RECURSOS COMPARTILHADOS (cada um com seu mutex)
//   xMutexADC    o ADC e um so: quem converte segura o mutex (senao um troca o canal do outro)
//   xMutexLeit   st_leit (floats nao sao atomicos no AVR de 8 bits)
//   xMutexCfg    st_cfg + EEPROM
//   xMutexSerial a Serial (Aula 10)
//
// O QUE VEIO DAS AULAS
//   Aula 1  struct para agrupar dados (st_cfg_t, st_med_t, st_leituras_t)
//   Aula 2  registrador ADCSRA (prescaler do ADC) com comentario de cada bit
//   Aula 3  EEPROM com verificacao de integridade
//   Aula 4  CRC-16 Modbus (polinomio 0xA001) na EEPROM
//   Aula 5  malloc() com checagem de NULL (buffer do burst do CP)
//   Aula 6  parser de comandos serial nao bloqueante
//   Aula 7  malloc() so UMA vez no boot (nunca free em loop: sem fragmentacao)
//   Aula 8  FreeRTOS + LCD 16x2 (mesma ligacao)
//   Aula 9  burst sampling com vTaskSuspendAll() (CP sem buracos de preempcao)
//   Aula 10 mutex na Serial (xMutexSerial)
//
// PADRAO DE NOMES (prefixo = tipo)
//   ui8_ uint8_t | ui16_ uint16_t | i_ int | ul_ unsigned long | b_ bool | c_ char
//   sz_ texto | f_ float | p_ ponteiro | tk_ TickType_t | st_ struct (st_xxx_t = tipo)
//   x... handle do FreeRTOS | ipin pino | MAIUSCULO constante
//
// TELAS (KEY1 troca 1 -> 2 -> 3 -> 1)
//   1 Principal: "B Conect 13A ALT" / "---V  1A OFF BLQ"   KEY3 = LIB/BLQ
//   2 Medicoes:  "CP   +9V  PP 13A" / "Fuga   0mA  14V"
//   3 Ajuste:    "Modo: ALT   [K2]" / "Limite: 13A [K3]"  KEY2 = ALT/FIX, KEY3 = 7 -> 9 -> 13 -> 20 -> 32 -> 63
//   Em E/F a tela 1 so mostra "E ERRO"/"F FALHA" no lugar do estado (igual a C/D)
//
// PWM DO CP (IEC 61851-1, Anexo A, Tabelas A.4/A.5)
//   A, sem cabo (0 A), E, F -> +12 V continuo (D11 100%)
//   B, C, D com cabo        -> PWM 1 kHz, duty = corrente anunciada (I/0,6 ou I/2,5+64)
//   LIB/BLQ so controla o rele (D2, ainda nao implementado): BLQ = rele OFF
//   Volta sozinho para BLQ em A, E, F ou sem cabo; KEY3/lib so liberam com cabo e CP em B/C/D
//
// RELE (D2): fecha so em C + LIB + cabo >= 6 A (D nao fecha: sem ventilacao); abre em <= ~69 ms (estado confirmado em 2 bursts)
// AINDA NAO FAZ: nada da rede -> tensao (A0) e correntes RMS dos TCs (A1/A2).
// =============================================================================

#include <Arduino_FreeRTOS.h>
#include <semphr.h>
#include <LiquidCrystal.h>
#include <EEPROM.h>
#include <stdlib.h>

// ============================== PINOS ========================================
const int ipinLED = 13;   // LED "L" do Mega (D13 livre no esquematico)

// LCD 16x2 (ligacao da Aula 8)
const int ipinDB7 = 23, ipinDB6 = 25, ipinDB5 = 27, ipinDB4 = 29;
const int ipinE   = 39, ipinRW  = 41, ipinRS  = 43, ipinV0  = 45;
const int ipinVDD = 47, ipinVSS = 49, ipin15  = 51, ipin16  = 53;

// Botoes KEY1..KEY3 (PCB: pull-up 10k + 100 nF): solto = HIGH, apertado = LOW
// CONFIRMAR: pinos herdados do encoder do esquematico (CLK=D10, DT=D9, SW=D8)
const int ipinKEY1 = 10, ipinKEY2 = 9, ipinKEY3 = 8;

// PWM do CP: D11 = OC1A (Timer1)
const int  ipinPWM_CP         = 11;
const bool B_D11_ALTO_MAIS12V = true;    // D11 HIGH = +12 V no CP (CONFIRMAR comparador U11.1)
const bool B_PWM_TAMBEM_EM_A  = false;   // true = teste rapido: PWM ja no estado A (fora da norma)
const uint16_t DUTY_CONTINUO_MAIS12 = 1000;  // decimos de %: 100% = +12 V sem PWM
const uint16_t DUTY_CONTINUO_MENOS12 = 0;    // 0% = -12 V (estado F gerado pelo EVSE)

// Rele de fase + neutro
const int  ipinRELE          = 2;
const bool B_RELE_ATIVO_ALTO = true;    // D2 HIGH = bobina ligada (se for invertido, mude so aqui)
const bool B_D_VENTILACAO_OK = false;   // estado D: so fecha com ventilacao (nao temos)

// Analogicos (Sheet_PCBCharger REV 1.0). A0, A1 e A2 (rede) ficam de fora por enquanto.
// A1 (TC1 IFASE) e A2 (TC2 IDIFF) ficam de fora por enquanto (RMS = rede)
const uint8_t ipinA_14V      = A3;   // +14V / 11 (R7 100k / R8 10k)
const uint8_t ipinA_CP       = A5;   // ADC_VA = 2V5BUFF + 0,206 x Vcp
const uint8_t ipinA_PP       = A6;   // R17 470 para +5V, Rc do cabo para PE
const uint8_t ipinA_2V5BUFF  = A7;   // zero do CP
const uint8_t ipinA_2V5BUFF2 = A8;   // zero dos TCs
const uint8_t ipinA_2V495    = A9;   // TL431: referencia do ADC

// ============================== CONSTANTES ===================================
const uint8_t LIMITE_MIN = 6;        // A, minimo da norma no CP
const uint8_t LIMITE_MAX = 63;       // A, maior cabo da norma
const uint8_t UI8_OPCOES_FIX[] = { 7, 9, 13, 20, 32, 63 };   // FIX: 7, 9 + as correntes dos cabos
const uint8_t NUM_OPCOES_FIX   = sizeof(UI8_OPCOES_FIX);

const float F_VREF_TL431  = 2.495;   // V (+2V495)
const float F_GANHO_CP    = 0.206;   // 33k / (127k + 33k)
const float F_DIVISOR_14V = 11.0;    // (100k + 10k) / 10k
const float F_R_PULLUP_PP = 470.0;   // R17
const float F_R_BURDEN    = 448.9;   // R36/R41 470 // trimpot 10k (CONFIRMAR trimpot)
const float F_RELACAO_TC  = 1000.0;  // CONFIRMAR modelo do TC

// Pilhas das tasks: neste port AVR StackType_t = uint8_t -> valores em BYTES.
// Folga proposital (bem acima do medido com o comando "stack"); RAM total 8 KB.
const uint16_t STACK_CP       = 384;   // burst + float
const uint16_t STACK_BLINK    = 192;
const uint16_t STACK_REFS     = 384;   // float
const uint16_t STACK_DISPLAY  = 640;   // snprintf + LiquidCrystal
const uint16_t STACK_SERIAL   = 768;   // parser + Serial.print(float)

const TickType_t TK_ESPERA_MUTEX = pdMS_TO_TICKS(200);
const TickType_t TK_FIM_COMANDO  = pdMS_TO_TICKS(1000); // sem Enter: 1 s parado = fim do comando
const TickType_t TK_PAUSA_RELATORIO = pdMS_TO_TICKS(5000);  // chegou tecla: relatorio para 5 s
const uint8_t    UI8_FOLGA_TX    = 48; // espaco minimo no buffer TX (64) antes de cada linha

const uint8_t  NUM_AMOSTRAS_DC   = 16;     // media das leituras DC
const uint8_t  TAM_BURST_CP      = 128;    // amostras do CP (~3,6 ms com ADC a 500 kHz: borda lenta + 7 A)
const uint8_t  NUM_DESCARTE_CP   = 3;      // ignora as 3 maiores e as 3 menores amostras (ruido)
const uint8_t  NUM_CONFIRMA_CP   = 2;      // estado novo so vale depois de 2 bursts iguais

// ============================== LISTAS (tabelas) =============================
// Estados do CP pela tensao do patamar alto (IEC 61851-1, +-1 V)
typedef struct {
  char        c_estado;
  float       f_vMin;
  float       f_vMax;
  const char *sz_nome;      // texto do display (ate 8 letras)
} st_estado_cp_t;

const st_estado_cp_t ST_ESTADOS_CP[] = {
  { 'A',  11.0,  13.0, "A Livre"  },   // sem veiculo
  { 'B',   8.0,  10.0, "B Conect" },   // veiculo conectado
  { 'C',   5.0,   7.0, "C Carreg" },   // carregando
  { 'D',   2.0,   4.0, "D Ventil" },   // carregando com ventilacao
  { 'E',  -1.0,   1.0, "E ERRO"   },   // CP em curto com PE
  { 'F', -13.0, -11.0, "F FALHA"  },   // EVSE indisponivel (-12 V)
};
const uint8_t NUM_ESTADOS_CP = sizeof(ST_ESTADOS_CP) / sizeof(ST_ESTADOS_CP[0]);

// Cabos pelo Rc do PP (IEC 61851-1 Tabela B.3; nota "carregador-VE - Tipos de cabo")
typedef struct {
  uint16_t ui16_ohms;       // Rc nominal
  uint16_t ui16_ohmsMax;    // limite superior da faixa
  uint8_t  ui8_amps;        // corrente do cabo
} st_cabo_t;

const st_cabo_t ST_CABOS[] = {
  {  100,  160, 63 },
  {  220,  450, 32 },
  {  680, 1000, 20 },
  { 1500, 2700, 13 },
};
const uint8_t NUM_CABOS = sizeof(ST_CABOS) / sizeof(ST_CABOS[0]);

// ============================== STRUCTS ======================================
// O que VOCE configura (salvo na EEPROM, menos o b_liberado)
typedef struct {
  uint8_t ui8_limiteFixo;   // A (7, 9, 13, 20, 32 ou 63)
  bool    b_modoFixo;       // false = ALT (usa o cabo), true = FIX (usa o limite)
  bool    b_liberado;       // false = BLQ, true = LIB (sempre liga em BLQ)
} st_cfg_t;

// Resumo inteiro para o display (montado a partir de st_leit)
typedef struct {
  char    c_estadoCP;       // 'A'..'F'
  uint8_t ui8_correnteCabo; // A (0 = sem cabo / invalido)
  int     i_tensaoRede;     // V (0 = ainda nao medida)
  int     i_correnteMed;    // A
  int     i_tensaoCP;       // V, patamar alto
  int     i_fugaMa;         // mA
  int     i_fonte14V;       // V
  bool    b_releLigado;
} st_med_t;

// Leituras completas (em unidades)
typedef struct {
  float    f_voltsPorPasso; // V por passo do ADC (calibrado pelo TL431)
  float    f_vcc;           // V, AVCC real
  float    f_2v5buff;       // V, A7
  float    f_2v5buff2;      // V, A8
  float    f_cpAlto;        // V
  float    f_cpBaixo;       // V
  float    f_ppVolts;       // V
  float    f_ppOhms;        // Ohm (-1 = aberto)
  uint8_t  ui8_cabo;        // A
  float    f_iFase;         // A rms
  float    f_iFugaMa;       // mA rms
  float    f_fonte14V;      // V
  char     c_estadoCP;
  bool     b_refOk;         // TL431 dentro da faixa
  uint16_t ui16_dutyX10;   // PWM gerado no D11, em decimos de % (1000 = +12 V continuo)
  bool     b_rele;          // D2 ligado
} st_leituras_t;

// ============================== GLOBAIS ======================================
const st_cfg_t ST_CFG_PADRAO = { 13, false, false };  // 13 A, ALT, BLQ

st_cfg_t      st_cfg  = ST_CFG_PADRAO;   // protegido por xMutexCfg
st_leituras_t st_leit;                   // protegido por xMutexLeit (cada task escreve os seus campos)

uint16_t *p_ui16_burstCP = NULL;         // malloc() UMA vez no setup (Aula 5/7)

SemaphoreHandle_t xMutexSerial = NULL;   // Aula 10: uma task por vez na Serial
SemaphoreHandle_t xMutexCfg    = NULL;   // st_cfg + EEPROM
SemaphoreHandle_t xMutexADC    = NULL;   // o ADC
SemaphoreHandle_t xMutexLeit   = NULL;   // st_leit

TaskHandle_t xTaskCP = NULL, xTaskBlink = NULL, xTaskRefs = NULL,
             xTaskDisplay = NULL, xTaskSerial = NULL;

LiquidCrystal lcd(ipinRS, ipinRW, ipinE, ipinDB4, ipinDB5, ipinDB6, ipinDB7);
uint8_t ui8_telaAtual = 1;               // so a TaskDisplay usa
bool    b_relatorioLigado = true;        // comando "med" liga/desliga (so a TaskSerial usa)

void TaskCP(void *pvParameters);
void TaskBlink(void *pvParameters);
void TaskRefs(void *pvParameters);
void TaskDisplay(void *pvParameters);
void TaskSerial(void *pvParameters);

TaskHandle_t xTaskRede = NULL;
const uint16_t STACK_REDE = 448;
const uint8_t TELA_CAL_V = 4, TELA_CAL_A = 5, NUM_TELAS = 5;
void TaskRede(void *pvParameters);

// >>>>>>>>>> BLOCO 1 (vai para a main): constantes, structs e variaveis
// volts RMS no pino x fator de projeto = valor da rede; o ajuste dos botoes corrige o resto
const uint8_t ipinA_VREDE = A0;                // 2,5 V + VtrAC x 5/70 (VtrAC = meio enrolamento, 15 V)
const uint8_t ipinA_IFASE = A1;                // 2,5 V + I x 448,9 / 1000 (TC1)
const float F_FATOR_V = 14.0 * 220.0 / 15.0;   // divisor x trafo 220 V / 15+15 V (CONFIRMAR na etiqueta)
const float F_FATOR_A = 1000.0 / 448.9;        // TC 1000:1 e R36 // trimpot = 448,9 ohms (CONFIRMAR)
const float F_REDE_MINIMA     = 20.0;          // V: abaixo disso e ruido = sem rede
const float F_CORRENTE_MINIMA = 0.05;          // A: abaixo disso e ruido = 0

const uint8_t  NUM_AMOSTRAS_CICLO = 64;        // uma a cada ~260 us
const uint8_t  NUM_CICLOS_REDE    = 10;        // ciclos validos por medida
const uint8_t  NUM_TENTATIVAS_REDE = 15;       // ciclo interrompido e descartado e refeito
const uint16_t UI16_CICLO_60HZ    = 4167;      // 16,67 ms em contagens do Timer4 (4 us)
const uint16_t UI16_ATRASO_MAX    = 75;        // 300 us: mais atrasada que isso, outra task entrou no meio
const uint16_t ADC_SAT_MIN = 3, ADC_SAT_MAX = 1020;   // encostou no limite do ADC = onda cortada

const float   F_PASSO_TOQUE   = 1.001;         // 0,1% por toque
const float   F_PASSO_SEGURAR = 1.01;          // 1% a cada 100 ms segurando
const uint8_t NUM_VOLTAS_SEGURAR = 6;          // ~0,6 s ate comecar a andar rapido
const uint8_t NUM_VOLTAS_PADRAO  = 10;         // ~1 s com os dois botoes = volta para 1.000
const uint8_t NUM_VOLTAS_SALVO   = 10;         // ~1 s mostrando "Ajuste salvo"

typedef enum { MED_FALHOU, MED_OK, MED_ZERO, MED_SATUROU } en_med_t;

typedef struct {
  en_med_t en_status;
  float    f_bruto;         // valor SEM o ajuste (so com o fator de projeto)
} st_medida_t;

typedef struct {
  float f_ajusteV;          // valor mostrado = bruto x ajuste
  float f_ajusteA;
} st_ajuste_t;

const float F_AJUSTE_V_MIN = 0.5, F_AJUSTE_V_MAX = 2.0;
const float F_AJUSTE_A_MIN = 0.1, F_AJUSTE_A_MAX = 10.0;   // largo: a relacao do TC nao foi confirmada

st_medida_t st_vRede = { MED_FALHOU, 0 };      // xMutexLeit
st_medida_t st_iFase = { MED_FALHOU, 0 };      // xMutexLeit
st_ajuste_t st_ajuste = { 1.0, 1.0 };          // xMutexCfg
bool    b_ajusteNaoSalvo = false;              // so a TaskDisplay usa
uint8_t ui8_voltasSalvo  = 0;                  // so a TaskDisplay usa

const int END_AJUSTE     = 64;                 // EEPROM: longe da st_cfg (endereco 0)
const int END_AJUSTE_CRC = END_AJUSTE + sizeof(st_ajuste_t);
// <<<<<<<<<< fim do BLOCO 1

// mutex so depois que o escalonador comecou (no setup roda direto, sozinho)
bool rtosRodando() {
  return xTaskGetSchedulerState() == taskSCHEDULER_RUNNING;
}
bool pegar(SemaphoreHandle_t x_mutex) {
  return !rtosRodando() || xSemaphoreTake(x_mutex, TK_ESPERA_MUTEX) == pdTRUE;
}
void soltar(SemaphoreHandle_t x_mutex) {
  if (rtosRodando()) xSemaphoreGive(x_mutex);
}

// ============================== SERIAL (mutex) ===============================
bool serialPegar() {
  return xSemaphoreTake(xMutexSerial, pdMS_TO_TICKS(500)) == pdTRUE;
}
void serialSoltar() {
  xSemaphoreGive(xMutexSerial);
}

// heap_3 = malloc da avr-libc: o heap cresce de __heap_start ate __brkval
extern char __heap_start;
extern char *__brkval;
int ramLivre() {
  char *p_topo = __brkval ? __brkval : &__heap_start;
  return (int)(RAMEND + 1) - (int) p_topo;           // ainda livre para novos malloc
}

// espera espaco no buffer TX dormindo (vTaskDelay) em vez de travar dentro do Serial.print
void esperarTx() {
  while (Serial.availableForWrite() < UI8_FOLGA_TX) vTaskDelay(1);
}

// texto da flash de qualquer tamanho: escreve so quando cabe no buffer TX (nunca enche)
void imprimirLinhaF(const __FlashStringHelper *p_texto) {
  PGM_P p_c = reinterpret_cast<PGM_P>(p_texto);
  char c;
  while ((c = pgm_read_byte(p_c++)) != '\0') {
    while (Serial.availableForWrite() < 8) vTaskDelay(1);
    Serial.write(c);
  }
  esperarTx();
  Serial.println();
}

// ============================== CFG (mutex) + EEPROM com CRC-16 ==============
const int END_CFG = 0;                               // struct no endereco 0
const int END_CRC = END_CFG + sizeof(st_cfg_t);      // CRC-16 logo depois

// CRC-16 Modbus (Aula 4): polinomio 0xA001, inicio 0xFFFF
uint16_t crc16Modbus(const uint8_t *p_dados, size_t n) {
  uint16_t ui16_crc = 0xFFFF;
  for (size_t i = 0; i < n; i++) {
    ui16_crc ^= p_dados[i];
    for (uint8_t b = 0; b < 8; b++)
      ui16_crc = (ui16_crc & 0x0001) ? (ui16_crc >> 1) ^ 0xA001 : (ui16_crc >> 1);
  }
  return ui16_crc;
}

// grava so o que mudou (EEPROM.put) e nunca grava LIB
void salvarCfgEeprom(st_cfg_t st_copia) {
  st_copia.b_liberado = false;
  uint16_t ui16_crc = crc16Modbus((const uint8_t *)&st_copia, sizeof(st_copia));
  EEPROM.put(END_CFG, st_copia);
  EEPROM.put(END_CRC, ui16_crc);
}

// chamado no setup(), antes do escalonador (nao precisa de mutex)
// true se o valor e uma das opcoes do FIX
bool opcaoFixValida(uint8_t ui8_a) {
  for (uint8_t i = 0; i < NUM_OPCOES_FIX; i++) if (UI8_OPCOES_FIX[i] == ui8_a) return true;
  return false;
}

// proxima opcao: 7 -> 9 -> 13 -> 20 -> 32 -> 63 -> 7 (fora da lista -> 7)
uint8_t proximaOpcaoFix(uint8_t ui8_atual) {
  for (uint8_t i = 0; i < NUM_OPCOES_FIX; i++)
    if (UI8_OPCOES_FIX[i] == ui8_atual) return UI8_OPCOES_FIX[(i + 1) % NUM_OPCOES_FIX];
  return UI8_OPCOES_FIX[0];
}

const char *carregarCfgEeprom() {
  st_cfg_t st_lida;
  uint16_t ui16_crcSalvo;
  EEPROM.get(END_CFG, st_lida);
  EEPROM.get(END_CRC, ui16_crcSalvo);

  bool b_crcOk   = crc16Modbus((const uint8_t *)&st_lida, sizeof(st_lida)) == ui16_crcSalvo;
  bool b_faixaOk = opcaoFixValida(st_lida.ui8_limiteFixo);    // valor antigo (ex.: 7 A) -> padrao

  const char *sz_msg;
  if (b_crcOk && b_faixaOk) {
    st_cfg = st_lida;
    sz_msg = "CFG: lida da EEPROM (CRC-16 ok)";
  } else {
    st_cfg = ST_CFG_PADRAO;                          // vazia ou corrompida
    salvarCfgEeprom(st_cfg);
    sz_msg = "CFG: CRC-16 invalido -> padrao gravado";
  }
  st_cfg.b_liberado = false;                         // sempre liga em BLQ
  return sz_msg;
}

st_cfg_t lerCfg() {
  st_cfg_t st_copia = ST_CFG_PADRAO;
  if (xSemaphoreTake(xMutexCfg, pdMS_TO_TICKS(100)) == pdTRUE) {
    st_copia = st_cfg;
    xSemaphoreGive(xMutexCfg);
  }
  return st_copia;
}

// muda a cfg; salva na EEPROM so se modo ou limite mudaram
void mudarCfg(const st_cfg_t &st_nova) {
  if (xSemaphoreTake(xMutexCfg, pdMS_TO_TICKS(100)) != pdTRUE) return;
  bool b_salvar = st_nova.ui8_limiteFixo != st_cfg.ui8_limiteFixo ||
                  st_nova.b_modoFixo     != st_cfg.b_modoFixo;
  st_cfg = st_nova;
  if (b_salvar) salvarCfgEeprom(st_cfg);
  xSemaphoreGive(xMutexCfg);
}

// ============================== LEITURAS (mutex) =============================
// copia inteira de st_leit (quem le nao ve metade de um float sendo escrito)
st_leituras_t lerLeituras() {
  st_leituras_t st_copia;
  if (pegar(xMutexLeit)) {
    st_copia = st_leit;
    soltar(xMutexLeit);
  } else {
    memset(&st_copia, 0, sizeof(st_copia));
    st_copia.c_estadoCP = 'F';                      // sem dado = trata como falha
  }
  return st_copia;
}

// resumo em inteiros para o display
st_med_t lerMed() {
  st_leituras_t st_l = lerLeituras();
  st_medida_t st_v = { MED_FALHOU, 0 }, st_a = { MED_FALHOU, 0 };
  lerRede(st_v, st_a);
  st_ajuste_t st_aj = lerAjuste();
  st_med_t st_m;
  st_m.c_estadoCP       = st_l.c_estadoCP;
  st_m.ui8_correnteCabo = st_l.ui8_cabo;
  st_m.i_tensaoRede     = (int) round(valorCalibrado(st_v, st_aj.f_ajusteV));
  st_m.i_correnteMed    = (int) round(valorCalibrado(st_a, st_aj.f_ajusteA));
  st_m.i_tensaoCP       = (int) round(st_l.f_cpAlto);
  st_m.i_fugaMa         = (int) round(st_l.f_iFugaMa);
  st_m.i_fonte14V       = (int) round(st_l.f_fonte14V);
  st_m.b_releLigado     = st_l.b_rele;
  return st_m;
}

// ============================== ADC (mutex) ==================================
// Aula 2: ADCSRA bits ADPS2..0 = prescaler do clock do ADC.
// 101 = /32 -> 16 MHz / 32 = 500 kHz -> ~28 us por conversao (o padrao /128 leva ~112 us).
// Mais rapido para pegar os dois patamares do PWM do CP; 10 bits continuam uteis.
void configurarADC() {
  ADCSRA = (ADCSRA & ~(_BV(ADPS2) | _BV(ADPS1) | _BV(ADPS0)))  // limpa ADPS2..0
         | _BV(ADPS2) | _BV(ADPS0);                           // ADPS = 101 -> /32
}

// Uma conversao direto nos registradores (Aula 2), COM TIMEOUT.
// O analogRead() espera o bit ADSC para sempre: se o ADC nao terminar, a task trava
// segurando o xMutexADC e as tasks de prioridade menor param.
// Aqui: ~28 us normais; desiste em ~1 ms, devolve ADC_ERRO e a medicao e descartada.
const uint16_t ADC_ERRO = 0xFFFF;
uint16_t adcLer(uint8_t ipin) {
  uint8_t ui8_canal = ipin - A0;                     // A0..A15 -> 0..15 (Mega)
  ADCSRB = (ADCSRB & ~_BV(MUX5)) | ((ui8_canal & 0x08) ? _BV(MUX5) : 0);  // canais 8..15
  ADMUX  = _BV(REFS0) | (ui8_canal & 0x07);          // referencia AVCC + canal
  ADCSRA |= _BV(ADSC);                               // inicia a conversao
  uint16_t ui16_espera = 0;
  while (ADCSRA & _BV(ADSC)) {                       // ADSC volta a 0 no fim
    if (++ui16_espera > 4000) return ADC_ERRO;       // ~1 ms: desiste
  }
  return ADC;                                        // le ADCL e depois ADCH
}

// media de 16 leituras (descarta a 1a: troca de canal). Segura o ADC so durante a media.
// Retorna ADC_ERRO se nao conseguiu o ADC ou se alguma conversao falhou.
uint16_t lerMedia(uint8_t ipin) {
  if (!pegar(xMutexADC)) return ADC_ERRO;
  uint32_t ul_soma = 0;
  bool b_ok = adcLer(ipin) != ADC_ERRO;              // descarta a 1a
  for (uint8_t i = 0; b_ok && i < NUM_AMOSTRAS_DC; i++) {
    uint16_t ui16_v = adcLer(ipin);
    if (ui16_v == ADC_ERRO) b_ok = false;
    else ul_soma += ui16_v;
  }
  soltar(xMutexADC);
  return b_ok ? ul_soma / NUM_AMOSTRAS_DC : ADC_ERRO;
}

float paraVolts(uint16_t ui16_adc, float f_voltsPorPasso) {
  return ui16_adc * f_voltsPorPasso;
}

// ============================== TaskRefs: referencias, PP e +14V =============
uint8_t caboPorOhms(float f_r) {
  if (f_r < 70) return 0;                            // curto / invalido
  for (uint8_t i = 0; i < NUM_CABOS; i++)
    if (f_r < ST_CABOS[i].ui16_ohmsMax) return ST_CABOS[i].ui8_amps;
  return 0;                                          // fora da norma
}

// TL431 em A9: volts por passo = 2,495 / leitura (esperado ~511)
// PP: Rc = 470 x V / (Vcc - V)  (CONFIRMAR: +5V do R17 = mesmo 5 V do AVCC)
void medirRefs() {
  uint16_t ui16_tl  = lerMedia(ipinA_2V495);
  uint16_t ui16_b1  = lerMedia(ipinA_2V5BUFF);
  uint16_t ui16_b2  = lerMedia(ipinA_2V5BUFF2);
  uint16_t ui16_pp  = lerMedia(ipinA_PP);
  uint16_t ui16_14v = lerMedia(ipinA_14V);
  if (ui16_tl == ADC_ERRO || ui16_b1 == ADC_ERRO || ui16_b2 == ADC_ERRO ||
      ui16_pp == ADC_ERRO || ui16_14v == ADC_ERRO) return;   // ADC ocupado/falhou: tenta na proxima

  st_leituras_t st_n;                                // calcula fora do mutex
  st_n.b_refOk = (ui16_tl >= 450 && ui16_tl <= 570);
  st_n.f_voltsPorPasso = st_n.b_refOk ? F_VREF_TL431 / ui16_tl
                                      : 5.0 / 1023.0;         // absurda: usa o nominal
  st_n.f_vcc      = 1023.0 * st_n.f_voltsPorPasso;
  st_n.f_2v5buff  = paraVolts(ui16_b1, st_n.f_voltsPorPasso);
  st_n.f_2v5buff2 = paraVolts(ui16_b2, st_n.f_voltsPorPasso);
  st_n.f_fonte14V = paraVolts(ui16_14v, st_n.f_voltsPorPasso) * F_DIVISOR_14V;
  st_n.f_ppVolts  = paraVolts(ui16_pp, st_n.f_voltsPorPasso);
  if (st_n.f_ppVolts >= st_n.f_vcc - 0.05) {         // aberto: sem cabo
    st_n.f_ppOhms = -1;
    st_n.ui8_cabo = 0;
  } else {
    st_n.f_ppOhms = F_R_PULLUP_PP * st_n.f_ppVolts / (st_n.f_vcc - st_n.f_ppVolts);
    st_n.ui8_cabo = caboPorOhms(st_n.f_ppOhms);
  }

  if (!pegar(xMutexLeit)) return;
  st_leit.b_refOk         = st_n.b_refOk;
  st_leit.f_voltsPorPasso = st_n.f_voltsPorPasso;
  st_leit.f_vcc           = st_n.f_vcc;
  st_leit.f_2v5buff       = st_n.f_2v5buff;
  st_leit.f_2v5buff2      = st_n.f_2v5buff2;
  st_leit.f_fonte14V      = st_n.f_fonte14V;
  st_leit.f_ppVolts       = st_n.f_ppVolts;
  st_leit.f_ppOhms        = st_n.f_ppOhms;
  st_leit.ui8_cabo        = st_n.ui8_cabo;
  soltar(xMutexLeit);
}

// ============================== TaskCP: Control Pilot ========================
char estadoPorTensao(float f_v) {
  for (uint8_t i = 0; i < NUM_ESTADOS_CP; i++)
    if (f_v >= ST_ESTADOS_CP[i].f_vMin && f_v <= ST_ESTADOS_CP[i].f_vMax)
      return ST_ESTADOS_CP[i].c_estado;
  return 'F';                                        // fora de todas as faixas = falha
}

// Estado pelo patamar alto; com PWM, o baixo tem que ser -12 V (senao falta o diodo do VE)
char decidirEstado(float f_alto, float f_baixo) {
  char c_estado = estadoPorTensao(f_alto);
  bool b_temPwm = (f_alto - f_baixo) > 3.0;
  if (b_temPwm && c_estado >= 'B' && c_estado <= 'D' && f_baixo > -11.0)
    return 'F';
  return c_estado;
}

// ============================== PWM DO CP (Timer1 / OC1A = D11) ===============
// Fast PWM modo 14 (WGM13..10 = 1110), TOP = ICR1 = 15999, prescaler 1 -> 16 MHz / 16000 = 1 kHz
void configurarPwmCP() {
  pinMode(ipinPWM_CP, OUTPUT);
  digitalWrite(ipinPWM_CP, B_D11_ALTO_MAIS12V ? HIGH : LOW);   // comeca em +12 V continuo
  TCCR1A = _BV(WGM11);                       // COM1A desligado: o pino fica com o digitalWrite
  TCCR1B = _BV(WGM13) | _BV(WGM12) | _BV(CS10);
  ICR1   = 15999;
  OCR1A  = 0;
}

// duty em decimos de %: 1000 = +12 V continuo, 0 = -12 V continuo, resto = PWM
void aplicarCP(uint16_t ui16_dutyX10) {
  if (ui16_dutyX10 >= 1000 || ui16_dutyX10 == 0) {
    TCCR1A &= ~(_BV(COM1A1) | _BV(COM1A0));  // solta o pino do timer
    bool b_mais12 = (ui16_dutyX10 >= 1000);
    digitalWrite(ipinPWM_CP, (b_mais12 == B_D11_ALTO_MAIS12V) ? HIGH : LOW);
    return;
  }
  OCR1A = (uint16_t) ui16_dutyX10 * 16 - 1;  // duty x 16000 / 1000 - 1
  if (B_D11_ALTO_MAIS12V) TCCR1A = (TCCR1A & ~_BV(COM1A0)) | _BV(COM1A1);   // nao invertido
  else                    TCCR1A |= _BV(COM1A1) | _BV(COM1A0);              // invertido
}

// Tabela A.5: 6..51 A -> I / 0,6 | 51..80 A -> I / 2,5 + 64 (em decimos de %, arredondado)
uint16_t dutyPorCorrente(uint8_t ui8_a) {
  if (ui8_a <= 51) return ((uint16_t) ui8_a * 200 + 6) / 12;
  return (uint16_t) ui8_a * 4 + 640;
}

// sem cabo: 0 (sem PWM) | ALT: corrente do cabo | FIX: o limite fixo (escolha do usuario)
uint8_t correnteDe(const st_cfg_t &st_c, uint8_t ui8_cabo) {
  // if (st_c.b_modoFixo)
  // {
  //   return st_c.ui8_limiteFixo;
  // }
  if (ui8_cabo < LIMITE_MIN) return 0;
  if (!st_c.b_modoFixo) return ui8_cabo;
  return st_c.ui8_limiteFixo;
}

// Tabela A.4: em A fica em +12 V continuo; ao entrar em B (com cabo) ja gera o PWM
uint16_t decidirDuty(char c_est, uint8_t ui8_corrente) {
  bool b_estadoPwm = (c_est == 'B' || c_est == 'C' || c_est == 'D') ||
                     (B_PWM_TAMBEM_EM_A && c_est == 'A');
  if (!b_estadoPwm || ui8_corrente < LIMITE_MIN) return DUTY_CONTINUO_MAIS12;   // A, E, F ou sem cabo
  return dutyPorCorrente(ui8_corrente);
}

// ============================== RELE (D2) ====================================
void aplicarRele(bool b_ligar) {
  digitalWrite(ipinRELE, (b_ligar == B_RELE_ATIVO_ALTO) ? HIGH : LOW);
}

// Tabela A.4 passo 5: fecha em C (ou D com ventilacao) so com LIB e cabo valido
bool decidirRele(char c_est, const st_cfg_t &st_c, uint8_t ui8_corrente) {
  return st_c.b_liberado && ui8_corrente >= LIMITE_MIN &&
         (c_est == 'C' || (c_est == 'D' && B_D_VENTILACAO_OK));
}

// guarda as (NUM_DESCARTE_CP + 1) maiores e menores amostras numa passada (sem ordenar tudo)
// devolve a (NUM_DESCARTE_CP + 1)-esima maior e menor: as NUM_DESCARTE_CP de cada ponta = ruido
void extremosSemRuido(const uint16_t *p_ui16_v, uint8_t ui8_n,
                      uint16_t &ui16_alto, uint16_t &ui16_baixo) {
  const uint8_t K = NUM_DESCARTE_CP + 1;
  uint16_t a_ui16_max[K], a_ui16_min[K];          // max: decrescente | min: crescente
  for (uint8_t k = 0; k < K; k++) { a_ui16_max[k] = 0; a_ui16_min[k] = 1023; }
  for (uint8_t i = 0; i < ui8_n; i++) {
    uint16_t ui16_x = p_ui16_v[i];
    if (ui16_x > a_ui16_max[K - 1]) {              // entra entre as K maiores
      int8_t j = K - 1;
      while (j > 0 && a_ui16_max[j - 1] < ui16_x) { a_ui16_max[j] = a_ui16_max[j - 1]; j--; }
      a_ui16_max[j] = ui16_x;
    }
    if (ui16_x < a_ui16_min[K - 1]) {              // entra entre as K menores
      int8_t j = K - 1;
      while (j > 0 && a_ui16_min[j - 1] > ui16_x) { a_ui16_min[j] = a_ui16_min[j - 1]; j--; }
      a_ui16_min[j] = ui16_x;
    }
  }
  ui16_alto  = a_ui16_max[K - 1];
  ui16_baixo = a_ui16_min[K - 1];
}

// Aula 9: burst sem preempcao (vTaskSuspendAll) -> 128 amostras seguidas (~3,6 ms = 3,6 periodos)
// Ruido: descarta as NUM_DESCARTE_CP maiores/menores amostras e so aceita um estado
// novo depois de NUM_CONFIRMA_CP bursts iguais. Tick do FreeRTOS (WDT) ~16 ms: "40 ms" = 2 ticks
// ~32 ms -> rele abre em <= ~69 ms (norma: 100 ms)
void medirCP() {
  st_leituras_t st_r = lerLeituras();                // escala e zero vindos da TaskRefs
  if (st_r.f_voltsPorPasso <= 0) return;             // TaskRefs ainda nao mediu

  if (!pegar(xMutexADC)) return;
  bool b_ok = adcLer(ipinA_CP) != ADC_ERRO;          // descarta (troca de canal)
  vTaskSuspendAll();
  for (uint8_t i = 0; b_ok && i < TAM_BURST_CP; i++) {
    p_ui16_burstCP[i] = adcLer(ipinA_CP);
    if (p_ui16_burstCP[i] == ADC_ERRO) b_ok = false;
  }
  xTaskResumeAll();
  soltar(xMutexADC);
  if (!b_ok) return;                                 // conversao falhou: mantem a anterior

  uint16_t ui16_max, ui16_min;                       // 4a maior e 4a menor (3 de cada ponta = ruido)
  extremosSemRuido(p_ui16_burstCP, TAM_BURST_CP, ui16_max, ui16_min);
  float f_alto  = (paraVolts(ui16_max, st_r.f_voltsPorPasso) - st_r.f_2v5buff) / F_GANHO_CP;
  float f_baixo = (paraVolts(ui16_min, st_r.f_voltsPorPasso) - st_r.f_2v5buff) / F_GANHO_CP;

  // debounce: o estado lido precisa se repetir NUM_CONFIRMA_CP vezes seguidas
  static char    c_est      = 'F';              // estado confirmado (comeca em falha)
  static char    c_cand     = 'F';              // candidato
  static uint8_t ui8_iguais = 0;
  char c_lido = decidirEstado(f_alto, f_baixo);
  if (c_lido != c_cand) { c_cand = c_lido; ui8_iguais = 0; }
  if (ui8_iguais < 255) ui8_iguais++;
  if (ui8_iguais >= NUM_CONFIRMA_CP) c_est = c_cand;

  st_cfg_t st_c      = lerCfg();
  uint8_t  ui8_i     = correnteDe(st_c, st_r.ui8_cabo);
  uint16_t ui16_duty = decidirDuty(c_est, ui8_i);
  bool     b_rele    = decidirRele(c_est, st_c, ui8_i);
  aplicarRele(b_rele);                               // abre ja (<= ~69 ms, norma: 100 ms)
  static bool b_releAntes = false;
  if (b_releAntes && !b_rele && st_c.b_liberado) {   // rele desligou (qualquer motivo) -> BLQ
    st_c.b_liberado = false;
    mudarCfg(st_c);
  }
  b_releAntes = b_rele;
  aplicarCP(ui16_duty);

  if (!pegar(xMutexLeit)) return;
  st_leit.f_cpAlto      = f_alto;
  st_leit.f_cpBaixo     = f_baixo;
  st_leit.c_estadoCP    = c_est;
  st_leit.ui16_dutyX10  = ui16_duty;
  st_leit.b_rele        = b_rele;
  soltar(xMutexLeit);
}

// so chamar com o xMutexSerial pego
// tudo numa linha, uma entrada ao lado da outra (A0, A1 e A2 = rede, ainda nao medidos):
// A3 13.94 V | A5 9.00/-12.02 V B | A6 1492 Ohm 13 A | A7 2.500 V | A8 2.500 V | A9 4.892 mV/passo | D11 21.7% | D2 OFF
//   A3 = +14V | A5 = CP alto/baixo + estado | A6 = Rc do cabo + corrente | A7/A8 = zeros | A9 = TL431
//   D11 = PWM gerado no CP (100% (+12V) = continuo, sem PWM)
void imprimirLeituras() {
  st_leituras_t st_l = lerLeituras();                // copia: nao segura o mutex imprimindo
  esperarTx(); Serial.print(F("A3 ")); Serial.print(st_l.f_fonte14V, 2); Serial.print(F(" V"));
  esperarTx(); Serial.print(F(" | A5 ")); Serial.print(st_l.f_cpAlto, 2);
               Serial.print('/'); Serial.print(st_l.f_cpBaixo, 2);
               Serial.print(F(" V ")); Serial.print(st_l.c_estadoCP);
  esperarTx(); Serial.print(F(" | A6 "));
  if (st_l.f_ppOhms < 0) Serial.print(F("aberto"));
  else { Serial.print(st_l.f_ppOhms, 0); Serial.print(F(" Ohm ")); Serial.print(st_l.ui8_cabo); Serial.print(F(" A")); }
  esperarTx(); Serial.print(F(" | A7 ")); Serial.print(st_l.f_2v5buff, 3);  Serial.print(F(" V"));
  esperarTx(); Serial.print(F(" | A8 ")); Serial.print(st_l.f_2v5buff2, 3); Serial.print(F(" V"));
  esperarTx(); Serial.print(F(" | A9 ")); Serial.print(st_l.f_voltsPorPasso * 1000.0, 3);
               Serial.print(st_l.b_refOk ? F(" mV/passo") : F(" mV/passo (nominal)"));
  esperarTx(); Serial.print(F(" | D11 "));
  if (st_l.ui16_dutyX10 >= 1000)  Serial.print(F("100% (+12V)"));
  else if (st_l.ui16_dutyX10 == 0) Serial.print(F("0% (-12V)"));
  else {
    Serial.print(st_l.ui16_dutyX10 / 10); Serial.print('.');
    Serial.print(st_l.ui16_dutyX10 % 10); Serial.print('%');
  }
  esperarTx(); Serial.println(st_l.b_rele ? F(" | D2 ON") : F(" | D2 OFF"));
}

// ============================== LOGICA =======================================
uint8_t correnteAnunciada(const st_cfg_t &st_c, const st_med_t &st_m) {
  return st_c.b_modoFixo ? st_c.ui8_limiteFixo : st_m.ui8_correnteCabo;   // tela: FIX = limite | ALT = cabo
}

// so libera com cabo valido e carro conectado (B, C ou D)
bool podeLiberar(const st_med_t &st_m) {
  return st_m.ui8_correnteCabo >= LIMITE_MIN &&
         (st_m.c_estadoCP == 'B' || st_m.c_estadoCP == 'C' || st_m.c_estadoCP == 'D');
}

const char *nomeEstado(char c_estado) {
  for (uint8_t i = 0; i < NUM_ESTADOS_CP; i++)
    if (ST_ESTADOS_CP[i].c_estado == c_estado) return ST_ESTADOS_CP[i].sz_nome;
  return "F FALHA";
}

// ============================== DISPLAY ======================================
void iniciarDisplay() {
  pinMode(ipinVDD, OUTPUT); digitalWrite(ipinVDD, HIGH); // alimentacao +
  pinMode(ipinVSS, OUTPUT); digitalWrite(ipinVSS, LOW);  // alimentacao -
  pinMode(ipin15,  OUTPUT); digitalWrite(ipin15,  LOW);  // pino 15 do LCD (igual Aula 8)
  pinMode(ipin16,  OUTPUT); digitalWrite(ipin16,  HIGH); // pino 16 do LCD (igual Aula 8)
  analogWrite(ipinV0, 64);                               // contraste (0 a 255)
  vTaskDelay(1000 / portTICK_PERIOD_MS);
  lcd.begin(16, 2);
}

// escreve as 2 linhas sem lcd.clear (nao pisca); completa com espacos ate 16
void escreverLinhas(const char *sz_linha1, const char *sz_linha2) {
  char sz_l[17];
  snprintf(sz_l, sizeof(sz_l), "%-16s", sz_linha1); lcd.setCursor(0, 0); lcd.print(sz_l);
  snprintf(sz_l, sizeof(sz_l), "%-16s", sz_linha2); lcd.setCursor(0, 1); lcd.print(sz_l);
}

// Tela 1: "B Conect 13A ALT" / "---V  1A OFF BLQ"
void telaPrincipal(const st_cfg_t &st_c, const st_med_t &st_m) {
  char sz_l1[17], sz_l2[17], sz_rede[5];
  if (st_m.i_tensaoRede > 0) snprintf(sz_rede, sizeof(sz_rede), "%3dV", st_m.i_tensaoRede);
  else                       strcpy(sz_rede, "---V");
  snprintf(sz_l1, sizeof(sz_l1), "%-8s %2dA %s", nomeEstado(st_m.c_estadoCP),
           correnteAnunciada(st_c, st_m), st_c.b_modoFixo ? "FIX" : "ALT");
  snprintf(sz_l2, sizeof(sz_l2), "%s %2dA %3s %s", sz_rede, st_m.i_correnteMed,
           st_m.b_releLigado ? "ON" : "OFF", st_c.b_liberado ? "LIB" : "BLQ");
  escreverLinhas(sz_l1, sz_l2);
}

// Tela 2: "CP   +9V  PP 13A" / "Fuga   0mA  14V"
void telaMedicoes(const st_med_t &st_m) {
  char sz_l1[17], sz_l2[17];
  snprintf(sz_l1, sizeof(sz_l1), "CP %+4dV  PP %2dA", st_m.i_tensaoCP, st_m.ui8_correnteCabo);
  snprintf(sz_l2, sizeof(sz_l2), "Fuga %3dmA %3dV", st_m.i_fugaMa, st_m.i_fonte14V);
  escreverLinhas(sz_l1, sz_l2);
}

// Tela 3: "Modo: ALT   [K2]" / "Limite:  7A [K3]"
void telaAjuste(const st_cfg_t &st_c) {
  char sz_l1[17], sz_l2[17];
  snprintf(sz_l1, sizeof(sz_l1), "Modo: %s   [K2]", st_c.b_modoFixo ? "FIX" : "ALT");
  snprintf(sz_l2, sizeof(sz_l2), "Limite: %2dA [K3]", st_c.ui8_limiteFixo);
  escreverLinhas(sz_l1, sz_l2);
}


// ============================== BOTOES =======================================
void iniciarBotoes() {
  pinMode(ipinKEY1, INPUT);   // pull-up ja esta na placa
  pinMode(ipinKEY2, INPUT);
  pinMode(ipinKEY3, INPUT);
}

bool apertado(int i_pino) {
  return digitalRead(i_pino) == LOW;
}

// true so no instante em que o botao passa de solto para apertado
bool cliqueKEY(int i_pino, bool &b_anterior) {
  bool b_agora  = apertado(i_pino);
  bool b_clique = b_agora && !b_anterior;
  b_anterior = b_agora;
  return b_clique;
}

// comeca logo depois da leitura do CP (a TaskCP avisa)
void esperarVezADC() {
  ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(100));
}

float voltsPorPassoAtual() {
  return lerLeituras().f_voltsPorPasso;
}

// >>>>>>>>>> BLOCO 2 (vai para a main): medida, ajuste, telas de calibracao e TaskRede
// ---- medida ----
// Timer4 livre (D6, D7 e D8 sem PWM) so como relogio: 16 MHz / 64 = 4 us por contagem
void configurarRelogioRede() {
  TCCR4A = 0;                                  // modo normal, pinos soltos
  TCCR4B = _BV(CS41) | _BV(CS40);              // prescaler 64
}

// Um ciclo inteiro de 60 Hz. Solta o xMutexADC entre as amostras: o CP nunca espera mais que uma leitura.
// f_var = variancia em passos^2 (a media do proprio ciclo e o zero da onda).
// false = amostra atrasada (outra task entrou no meio) ou ADC falhou: ciclo descartado
bool medirCicloRede(uint8_t ipin, float &f_var, bool &b_saturou) {
  uint32_t ul_soma = 0, ul_soma2 = 0;
  uint16_t ui16_ini = TCNT4;
  for (uint8_t i = 0; i < NUM_AMOSTRAS_CICLO; i++) {
    uint16_t ui16_alvo = (uint32_t) i * UI16_CICLO_60HZ / NUM_AMOSTRAS_CICLO;
    while ((uint16_t)(TCNT4 - ui16_ini) < ui16_alvo) { }
    if (!pegar(xMutexADC)) return false;
    bool b_atrasou = (uint16_t)(TCNT4 - ui16_ini) > ui16_alvo + UI16_ATRASO_MAX;
    uint16_t ui16_v = b_atrasou ? ADC_ERRO : adcLer(ipin);
    soltar(xMutexADC);
    if (ui16_v == ADC_ERRO) return false;
    if (ui16_v <= ADC_SAT_MIN || ui16_v >= ADC_SAT_MAX) b_saturou = true;
    ul_soma  += ui16_v;
    ul_soma2 += (uint32_t) ui16_v * ui16_v;
  }
  float f_media = (float) ul_soma / NUM_AMOSTRAS_CICLO;
  f_var = (float) ul_soma2 / NUM_AMOSTRAS_CICLO - f_media * f_media;
  return true;
}

st_medida_t medirRms(uint8_t ipin, float f_fator, float f_minimo) {
  st_medida_t st_m = { MED_FALHOU, 0 };
  float f_soma = 0, f_var;
  bool b_saturou = false;
  uint8_t ui8_ok = 0;
  for (uint8_t i = 0; i < NUM_TENTATIVAS_REDE && ui8_ok < NUM_CICLOS_REDE; i++) {
    esperarVezADC();
    if (medirCicloRede(ipin, f_var, b_saturou)) { f_soma += f_var; ui8_ok++; }
  }
  if (ui8_ok == 0) return st_m;
  st_m.f_bruto = sqrt(f_soma / ui8_ok) * voltsPorPassoAtual() * f_fator;
  if (b_saturou)                    st_m.en_status = MED_SATUROU;
  else if (st_m.f_bruto < f_minimo) st_m.en_status = MED_ZERO;
  else                              st_m.en_status = MED_OK;
  return st_m;
}

// copia as duas medidas; false = nao conseguiu o mutex
bool lerRede(st_medida_t &st_v, st_medida_t &st_a) {
  if (!pegar(xMutexLeit)) return false;
  st_v = st_vRede; st_a = st_iFase;
  soltar(xMutexLeit);
  return true;
}

// ---- ajuste + EEPROM ----
st_ajuste_t lerAjuste() {
  st_ajuste_t st_aj = { 1.0, 1.0 };
  if (pegar(xMutexCfg)) { st_aj = st_ajuste; soltar(xMutexCfg); }
  return st_aj;
}

// valor final: 0 se nao ha medida valida
float valorCalibrado(const st_medida_t &st_m, float f_ajuste) {
  return st_m.en_status == MED_OK || st_m.en_status == MED_SATUROU ? st_m.f_bruto * f_ajuste : 0.0;
}

// um byte por vez: cada gravacao leva ~3,4 ms e o mutex nao fica preso pela struct inteira
bool gravarBytes(int i_end, const uint8_t *p_dados, size_t n) {
  for (size_t i = 0; i < n; i++) {
    if (!pegar(xMutexCfg)) return false;
    EEPROM.update(i_end + i, p_dados[i]);
    soltar(xMutexCfg);
  }
  return true;
}

void salvarAjusteSeMudou() {
  if (!b_ajusteNaoSalvo) return;
  st_ajuste_t st_aj = lerAjuste();
  uint16_t ui16_crc = crc16Modbus((const uint8_t *)&st_aj, sizeof(st_aj));
  if (!gravarBytes(END_AJUSTE, (const uint8_t *)&st_aj, sizeof(st_aj))) return;
  if (!gravarBytes(END_AJUSTE_CRC, (const uint8_t *)&ui16_crc, sizeof(ui16_crc))) return;
  b_ajusteNaoSalvo = false;
  ui8_voltasSalvo = NUM_VOLTAS_SALVO;
}

// no setup, antes das tasks. Vazia ou corrompida: fica em 1.000 e nao grava nada
bool carregarAjuste() {
  st_ajuste_t st_lido;
  uint16_t ui16_crc;
  EEPROM.get(END_AJUSTE, st_lido);
  EEPROM.get(END_AJUSTE_CRC, ui16_crc);
  if (crc16Modbus((const uint8_t *)&st_lido, sizeof(st_lido)) != ui16_crc) return false;
  if (!(st_lido.f_ajusteV >= F_AJUSTE_V_MIN && st_lido.f_ajusteV <= F_AJUSTE_V_MAX)) return false;
  if (!(st_lido.f_ajusteA >= F_AJUSTE_A_MIN && st_lido.f_ajusteA <= F_AJUSTE_A_MAX)) return false;
  st_ajuste = st_lido;
  return true;
}

void definirAjuste(bool b_tensao, float f_novo) {
  f_novo = b_tensao ? constrain(f_novo, F_AJUSTE_V_MIN, F_AJUSTE_V_MAX)
                    : constrain(f_novo, F_AJUSTE_A_MIN, F_AJUSTE_A_MAX);
  if (!pegar(xMutexCfg)) return;
  float &f_aj = b_tensao ? st_ajuste.f_ajusteV : st_ajuste.f_ajusteA;
  if (f_aj != f_novo) { f_aj = f_novo; b_ajusteNaoSalvo = true; }
  soltar(xMutexCfg);
}

// ---- botoes e telas de calibracao ----
// chamar a cada volta da TaskDisplay enquanto a tela for de calibracao
void botoesCalibracao(bool b_tensao) {
  static bool b_travado = false;
  static uint8_t ui8_voltas = 0;               // ha quantas voltas K2 ou K3 esta apertado
  static uint8_t ui8_voltasDois = 0;           // idem, os dois juntos
  bool b_k2 = apertado(ipinKEY2), b_k3 = apertado(ipinKEY3);

  if (!b_k2 && !b_k3) { ui8_voltas = 0; ui8_voltasDois = 0; b_travado = false; return; }
  if (b_k2 && b_k3) {                          // os dois por 1 s: volta para 1.000
    b_travado = true;                          // so ajusta de novo depois de soltar os dois
    if (ui8_voltasDois < 255) ui8_voltasDois++;
    if (ui8_voltasDois == NUM_VOLTAS_PADRAO) definirAjuste(b_tensao, 1.0);
    return;
  }
  if (b_travado) return;

  st_medida_t st_v, st_a;
  if (!lerRede(st_v, st_a)) return;
  if ((b_tensao ? st_v : st_a).en_status != MED_OK) return;   // sem sinal ou onda cortada: nao calibra

  if (ui8_voltas < 255) ui8_voltas++;
  bool b_rapido = ui8_voltas > NUM_VOLTAS_SEGURAR;
  if (ui8_voltas != 1 && !b_rapido) return;
  float f_passo = b_rapido ? F_PASSO_SEGURAR : F_PASSO_TOQUE;
  st_ajuste_t st_aj = lerAjuste();
  float f_atual = b_tensao ? st_aj.f_ajusteV : st_aj.f_ajusteA;
  definirAjuste(b_tensao, b_k3 ? f_atual * f_passo : f_atual / f_passo);
}

// "Tensao   220.2 V" | "sem rede" | "SATUROU" | "falhou"
void textoMedida(char *sz_saida, size_t n, const char *sz_nome, const st_medida_t &st_m,
                 float f_ajuste, uint8_t ui8_casas, char c_unidade) {
  char sz_num[12];
  if (st_m.en_status == MED_SATUROU)                          strcpy(sz_num, " SATUROU");
  else if (st_m.en_status == MED_FALHOU)                      strcpy(sz_num, "  falhou");
  else if (st_m.en_status == MED_ZERO && c_unidade == 'V')    strcpy(sz_num, "sem rede");
  else {
    dtostrf(valorCalibrado(st_m, f_ajuste), 6, ui8_casas, sz_num);
    snprintf(sz_saida, n, "%-8s%s %c", sz_nome, sz_num, c_unidade);
    return;
  }
  snprintf(sz_saida, n, "%-8s%s", sz_nome, sz_num);
}

// "Cal V    220.2 V" / "K2- K3+ x1.000*"   (* = falta salvar; salva ao sair com KEY1)
void telaCalibracao(bool b_tensao) {
  st_medida_t st_v, st_a;
  if (!lerRede(st_v, st_a)) return;
  st_ajuste_t st_aj = lerAjuste();
  char sz_l1[20], sz_l2[24], sz_num[10];
  if (b_tensao) textoMedida(sz_l1, sizeof(sz_l1), "Cal V", st_v, st_aj.f_ajusteV, 1, 'V');
  else          textoMedida(sz_l1, sizeof(sz_l1), "Cal A", st_a, st_aj.f_ajusteA, 2, 'A');
  dtostrf(b_tensao ? st_aj.f_ajusteV : st_aj.f_ajusteA, 1, 3, sz_num);
  snprintf(sz_l2, sizeof(sz_l2), "K2- K3+ x%s%s", sz_num, b_ajusteNaoSalvo ? "*" : "");
  escreverLinhas(sz_l1, sz_l2);
}

// ---- task ----
// prioridade 2, abaixo da TaskCP (3): tensao e corrente, 10 ciclos cada, 1x por segundo
void TaskRede(void *pvParameters) {
  (void) pvParameters;
  TickType_t tk_ultimo = xTaskGetTickCount();
  for (;;) {
    st_medida_t st_v = medirRms(ipinA_VREDE, F_FATOR_V, F_REDE_MINIMA);
    st_medida_t st_a = medirRms(ipinA_IFASE, F_FATOR_A, F_CORRENTE_MINIMA);
    if (pegar(xMutexLeit)) { st_vRede = st_v; st_iFase = st_a; soltar(xMutexLeit); }
    vTaskDelayUntil(&tk_ultimo, pdMS_TO_TICKS(1000));
  }
}
// <<<<<<<<<< fim do BLOCO 2

void lerBotoes() {
  static bool b_k1 = false, b_k2 = false, b_k3 = false;
  bool b_c1 = cliqueKEY(ipinKEY1, b_k1);
  bool b_c2 = cliqueKEY(ipinKEY2, b_k2);
  bool b_c3 = cliqueKEY(ipinKEY3, b_k3);

  if (b_c1) {                                  // KEY1: troca de tela 1 -> 2 -> 3 -> 1
    salvarAjusteSeMudou();
    ui8_telaAtual = (ui8_telaAtual % NUM_TELAS) + 1;
    lcd.clear();
  }
  if (ui8_telaAtual >= TELA_CAL_V) { botoesCalibracao(ui8_telaAtual == TELA_CAL_V); return; }
  if (!b_c2 && !b_c3) return;

  st_cfg_t st_c = lerCfg();
  if (ui8_telaAtual == 1 && b_c3) {            // Tela 1: KEY3 = LIB <-> BLQ (nao salva)
    if (st_c.b_liberado)              st_c.b_liberado = false;
    else if (podeLiberar(lerMed()))   st_c.b_liberado = true;   // sem cabo ou fora de B/C/D: fica BLQ
    else return;
  } else if (ui8_telaAtual == 3) {             // Tela 3: ajuste (salva na EEPROM)
    if (b_c2) st_c.b_modoFixo = !st_c.b_modoFixo;           // KEY2 = ALT <-> FIX
    if (b_c3) {                                              // KEY3 = +1 A (63 -> 6)
      st_c.ui8_limiteFixo = proximaOpcaoFix(st_c.ui8_limiteFixo);
    }
  } else {
    return;
  }
  mudarCfg(st_c);
}

// ============================== COMANDOS SERIAL (Aula 6) =====================
void imprimirAjuda() {
  imprimirLinhaF(F("Comandos: help | status | stack | med"));
  imprimirLinhaF(F("          lib | blq | alt | fix | lim <7|9|13|20|32|63>"));
}

void imprimirUmaStack(const __FlashStringHelper *sz_nome, TaskHandle_t x_task, uint16_t ui16_total) {
  esperarTx();
  Serial.print(sz_nome); Serial.print(uxTaskGetStackHighWaterMark(x_task));
  Serial.print(F(" de ")); Serial.println(ui16_total);
}

void imprimirStack() {
  esperarTx(); Serial.println(F("Stack livre (bytes que nunca foram usados):"));
  imprimirUmaStack(F("  CP       "), xTaskCP,       STACK_CP);
  imprimirUmaStack(F("  Blink    "), xTaskBlink,    STACK_BLINK);
  imprimirUmaStack(F("  Refs     "), xTaskRefs,     STACK_REFS);
  imprimirUmaStack(F("  Display  "), xTaskDisplay,  STACK_DISPLAY);
  imprimirUmaStack(F("  Serial   "), xTaskSerial,   STACK_SERIAL);
  esperarTx(); Serial.print(F("RAM livre acima do heap: ")); Serial.println(ramLivre());
}

// executa uma linha ja em minusculas; responde com o mutex da Serial pego
void executarComando(char *sz_cmd) {
  st_cfg_t st_c = lerCfg();
  st_med_t st_m = lerMed();
  bool b_mudou = true;
  bool b_ok = true;
  bool b_libNegado = false;

  if (!strcmp(sz_cmd, "help") || !strcmp(sz_cmd, "?")) { b_mudou = false; }
  else if (!strcmp(sz_cmd, "status")) { b_mudou = false; }
  else if (!strcmp(sz_cmd, "stack"))  { b_mudou = false; }
  else if (!strcmp(sz_cmd, "med"))    { b_mudou = false; b_relatorioLigado = !b_relatorioLigado; }
  else if (!strcmp(sz_cmd, "lib")) {
    if (podeLiberar(st_m)) st_c.b_liberado = true;
    else { b_libNegado = true; b_mudou = false; }
  }
  else if (!strcmp(sz_cmd, "blq"))    st_c.b_liberado = false;
  else if (!strcmp(sz_cmd, "alt"))    st_c.b_modoFixo = false;
  else if (!strcmp(sz_cmd, "fix"))    st_c.b_modoFixo = true;
  else if (!strncmp(sz_cmd, "lim ", 4)) {
    int i_val = atoi(sz_cmd + 4);
    if (i_val > 0 && i_val < 256 && opcaoFixValida((uint8_t) i_val)) st_c.ui8_limiteFixo = (uint8_t) i_val;
    else b_ok = false;
  }
  else b_ok = false;

  if (b_ok && b_mudou) mudarCfg(st_c);

  if (!serialPegar()) return;
  if (!b_ok) {
    esperarTx();
    Serial.println(F("ERRO (digite help)"));
  } else if (b_libNegado) {
    esperarTx();
    if (st_m.ui8_correnteCabo < LIMITE_MIN) Serial.println(F("ERRO | sem cabo (0 A): continua BLQ"));
    else { Serial.print(F("ERRO | estado ")); Serial.print(st_m.c_estadoCP); Serial.println(F(": continua BLQ")); }
  } else if (!strcmp(sz_cmd, "help") || !strcmp(sz_cmd, "?")) {
    imprimirAjuda();
  } else if (!strcmp(sz_cmd, "status")) {
    imprimirLeituras();
  } else if (!strcmp(sz_cmd, "stack")) {
    imprimirStack();
  } else if (!strcmp(sz_cmd, "med")) {
    esperarTx();
    Serial.println(b_relatorioLigado ? F("OK | envio das medicoes LIGADO (1x/s)")
                                     : F("OK | envio das medicoes DESLIGADO (use status)"));
  } else {
    st_c = lerCfg();
    esperarTx();
    Serial.print(F("OK | modo ")); Serial.print(st_c.b_modoFixo ? F("FIX") : F("ALT"));
    Serial.print(F(" | limite ")); Serial.print(st_c.ui8_limiteFixo);
    Serial.print(F(" A | ")); Serial.println(st_c.b_liberado ? F("LIB") : F("BLQ"));
  }
  serialSoltar();
}

// ============================== PROGRAMA =====================================
void setup() {
  Serial.begin(9600);
  Serial.println(F("EVSE Modo 3 - Mega 2560 (9600). Digite 'help'."));

  // Aula 5/7: malloc UMA vez, com checagem de NULL; nunca liberado
  p_ui16_burstCP = (uint16_t *) malloc(TAM_BURST_CP * sizeof(uint16_t));
  xMutexSerial   = xSemaphoreCreateMutex();
  xMutexCfg      = xSemaphoreCreateMutex();
  xMutexADC      = xSemaphoreCreateMutex();
  xMutexLeit     = xSemaphoreCreateMutex();
  if (p_ui16_burstCP == NULL || xMutexSerial == NULL || xMutexCfg == NULL ||
      xMutexADC == NULL || xMutexLeit == NULL) {
    Serial.println(F("ERRO: sem memoria (malloc/mutex). Parado."));
    pinMode(ipinLED, OUTPUT);
    for (;;) { digitalWrite(ipinLED, !digitalRead(ipinLED)); delay(100); }  // pisca rapido
  }

  configurarADC();
  configurarRelogioRede();
  carregarAjuste();
  configurarPwmCP();                                 // D11 comeca em +12 V continuo
  pinMode(ipinRELE, OUTPUT); aplicarRele(false);     // rele aberto no boot
  Serial.println(carregarCfgEeprom());               // antes das tasks (ja forca BLQ)

  memset(&st_leit, 0, sizeof(st_leit));
  st_leit.c_estadoCP = 'F';                          // ate o 1o burst do CP: falha
  st_leit.ui16_dutyX10 = DUTY_CONTINUO_MAIS12;
  medirRefs();                                       // escala do ADC antes das tasks

  BaseType_t x_ok = pdPASS;
  x_ok &= xTaskCreate(TaskCP,       "CP",       STACK_CP,       NULL, 3, &xTaskCP);
  x_ok &= xTaskCreate(TaskBlink,    "Blink",    STACK_BLINK,    NULL, 2, &xTaskBlink);
  x_ok &= xTaskCreate(TaskRefs,     "Refs",     STACK_REFS,     NULL, 2, &xTaskRefs);
  x_ok &= xTaskCreate(TaskDisplay,  "Display",  STACK_DISPLAY,  NULL, 1, &xTaskDisplay);
  x_ok &= xTaskCreate(TaskSerial,   "Serial",   STACK_SERIAL,   NULL, 1, &xTaskSerial);
  x_ok &= xTaskCreate(TaskRede,     "Rede",     STACK_REDE,     NULL, 2, &xTaskRede);
  if (x_ok != pdPASS) Serial.println(F("ERRO: sem memoria para criar as tasks"));
  Serial.print(F("RAM livre acima do heap: ")); Serial.println(ramLivre());
}

void loop() {
  // vazio: quem trabalha sao as tasks
}

// ============================== TASKS ========================================
void TaskBlink(void *pvParameters) {
  (void) pvParameters;
  pinMode(ipinLED, OUTPUT);
  TickType_t tk_ultimo = xTaskGetTickCount();
  for (;;) {
    digitalWrite(ipinLED, !digitalRead(ipinLED));
    vTaskDelayUntil(&tk_ultimo, pdMS_TO_TICKS(500));
  }
}

void TaskDisplay(void *pvParameters) {
  (void) pvParameters;
  iniciarDisplay();
  iniciarBotoes();
  escreverLinhas("EVSE Modo 3", "iniciando...");
  vTaskDelay(pdMS_TO_TICKS(1000));
  lcd.clear();

  TickType_t tk_ultimo = xTaskGetTickCount();
  for (;;) {
    lerBotoes();
    st_med_t st_m = lerMed();
    st_cfg_t st_c = lerCfg();

    // BLQ automatico: carro saiu (A), erro/falha (E/F) ou sem cabo (0 A)
    if (st_c.b_liberado && !podeLiberar(st_m)) {
      st_c.b_liberado = false;
      mudarCfg(st_c);
    }

    if (ui8_voltasSalvo > 0) { ui8_voltasSalvo--; escreverLinhas("Ajuste salvo", ""); }
    else switch (ui8_telaAtual) {                            // E/F: mesma tela, so muda o estado
      case 1: telaPrincipal(st_c, st_m); break;
      case 2: telaMedicoes(st_m);        break;
      case 3: telaAjuste(st_c);          break;
      case TELA_CAL_V: telaCalibracao(true);  break;
      case TELA_CAL_A: telaCalibracao(false); break;
    }
    vTaskDelayUntil(&tk_ultimo, pdMS_TO_TICKS(100));    // 10x por segundo
  }
}

void TaskCP(void *pvParameters) {
  (void) pvParameters;
  TickType_t tk_ultimo = xTaskGetTickCount();
  for (;;) {
    medirCP();
    if (xTaskRede != NULL) xTaskNotifyGive(xTaskRede);   // vez da rede usar o ADC
    vTaskDelayUntil(&tk_ultimo, pdMS_TO_TICKS(40));     // 2 ticks do WDT (~16 ms) = ~32 ms (debounce de 2 -> <= ~69 ms)
  }
}

void TaskRefs(void *pvParameters) {
  (void) pvParameters;
  TickType_t tk_ultimo = xTaskGetTickCount();
  for (;;) {
    medirRefs();
    vTaskDelayUntil(&tk_ultimo, pdMS_TO_TICKS(250));    // 4x por segundo
  }
}

// Aula 6: parser nao bloqueante (le o que chegou, executa no Enter ou apos 1 s parado)
void TaskSerial(void *pvParameters) {
  (void) pvParameters;
  static char sz_linha[24];
  uint8_t ui8_tam = 0;
  TickType_t tk_relatorio  = xTaskGetTickCount();
  TickType_t tk_ultimoChar = tk_relatorio - TK_PAUSA_RELATORIO;   // comeca sem pausa
  for (;;) {
    if ((TickType_t)(xTaskGetTickCount() - tk_relatorio) >= pdMS_TO_TICKS(1000)) {
      tk_relatorio += pdMS_TO_TICKS(1000);
      bool b_digitando = (TickType_t)(xTaskGetTickCount() - tk_ultimoChar) < TK_PAUSA_RELATORIO;
      if (b_relatorioLigado && !b_digitando && serialPegar()) {              // relatorio 1x por segundo
        imprimirLeituras();
        serialSoltar();
      }
    }
    while (Serial.available() > 0) {
      char c = (char) Serial.read();
      tk_ultimoChar = xTaskGetTickCount();
      if (c == '\r' || c == '\n') {
        if (ui8_tam > 0) {
          sz_linha[ui8_tam] = '\0';
          executarComando(sz_linha);
          ui8_tam = 0;
        }
      } else if (ui8_tam < sizeof(sz_linha) - 1) {
        sz_linha[ui8_tam++] = (char) tolower(c);
      }
    }
    // terminal sem Enter (SimulIDE, Monitor Serial em "No line ending"):
    // 1 s sem chegar nada = fim do comando
    if (ui8_tam > 0 && (TickType_t)(xTaskGetTickCount() - tk_ultimoChar) >= TK_FIM_COMANDO) {
      sz_linha[ui8_tam] = '\0';
      executarComando(sz_linha);
      ui8_tam = 0;
    }
    vTaskDelay(pdMS_TO_TICKS(20));
  }
}
