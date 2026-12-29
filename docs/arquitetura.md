# Arquitetura do firmware

```
 Serial CLI (main.cpp)      Interface local (ui_task: botões, display)
        │ parseLine()                │ UiModel -> texto -> parseLine() (mesmo Command, origin=1, expectRev)
        └──────────┬─────────────────┘   lê só service::latest() (sem CAN)
                   ▼
   service::submit()  ── fila FreeRTOS (8) ──►  tarefa "bus" (prio 2)
   service::latest()  ◄── Snapshot publicado ──  Controller   (control core: estado, limites, segurança)
                                                     │
                                                RollerDriver  (transações tipadas, escrita com confirmação)
                                                     │
                                                  protocol    (codec puro de quadros, lista de permissão)
                                                     │ IBus
                                                  TwaiBus     (CAN transport, ESP-IDF TWAI, timeouts)
                                                     │
                                                  board       (pinos CAN 42/43, M5Unified: display, botões, INA226)
 console (USB Serial/JTAG: RX pelo HWCDC, TX direto na FIFO, mutex por linha) — usado por todas as tarefas
```

| Camada | Arquivo | Depende de Arduino? |
| --- | --- | --- |
| Board support | `firmware/src/board.*` | sim |
| Console serial | `firmware/src/console.*` | sim |
| Interface local: modelo e botões | `firmware/lib/rcl_core/ui_model.*`, `ui_input.*` | não |
| Interface local: desenho e tarefa | `firmware/src/ui_task.*` (M5GFX) | sim |
| CAN transport | `firmware/src/can_transport.*` (implementa `rcl::IBus`) | sim (TWAI) |
| Protocolo | `firmware/lib/rcl_core/protocol.*` | não |
| RollerCAN driver | `firmware/lib/rcl_core/driver.*` | não |
| Control core | `firmware/lib/rcl_core/controller.*`, `safety_limits.h` | não |
| Parser e ajuda da CLI | `firmware/lib/rcl_core/cli_parser.*`, `help.*`, `units.*` | não |
| Serviço / concorrência | `firmware/src/service.*` | sim (FreeRTOS) |
| CLI serial | `firmware/src/main.cpp` | sim |
| Telemetria e diagnóstico | `Controller::poll` (`MONITOR`, eventos), comando `CAN` | não |

## Regras

- **Um dono do barramento:** só a tarefa `bus` executa o `Controller`. As interfaces apenas enfileiram `ParseResult` e leem a cópia do `Snapshot`. A CLI e a interface local compartilham, portanto, o mesmo estado e a mesma lógica.
- **Sem bloqueio longo:** cada transação CAN tem timeout de 50 ms e 2 tentativas; em timeout, a fila de TX é descartada (`twai_stop`/`twai_start`) para que um comando atrasado não seja entregue depois. A leitura serial roda em outra tarefa e nunca espera o CAN. `DISABLE` entra na frente da fila.
- **Saída:** `console` escreve cada linha diretamente na FIFO do USB Serial/JTAG, sob mutex, sem passar pelo ring/ISR do HWCDC, que perdia dados sob carga ([decisão 0006](decisions/0006-console-usb-serial-jtag.md)). Sem host lendo, desiste após 50 ms e passa a descartar sem esperar.
- **Interface local:** tarefa `ui` (núcleo 1, prioridade 1). Botões a 10 ms, desenho até 10 Hz só quando a View muda, INA226 a 1 s. É a única usuária do I²C interno. Ver [interface local](interface-local.md).
- **Telemetria compartilhada:** a tarefa `bus` lê velocidade, posição, corrente, tensão e temperatura (e o encoder, no modo ENCODER) a cada 200 ms e publica no `Snapshot` com carimbo de tempo. `Snapshot::rev` muda só com o estado de controle.
- **Ciclo:** a tarefa acorda a cada comando ou a cada 250 ms (ou no período do MONITOR, se menor); faz a verificação de saúde (status + leitura da saída), detecta perda de enlace e mudanças feitas no próprio motor, aplica o watchdog e emite as amostras.
- O pior caso de latência de um comando é a transação em curso mais a do próprio comando, poucas centenas de ms com o motor ausente. Ainda não medido em bancada.

## Testes

`tests/test_core/fake_motor.h` simula o motor no nível de quadro, segundo o protocolo documentado. Os testes do núcleo (`tests/test_core`, 50) cobrem conversões, parser, codec (exemplos do PDF), lista de permissão e transições de estado: boot, MODE, ENABLE, setpoints, perda e retorno do enlace, watchdog, mudanças no próprio motor e firmware anterior ao V3, modelado pelo código V2. Os testes da interface (`tests/test_ui`, 33) integram botões, modelo, parser, Controller e motor simulado. **Simulação não é evidência do comportamento do hardware.**
