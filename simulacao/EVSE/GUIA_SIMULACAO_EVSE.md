# Guia — Simulação do EVSE_Mega contra a Bancada (SimulIDE 1.1.0-SR2)

> Estado em 2026-12-03: circuito, builds e diagnósticos prontos. Os **cenários B em diante
> não rodam no SimulIDE**: a RX serial é limitação do simulador (E1) e, sem depender da RX,
> o EVSE mede a rede de forma instável e para ao entrar em B (E2). Ver as seções 6 e 7.
> Os cenários ficam para a bancada física.

## 1. Arquivos

| Arquivo | O que é |
| :--- | :--- |
| `gerar_circuito_evse.py` | Gera os dois circuitos a partir de `simulacao/Bancada/circuito_bancada_mega_placa.sim1` (veículo) + a frente analógica da placa EVSE. Rode na raiz: `python simulacao/EVSE/gerar_circuito_evse.py`. |
| `circuito_evse_bancada.sim1` | **(a) Teste do EVSE:** EVSE na `BRIDGE_COM1`; Bancada no terminal `SERIAL BANCADA 9600`. |
| `circuito_evse_bancada_devsandbox.sim1` | **(b) Uso com o app DevSandbox:** Bancada na `BRIDGE_COM1`; EVSE no terminal `SERIAL EVSE 9600`. |
| `capturas/` | Capturas só da janela do SimulIDE. |
| `diag/` | Diagnósticos, fora do firmware padrão (seção 7): `rx_adc/` + `circuito_diag_rx_adc.sim1` (E1); `evse_status/diag_status.cpp` + `montar_evse_diag.py` + `circuito_evse_bancada_diag.sim1` (E2). Os `build/` são ignorados pelo git. |

Regra da ponte serial: o HHD gratuito tem só o par **COM1 ↔ COM2**. Cada circuito tem
**um único** `SerialPort` (COM1), ligado a um Mega; o outro Mega fica num `SerialTerm`.
O gerador confere isso (`assert`) e cada rede serial (`EVSE_RX/TX`, `BANCADA_RX/TX`) liga só dois pinos.

## 2. Gerar os .hex

```powershell
# EVSE (arduino-cli do Arduino IDE 2): build normal e build da simulação
$cli = "C:\Program Files\Arduino IDE\resources\app\lib\backend\resources\arduino-cli.exe"
& $cli compile -b arduino:avr:mega --warnings all --output-dir firmware\EVSE_Mega\build firmware\EVSE_Mega
& $cli compile -b arduino:avr:mega --warnings all `
  --build-property "compiler.cpp.extra_flags=-DRELACAO_TC_IFASE=4000.0f" `
  --output-dir firmware\EVSE_Mega\build\simulacao firmware\EVSE_Mega
# Bancada (veículo)
"C:\Program Files\Arduino IDE\resources\app\lib\backend\resources\arduino-cli.exe" compile --fqbn arduino:avr:mega --output-dir firmware\Bancada\build firmware\Bancada   (ou Arduino IDE: abrir firmware\Bancada\Bancada.ino, placa Mega 2560, Sketch > Exportar binário compilado)
```

Os circuitos carregam `../../firmware/EVSE_Mega/build/simulacao/EVSE_Mega.ino.hex` e
`../../firmware/Bancada/build/Bancada.ino.hex` (caminhos relativos).

### Achado: TC de fase 1000:1 com burden 448,9 Ω

Com 1000:1 e 448,9 Ω, o A1 satura (2,5 V de pico sobre o offset de 2,5 V) em
**~3,9 A RMS**: 2,5 / √2 / 448,9 × 1000. Isso é incompatível com a faixa de 6 a 63 A, e é
preciso outro TC ou outro burden (**PENDENTE**, decisão do usuário). Em `config.h`:
`#ifndef RELACAO_TC_IFASE` → padrão **1000** (placa); só o `.hex` da simulação usa
`-DRELACAO_TC_IFASE=4000`. Na simulação, a fonte `TC fase` (2,5 ± 1,2 V, 60 Hz) dá
0,849 V RMS → **7,6 A** quando o relé D2 fecha.

## 3. Abrir e ligar

1. HHD Virtual Serial Port Tools: par `COM1 ↔ COM2` ativo.
2. `simulide.exe` **1.1.0-SR2** → `Ctrl+O` → o circuito (a) ou (b) → **Power Circuit**.
   O console mostra `Firmware successfully loaded` (2×) e `Connected to COM1`.
