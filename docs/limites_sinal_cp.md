# Limites do sinal do CP (PWM)

Norma: IEC 61851-1:2010, Anexo A, Tabelas A.1, A.3 e A.5.

## Subida e descida

| Item | Mínimo | Máximo | Como medir |
|---|---|---|---|
| Subida (Trg) | a norma não define | **2 µs** | de 10 % a 90 % |
| Descida (Tfg) | a norma não define | **2 µs** | de 90 % a 10 % |
| Acomodação até 95 % (Tsg) | **3 µs** (a norma chama de "minimum settling time") | a norma não define | até 95 % do valor final |

**Onde medir:** em **Vg**, a saída do gerador, **antes** do resistor de 1 kΩ. Na placa: saída do U11.1, antes do R10.

De −12 V a +12 V, 10 % = −9,6 V e 90 % = +9,6 V. São 19,2 V em no máximo 2 µs, ou seja, o amp-op precisa de **pelo menos 9,6 V/µs** de *slew rate* (conta nossa, não é valor da norma).

Depois do R10 a borda fica mais lenta por causa da capacitância do cabo. Isso é normal e não entra no limite de 2 µs. Estimativa sem carro: 2,2 × 1 kΩ × 3100 pF ≈ 6,8 µs.

## Outros limites do sinal

| Item | Mínimo | Nominal | Máximo | Onde |
|---|---|---|---|---|
| Nível positivo, sem carga | 11,4 V | 12 V | 12,6 V | Vg |
| Nível negativo, sem carga | −12,6 V | −12 V | −11,4 V | Vg |
| Frequência | 995 Hz | 1000 Hz | 1005 Hz | — |
| Largura do pulso | nominal − 25 µs | conforme a corrente | nominal + 25 µs | Vg, na passagem por 0 V |
| Duty | nominal − 1 ponto | conforme a corrente | nominal + 1 ponto | — |
| Resistor R1 (R10 na placa) | 970 Ω | 1000 Ω | 1030 Ω | — |
| Capacitância Cs + cabo | — | Cs recomendado: 300 pF | 3100 pF | CP |

## Níveis no CP por estado (Va, ±1 V, patamar alto)

| Estado | Mínimo | Nominal | Máximo |
|---|---|---|---|
| A | 11 V | 12 V | 13 V |
| B | 8 V | 9 V | 10 V |
| C | 5 V | 6 V | 7 V |
| D | 2 V | 3 V | 4 V |
| E | −1 V | 0 V | 1 V |
| F | −13 V | −12 V | −11 V |

## O que mais medir na placa

Norma = valor da IEC 61851-1:2010. Projeto = valor do esquemático ou conta nossa.

### Sinal do CP

| # | O que medir | Onde | Esperado | Origem |
|---|---|---|---|---|
| 1 | Polaridade: D11 em nível alto dá +12 V? | D11 e saída do U11.1, dois canais | os dois sobem juntos; se não, `B_D11_ALTO_MAIS12V = false` | projeto |
| 2 | CI montado no U11 | marcação do componente | TL072 | projeto |
| 3 | Alimentação do U11 | trilhos ±14 V | ~ +13,4 V e −13,4 V | projeto |
| 4 | Borda no D11 | pino D11 | bem menor que 1 µs; se for rápida aqui e lenta no U11.1, o problema está no U11 | projeto |
| 5 | R10 (R1 da norma) | placa desligada | 970 a 1030 Ω | norma |
| 6 | C18 entre CP e terra | marcação do componente | a norma recomenda 300 pF; o esquemático tem 1 nF, o que deixa até 2100 pF para o cabo | norma / projeto |
| 7 | Patamar negativo com o carro ligado (B, C, D) | CP | continua em −12 V (±1 V); se subir, falta o diodo do carro | norma |

### Duty por corrente

Medir na passagem por 0 V. Tolerância: ±1 ponto percentual. Até 51 A, 1 ponto equivale a 0,6 A.

| Corrente | Duty mínimo | Duty nominal | Duty máximo | Pulso nominal |
|---|---|---|---|---|
| 7 A | 10,7 % | 11,7 % | 12,7 % | 117 µs |
| 9 A | 14,0 % | 15,0 % | 16,0 % | 150 µs |
| 13 A | 20,7 % | 21,7 % | 22,7 % | 217 µs |
| 20 A | 32,3 % | 33,3 % | 34,3 % | 333 µs |
| 32 A | 52,3 % | 53,3 % | 54,3 % | 533 µs |
| 63 A | 88,2 % | 89,2 % | 90,2 % | 892 µs |

### Tempos (Tabela A.7)

