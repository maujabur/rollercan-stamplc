# Roadmap

Estados: **feito** (com evidência), **parcial**, **pendente**, **planejado**.

## Missão 001: fundação, comunicação e CLI: **aprovada** em 2026-12-28 ([registro](docs/missions/001-fundacao.md), [relatório](docs/missions/001-relatorio-avaliacao.md))

Aprovada pelo avaliador com as limitações experimentais registradas. Firmware no StamPLC: **0.2.1**. A 0.2.2, que só muda um texto, não será gravada só por isso.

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
| Contribuições ao engineering-handbook | feito: 3 publicadas em [`faeace3`](https://github.com/maujabur/engineering-handbook/commit/faeace370da351a2876881277ec932d8bd0864ea); 4ª (princípio arquitetural) proposta aos mantenedores ([proposta](docs/proposals/principio-deteccao-capacidades.md)) |

## Sequência das próximas missões

A ordem segue a orientação do avaliador (2026-12-28): **caracterizar o firmware original com instrumentação antes de atualizá-lo** e **atualizar antes de desenvolver trajetórias avançadas**. Assim, a atualização é comparada com uma linha de base medida, e as trajetórias são construídas sobre o firmware definitivo. Escopos e números são provisórios; cada missão será especificada pelo coordenador.

### Missão 002: interface local: **aprovada** em 2026-12-29

Validada pelo operador (10/10 passos) na versão 0.3.2. Ver [interface local](docs/interface-local.md) e o [relatório](docs/missions/002-relatorio-avaliacao.md).

### Missão 002A: consolidação (escopo preliminar; aguarda instrução definitiva)

Gesto A+C (implementado antes do escopo, 0.3.3, não gravado); limites de posição e corrente pela interface; posição em voltas + ângulo; referência de posição relativa no host (ZERO, consulta, remoção), sem mudar os comandos absolutos. Ver [Missão 002A](docs/missions/002A-consolidacao.md), com proposta e perguntas.

### Missão 003: caracterização instrumentada do firmware original (< V3) (planejado)

Linha de base antes de qualquer atualização. **Somente com os recursos já disponíveis** (orientação de 2026-12-28): telemetria do RollerCAN, telemetria do StamPLC (INA226), comunicação serial, scripts de coleta no computador e geração de CSV e gráficos. Sem suportes impressos, massas calibradas, dinamômetros, encoders externos ou outros instrumentos mecânicos. A caracterização mecânica adicional fica **adiada, sem prazo**. Os scripts de coleta serão escritos nessa missão, não antes.
- Movimento muito lento: menor velocidade estável, ripple e variação, ruído acústico, aquecimento. **Prioridade:** velocidades baixas inconstantes com o PID de fábrica.
- Corrente de partida e cogging por posição do eixo, nos dois sentidos (indicação qualitativa, sem carga: entre 30 e 50 mA). Verificar a temperatura do MCU em correntes baixas mantidas.
- Modo posição: velocidade e overshoot em função do limite de corrente.
- Latência do laço host↔motor por CAN (RTT medido de 0,3 a 2 ms em `PING`; medir o ciclo leitura→comando sob carga de polling).
- Testes de falha com log (`LINK_LOST`, watchdog) e detecção de stall com a saída ON (hoje só simulada).
- PID: leitura e ajuste em RAM (nunca em flash sem comando explícito), overshoot e tempo de acomodação.
- Registrar o menu/OLED do motor (versão visível, configuração) como estado anterior à atualização.

### Atualização do firmware interno do RollerCAN (planejado; exige autorização específica)

Depois da caracterização e antes das trajetórias avançadas. Procedimento oficial documentado em [firmware-interno](docs/references/firmware-interno.md) (V4 publicado em 2026-11-13). Escopo esperado: backup e registro do estado; atualização; verificação de consulta de status, versão, UID e posição estendida (`0x17`/`0x18`); repetição dos ensaios da caracterização para comparar. O host continua suportando o modo legado.

### Trajetórias avançadas (planejado)

- Perfis de aceleração/desaceleração gerados no host (trapezoidal, S-curve). **Prioridade de segurança:** o modo posição do motor não limita a velocidade.
- **Controle externo de posição pelo modo velocidade:** o host fecha a malha de posição e comanda velocidades, como alternativa ao envio de posições intermediárias ao modo posição. Hipóteses a investigar: limite natural de velocidade e aceleração, suavidade em movimentos lentos, comportamento perto do alvo e na parada (retenção sem modo posição), efeito do PID interno de velocidade, influência da latência e da cadência do laço CAN, comportamento na perda de comunicação (o último comando de velocidade continua ativo: exige watchdog e parada segura). Comparar com posições intermediárias e com a posição estendida da V4.
- Medição de overshoot, tempo de acomodação, ruído e suavidade dos perfis.
- **Deslocamento máximo por comando** (distinto da largura da janela, que é de até 72000°; ver decisão 0003): definir um limite ou dividir em alvos intermediários, já que o modo POSITION do motor não limita a velocidade.

### Demais temas (planejado, sem ordem fixa)

- Feedback háptico: modo ENCODER/DIAL do firmware interno (detentes ~44 por volta, medidos) e detentes e batentes implementados no host via modo corrente.
- Periféricos I²C pelo slip ring (comandos CAN `0x13`–`0x16`, CAN→I²C).
- Redutores e transmissões mecânicas; retenção passiva.
- Caracterização mecânica com instrumentos (massas, dinamômetro, encoder externo, suportes impressos): adiada, sem prazo.
- Mecânica: o diretório `mechanical/` será criado quando houver os primeiros modelos (suportes, acoplamentos e elementos compatíveis com o padrão Technic; o RollerCAN já tem furação compatível com LEGO e M3).
