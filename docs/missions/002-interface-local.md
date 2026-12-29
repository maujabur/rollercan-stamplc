# Missão 002: Interface local do RollerCAN Research Lab

Início: 2026-12-28. Estado: **aprovada em 2026-12-29**, após a validação física pelo operador (10/10 passos OK, qualitativo; firmware 0.3.2). Consolidação na [Missão 002A](002A-consolidacao.md). Relatório: [002-relatorio-avaliacao.md](002-relatorio-avaliacao.md).

## Enunciado (resumo)

Permitir a operação autônoma da bancada com o display e os três botões do StamPLC, preservando a CLI. Requisitos:
- telas STATUS, SPEED, POSITION, CURRENT, ENCODER e DIAG;
- navegação circular, distinção entre navegação e edição, cancelamento, incrementos com repetição e aceleração, debounce e indicação das funções dos botões;
- valores só aplicados após confirmação; navegação sem mudar o modo; DISABLE global por pressionamento longo; estado da saída sempre visível;
- cancelamento em perda de enlace; tratamento de telemetria desatualizada;
- convivência com a CLI e política determinística para conflitos;
- desempenho sem prejuízo ao CAN, watchdog, CLI e telemetria; testes; gravação; testes físicos sem movimento; roteiro para o operador.

Também pede atualizar o roadmap: caracterização só com os recursos existentes, mecânica adiada.

Fora do escopo: atualização do firmware interno, FOC, trajetórias, PID avançado, novos hápticos, CAN–I²C, instrumentos mecânicos, MQTT/web.

## Entregas

| Entrega | Onde |
| --- | --- |
| Firmware 0.3.0 gravado (`34d6d15`) | `firmware/`, [CHANGELOG](../../CHANGELOG.md) |
| Telas e botões | [interface local](../interface-local.md) |
| Testes (83: 50 do núcleo, 33 da interface) | `tests/test_core`, `tests/test_ui` |
| Verificações físicas | [experimento](../experiments/2026-12-28-interface-local.md) |
| Roteiro do operador | [validação da interface local](../operacao/validacao-interface-local.md) |
| Decisão do console serial | [0006](../decisions/0006-console-usb-serial-jtag.md) |
| Roadmap | [ROADMAP](../../ROADMAP.md) |