| # | O que medir | Limite |
|---|---|---|
| 8 | Carro sai de C ou D (S2 abre) até o contator abrir | máx. **100 ms** |
| 9 | Carro pede carga (C ou D) até ligar a energia | 3 s |
| 10 | Falha (tensão do CP fora da faixa etc.) até o contator abrir | máx. 3 s |
| 11 | Volta para A até desligar o PWM | máx. 3 s |
| 12 | Volta para A até o +12 V fixo | máx. 2 s |
| 13 | Comando externo até mudar o duty | 10 s |

Nos itens 8 e 10, medir no **contato** do relé, não só no D2: o relé tem o próprio atraso. Usar uma carga de baixa tensão no contato, sem a rede ligada.

### Relé e leituras do Arduino

| # | O que medir | Onde | Esperado |
|---|---|---|---|
| 14 | Polaridade do relé | D2 e bobina | D2 alto = relé ligado; se não, `B_RELE_ATIVO_ALTO = false` |
| 15 | Relé ao ligar e ao resetar o Mega | contato | sempre aberto |
| 16 | Referência | A9 | ~2,495 V |
| 17 | Zero do CP e dos TCs | A7 e A8 | ~2,5 V |
| 18 | Leitura do CP | A5 no relatório × osciloscópio no CP | iguais (A5 = 2,5 + 0,206 × Vcp) |

**Segurança:** medir o CP e os tempos com a parte de 220 V **desligada**. O terra da ponta do osciloscópio é ligado ao terra da rede: encostado na fase, causa curto.

**Ordem sugerida:** 2 → 3 → 4 → subida e descida no U11.1 → 1 → duty → tempos.

## Como medir: onde pôr as pontas

**Regra geral:** a ponta preta vai sempre no GND/PE e a vermelha no ponto a medir. O CP e o PP são medidos cada um contra o PE. **Nunca medir do PP para o CP**: a norma não tem valor para isso.

### Tensão e sinal (placa ligada, 220 V desligado)

| O que medir | Preta (garra) | Vermelha (ponta) | Aparelho |
|---|---|---|---|
| Sinal do CP, níveis e duty | GND/PE | CP | osciloscópio, DC, 10X |
| **Subida e descida** | GND | lado do R10 ligado ao **U11** (pino 1), não o do CP | osciloscópio, 10 µs/div ou menos |
| PWM do Arduino | GND | D11 | osciloscópio |
| Polaridade do D11 | GND (as duas garras) | canal 1 no D11, canal 2 na saída do U11 | osciloscópio |
| Alimentação do U11 | GND | pino 8 (~ +13,4 V) e pino 4 (~ −13,4 V) | multímetro, V DC |
| PP (cabo) | GND/PE | PP ou A6 | multímetro, V DC |
| Referências A7, A8 e A9 | GND | o próprio pino | multímetro, V DC |
| Comando do relé | GND | D2 | multímetro, V DC |

### Resistência e continuidade (tudo desligado)

| O que medir | Uma ponta | Outra ponta | Esperado |
|---|---|---|---|
| Resistor do cabo, fora da placa | PP | PE | 1500 Ω = 13 A · 680 Ω = 20 A · 220 Ω = 32 A · 100 Ω = 63 A |
| R10 | um lado dele | outro lado | 970 a 1030 Ω |
| GND ligado ao PE | GND | PE | ~0 Ω |
| Contato do relé desligado | entrada da fase | saída da fase | aberto (repetir no neutro) |

### Cuidados

- **Com PWM, o multímetro não serve para o CP:** ele mostra a média. Com 13 A e sem carro, daria cerca de −6,8 V. Usar o osciloscópio.
- **Conferir primeiro se o GND e o PE estão ligados.** Pelo esquemático estão (R22/R25 de 0 Ω); **CONFIRMAR** na placa.
- **Nunca pôr a garra do osciloscópio** no CP, na fase ou no neutro, só no GND/PE.

## Medição de 2026-12-04 (leitura a olho nas fotos, 250 µs/div)

| Item | Medido | Limite | Resultado |
|---|---|---|---|
| Frequência | 1000 Hz | 995 a 1005 Hz | OK |
| Subida | ~40 a 60 µs | 2 µs | **fora** |
| Descida | ~30 a 50 µs | 2 µs | **fora** |
| Nível positivo | ~12 V | 11,4 a 12,6 V | provável OK |
| Nível negativo | ~−13 V | −12,6 a −11,4 V | medir melhor |

**A confirmar:** ponto exato da medição e CI montado no U11 (o esquemático pede TL072, ~16 V/µs). A rampa quase reta, de ~0,4 V/µs, sugere amp-op lento; a causa ainda não foi confirmada.

**Para repetir:** 10 µs/div ou menos, ponta em 10X, *Measure* → *Rise Time* e *Fall Time*, na saída do U11.1.
