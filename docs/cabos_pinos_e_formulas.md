# carregador-VE — Cabos, pinos e fórmulas
Norma: IEC 61851-1:2010 (Tabela B.3) · Rc entre PP e PE, ±3 % · Placa: R17 470 Ω para +5 V → A6

**Fórmulas desta tabela**
- V no A6 = Vcc × Rc ÷ (Rc + 470) → com Vcc = 5 V: 1500 Ω → 5 × 1500 ÷ 1970 = 3,81 V
- ADC do A6 = 1023 × Rc ÷ (Rc + 470) (não depende do Vcc se o +5 V do R17 for o AVCC)
- Duty do CP (%): 6 a 51 A → **D = I ÷ 0,6** · 51 a 80 A → **D = I ÷ 2,5 + 64**
- Volta (o que o carro lê): 10 a 85 % → **I = D × 0,6** · 85 a 96 % → **I = (D − 64) × 2,5**
- Registrador: **OCR1A = D ÷ 100 × 16000** (Timer1, TOP = ICR1 = 15999 → 1 kHz)

| Corrente | R no PP (cabo) | V no A6 | ADC | Duty CP | OCR1A | Obs. |
|---|---|---|---|---|---|---|
| 4 A | — | — | — | — | — | NÃO permitido (mínimo 6 A) |
| 6 A | — | — | — | 10,0 % | 1600 | mínimo da norma, só pelo CP |
| 7 A | — | — | — | 11,7 % | ~1867 | só pelo CP (não existe cabo) |
| 13 A | 1500 Ω | 3,81 V | ~779 | 21,7 % | ~3467 | cabo |
| 20 A | 680 Ω | 2,96 V | ~605 | 33,3 % | ~5333 | cabo |
| 32 A | 220 Ω | 1,59 V | ~326 | 53,3 % | ~8533 | cabo |
| 63 A (3F) / 70 A (1F) | 100 Ω | 0,88 V | ~179 | 89,2 % / 92,0 % | ~14272 / ~14720 | cabo |
| sem cabo | aberto | 5,00 V | ~1023 | — | — | não carrega |

Corrente anunciada no CP = menor entre o limite escolhido e o limite do cabo.

## Entradas analógicas (Mega 2560) — do ADC até o valor real
**Passo 1 — escala do ADC (sempre):** **Vpasso = 2,495 V ÷ ADC_A9** (TL431; A9 lê ~510 → ~4,89 mV/passo).
Se o ADC_A9 sair de 450 a 570, usar o nominal 5 V ÷ 1023. AVCC real = 1023 × Vpasso.

**Passo 2 — tensão no pino:** **V_An = ADC_An × Vpasso**

**Passo 3 — valor real (tabela):**