3. (a) script/terminal na **COM2, 9600** fala com o EVSE; a Bancada é comandada pelo
   terminal `SERIAL BANCADA 9600` (`Send Text` + **Send Value = 10**, porque a Bancada só executa com `\n`).
   (b) app DevSandbox na **COM2, 9600** (Bancada); o EVSE fica no terminal `SERIAL EVSE 9600`.

## 4. Circuito (frente analógica da placa)

| Bloco | Montagem | Valor esperado |
| :--- | :--- | :--- |
| Geração do CP | D11 → R13 → U11.1 (comparador vs 2,5 V, ±12 V) → R10 1 kΩ → CP; C18 1 nF | +12 V em A |
| Medição do CP (A5) | R14 100k / R15 27k / R18 33k → buffer U11.2 → somador U13.1 (+2,5 V, ganho 2) | `ADC_VA = 2,5 + 0,206·V_CP` (medido 4,944 V com V_CP 11,92 V) |
| Referências | R6/R4 → U1.1/U1.2 → A7, A8 (2,5 V); U5 2,495 V → A9 | Vref 5,005 V (TL431 OK) |
| PP (A6) | R17 470 Ω a +5 V, R21 10 Ω + C21 100 nF | 1,624 V com `cabo 4` (220 Ω) |
| +14 V (A3) | R7 100k / R8 10k | 13,99 V |
| Rede (A0) | WaveGen 2,5 ± 2,45 V, 60 Hz | ~222 V |
| TC fase (A1) | WaveGen pelo contato do relé D2; R36 100k a 2,5 V | 0 A aberto / 7,6 A fechado |
| TC diferencial (A2) | 2,5 V fixo | 0 mA |
| Relé D2 | RelaySPST + LED3 | — |
| Veículo | Mega da Bancada real (`firmware/Bancada`): CP por relés D22–D31, PP por MOSFETs D4–D9 | — |

**Dois Megas rodam juntos** no 1.1.0-SR2 a ~100% de velocidade real.

## 5. Cenários

| Cenário | Resultado | Medido |
| :--- | :--- | :--- |
| Abrir/ligar (a) e (b) | **passou** | `capturas/00a_config_a_evse_com1.png`, `00b_config_b_bancada_com1.png` |
| A — sem veículo, +12 V | **passou** | V_CP 11,92 V; A5 4,944 V; CP 11,9 V (A), relé ABERTO |
| `SET_I=16`, `STATUS` | **passou só byte a byte (60 ms) e não sempre** | `OK: I_evse = 16 A`; STATUS completo (~600 bytes, stack da comunicação 118/512) |
| B — PWM min(I_evse, I_cabo) | **falhou no SimulIDE** | a Bancada executa `cabo 4` / `estado bx` (V_CP 8,858 V, PP 1,624 V), mas o EVSE lê PP = 1022 (5 V) e para por inteiro: nem o controle leva o CP a −12 V (`capturas/diag_e2_apos_estado_B.png`) |
| C, volta a B e A, PP 13/20/32/63 A, E, sobrecorrente 4×, `REARMAR` | **não executados** (dependem de B) | — |

A Bancada é comandada pelo terminal dela (`Send Text` + `Send Value` = 10). Na automação,
isso foi feito por UI Automation, sem teclado.

## 6. Problemas encontrados no SimulIDE

1. **TX > 64 bytes trava (resolvido no firmware):** a TX passou a usar
   `saida_serial.*` (polling do UDRE + `taskYIELD`, mesmo padrão da `lib/SaidaSerial` da Bancada).
   A RX continua na `Serial`.
2. **Task de comunicação com 320 bytes de stack para no meio da 1ª linha de evento**,
   embora o STATUS indique ~200 bytes livres; com 512 (e 768) roda normal. A stack subiu para
   512 em `tarefas.cpp`. A causa raiz não foi isolada.
3. **RX do EVSE perde bytes e "morre"** (não recebe mais nada) quando os comandos chegam em
   rajada, inclusive pelo `SerialTerm`. Byte a byte com 60 ms ajuda, mas falha às vezes.
   O SimulIDE 2.0 se comporta igual. O E1 (seção 7) mostrou que isso é **limitação do simulador**,
   e não do firmware nem do ADC.
