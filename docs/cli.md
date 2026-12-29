# Referência da CLI serial

Porta USB CDC nativa do StamPLC (`/dev/ttyACM*` no Linux). Uma linha por comando, terminada em CR, LF ou CRLF; no máximo 96 caracteres. Maiúsculas e minúsculas são equivalentes. Backspace edita a linha (sem eco local: ative o eco no terminal se quiser ver o que digita).

## Contrato de saída (para terminal e scripts)

- Todo comando termina com exatamente uma linha `OK` ou `ERR <CODIGO> <mensagem>`.
- As linhas anteriores são `chave=valor` separadas por espaço.
- `! <EVENTO> ...` são eventos assíncronos (podem aparecer entre comandos).
- `M <t_ms> <modo> <saida> <rpm> <graus> <mA> <V> <°C> <bits_falha>` são amostras do `MONITOR`; `#` marca comentário/cabeçalho.
- Linha vazia: sem resposta.

Códigos de erro: `UNKNOWN_CMD`, `MISSING_ARG`, `BAD_ARG`, `TOO_MANY_ARGS`, `TOO_LONG` (sintaxe); `RANGE` (fora do limite); `STATE` (estado não permite, ex.: setpoint com saída OFF); `LINK` (motor não respondeu); `FAULT` (motor em erro); `MISMATCH` (a leitura de confirmação diverge do valor escrito); `BUSY` (fila cheia); `CONFLICT` (comando da interface local baseado num estado que já mudou; só ocorre com origem local); `INTERNAL`.

## Números

Decimais com até 2 casas: `[+-]dígitos[.dd]`. Três casas ou mais é `BAD_ARG` (não há arredondamento silencioso). IDs aceitam decimal ou `0x..`.

## Comandos

| Comando | Alias | Argumentos | Condições | Efeito |
| --- | --- | --- | --- | --- |
| `HELP [CMD\|UNITS\|SAFETY\|EXAMPLES]` | `H`, `?` | tópico opcional | – | ajuda |
| `INFO` | `I` | – | – | firmware, pinos, bitrate, limites, tensão do StamPLC; identidade e versão do motor |
| `STATUS` | `ST` | – | – | estado do host e do motor, alvos, valores reais, tensão, temperatura |
| `PING` | – | – | – | descoberta (`0x00`) e tempo de ida e volta |
| `MODE [SPEED\|POSITION\|CURRENT\|ENCODER]` | `M` | modo opcional | saída OFF confirmada | sem argumento: lê; com argumento: grava o modo e neutraliza os setpoints |
| `SPEED [<rpm>]` | `SP`, `SPD` | ±limite de velocidade | saída ON, modo SPEED | sem argumento: alvo e valor real |
| `POSITION [<graus>]` | `POS`, `PO` | dentro da janela | saída ON, modo POSITION | absoluto, graus |
| `CURRENT [<mA>]` | `CUR`, `CU` | ±limite de corrente | saída ON, modo CURRENT | |
| `ENCODER [SET <n>]` | `ENC` | contagens inteiras | SET: saída OFF, modo ENCODER | lê ou grava o contador |
| `ENABLE` | `EN` | – | sem falha, link OK, posição dentro da janela | neutraliza os setpoints, habilita e confirma |
| `DISABLE` | `DIS` | – | sempre | entra na frente da fila; desabilita e confirma por leitura |
| `MONITOR [<ms>\|OFF]` | `MON` | 50–10000, padrão 250 | – | telemetria periódica |
| `LIMIT [CURRENT <mA>\|SPEED <rpm>\|POSITION <min> <max>]` | `LIM` | até o teto | saída OFF para alterar | limites do host |
| `PID [SPEED\|POSITION]` | – | – | – | lê Kp, Ki e Kd (valores escalados e brutos) |
| `ERRORS` | `ERR` | – | – | bits de falha, código de erro, estado das proteções |
| `CLEAR` | `CLR` | – | – | libera a trava de stall (`0x09`); não reabilita |
| `CAN` | – | – | – | estado do TWAI, contadores de erro, quadros, timeouts |
| `BITRATE [<bps>\|SCAN]` | `BPS` | 1000000, 500000, 125000 | saída não ON | muda só o bitrate do **host**; SCAN procura o motor |
| `TARGET [<id>]` | `ID` | 0–255, exceto 0x00, 0xFE e 0xFF | saída não ON | ID do motor com que o host fala (o ID do motor não muda) |
| `TRACE [ON\|OFF]` | `TR` | – | – | exibe cada quadro CAN: `T>` enviado; `R<+` resposta casada, `R<-` ignorada, `R<~` antiga descartada |
| `SCREEN` | – | – | – | captura do framebuffer da interface local: `SCR BEGIN 240 135 RGB888`, 135 linhas `SCR <y> <hex>`, `SCR END`, `OK` (use `tools/screenshot.py`) |
| `WATCHDOG [<ms>\|OFF]` | `WDG` | 500–600000 | – | desabilita a saída após esse tempo sem comando do operador (padrão OFF) |

Os comandos obrigatórios da missão (`HELP`, `INFO`, `STATUS`, `MODE SPEED`, `MODE POSITION`, `MODE CURRENT`, `MODE ENCODER`, `SPEED`, `POSITION`, `CURRENT`, `ENABLE`, `DISABLE`, `MONITOR`) estão todos presentes. Os mnemônicos curtos seguem o princípio de *interfaces de comando compactas* do handbook.

## Eventos

| Evento | Significado |
| --- | --- |
| `BOOT` | resultado da sondagem inicial; se a saída estava ON, ela é desligada |
| `HOST_SUPPLY` | tensão de entrada do StamPLC fora de 6–16 V |
| `LINK_UP`, `LINK_LOST`, `LINK_RESTORED` | o enlace é declarado perdido após 3 verificações sem resposta; ao voltar, a saída é forçada a OFF se estiver ON |
| `OUTPUT_OFF_BY_DEVICE` | o motor desligou sozinho (proteção ou botão) |
| `UNEXPECTED_OUTPUT_ON` | saída ON sem comando deste host; o host envia DISABLE |
| `MODE_CHANGED_ON_DEVICE` | o modo mudou com a saída ON; o host envia DISABLE |
| `FAULT` | falha com a saída ON; o host envia DISABLE |
| `WATCHDOG` | tempo sem comando do operador esgotado; DISABLE |
| `LEGACY_FW` | o motor não responde à consulta de status `0x02` (firmware < V3); estado montado por leituras, falhas vindas das respostas a comandos |
| `LOCAL <comando> -> <resposta>` | comando executado pela interface local (botões) e sua resposta final |
| `VIN_OUT_OF_RANGE` | tensão informada pelo motor fora de 6–16 V |

## Uso por script

`tools/rcl.py` envia comandos, espera `OK`/`ERR` e devolve código de saída 0 (todos OK), 2 (algum ERR) ou 3 (timeout):

```sh
tools/rcl.py -p /dev/ttyACM0 INFO STATUS
tools/rcl.py -p /dev/ttyACM0 "MONITOR 100" && tools/rcl.py --listen 10 > log.txt
```
