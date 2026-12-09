# carregador-VE — Resultados dos testes (SimulIDE, 2026-12-09)

> Firmware com PWM no D11, bloqueios e relé D2. Cenários em [cenarios_de_teste.md](cenarios_de_teste.md).
> Execução automática no SimulIDE 2.0: cliques nas chaves/KEYs + comandos pelo terminal serial + leitura do relatório (`… | D11 xx.x% | D2 ON/OFF`) e foto do LCD ([resultados_testes_lcd.png](resultados_testes_lcd.png)).
> FIX/limite foram pré-gravados na EEPROM do arquivo de simulação (ver Achado 1).

**Resumo:** 58 cenários → **50 passaram**, **0 falharam**, **6 não concluídos** (serial travou no simulador, ver Achado 1), **1 manual** (T5.7) e **1 só registro** (T8.3).

## T1 — Cabos (B, ALT)
| # | Esperado | Obtido | Resultado |
|---|---|---|---|
| T1.1 sem cabo | 100 % | `A6 aberto`, `D11 100%` | ✅ |
| T1.2 13 A | 21,7 % | `1492 Ohm 13 A`, `21.7%` | ✅ |
| T1.3 20 A | 33,3 % | `678 Ohm 20 A`, `33.3%` | ✅ |
| T1.4 32 A | 53,3 % | `220 Ohm 32 A`, `53.3%` | ✅ |
| T1.5 63 A | 89,2 % | `100 Ohm 63 A`, `89.2%` | ✅ |
| T1.6 tira o cabo com LIB | 100 %, BLQ | `100%`; BLQ confirmado depois (T7.10/T8.2) | ✅ |

## T2 — Modo FIX
| # | Esperado | Obtido | Resultado |
|---|---|---|---|
| T2.1 FIX 6 + cabo 32 | 10,0 % | `10.0%` | ✅ |
| T2.2 FIX 10 + cabo 32 | 16,7 % | `16.7%` | ✅ |
| T2.3 FIX 40 + cabo 32 | 53,3 % (cabo limita) | `53.3%` | ✅ |
| T2.5 FIX 40 + cabo 13 | 21,7 % | `21.7%` | ✅ |
| T2.4 `alt` | 53,3 % | coberto por T9.7 (KEY2) | ✅ |

## T3 / T7 — Estados e relé (cabo 13 A)
| # | Esperado | Obtido | Resultado |
|---|---|---|---|
| T3.2 CONECTAR | B, 21,7 %, D2 OFF | igual | ✅ |
| T3.4/T7.2 C + LIB | D2 **ON**, LCD `ON LIB` | `D2 ON`, LCD `C Carreg 13A ALT / ON LIB` | ✅ |
| T3.6/T7.4 abre CARREGAR (B) | D2 OFF, continua LIB | `D2 OFF`; LIB mantido (T7.5 volta ON sem liberar) | ✅ |
| T3.5/T7.6 D + LIB | D2 OFF (sem ventilação) | `D2 OFF`, LCD `D Ventil … OFF LIB` | ✅ |
| T7.5 B+LIB → C | D2 ON | `D2 ON` | ✅ |
| T7.3 KEY3 em C | BLQ, D2 OFF | `D2 OFF` | ✅ |
| T7.3b KEY3 em C | LIB, D2 ON | `D2 ON` | ✅ |
| T7.10 tira o cabo em C+LIB | D2 OFF, BLQ | `D2 OFF`, `100%` | ✅ |
| T7.11 abre CONECTAR em C+LIB (A) | D2 OFF, BLQ | `A`, `D2 OFF`, `100%` | ✅ |
| T3.8 B+LIB → A | 100 %, BLQ | `A`, `100%`, `D2 OFF` | ✅ |
| T3.1 A + KEY3 | BLQ | — (serial travada; não dá para ler LIB/BLQ em A) | ⚠️ não concluído |
| T3.3 / T3.7 KEY3 em B | LIB / BLQ | em B o relé não indica; LIB comprovado em T3.4 | ✅ (indireto) |

## T4 — Falhas (C + LIB antes)
| # | Esperado | Obtido | Resultado |
|---|---|---|---|
| T4.1 CURTO (E) | `E ERRO`, BLQ, D2 OFF, 100 % | LCD `E ERRO 13A ALT / OFF BLQ`, `D2 OFF` | ✅ |
| T4.2 FALHA −12 V (F) | `F FALHA`, BLQ, D2 OFF | LCD `F FALHA … OFF BLQ`, `D2 OFF` | ✅ |
| T4.3 sem diodo | `F FALHA`, D2 OFF | `5.58/-5.58 V F`, LCD `F FALHA`, `D2 OFF` | ✅ |
| T4.4 tira a falha | volta ao estado, continua BLQ | `C`, `21.7%`, `D2 OFF` | ✅ |

## T5 — Bloqueios e comandos
| # | Esperado | Obtido | Resultado |
|---|---|---|---|
| T5.1 sem cabo + KEY3 | continua BLQ | `OK … BLQ` | ✅ |
| T5.2 sem cabo + `lib` | `ERRO \| sem cabo` | `ERRO \| sem cabo (0 A): continua BLQ` | ✅ |
| T5.3 A + `lib` | `ERRO \| estado A` | sem resposta | ⚠️ não concluído |
| T5.4 `med` | para / volta | sem resposta | ⚠️ não concluído |
| T5.6 `lim 5` / `lim 64` | `ERRO` | sem resposta | ⚠️ não concluído |
| T5.8 `xyz` | `ERRO` | sem resposta | ⚠️ não concluído |
| T5.9 `help` | lista | sem resposta | ⚠️ não concluído |
| T5.7 PWM em A (`B_PWM_TAMBEM_EM_A`) | 21,7 % em A | precisa recompilar | ⏳ manual |

