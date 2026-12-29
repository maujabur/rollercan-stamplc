# Segurança operacional

## Garantias do firmware (implementadas e testadas em simulação)

1. **Boot sem movimento.** O firmware não envia `ENABLE` no boot. Ele sonda o motor e, se a saída estiver ON (sessão anterior), envia `DISABLE` e confirma.
2. **ENABLE neutro.** Antes de habilitar, grava velocidade 0, corrente 0 ou posição alvo igual à posição atual, conforme o modo, e o limite de corrente. Também confirma que não há falha. Se a resposta ao ENABLE se perder, envia DISABLE.
3. **Setpoints só com saída ON e no modo correspondente**, sempre dentro dos limites do host e com leitura de confirmação.
4. **MODE só com saída OFF confirmada por leitura**; neutraliza os setpoints herdados.
5. **Perda de comunicação:** após 3 verificações sem resposta (cerca de 1 s; estimado, não medido), `! LINK_LOST`, estado da saída `UNKNOWN` e tentativa de DISABLE. Quando o enlace volta, se a saída estiver ON, o host a força a OFF.
6. **Mudanças no próprio motor** (botão, proteção): o host detecta saída ou modo alterados e reage no sentido seguro.
7. **Watchdog opcional** de inatividade do operador (`WATCHDOG <ms>`).
8. **Nada persistente:** nenhuma escrita na flash do motor, no CAN ID, no bitrate, na calibração ou nas proteções ([decisão 0004](decisions/0004-politica-escrita.md)).

## Limitações conhecidas

- **Modo posição sem limite de velocidade:** o RollerCAN converte o erro de posição em corrente, limitada apenas pela corrente máxima. O limite de RPM do host vale só para o modo SPEED. Os movimentos de posição observados foram rápidos. Use passos pequenos ou reduza `LIMIT CURRENT` até haver trajetória gerada no host.

- **Um DISABLE pode não chegar ao motor.** Com o barramento caído (cabo solto, motor sem energia, bitrate errado), nenhum comando CAN é entregue, e o motor mantém o último estado e setpoint. O firmware informa `ERR LINK DISABLE NOT CONFIRMED`, mas não consegue parar o motor. **Parada garantida: cortar a alimentação de 6–16 V**, que é a do StamPLC e do PWR-CAN ao mesmo tempo, ou usar o botão do RollerCAN.
- O RollerCAN não tem, pelo protocolo documentado, um timeout de comunicação próprio que desabilite a saída. Hipótese baseada na ausência de documentação; não verificado.
- Reiniciar o StamPLC (reset, regravação, alguns terminais ao abrir a porta) **não desliga o motor**: ele continua no último setpoint até o boot enviar DISABLE, cerca de 0,1 s após o boot quando o enlace está OK.
- Sem confirmação do lado do motor de que os limites de corrente realmente limitam o torque; validar com medição.
- O modo ENCODER executa o handler háptico do firmware interno, que pode produzir torque mesmo com a saída OFF (hipótese; ver [firmware-interno](references/firmware-interno.md)).

### Firmware do motor anterior ao V3 (caso desta bancada)

- Sem consulta de status: com a saída OFF, os bits de falha atuais são desconhecidos (`fault=unknown`). Eles aparecem nas respostas a `MODE`, ao ENABLE e aos setpoints. O `ENABLE` é recusado antes do envio se essas respostas indicarem falha.
- Com a saída ON, a verificação de saúde regrava a corrente máxima (`0x7018`, mesmo valor, RAM) para receber o quadro de status e detectar um stall durante o movimento. Testado só em simulação.
- `0x7004` pode valer 1 com a ponte desligada por proteção; a decisão usa os bits do quadro de status.

### Referência relativa (0.4.0)

- `ZERO` e `ZERO CLEAR` exigem a saída OFF confirmada por leitura; não movem o motor, não alteram o alvo nem os limites.
- Limites são sempre absolutos: um novo ZERO **não desloca** a janela de segurança. `LIMIT RPOS`/`LIMIT CENTER` convertem uma única vez, na definição.
- A janela nunca é criada nem ampliada automaticamente; `LIMIT CENTER` exige largura explícita, saída OFF e zero válido.
- Perda de referência: boot, perda do enlace, TARGET, BITRATE. **Limitação:** se o RollerCAN reiniciar sem que o host perca o enlace, a posição absoluta reinicia (o contador de voltas volta a 0 no firmware V2), e a referência e os limites passam a apontar para outra posição física. O resultado da investigação dessa hipótese está em `docs/experiments/` (Missão 002A).

## Alimentação

O PWR-CAN do StamPLC é ligado diretamente à entrada DC do StamPLC (que aceita 6–36 V). O RollerCAN aceita **6–16 V** no XT30. Alimente o StamPLC com 12 V (recomendado) e nunca acima de 16 V com o RollerCAN conectado. `INFO`/`STATUS` mostram `host.supply_V`; o boot emite `! HOST_SUPPLY` fora da faixa. Só com USB, a entrada medida foi 4,38 V: insuficiente para o motor.
