# carregador-VE — Cenários de teste (PWM do CP, bloqueios e display)

> Montagem: SimulIDE `simulacao/passos/estados_cp_rele/estados_cp_rele.sim2` (chaves do carro e dos cabos).
> - O PWM gerado aparece no relatório serial como `| D11 xx.x%` (`100% (+12V)` = contínuo, sem PWM).
> - O gerador **W-CP** faz o papel do CP da linha; o A5 lê o duty dele, não o do D11 (ligação D11 → driver do CP é etapa futura).
> - Antes de cada bloco: `blq`, modo `alt`, todas as chaves abertas.

## Regras (IEC 61851-1, Anexo A, Tabelas A.4/A.5)
| Situação | D11 |
|---|---|
| A, E, F, sem diodo | 100 % (+12 V contínuo) |
| B, C, D **sem cabo** (0 A) | 100 % |
| B, C, D com cabo (LIB **ou** BLQ) | PWM: 6–51 A → I/0,6; 51–80 A → I/2,5 + 64 |
| `B_PWM_TAMBEM_EM_A = true` (só teste) | PWM também em A |

- **LIB/BLQ controla só o relé** (D2, etapa futura). BLQ = relé OFF.
- Só libera (KEY3 na tela 1 ou `lib`) com cabo ≥ 6 A e CP em B/C/D.
- Volta sozinho para BLQ em A, E, F ou sem cabo.
- Em E/F a tela 1 só troca o estado por `E ERRO` / `F FALHA` (igual a C/D).

## T1 — Cabos, um por um (ALT, carro em B)
| # | Chave do cabo | Rc | Cabo | D11 esperado | Simulado |
|---|---|---|---|---|---|
| T1.1 | nenhuma | aberto | 0 A | 100 % | ✅ |
| T1.2 | CABO 13 A | 1500 Ω | 13 A | 21,7 % | ✅ |
| T1.3 | CABO 20 A | 680 Ω | 20 A | 33,3 % | ✅ |
| T1.4 | CABO 32 A | 220 Ω | 32 A | 53,3 % | ✅ |
| T1.5 | CABO 63 A | 100 Ω | 63 A | 89,2 % | ✅ |
| T1.6 | tirar o cabo com LIB | — | 0 A | 100 % e BLQ automático | |

## T2 — Modo FIX (cabo 32 A, carro em B)
| # | Comando | Corrente anunciada | D11 esperado |
|---|---|---|---|
| T2.1 | `fix` + `lim 6` | 6 A | 10,0 % |
| T2.2 | `lim 10` | 10 A | 16,7 % |
| T2.3 | `lim 40` | 32 A (o cabo limita) | 53,3 % |
| T2.4 | `alt` | 32 A | 53,3 % |
| T2.5 | cabo 13 A + `fix` + `lim 40` | 13 A | 21,7 % |

## T3 — Estados do CP (cabo 13 A, ALT)
| # | Ação | Estado | LIB/BLQ | D11 esperado | Simulado |
|---|---|---|---|---|---|
| T3.1 | nenhuma chave | A | BLQ (KEY3 recusado) | 100 % | ✅ |
| T3.2 | 1 CONECTAR | B | BLQ | 21,7 % | ✅ |
| T3.3 | KEY3 (tela 1) | B | LIB | 21,7 % | |
| T3.4 | + 2 CARREGAR | C | LIB | 21,7 % (relé fecharia — futuro) | ✅ |
| T3.5 | troca para 3 VENTILAÇÃO | D | LIB | 21,7 % | |
| T3.6 | abre 2/3 | B | LIB | 21,7 % | |
| T3.7 | KEY3 | B | BLQ | 21,7 % | |
| T3.8 | abre 1 (com LIB antes) | A | BLQ automático | 100 % | |

