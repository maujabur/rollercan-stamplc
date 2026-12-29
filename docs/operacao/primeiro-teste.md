# Primeiro teste de bancada (operador)

Execução manual, **sem carga mecânica, sob supervisão**. Registre a saída do terminal; o modelo de registro está em `docs/experiments/`.

## 0. Preparação

1. RollerCAN fixo (flange ou base), eixo livre, nada preso ao eixo ou ao slip ring.
2. **Alimentar o StamPLC por fonte DC de 12 V** (faixa permitida: 6–16 V; o PWR-CAN repassa essa tensão ao RollerCAN). Só USB não basta.
3. Cabo PwrCAN conectado. Deixe a fonte ao alcance da mão: desligá-la é a parada garantida.
4. No OLED/menu do RollerCAN, confira (sem alterar): modo de comunicação CAN, ID 168 (0xA8) e o bitrate configurado.
5. Abrir o terminal na porta do StamPLC.

## 1. Sem movimento

Nesta bancada (2026-12-28), o motor tem firmware anterior ao V3: `INFO` mostra `motor.fw_version=legacy(<V3)` e `STATUS`/`ERRORS` mostram `fault=unknown` com a saída OFF. Isso é esperado.

```
INFO          -> host.supply_V entre 6 e 16; motor.link=RESPONDING; anotar motor.fw_version
PING
STATUS        -> link=UP output=OFF; anotar vin_V, temp_C, modo
ERRORS        -> fault=none (firmware legado: fault=unknown)
PID           -> anotar os ganhos de fábrica
CAN           -> bus_errors deve parar de crescer
```

Se `motor.link=NO_RESPONSE`: confira a tensão (`host.supply_V`), o cabo e o modo CAN no motor e rode `BITRATE SCAN` (procura em 1M/500k/125k e muda apenas o bitrate do host). Não altere o bitrate do motor.

## 2. Velocidade (primeiro movimento)

```
MODE SPEED
ENABLE         -> output=ON; o eixo deve ficar parado
MONITOR 200
SPEED 10       -> 10 RPM; observe sentido, ruído, vibração
SPEED -10
SPEED 1
SPEED 0.1      -> movimento muito lento: estável ou aos trancos?
SPEED 0
DISABLE        -> output=OFF; o eixo deve girar livre com a mão
MONITOR OFF
```

## 3. Posição

**Atenção:** sem limite de velocidade neste modo; o motor vai ao alvo tão rápido quanto a corrente permite. Comece com `LIMIT CURRENT 50` (com a saída OFF).

```
MODE POSITION
ENABLE         -> alvo = posição atual; não deve mover
POSITION <atual+90>    (veja position.actual_deg em STATUS)
POSITION <atual>
DISABLE
```

Observe se há overshoot ou oscilação ao parar.

## 4. Corrente (cuidado: sem limite de velocidade no motor)

```
MODE CURRENT
ENABLE
CURRENT 30     -> começar baixo; sem carga, o eixo pode acelerar
CURRENT 0
DISABLE
```

## 5. Encoder (hipótese a verificar)

```
MODE ENCODER
ENCODER        -> gire à mão: conta detentes (código: ~43,8 por volta; 1ª bancada: ~36 estimado). Conte 5 voltas exatas
```

Com a saída OFF, há torque de detente ao girar o eixo? Depois `ENABLE` e repita, e então `DISABLE`. Registre a diferença.

## 6. Testes de falha (opcional)

- Com `ENABLE` e `SPEED 10`, desconecte o cabo PwrCAN: espere `! LINK_LOST`. Reconecte: espere `! LINK_RESTORED` e saída forçada a OFF. Observe e registre se o motor continuou girando enquanto desconectado; motor desconectado também perde a alimentação, então esse caso coincide com a parada.
- `WATCHDOG 3000`, `ENABLE`, `SPEED 5` e espere sem enviar nada: a saída deve desligar após 3 s.

## Parada de emergência

`DISABLE` (ou `dis`). Se a resposta for `ERR LINK ... NOT CONFIRMED`, **desligue a fonte**.
