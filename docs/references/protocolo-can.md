# Protocolo CAN do RollerCAN: resumo de trabalho

Fontes: PDF *Unit-RollerCAN CAN Control Protocol* e `protocol/M5Stack-Unit-RollerCAN-CAN-Protocol.md` V3.1 ([versões](referencias.md)). Este resumo é **documentação do fabricante**, não resultado de bancada. Implementação: `firmware/lib/rcl_core/protocol.{h,cpp}`; testes com os exemplos de quadros do PDF em `tests/test_core`.

## Enlace

- CAN 2.0B, **quadro estendido de 29 bits**, DLC 8, little-endian.
- Bitrate: 1 Mbit/s (padrão e recomendado), 500 kbit/s ou 125 kbit/s, selecionado no menu do motor.
- ID: `(cmd << 24) | (cmd_para << 16) | (host << 8) | alvo`. Host usado aqui: `0x00`.

## Comandos

| cmd | Função | Resposta | Usado aqui |
| --- | --- | --- | --- |
| `0x00` | Descoberta / obter ID | `0x00`, bits 15–8 = ID do motor, bits 7–0 = `0xFE` | sim (`PING`, `INFO`) |
| `0x02` | Status | quadro de status (abaixo) | sim |
| `0x03` / `0x04` | Habilitar / desabilitar saída | status | sim |
| `0x07` | Alterar CAN ID (**grava flash automaticamente**) | descoberta | **não** |
| `0x09` | Liberar trava de stall | status | sim (`CLEAR`) |
| `0x0A` | Salvar parâmetros na flash | status | **não** |
| `0x0B` | Alterar bitrate do motor | `0x0B` | **não** |
| `0x0C`–`0x0F` | Ligar/desligar proteções de stall e de faixa | status | **não** |
| `0x11` | Ler parâmetro | `0x11`, data0–1 = índice, data4–7 = valor | sim |
| `0x12` | Escrever parâmetro (RAM, perde ao desligar) | status, **sem indicação de sucesso** | sim, com leitura de confirmação |
| `0x13`–`0x16` | CAN→I²C (parâmetros e bytes brutos) | vários | não (futuro: slip ring) |
| `0x17` / `0x18` | Posição estendida (voltas + ângulo + corrente máx.), V3+ | `cmd_para` 0/1 = falha/sucesso | não (futuro) |

## Quadro de status (`0x02`)

- ID: bits 23–22 estado (0 espera, 1 execução, 2 erro); bits 21–19 modo (1–4); bits 18–16 falhas (16 sobretensão, 17 stall, 18 fora de faixa); bits 15–8 ID do motor; bits 7–0 ID do host.
- Dados: `int16` velocidade (RPM), posição (°), corrente (mA), tensão (V), **valores inteiros**. Para precisão x100, ler os parâmetros.

## Parâmetros (`0x11`/`0x12`)

| Índice | Nome | Escala | Acesso | Escrita permitida aqui |
| --- | --- | --- | --- | --- |
| `0x7002` | salvar flash | – | W | **não** |
| `0x7003` | liberar proteção | – | W | não (usa-se `0x09`) |
| `0x7004` | saída on/off | 0/1 | R/W | não (usa-se `0x03`/`0x04`) |
| `0x7005` | modo | 1 vel., 2 pos., 3 corr., 4 encoder | R/W | sim |
| `0x7006` | corrente alvo | mA x100, ±120000 | R/W | sim |
| `0x700A` | velocidade alvo | RPM x100 | R/W | sim |
| `0x7016` | posição alvo | graus x100 | R/W | sim |
| `0x7017` / `0x7018` | corrente máx. modo posição / velocidade | mA x100, ±120000 | R/W | sim |
| `0x7020`–`0x7025` | PID velocidade e posição (Kp, Ki, Kd) | Kp, Kd: /100000; Ki: /10000000 | R/W | **não** (somente leitura nesta missão) |
| `0x7030`–`0x7032` | velocidade, posição, corrente reais | x100 | R | – |
| `0x7033` | contador do encoder: **índice de detente** do modo háptico (V2/V4: 8,2258°/detente, ~43,8 por volta; bancada: ~44) | contagens | R/W | sim (com saída OFF, modo encoder) |
| `0x7034` | tensão de entrada | V x100 | R | – |
| `0x7035` | temperatura do MCU | °C | R | – |
| `0x7050`–`0x7052` | LED RGB | – | R/W | não |
| `0x7060`–`0x706D` | versão FW, ID do produto (0x02), UID, CAN ID, índice de bitrate, modo de comunicação, endereço I²C, status, código de erro, proteções | – | R (alguns R/W) | **não**; só leitura, existe a partir do FW V3 |
| `0x7070`–`0x7072` | calibração do encoder | – | W/R | **não** |

Regras do fabricante relevantes:
- A escrita `0x12` responde com status, mas índices desconhecidos ou valores inválidos podem ser **ignorados em silêncio**. É preciso ler de volta: o firmware faz isso em toda escrita (`writeVerified`).
- O host deve casar comando, ID do motor e ID do host na resposta. Não basta receber qualquer `0x02`.
- `0x04` (desabilitar) não apaga os setpoints: ao reabilitar, o motor volta ao último alvo. O firmware neutraliza os alvos antes de cada `ENABLE`.
- Modo posição: a saída do PID de posição é corrente, limitada por `0x7017`. Não há limite de velocidade (código V2; operador observou movimentos rápidos).
- Hipótese a validar: a resolução real da posição (36000 contagens por volta; erro de montagem de cerca de 2°, segundo a página de uso).

## Firmware anterior ao V3 (observado nesta bancada)

Validado em bancada em 2026-12-28 ([experimento](../experiments/2026-12-28-bancada-12v.md)); comportamento igual ao código V2 (`e91629d`):

- `0x02` (consulta de status): **sem resposta**. O quadro de status só vem como resposta a `0x03`, `0x04`, `0x09`, `0x0A`, `0x0C`–`0x0F` e `0x12`.
- `0x11` com índice desconhecido (`0x7060+`): responde `0x11` com 8 bytes zerados, **sem eco do índice**.
- `0x7004` (saída) passa a 1 com ENABLE mesmo quando a ponte não liga por falha; o modo lido mascara os estados internos de proteção (`*_ERR_PROTECT` aparecem como SPEED/POSITION).
- Não existem UID, versão, configuração de CAN, código de erro nem posição estendida (`0x17`/`0x18`).

O firmware do host detecta esse caso automaticamente (`! LEGACY_FW`; `motor_fw=legacy(<V3)` em `STATUS`).

## Versão do firmware do motor

`INFO` lê `0x7060` (versão), `0x7061` (ID do produto, RollerCAN = `0x02`), UID e configuração de comunicação. Em firmware anterior ao V3 esses índices não existem; a CLI mostra `n/a` (sem resposta) ou um valor 0 (o doc V3.1 diz que índices desconhecidos retornam 0).