## T4 — Falhas (cabo 13 A, B + LIB antes)
| # | Ação | Display (tela 1) | LIB/BLQ | D11 esperado | Simulado |
|---|---|---|---|---|---|
| T4.1 | CURTO CP-PE | `E ERRO` | BLQ automático | 100 % | ✅ |
| T4.2 | FALHA | `F FALHA` | BLQ automático | 100 % | ✅ |
| T4.3 | 1 + SEM diodo | `F FALHA` | BLQ automático | 100 % | ✅ |
| T4.4 | tirar a falha | volta ao estado | continua BLQ (liberar de novo) | conforme estado | |

## T5 — Bloqueios e comandos
| # | Ação | Esperado |
|---|---|---|
| T5.1 | sem cabo + KEY3 | continua BLQ |
| T5.2 | sem cabo + `lib` | `ERRO \| sem cabo (0 A): continua BLQ` |
| T5.3 | estado A + `lib` | `ERRO \| estado A: continua BLQ` |
| T5.4 | `med` | o relatório para / volta |
| T5.5 | `status` | uma linha terminando em `D11 xx.x%` |
| T5.6 | `lim 5` e `lim 64` | `ERRO` (fora de 6..63) |
| T5.7 | `B_PWM_TAMBEM_EM_A = true`, estado A, cabo 13 A | `D11 21.7%` |
| T5.8 | comando inválido (`xyz`) | `ERRO (digite help)` |
| T5.9 | `help` | lista de comandos |

## T6 — Teste em conjunto (sessão completa)
1. Liga sem nada → `A`, BLQ, `D11 100%`.
2. Cabo 32 A → `A6 … 32 A`, continua `100%`.
3. CONECTAR → `B`, `D11 53.3%`.
4. `lib` → LIB, `53.3%`.
5. `fix` + `lim 16` → `D11 26.7%`.
6. CARREGAR → `C`, `26.7%`.
7. CURTO → `E ERRO`, BLQ, `100%`.
8. Abre o CURTO → `C`, BLQ, `26.7%`.
9. KEY3 → LIB.
10. Tira o cabo → BLQ automático, `100%`.
11. Volta o cabo 13 A + `alt` + `lib` → `21.7%`.
12. Abre tudo → `A`, BLQ, `100%`.

## T7 — Relé D2 (fase + neutro)
Regra: fecha só em **C + LIB + cabo ≥ 6 A**. D não fecha (sem ventilação, `B_D_VENTILACAO_OK = false`). Abre em ≤ ~69 ms (estado confirmado em 2 bursts; período real ~32 ms pelo tick de ~16 ms do FreeRTOS; norma: 100 ms).
Polaridade: `B_RELE_ATIVO_ALTO = true` (D2 HIGH = bobina ligada); se for invertido, mudar só essa constante.

| # | Situação | Comando | Relatório | Tela 1 | Simulado |
|---|---|---|---|---|---|
| T7.1 | C, cabo 13 A, BLQ | — | `D2 OFF` | `OFF BLQ` | ✅ |
| T7.2 | C, cabo 13 A | `lib` / KEY3 | `D2 ON` | `ON LIB` | |
| T7.3 | C + LIB | `blq` / KEY3 | `D2 OFF` | `OFF BLQ` | |
| T7.4 | C + LIB → abre CARREGAR (B) | — | `D2 OFF`, continua LIB, `D11 21.7%` | `OFF LIB` | |
| T7.5 | B + LIB → fecha CARREGAR (C) | — | `D2 ON` | `ON LIB` | |
| T7.6 | D, cabo 13 A + `lib` | `lib` | `D2 OFF` (sem ventilação) | `OFF LIB` | ✅ (BLQ) |
| T7.7 | B, cabo 13 A + `lib` | `lib` | `D2 OFF` | `OFF LIB` | ✅ (BLQ) |
| T7.8 | C sem cabo + `lib` | `lib` | `ERRO \| sem cabo`, `D2 OFF` | `OFF BLQ` | ✅ (D2 OFF) |
| T7.9 | C + LIB → CURTO (E) / FALHA (F) | — | `D2 OFF`, BLQ automático | `E ERRO` / `F FALHA` | ✅ (E: OFF) |
| T7.10 | C + LIB → tira o cabo | — | `D2 OFF`, BLQ automático | `OFF BLQ` | |
| T7.11 | C + LIB → abre tudo (A) | — | `D2 OFF`, BLQ automático | `OFF BLQ` | |
| T7.12 | boot | — | `D2 OFF` desde o início | — | ✅ |

