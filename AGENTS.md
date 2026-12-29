# Instruções para agentes

Projeto de pesquisa em motion control com M5Stack RollerCAN (U188) e StamPLC (ESP32-S3). Documentação em português, preservando a terminologia técnica original. A CLI do firmware usa mnemônicos em inglês/ASCII.

## Conhecimento técnico compartilhado

Consulte o índice do [engineering-handbook](https://github.com/maujabur/engineering-handbook) no início do trabalho e antes de desenvolver ferramentas, instalar dependências ou investigar problemas recorrentes. Leia apenas as seções pertinentes à tarefa e siga as referências à documentação de origem.

Priorize soluções existentes quando adequadas. Verifique versões, disponibilidade local, maturidade e limitações; o catálogo não autoriza operações.

Ao encerrar o trabalho, avalie se há conhecimento reutilizável a registrar. Ao alterar uma capacidade catalogada, atualize a documentação de origem e, quando necessário, o catálogo. Faça a contribuição conforme as permissões vigentes ou encaminhe proposta ao coordenador. Não produza registros sem utilidade transversal nem publique informações sensíveis.

Seções do handbook pertinentes a este projeto (consultadas em 2026-12-28, commit `df5ca6c`):
- `PRINCIPLES.md`: *Interfaces de comando compactas* (aplicada à CLI) e *Disponibilidade funcional na linguagem do usuário*.
- `TOOLS.md` / `PROCEDURES.md`: *esp-recover*, para ESP32-S3 preso em modo download após entrada manual. Não foi necessário até aqui.
- `INFRASTRUCTURE.md`: *Ambientes ESP-IDF isolados*. Este projeto usa o PlatformIO com versão de plataforma fixada.

Entradas publicadas a partir deste projeto (handbook `faeace3`, 2026-12-28), a manter atualizadas quando a capacidade mudar: `COMPONENTS.md` *M5Stack Unit RollerCAN (U188) por CAN a partir do StamPLC* e *StamPLC: PWR-CAN e PWR-485 alimentados pela entrada DC*; `PROCEDURES.md` *Saída serial íntegra no USB Serial/JTAG do ESP32-S3* (corrigida em `b74a398` na Missão 002: TX direto na FIFO, não `flush()`). Proposta pendente: [princípio de detecção de capacidades](docs/proposals/principio-deteccao-capacidades.md).

## Limites de autorização

- **Permitido:** gravar o firmware deste projeto no StamPLC (o operador tem backup do firmware original).
- **Saída serial:** todo texto de saída passa por `console::writeLine/writeRaw` (TX direto na FIFO, decisão 0006). Não usar `Serial.print/write`. Antes de mexer na saída, rodar `tools/serial_stress.py`.
- **Firmware do RollerCAN:** permanece o original (< V3) até a missão específica de atualização, que vem depois da caracterização instrumentada. **Firmware do StamPLC:** 0.2.1 gravada; não regravar só por mudanças textuais.
- **Proibido sem autorização explícita da missão:** atualizar ou substituir o firmware interno do RollerCAN (STM32); gravar a flash do RollerCAN (comando `0x0A`, índice `0x7002`); alterar CAN ID, bitrate, endereço I²C, calibração ou proteções do motor.
- **Movimento:** não executar movimentos de forma autônoma. Os testes de movimento são feitos pelo operador, sem carga e sob supervisão. Agentes executam apenas testes sem movimento, a menos que a missão diga o contrário.
- Não declarar testes físicos como concluídos sem evidência (log, medição, foto). Diferenciar *documentado pelo fabricante*, *hipótese*, *simulado* e *validado em bancada*.
- Não publicar credenciais, backups de firmware do operador, endereços privados ou arquivos locais.

## Convenções técnicas

- O núcleo (`firmware/lib/rcl_core`) não depende de Arduino e é testado no host: `pio test -e native`. Toda lógica nova de controle, parsing ou protocolo entra ali, com testes.
- Somente o `Controller` fala com o motor. A CLI e a futura interface local enviam comandos via `service::submit()` e leem `service::latest()`.
- Escritas no motor passam pela lista de permissão `proto::isWriteAllowed()`. Ampliar essa lista exige uma decisão registrada em `docs/decisions/`.
- Unidades físicas na CLI (RPM, graus, mA, V, °C); escala x100 do protocolo apenas internamente.
- Nenhuma operação de comunicação pode bloquear por tempo indefinido; os timeouts são explícitos.
- Antes de commitar: `pio test -e native` e `pio run -e stamplc` precisam passar.

## Fluxo

- Missões em `docs/missions/NNN-*.md`; não avançar para a próxima missão sem pedido.
- Decisões em `docs/decisions/NNNN-*.md`; resultados de bancada em `docs/experiments/AAAA-MM-DD-*.md`; propostas a outros repositórios em `docs/proposals/`.
- `mechanical/` será criado só quando houver os primeiros modelos mecânicos (suportes, acoplamentos, elementos compatíveis com Technic).
- Atualizar `ROADMAP.md` ao concluir uma missão.
