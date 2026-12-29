# 2026-12-28: Primeiros testes de movimento (operador)

Executor: **operador**, manualmente, sem carga e sob supervisão, seguindo [primeiro-teste](../operacao/primeiro-teste.md). Firmware 0.2.0 (`3b4b014`). Alimentação: 11,98 V.

Nível de evidência: **relato qualitativo do operador**. Não há log de MONITOR nem medição instrumentada. Os números abaixo são estimativas do operador, salvo indicação.

## Estado antes dos testes (log do operador)

```
fw=rollercan-stamplc version=0.2.0 git=3b4b0142c
host.supply_V=11.98 pwrcan_in_rollercan_range=yes
motor.fw_version=legacy(<V3) ...
ping target=0xA8 ok rtt_us=326
link=UP output=OFF mode=SPEED state=n/a fault=unknown(no_status_query_fw<V3) motor_fw=legacy(<V3)
position.actual_deg=-49.50  current.actual_mA=3.91  vin_V=11.96  temp_C=46
pid.speed kp=15.00000 ki=0.0100000 kd=400.00000
pid.position kp=15.00000 ki=0.0000030 kd=400.00000
twai.tx_err=0 rx_err=0 ... bus_errors=0
host.frames_tx=5700 frames_rx=5698 timeouts=2 restarts=2   (cerca de 473 s de operação)
```

O CAN funcionou durante a sessão: 2 timeouts em 5700 quadros, sem erros de barramento.

## Resultados

| Ensaio | Relato do operador | Análise |
| --- | --- | --- |
| Velocidade baixa (`SPEED 1`, `0.1` etc.) | "Velocidades baixas são inconstantes" | Esperado com o PID de fábrica (Kp 15, Ki 0,01, Kd 400), ajustado para uso geral. Causas candidatas, não verificadas: cogging do motor, resolução e filtragem da velocidade medida, integrador fraco. Tema central da caracterização de movimento lento |
| Posição | "Gira bem rápido" | **Explicado pelo código V2:** a saída do PID de posição é corrente, limitada só pela corrente máxima do modo posição (`0x7017`, 300 mA aqui). **Não há limite de velocidade no modo posição**; o limite de 300 RPM do host vale só para o modo SPEED. Mitigação imediata: passos pequenos ou `LIMIT CURRENT` menor. Solução: trajetória gerada no host (roadmap) |
| Corrente | "Funciona; com 30 mA quase roda" | Indica atrito estático e cogging da ordem de 30 mA sem carga. Medir com `MONITOR` |
| Encoder (modo 4) | Contagem "muito menor que 36000 por volta, parece 36 por volta". Sem torque antes do ENABLE; com torque depois | O registrador `0x7033` é o **índice de detente** do modo háptico (SmartKnob), não um ângulo. O código V2/V4 usa 8,2258° por detente, cerca de **43,8 por volta**. A estimativa inicial de ~36 foi depois **corrigida pela medição de 5 voltas: ~44 por volta** (abaixo). O "36000 = 360°" da documentação se refere à posição, não a este contador |
| Torque no modo encoder com saída OFF | Não houve | **Hipótese respondida:** apesar de o handler rodar em STANDBY, não há torque com a saída OFF |
| Testes de falha (cabo desconectado, watchdog) | "Funcionaram" | Sem log; os eventos esperados eram `LINK_LOST`, `LINK_RESTORED` e `WATCHDOG` |
| Corte de alimentação | "Sem alimentação o motor com certeza para" | Confirma a parada garantida documentada em [segurança](../seguranca.md) |

## Mudanças decorrentes (firmware 0.2.1)

- `MODE POSITION` e `ENABLE` em posição avisam que a velocidade não é limitada nesse modo; o HELP SAFETY também.
- `ENCODER` passa a reportar índice de detente, sem a conversão equivocada de 36000 por volta.

## Próximos ensaios sugeridos (não executados)

1. ~~Detentes por volta~~: feito (~44 por volta, abaixo).
2. Velocidade lenta: `MONITOR 50` com `SPEED 0.5 / 1 / 2 / 5 / 10`, 30 s cada; registrar via `tools/rcl.py --listen` e calcular a média e a variação da velocidade real.
3. Corrente de partida: subir `CURRENT` de 5 em 5 mA até girar, nos dois sentidos e em várias posições do eixo (cogging).
4. Posição: `LIMIT CURRENT 50` e repetir passos de 90°, observando velocidade e overshoot.

## Medição de detentes por volta (operador, 2026-12-28, após a 0.2.1)

Modo ENCODER, saída ON (torque de detente presente), eixo girado à mão por **cerca de 5 voltas**:

```
mode encoder   -> mode=ENCODER output=OFF setpoints=neutral
enable         -> output=ON mode=ENCODER
encoder        -> encoder_counts=-75
(cerca de 5 voltas à mão)
encoder        -> encoder_counts=-295
```

Δ = 220 detentes ⇒ **~44 por volta**, coerente com o código (360 / 8,2258 = 43,77; 218,8 em 5 voltas). A estimativa anterior de ~36 fica descartada. As voltas foram contadas de forma aproximada; a precisão não foi registrada. O sinal negativo corresponde ao sentido em que o eixo foi girado (não registrado).

## Gravação da 0.2.1 (2026-12-28T21:14:17-03:00)

Build do commit `551f9d1` gravada (hash verificado pelo esptool). Verificação somente de leitura:

```
fw=rollercan-stamplc version=0.2.1 git=551f9d1e3
link=UP output=OFF mode=ENCODER state=n/a fault=none(from_last_command_reply) motor_fw=legacy(<V3)
twai.tx_err=0 rx_err=0 tx_failed=0 rx_missed=0 rx_overrun=0 arb_lost=0 bus_errors=0
```