4. **RMS da rede instável e parada em B**: ver o E2 (seção 7).

## 7. Diagnósticos (fora do firmware padrão)

### E1 — RX mínima (`diag/rx_adc/rx_adc.ino`, `diag/circuito_diag_rx_adc.sim1`)

Um Mega com FreeRTOS: a task "adc" (prioridade 2) e a task "eco" (prioridade 1) devolvem cada
byte recebido (RX pela HardwareSerial) por polling do UDRE0. Para gerar e testar:
`python simulacao/EVSE/diag/gerar_circuito_diag.py [--sem-adc | --sem-carga]`, depois
abrir o circuito, ligar e mandar uma rajada de 36 bytes pela COM2.

| Variante | Task "adc" | Eco de 36 bytes |
| :--- | :--- | :--- |
| padrão | ~35 ms de `analogRead` (prescaler /32) + 1 tick | **0** |
| `SEM_ADC` | ~35 ms de laço ocupado em `micros()` + 1 tick | **0** |
| `SEM_CARGA` | só `vTaskDelay(3)` | **16** e depois nada (`capturas/diag_e1_rx_sem_carga.png`) |

**Conclusão:** mesmo sem ADC e sem carga, o SimulIDE 1.1.0-SR2 perde bytes de RX com FreeRTOS.
É limitação do simulador, e a investigação da RX foi encerrada. A Bancada funciona porque
lê linhas curtas e o app espera a resposta. Em hardware real não há evidência de problema.

### E2 — STATUS periódico sem RX (`diag/evse_status/`, `diag/circuito_evse_bancada_diag.sim1`)

`python simulacao/EVSE/diag/montar_evse_diag.py` copia o firmware para
`diag/evse_status/build/EVSE_Mega/`, junta `diag_status.cpp` (uma task criada num construtor
estático que imprime `#D ...` a cada 2 s pela `saida_serial`) e compila. O firmware padrão
não muda.

Resultado (configuração (a), Bancada pelo terminal dela):

```
#D t=1 E=A m=0 cp=11.9/11.9 A o=0 d=0.0 r=0 ie=0.0 Vr=147.1 If=0.00 pp=1022 Ic=0 n=125
#D t=2 E=A ...                                        Vr=298.7 ...            n=249
#D t=3 E=A ...                                        Vr=18.3  ...            n=373
#D t=4 / 5 / 6 / 7                                    Vr=241.0 / 209.6 / 147.1 / 295.3
(estado bx) -> nenhuma linha a mais; V_CP 8,858 V contínuo (o EVSE não gera PWM nem -12 V)
```

- **RMS da rede oscila de 18 a 299 V** com a mesma fonte (2,5 ± 2,45 V, ~222 V). A sequência
  se repete igual em duas execuções, ou seja, é determinística (efeito de janela/fase) e não ruído.
- **Base de tempo incoerente:** `millis()` avança 1 s a cada print de "2 s" de ticks do FreeRTOS,
  e ~124 ciclos de leitura cabem em cada print (o esperado seria ~40 com uma janela de 33 ms + 1 tick).
- **PP lido = 1022 (5 V)** com 1,624 V na rede PP (A6 ligado por R21 10 Ω, ligação conferida).
- **Ao entrar em B, o MCU do EVSE para por inteiro:** não saem mais `#D` nem eventos, e o
  controle (prioridade 3, timeout de 300 ms) também não leva o CP a −12 V.

**Causa provável (a decidir pelo Maestro/usuário):** as medições dependem de janelas de tempo
em `micros()` (`medicoes_ler_rede`: 33 ms; `medicoes_ler_cp`: 1,2 ms), em laços `do-while` sem
limite de iterações. No SimulIDE, a base de tempo do Timer0 (millis/micros) não bate com o tick do
FreeRTOS (WDT), e as leituras do ADC saem incoerentes (A6). Com isso, a janela de RMS não cobre
ciclos inteiros (RMS dependente da fase). Se `micros()` parar, a task de leitura fica presa no
`do-while`. O travamento total, inclusive do controle, indica que as interrupções (tick) também
pararam, o que é coerente com o modelo AVR do SimulIDE e não só com o nosso código.
Robustez possível no firmware, **não aplicada**: janelas por número fixo de amostras em vez
de `micros()`, ou limite de iterações nos `do-while`.
