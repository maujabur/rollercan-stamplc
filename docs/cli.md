# Referência da CLI serial

Porta USB CDC nativa do StamPLC (`/dev/ttyACM*` no Linux). Uma linha por comando, terminada em CR, LF ou CRLF; no máximo 96 caracteres. Maiúsculas e minúsculas são equivalentes. Backspace edita a linha (sem eco local: ative o eco no terminal se quiser ver o que digita).

## Contrato de saída (para terminal e scripts)

- Todo comando termina com exatamente uma linha `OK` ou `ERR <CODIGO> <mensagem>`.
- As linhas anteriores são `chave=valor` separadas por espaço.
- `! <EVENTO> ...` são eventos assíncronos (podem aparecer entre comandos).
- `M <t_ms> <modo> <saida> <rpm> <graus> <mA> <V> <°C> <bits_falha>` são amostras do `MONITOR`; `#` marca comentário/cabeçalho.
- Linha vazia: sem resposta.

Códigos de erro: `UNKNOWN_CMD`, `MISSING_ARG`, `BAD_ARG`, `TOO_MANY_ARGS`, `TOO_LONG` (sintaxe); `RANGE` (fora do limite); `STATE` (estado não permite, ex.: setpoint com saída OFF); `LINK` (motor não respondeu); `FAULT` (motor em erro); `MISMATCH` (a leitura de confirmação diverge do valor escrito); `BUSY` (fila cheia); `CONFLICT` (comando da interface local baseado num estado que já mudou; só ocorre com origem local); `NO_ZERO` (operação relativa sem referência válida); `INTERNAL`.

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
| `POSITION [<graus>]` | `POS`, `PO` | dentro da janela | saída ON, modo POSITION | **absoluto**, graus; a consulta mostra também voltas + residual e o relativo |
| `RPOS [<graus>]` | `RP` | dentro da janela | zero válido (`ERR NO_ZERO`), saída ON, modo POSITION | **relativo ao ZERO**; convertido para absoluto e enviado como `POSITION` |
| `ZERO` | – | – | saída OFF **confirmada por leitura**, enlace ativo | referência relativa = posição medida agora; só no host; não escreve no motor nem altera limites |
| `ZERO CLEAR` | – | – | idem | remove a referência |
| `ZERO STATUS` | – | – | – | referência, posição ABS, voltas + residual e REL |
| `READ <0x70xx>` | – | `0x7000`–`0x70FF` | – | leitura de diagnóstico de um parâmetro (somente `0x11`) |
| `CURRENT [<mA>]` | `CUR`, `CU` | ±limite de corrente | saída ON, modo CURRENT | |
| `ENCODER [SET <n>]` | `ENC` | contagens inteiras | SET: saída OFF, modo ENCODER | lê ou grava o contador |
| `ENABLE` | `EN` | – | sem falha, link OK, posição dentro da janela | neutraliza os setpoints, habilita e confirma |
| `DISABLE` | `DIS` | – | sempre | entra na frente da fila; desabilita e confirma por leitura |
| `MONITOR [<ms>\|OFF]` | `MON` | 50–10000, padrão 250 | – | telemetria periódica |
| `LIMIT [CURRENT <mA>\|SPEED <rpm>\|POSITION <min> <max>]` | `LIM` | até o teto | saída OFF para alterar | limites do host; a consulta mostra a janela também em relativo |
| `LIMIT RPOS <min> <max>` | `LIM` | conversão representável e dentro do teto absoluto | saída OFF, zero válido | janela relativa ao zero, **guardada em absoluto** |
| `LIMIT CENTER <meia_largura>` | `LIM` | > 0 | saída OFF, zero válido | janela `ZERO ± meia_largura`, guardada em absoluto |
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
| `ZERO_INVALIDATED <motivo>` | a referência relativa foi removida: `link lost`, `target changed`, `bitrate changed`. Os limites, que são absolutos, não mudam; a recuperação do enlace **não** restaura a referência |
| `LOCAL <comando> -> <resposta>` | comando executado pela interface local (botões) e sua resposta final |
| `VIN_OUT_OF_RANGE` | tensão informada pelo motor fora de 6–16 V |

## Uso por script

`tools/rcl.py` envia comandos, espera `OK`/`ERR` e devolve código de saída 0 (todos OK), 2 (algum ERR) ou 3 (timeout):

```sh
tools/rcl.py -p /dev/ttyACM0 INFO STATUS
tools/rcl.py -p /dev/ttyACM0 "MONITOR 100" && tools/rcl.py --listen 10 > log.txt
```

## Coordenadas absolutas e relativas (0.4.0)

- **Absoluto** é a posição do motor (`0x7031`, centigraus). `POSITION`, `LIMIT POSITION` e os limites guardados são sempre absolutos.
- **Relativo** existe só no StamPLC: `rel = abs − zero`. O motor não tem comando de zero, e o host nunca escreve nada no motor para isso.
- **Voltas + residual:** `turns = floor(abs / 360)`, `residual ∈ [0, 360)`. Ex.: −540° → `turns=-2 residual=180.00`.
- A referência é perdida no boot do StamPLC, na perda do enlace e em mudanças de TARGET/BITRATE. Um reset do motor **sem** perda de enlace detectada pode deixar a referência incoerente (ver [segurança](seguranca.md)).
- A janela de posição tem **largura** máxima de 72000° e pode estar em qualquer coordenada absoluta representável (±21.000.000°). Assim, `ZERO` + `LIMIT CENTER 3600` funciona mesmo com a posição acumulada em centenas de milhares de graus (0.4.1; ver decisão 0003). A largura da janela não é o deslocamento máximo de um comando.