Na simulação, o relé "RELE D2 (fase + neutro)" deve fechar os dois contatos em T7.2 e T7.5.

## T8 — Mudanças com o relé ligado
| # | Situação | Esperado |
|---|---|---|
| T8.1 | C + LIB, FIX 10 A → KEY3 na tela 3 (11 A) | duty 16,7 % → 18,3 %, **D2 continua ON** |
| T8.2 | C + LIB → tira o cabo → põe cabo 32 A | D2 OFF, BLQ; só volta ON depois de KEY3/`lib` |
| T8.3 | dois cabos ao mesmo tempo (13 A + 32 A) | só registro (fisicamente impossível): Rc em paralelo |
| T8.3b | troca de cabo em carga (32 A → 13 A) | duty acompanha (53,3 % → 21,7 %), D2 ON |

## T9 — Telas e botões
| # | Ação | Esperado |
|---|---|---|
| T9.1 | KEY1 (tela 1 → 2) | `CP +9V PP 13A` / `Fuga 0mA 14V` |
| T9.2 | KEY3 na tela 2 | não libera (continua BLQ) |
| T9.3 | KEY1 (tela 2 → 3) | `Modo: ALT [K2]` / `Limite: 7A [K3]` |
| T9.4 | KEY2 na tela 3 | ALT → FIX (cabo 13 A, limite 7 → 11,7 %) |
| T9.5 | KEY3 na tela 3 | limite +1 (8 A → 13,3 %) |
| T9.6 | KEY3 com limite 63 | volta para 6 A (10,0 %) |
| T9.7 | KEY2 de novo | FIX → ALT (21,7 %) |
| T9.8 | KEY1 (tela 3 → 1) | tela principal |

## T10 — FIX com opções fixas e relé OFF → BLQ (substitui T2, T5.6, T9.5, T9.6 e a regra "continua LIB" de T3.6/T7.4/T7.5)
Regras novas:
- FIX só aceita **7, 9, 13, 20, 32, 63 A**; KEY3 na tela 3 cicla nessa ordem; `lim` com outro valor → `ERRO`.
- Em FIX o PWM anuncia **o valor do FIX**, mesmo com cabo menor (escolha do usuário). Sem cabo: 100 %, BLQ.
- Tela 1: em FIX mostra o limite fixo; em ALT mostra o cabo.
- Sempre que o relé passa de ON para OFF → **BLQ** (o carro pausar C → B também bloqueia).
- EEPROM com valor fora da lista ou CRC inválido → padrão **13 A, ALT**.

| # | Situação | Esperado |
|---|---|---|
| T10.1 | FIX 32 + cabo 13 A, B | `D11 53.3%`, tela `B Conect 32A FIX` |
| T10.2 | C + LIB | `D2 ON` |
| T10.3 | abre CARREGAR (B) | `D2 OFF` e **BLQ** |
| T10.4 | fecha CARREGAR de novo | continua `D2 OFF` até KEY3/`lib` |
| T10.5 | KEY3 | `D2 ON` |
| T10.6 | tira o cabo | `100%`, `D2 OFF`, BLQ |
| T10.7 | KEY3 na tela 3 a partir de 32 | 63 → 7 → 9 → 13 → 20 → 32 (89,2 / 11,7 / 15,0 / 21,7 / 33,3 / 53,3 %) |
| T10.8 | KEY2 → ALT | cabo 13 A: `21.7%`, tela `13A ALT` |
| T10.9 | EEPROM FIX 7 + cabo 20 A | `11.7%` |
| T10.10 | EEPROM inválida | padrão 13 A ALT (cabo 20 A: `33.3%`) |
| T10.11 | `lim 9` | `OK … limite 9 A` |
| T10.12 | `lim 8` / `lim 64` | `ERRO` |
