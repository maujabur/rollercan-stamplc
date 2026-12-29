# Arquitetura do firmware

```
 Serial CLI (main.cpp)      Interface local (Missão 002)
        │ parseLine()                │ (mesmo Command)
        └──────────┬─────────────────┘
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
                                                  board       (pinos CAN 42/43, Serial, INA226)
```

| Camada | Arquivo | Depende de Arduino? |
| --- | --- | --- |
| Board support | `firmware/src/board.*` | sim |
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
- **Saída:** cada linha é escrita de uma vez com `flush()`. No Arduino-ESP32 2.0.17 o HWCDC perdia trechos em rajadas de escritas pequenas (observado em bancada); sem terminal conectado, ele descarta sem bloquear.
- **Ciclo:** a tarefa acorda a cada comando ou a cada 250 ms (ou no período do MONITOR, se menor); faz a verificação de saúde (status + leitura da saída), detecta perda de enlace e mudanças feitas no próprio motor, aplica o watchdog e emite as amostras.
- O pior caso de latência de um comando é a transação em curso mais a do próprio comando, poucas centenas de ms com o motor ausente. Ainda não medido em bancada.

## Testes

`tests/test_core/fake_motor.h` simula o motor no nível de quadro, segundo o protocolo documentado. Os 50 testes cobrem conversões, parser, codec (exemplos do PDF), lista de permissão e transições de estado: boot, MODE, ENABLE, setpoints, perda e retorno do enlace, watchdog, mudanças no próprio motor e firmware anterior ao V3, modelado pelo código V2. **Simulação não é evidência do comportamento do hardware.**