| Pino | Sinal | Circuito (esquemático) | Fórmula: valor real | Volta: V no pino | Faixa no pino | Resolução (1 passo) |
|---|---|---|---|---|---|---|
| A0 | VGRID (rede) | divisor 10k/(10k+60k) = 10/70 → buffer U13.2 → média com +5 V (R28/R33 10k): V_A0 = ½ × (5 + 10/70 × Vtrafo) = 2,5 + 5/70 × Vtrafo | **Vtrafo = (V_A0 − Vmeio) × 14** · **Vrede = Vtrafo × N** · **Vrede(rms) = RMS(V_A0 − Vmeio) × 14 × N** (trafo 220 V / 15+15 V, VtrAC = meio enrolamento: N = 220 ÷ 15 ≈ 14,67 → × 205,3) | V_A0 = Vmeio + Vrede ÷ (14 × N) | ~1,0 a 4,0 V com 220 V rms (2,5 ± 1,515 V) | ~1,0 V de rede |
| A1 | IFASE (TC1) | TC 1000:1 → burden R36 470 Ω // trimpot 10k = 448,9 Ω, sobre +2V5BUFF2 | **I(rms) = RMS(V_A1 − V_A8) ÷ 448,9 × 1000** | V_A1 = V_A8 + I × 448,9 ÷ 1000 | 2,5 ± 2,5 V → até 5,57 A pico = **3,9 A rms (satura)** | ~11 mA |
| A2 | IDIFF (TC2, fuga) | igual ao A1 (R41 470 Ω // trimpot) | **I(mA rms) = RMS(V_A2 − V_A8) ÷ 448,9 × 1 000 000** | igual ao A1 | igual ao A1 | ~11 mA (**ruim para fuga de 30 mA**) |
| A3 | +14V | divisor R7 100k / R8 10k = 1/11 | **V14 = V_A3 × 11** | V_A3 = V14 ÷ 11 (14 V → 1,27 V, ADC ~260) | 0 a 5 V (até 55 V) | ~54 mV |
| A5 | CP | ganho 33k / (127k + 33k) = 0,206 sobre +2V5BUFF | **Vcp = (V_A5 − V_A7) ÷ 0,206** | V_A5 = V_A7 + 0,206 × Vcp | 0,03 V (−12 V) a 4,97 V (+12 V) | ~24 mV de CP |
| A6 | PP | R17 470 Ω para +5 V, Rc do cabo para PE | **Rc = 470 × V_A6 ÷ (Vcc − V_A6)** · ou só com ADC: **Rc = 470 × ADC ÷ (1023 − ADC)** | V_A6 = Vcc × Rc ÷ (Rc + 470) | 0,88 V (100 Ω) a 5 V (aberto) | varia (melhor perto de 1500 Ω) |
| A7 | +2V5BUFF | referência de 2,5 V (buffer) | zero do CP (entra no A5) | — | 2,5 V (ADC ~511) | — |
| A8 | +2V5BUFF2 | referência de 2,5 V (buffer) | zero dos TCs (entra no A1 e A2) | — | 2,5 V (ADC ~511) | — |
| A9 | +2V495 (TL431) | referência de 2,495 V | **Vpasso = 2,495 ÷ ADC_A9** | — | 2,495 V (ADC ~510) | — |

**Observações**
- **A0 — o centro não é o A7:** o meio da senoide é **Vmeio = +5 V ÷ 2** (média com o +5 V pelo R28/R33). O jeito mais preciso: **Vmeio = média do A0 em 1 ciclo** (a média de uma senoide é o centro dela). **CONFIRMAR N** (etiqueta do trafo); a diferença é corrigida na calibração (tela `Cal V`).
- **RMS (A0, A1, A2):** RMS(x) = √( soma de x² ÷ n ), sempre tirando o zero antes de elevar ao quadrado. No firmware (A0 e A1): 10 ciclos de 60 Hz com 64 amostras cada, 1x por segundo; o zero é a média de cada ciclo.
- **A1/A2:** **CONFIRMAR** a relação do TC e o ajuste do trimpot; com 1000:1 e 448,9 Ω o TC satura em ~3,9 A rms e cada passo do ADC vale ~11 mA.
- **A6:** a fórmula só com o ADC vale se o +5 V do R17 for o mesmo AVCC (**CONFIRMAR**). Faixas usadas no firmware: < 70 Ω inválido · < 160 Ω 63 A · < 450 Ω 32 A · < 1000 Ω 20 A · < 2700 Ω 13 A · acima disso fora da norma · V_A6 ≥ Vcc − 0,05 V = sem cabo.

Estados do CP (patamar alto, ±1 V): A 12 V · B 9 V · C 6 V · D 3 V · E 0 V · F −12 V → no A5 (Vcp × 0,206 + 2,5): 4,97 · 4,35 · 3,74 · 3,12 · 2,50 · 0,03 V.
### Estados do CP convertidos para o A5 (0 a 5 V)
V_A5 = 2,5 + 0,206 × Vcp · ADC = V_A5 ÷ 4,892 mV (Vpasso típico) · faixa aceita = patamar ± 1 V

| Estado | Vcp (patamar alto) | V no A5 | ADC | Faixa aceita no CP | Faixa no A5 | Faixa no ADC |
|---|---|---|---|---|---|---|
| A (sem carro) | +12 V | 4,97 V | ~1016 | 11 a 13 V | 4,77 a 5,00 V (13 V passaria de 5 V) | ~974 a 1023 |
| B (conectado) | +9 V | 4,35 V | ~890 | 8 a 10 V | 4,15 a 4,56 V | ~848 a 932 |
| C (carregar) | +6 V | 3,74 V | ~764 | 5 a 7 V | 3,53 a 3,94 V | ~722 a 806 |
| D (ventilação) | +3 V | 3,12 V | ~637 | 2 a 4 V | 2,91 a 3,32 V | ~595 a 679 |
| E (curto) | 0 V | 2,50 V | ~511 | −1 a +1 V | 2,29 a 2,71 V | ~469 a 553 |
| F (falha) | −12 V | 0,03 V | ~6 | −13 a −11 V | 0,00 a 0,23 V | ~0 a 48 |

Entre as faixas (ex.: A5 entre 4,56 e 4,77 V) o firmware considera F (falha).

No firmware atual, A0 (tensão) e A1 (corrente) são lidos e têm calibração pelos botões (telas 4 `Cal V` e 5 `Cal A`, salva na EEPROM). O A2 (fuga) ainda não é lido.

## Saídas (e entradas digitais) — pino e função
| Pino | Sinal (esquemático) | Tipo | Função | No firmware atual |
|---|---|---|---|---|
| D11 | GPIO_PWM_D11 = OC1A (Timer1) | saída PWM 1 kHz | gera o CP: +12 V fixo (A / bloqueado), PWM ±12 V com duty = corrente anunciada (tabela acima, OCR1A = duty × 16000, TOP 15999), −12 V fixo (falha F) · **CONFIRMAR polaridade do U11.1** | ainda não |
| D2 | GPIO_RLY | saída digital | Q1 (D882) → RLY1 (fase) + RLY2 (neutro): liga a energia para o carro só no estado C/D | ainda não |
| D17 | D17_BTPWR | saída digital | HIGH → Q7 (NPN) conduz → Q8 (PNP) liga o +5Vcomm do módulo Bluetooth | ainda não |
| D18 / D19 | TX1 / RX1 (Serial1) | serial 9600 | módulo Bluetooth HC (P19) | ainda não |
| D1 / D0 | TX0 / RX0 (Serial) | serial 9600 | USB: comandos (help, status, stack, med, lib, blq, alt, fix, lim) e medições | sim |
| D13 | LED "L" da placa Mega | saída digital | pisca a cada 500 ms (mostra que o FreeRTOS está rodando) | sim |
| D23 / D25 / D27 / D29 | LCD DB7 / DB6 / DB5 / DB4 | saída digital | dados do LCD 16×2 (4 bits, ligação da Aula 8) | sim |
| D39 / D41 / D43 | LCD E / RW / RS | saída digital | controle do LCD | sim |
| D45 | LCD V0 | saída PWM | contraste (analogWrite 64) | sim |
| D47 / D49 | LCD VDD / VSS | saída digital | alimentação do LCD pelo pino (HIGH / LOW) | sim |
| D51 / D53 | LCD pino 15 / pino 16 | saída digital | backlight (LOW / HIGH, como na Aula 8) | sim |
| D10 / D9 / D8 | KEY1 / KEY2 / KEY3 (antigo encoder CLK / DT / SW) | entrada (pull-up 10k + 100 nF) | KEY1 troca a tela · KEY2 ALT/FIX (tela 3) · KEY3 LIB/BLQ (tela 1) ou próximo limite (tela 3) · telas 4 e 5 (calibração): KEY2 diminui, KEY3 aumenta, KEY1 salva ao sair · apertado = LOW · **CONFIRMAR pinos** | sim |