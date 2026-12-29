# Roadmap

Estados: **feito** (com evidência), **parcial**, **pendente**, **planejado**.

## Missão 001: fundação, comunicação e CLI ([registro](docs/missions/001-fundacao.md))

| Entrega | Estado |
| --- | --- |
| Repositório, estrutura, licença, AGENTS.md com orientações do handbook | feito |
| Investigação técnica (biblioteca, protocolo, pinagem, firmware interno) | feito ([referências](docs/references/)) |
| Firmware de bancada: CLI serial, driver CAN, controller, segurança | feito (compila; 50 testes no host) |
| Gravação no StamPLC e CLI validada em bancada | feito (2026-12-28) |
| Comunicação CAN com o RollerCAN, identificação e versão | feito (2026-12-28): 1 Mbit/s, ID 0xA8; firmware do motor < V3 (inferido), suportado em modo legado |
| Leitura de telemetria do motor e confirmação de saída desabilitada | feito (2026-12-28), sem bits de falha atuais com a saída OFF (limitação do firmware do motor) |
| Testes de movimento | feito pelo operador (2026-12-28, qualitativo; [relatório](docs/experiments/2026-12-28-primeiros-movimentos.md)) |
| Instruções do primeiro teste de movimento para o operador | feito ([primeiro-teste](docs/operacao/primeiro-teste.md)) |

## Missão 002: interface local (planejado)

Display ST7789V2 e três botões do StamPLC sobre a mesma camada `Controller`/`service`. Telas de status, velocidade, posição, corrente e encoder; edição pelos três botões; indicação clara de saída ON/OFF; `DISABLE` global por pressionamento longo. Conceito em [docs/interface-local.md](docs/interface-local.md).

## Próximas (planejado, sem ordem fixa)

- Caracterização de movimento muito lento: menor velocidade estável, ripple, ruído acústico, aquecimento. **Prioridade:** o operador observou velocidades baixas inconstantes com o PID de fábrica.
- Trajetórias com rampas de aceleração/desaceleração geradas no host (perfil trapezoidal / S-curve). **Prioridade:** o modo posição do motor não limita a velocidade, e os movimentos de posição foram rápidos.
- Contagem precisa de detentes por volta no modo encoder (código: ~43,8; estimativa de bancada: ~36).
- PID: leitura e ajuste controlado (escrita em RAM, nunca em flash sem comando explícito), medição de overshoot e tempo de acomodação.
- Feedback háptico: avaliar o modo DIAL/encoder do firmware interno (baseado em SmartKnob) e detentes e batentes implementados no host via modo corrente.
- Periféricos I²C pelo slip ring (comandos CAN `0x13`–`0x16`, CAN→I²C).
- Investigação do firmware interno STM32 (código aberto, V4 publicado em 2026-11-13). O motor desta bancada roda firmware < V3; atualizar para V4 traria consulta de status, UID, versão e posição estendida, mas só com autorização específica e após registrar o estado atual.
- Redutores e transmissões mecânicas; retenção passiva.
- Registro de dados (CSV) a partir do `MONITOR` via `tools/rcl.py`.
- Avaliar o comando de posição estendida (`0x17`/`0x18`, firmware V3+) para movimentos multivolta precisos.
