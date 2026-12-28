# 0002: Driver CAN próprio, mínimo, em vez da classe UnitRollerCAN

Data: 2026-12-28. Estado: aceita (revisável).

## Contexto

A missão pede para não reimplementar o protocolo se a biblioteca oficial atender. A classe `UnitRollerCAN` (M5Unit-Roller 0.0.4, `963e6a8`) foi inspecionada.

## O que a biblioteca não atende

1. **Bloqueio longo:** `twai_transmit(..., 2000)` espera até 2000 ticks por transmissão, e `setOutput`/`setMode`/`setSpeed` fazem escrita + leitura de confirmação com 300 ms de timeout cada. Um `DISABLE` pode levar mais de 600 ms quando o barramento falha.
2. **Erros misturados com valores:** `getSpeed()` e similares retornam o código de erro no mesmo `int32` do valor (`-2` = timeout é também uma velocidade válida de −2 RPM).
3. **Inicialização:** `beginCAN` usa `ESP_ERROR_CHECK` (aborta e reinicia o ESP32 em falha) e não há troca de bitrate sem reiniciar.
4. **Resolução:** `setSpeed(int32 rpm)` multiplica por 100 internamente, então só aceita RPM inteiros. Movimentos muito lentos (0,01 RPM) são um objetivo do projeto.
5. **Superfície de risco:** a API expõe `setSaveFlash`, `setMotorID`, `setBPS`, calibração e proteções; os exemplos as chamam diretamente.
6. **Sem teste no host:** depende de `driver/twai.h` e `Arduino.h`.

## Decisão

Implementar localmente apenas o subconjunto necessário: 7 tipos de comando e cerca de 40 índices. O codec é puro (`rcl_core/protocol.cpp`) e validado com os **exemplos de quadros do PDF oficial**, mais um transporte TWAI não bloqueante (timeout de 50 ms por tentativa, 2 tentativas). Escritas passam por lista de permissão e leitura de confirmação, como a própria biblioteca faz.

A biblioteca continua sendo referência de comportamento (casamento de respostas, layouts V3). Nenhum código dela foi copiado.

## Revisão

Reavaliar se a biblioteca ganhar API não bloqueante e retorno de erro separado do valor, ou se precisarmos de funções complexas que ela já cobre, como CAN→I²C ou atualização de firmware.