## T6 — Sessão completa (FIX 16 A)
| # | Obtido | Resultado |
|---|---|---|
| 1 nada | `A`, `100%`, `D2 OFF` | ✅ |
| 2 cabo 32 A | `A`, `100%` | ✅ |
| 3 CONECTAR | `B`, `26.7%` | ✅ |
| 4 `lib` | `OK … LIB` | ✅ |
| 6 CARREGAR | `C`, `26.7%`, **`D2 ON`** | ✅ |
| 7 CURTO | `E`, `100%`, `D2 OFF`, `BLQ`, LCD `E ERRO 16A FIX` | ✅ |
| 8 abre CURTO | `C`, `26.7%`, `D2 OFF`, BLQ | ✅ |
| 9 KEY3 | `D2 ON` | ✅ |
| 10 tira o cabo | `100%`, `D2 OFF`, BLQ | ✅ |
| 11 cabo 13 A + `lib` | `OK … LIB`, `21.7%` (13 A < 16 A) | ✅ |
| 12 abre tudo | `A`, `100%`, `D2 OFF`, BLQ | ✅ |

## T8 — Mudanças com o relé ligado
| # | Obtido | Resultado |
|---|---|---|
| T8.1 FIX 10 → 11 A com relé ON | `16.7%` → `18.3%`, `D2 ON` | ✅ |
| T8.2 novo cabo após retirada | `D2 OFF` até KEY3; depois `D2 ON` | ✅ |
| T8.3 13 A + 32 A juntos | `191 Ohm` → **32 A** | ⚠️ ver Achado 2 |
| T8.3b troca 32 → 13 A em carga | `21.7%`, `D2 ON` | ✅ |

## T9 — Telas e botões
| # | Obtido | Resultado |
|---|---|---|
| T9.1 tela 2 | `CP +9V PP 13A` / `Fuga 0mA 14V` | ✅ |
| T9.2 KEY3 na tela 2 | continua BLQ (LCD da tela 1 depois: `BLQ`) | ✅ |
| T9.3 tela 3 | `Modo: ALT [K2]` / `Limite: 7A [K3]` | ✅ |
| T9.4 KEY2 → FIX 7 A | `11.7%` | ✅ |
| T9.5 KEY3 → 8 A | `13.3%` | ✅ |
| T9.6 KEY3 com 63 → 6 A | `10.0%` | ✅ |
| T9.7 KEY2 → ALT | `21.7%` | ✅ |
| T9.8 volta à tela 1 | `B Conect 13A ALT` | ✅ |

## Achados
1. **Serial para de receber no SimulIDE** (o envio continua). Reproduzido 3 vezes:
   - `fix` (grava EEPROM) → `blq` OK → `alt` chega corrompido (`ERRO (digite help)`) → nada mais é recebido;
   - `lib` com cabo em B → tira o cabo → `alt` → `ERRO` → nada mais é recebido.
   Comandos sem gravação (`lib`/`blq` 8×) funcionam sempre. **Conferir na placa real**; se acontecer lá, é bug do firmware na recepção (investigar). Por isso T5.3–T5.9 ficaram sem resultado.
2. **Dois cabos ao mesmo tempo** (só na simulação; fisicamente impossível): Rc em paralelo (191 Ω) é lido como 32 A. Sem ação necessária.
3. Em B, o relatório não mostra LIB/BLQ; para testes, seria útil acrescentar `LIB/BLQ` na linha do relatório (sugestão).

## Atualização — T10: FIX 7/9/13/20/32/63 e relé OFF → BLQ (SimulIDE)
| # | Obtido | Resultado |
|---|---|---|
| T10.1 | `13 A` no cabo, `D11 53.3%`, LCD `B Conect 32A FIX` | ✅ |
| T10.2 | `C`, `D2 ON` | ✅ |
| T10.3 | `B`, `D2 OFF` | ✅ |
| T10.4 | `C`, **`D2 OFF`**, LCD `… OFF BLQ` | ✅ |
| T10.5 | `D2 ON` | ✅ |
| T10.6 | `A6 aberto`, `100%`, `D2 OFF`, LCD `BLQ` (mostra `32A FIX`) | ✅ |
| T10.7 | 89.2 → 11.7 → 15.0 → 21.7 → 33.3 → 53.3 % | ✅ |
| T10.8 | `21.7%`, LCD `B Conect 13A ALT` | ✅ |
| T10.9 | `D11 11.7%` com cabo 20 A | ✅ |
| T10.10 | LCD `B Conect 20A ALT`, `33.3%` | ✅ |
| T10.11 | `OK \| modo ALT \| limite 9 A \| BLQ` | ✅ |
| T10.12 | — | ⏳ manual (serial do simulador, Achado 1) |

Os resultados antigos de T2, T5.6, T9.5, T9.6 e "continua LIB" (T3.6/T7.4/T7.5) ficam substituídos pelo T10.
