# carregador-VE

Firmware e material de projeto de um carregador de veículo elétrico **Modo 3 (IEC 61851-1)** com Arduino Mega 2560, placa *EVSE Mode 3* (LDSB Tech).

## Estrutura

| Pasta | Conteúdo |
|---|---|
| `firmware/EVSE_Mega/` | **Firmware principal** do carregador (FreeRTOS): PWM do CP em D11, máquina de estados A–F, relés, PP, RMS de rede e corrente, `SET_I`/`STATUS`/`REARMAR`. Abrir `EVSE_Mega.ino` na Arduino IDE (placa *Arduino Mega 2560*, biblioteca *FreeRTOS* de Richard Barry). |
| `firmware/EVSE_Mega/teste_nativo/` | Teste da lógica pura no PC (máquina de estados, IEC, conversões, comandos). |
| `firmware/Leitura_e_conversoes/` | Primeira versão (só leitura dos sensores). Histórico. |
| `firmware/Bancada/` | Firmware da **bancada de testes** que emula o veículo (CP/PP, relés D22–D31). Abrir `Bancada.ino` na Arduino IDE. Um único `Bancada.ino` (versão simplificada, ~230 linhas, só Mega 2560); biblioteca FreeRTOS (Richard Barry). A versão completa (Nano, `debug stack`, documentação, LTSpice e testes) fica no `dev-sandbox`. |
| `simulacao/Bancada/` | Simulação da bancada no SimulIDE. Cópia do `dev-sandbox`. |
| `docs/` | Esquemático `Schematic_EVSEMode3_2026-09-24.pdf` e PDFs da bancada. O zip de normas fica só local (fora do Git). |

## Ferramentas

- **DevSandbox** (app Windows com a tela *Bancada EVSE* para comandar a bancada pela serial): baixar a Release em https://github.com/luanjjbr/dev-sandbox/releases/tag/v1.2.1
- A fonte principal de `firmware/Bancada` e `simulacao/Bancada` continua no repositório [dev-sandbox](https://github.com/luanjjbr/dev-sandbox) (cópia feita do commit `1a669ab`); as duas cópias podem divergir.

## Serial

USB e Bluetooth a **9600 bps**. O Bluetooth (módulo HC no conector P19) está desligado: ver `USAR_BLUETOOTH` em `firmware/EVSE_Mega/config.h`.

## Pendências

Marcadas como `PENDENTE` no cabeçalho de `firmware/EVSE_Mega/EVSE_Mega.ino` (relação dos TCs, polaridade do CP, fator do transformador, sentido do encoder).
