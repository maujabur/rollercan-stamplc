# 2026-12-29: Investigação de reinício do RollerCAN, tentativa 1 (PRELIMINAR, a refazer)

Estado: **interrompida a pedido do operador; será refeita do zero.** Nenhuma conclusão é tirada destes dados.

Procedimento previsto: interromper a alimentação de 12 V do StamPLC pela entrada DC. O StamPLC continua ligado pelo USB e o PWR-CAN cai para ~4,38 V: é **subtensão**, não necessariamente um desligamento completo do RollerCAN. A saída fica OFF o tempo todo, com o marcador `0x7018=30000` (RAM) armado.

## O que aconteceu

As mensagens se cruzaram: o operador começou a sequência logo após o "pronto", antes de o agente iniciar a coleta, e um reinício já tinha apagado o marcador.

- 11:11: marcador `0x7018=30000`, zero válido em −5,39°.
- 11:20:05: a primeira coleta já começou com o marcador em 100000, posição 354,50° (0 voltas), zero inválido por `link lost` e 62 timeouts acumulados. Coleta abortada após ~30 s ([CSV](data/2026-12-29-reset-probe-run0-aborted.csv)).
- 11:21:00: rearmado (marcador 30000, zero em 354,50°).
- 11:21:06: segunda coleta (240 s, [CSV](data/2026-12-29-reset-probe.csv)). Já começou sem resposta do motor e com o marcador de novo em 100000. Eventos: `ZERO_INVALIDATED link lost` (t=0,08 s) e `LINK_LOST` (t=29,7 s).
- Os horários reais das interrupções não foram registrados com precisão. O operador relatou ter seguido a sequência combinada "tanto quanto possível".

## Indícios (não conclusões)

- Após uma perda de enlace, o marcador voltou de 30000 para 100000 e o contador de voltas foi zerado, com o ângulo na volta preservado (−5,39° = −1 volta + 354,61° → 354,50°). É compatível com um reinício do motor e com o código V2 (`mechanical_turns=0` no boot).
- A referência relativa foi invalidada pela perda do enlace e não foi restaurada.

## Para a repetição

- Rearmar o marcador e o zero, confirmar a leitura, iniciar a coleta e **só então** pedir cada interrupção, uma por vez, esperando o "feito" do operador e anotando o horário.
- Primeiro uma interrupção longa (~5 s); depois interrupções rápidas, rearmando o marcador entre elas.

## Estado ao encerrar (11:30)

Saída OFF confirmada, enlace UP, zero inválido (`link lost`), janela de posição restaurada para −3600..3600°. Firmware 0.4.1 (`71aefac`).
