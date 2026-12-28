# 2026-12-28: Gravação e testes sem movimento (Missão 001)

Executor: agente, com o hardware já conectado pelo operador. Nenhum comando de movimento foi enviado com o enlace ativo (o motor nunca respondeu).

## Configuração

- Host Linux; porta `/dev/ttyACM0`, USB `303a:1001` (Espressif USB JTAG/serial debug unit).
- `esptool flash_id`: ESP32-S3 rev. v0.2, 8 MB de flash, cristal de 40 MHz.
- Firmware: rollercan-stamplc 0.1.0 (o hash aparece em `INFO`; ver o relatório de entrega da missão), `espressif32@6.9.0`.
- Alimentação do StamPLC: **somente USB**.

## Resultados

| Teste | Resultado | Evidência |
| --- | --- | --- |
| Gravação | OK, hash verificado pelo esptool | log de upload |
| Boot sem reset ao abrir a porta | OK após o ajuste de DTR/RTS em `rcl.py` | ausência do banner ESP-ROM |
| HELP completo | OK após a correção da saída serial (1ª versão perdia trechos) | captura bruta `cat /dev/ttyACM0` |
| INFO / STATUS / LIMIT / BITRATE / WATCHDOG | OK | abaixo |
| Erros de sintaxe (`SPEED 1.234`, `FLY`) | `ERR BAD_ARG`, `ERR UNKNOWN_CMD` | abaixo |
| Comandos de motor sem enlace | `MODE`, `ENABLE`: `ERR LINK`; `SPEED`: `ERR STATE`; `DISABLE`: `ERR LINK ... NOT CONFIRMED` | abaixo |
| Comunicação CAN | **falhou**: nenhuma resposta em 1M, 500k ou 125k; `bus_errors` cresce (quadros sem ACK) | `CAN` |
| Tensão de entrada do StamPLC (INA226) | **4,38 V**, abaixo de 6 V | `INFO` |
| Identificação e versão do RollerCAN | não obtidas | – |
| Confirmação de saída desabilitada | não obtida (estado `UNKNOWN`) | – |

Interpretação (hipótese): o PWR-CAN repassa a entrada do StamPLC; com USB, cerca de 4,4 V chegam ao RollerCAN, abaixo do mínimo documentado de 6 V. Por isso o motor provavelmente não está ligado e nenhum nó confirma (ACK) os quadros. Confirmar alimentando com 12 V. Bitrate do motor: ainda desconhecido.

## Trechos de log

```
>>> INFO
fw=rollercan-stamplc version=0.1.0 git=nogit-dirty
can.tx_gpio=42 can.rx_gpio=43 can.bitrate=1000000 host_id=0x00 target=0xA8
limits.speed_rpm=300.00 limits.current_mA=300.00 limits.position_deg=-3600.00..3600.00
host.supply_V=4.38 pwrcan_in_rollercan_range=NO(6-16V)
motor.link=NO_RESPONSE
OK
>>> BITRATE SCAN
ERR LINK no response at 1000000/500000/125000; host bitrate restored to 1000000
>>> CAN
twai.state=RUNNING bitrate=1000000
twai.tx_err=0 rx_err=1 tx_failed=0 rx_missed=0 rx_overrun=0 arb_lost=0 bus_errors=307
twai.queue_tx=0 queue_rx=0
host.frames_tx=14 frames_rx=0 timeouts=14 restarts=14
link=UNKNOWN fail_streak=2 last_ok_ms=0
OK
>>> ENABLE
ERR LINK ENABLE: no response from motor 0xA8 (check power 6-16 V, wiring, BITRATE)
>>> SPEED 10
ERR STATE output is UNKNOWN; send ENABLE first (setpoints are only accepted while enabled)
>>> SPEED 1.234
ERR BAD_ARG bad rpm (max 2 decimals)
```

(Logs da build de desenvolvimento, antes do primeiro commit; daí `git=nogit-dirty`. A verificação da build publicada está no fim deste arquivo.)

## Problemas encontrados e corrigidos

1. A saída serial perdia trechos de linhas em rajadas (HELP). Causa provável: o HWCDC do Arduino-ESP32 2.0.17 com várias escritas pequenas seguidas. Correção: uma `Serial.write` por linha + `flush()`, buffer de TX de 4 kB e timeout de 50 ms.
2. `tools/rcl.py` reiniciava a placa ao abrir a porta porque baixava DTR/RTS. Correção: manter o padrão.
3. A mensagem de `DISABLE NOT CONFIRMED` saía truncada (buffer de 144 bytes). Correção: buffers de 200 bytes.

## Verificação da build publicada (2026-12-28T19:55:59-03:00)

Firmware compilado do commit `0e239d9` e gravado no StamPLC (hash verificado pelo esptool). Ainda alimentado só por USB.

```
>>> INFO
fw=rollercan-stamplc version=0.1.0 git=0e239d9e1
can.tx_gpio=42 can.rx_gpio=43 can.bitrate=1000000 host_id=0x00 target=0xA8
limits.speed_rpm=300.00 limits.current_mA=300.00 limits.position_deg=-3600.00..3600.00
host.supply_V=4.38 pwrcan_in_rollercan_range=NO(6-16V)
motor.link=NO_RESPONSE
OK
>>> DISABLE
ERR LINK DISABLE NOT CONFIRMED. The motor may still be enabled. Remove power or use the device button; a CAN command cannot be delivered if the bus is down
```
