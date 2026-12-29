# 0006: Saída serial por escrita direta na FIFO do USB Serial/JTAG

Data: 2026-12-28. Estado: aceita (Missão 002). Substitui a solução empírica da Missão 001 (escrita + `flush()` por linha).

## Contexto

Na Missão 002, o novo teste de estresse `tools/serial_stress.py` mostrou que a saída serial perdia linhas sob carga. São 500 `PING` seguidos e 20 `HELP` comparados byte a byte, todos comandos de leitura. Para scripts isso é grave: `OK`/`ERR` é o terminador do contrato.

## Medições (StamPLC, Arduino-ESP32 2.0.17, 2026-12-28)

| Variante | Resultado |
| --- | --- |
| 0.2.1 (Missão 001: `write` + `flush` por linha, sem UI) | 3/500 PING incompletos no prazo; HELP 20/20 íntegros |
| 0.3.0 inicial (`write` + `flush`, com UI) | 14/500 PING com problema; HELP 12/20 diferentes. Em 300 PING: só 280 linhas `ping` e 299 `OK` chegaram (**perda real**) |
| `write` sem `flush` | 125/500 PING fora do prazo; HELP 19/20 diferentes (totais não medidos nesta rodada) |
| Driver `usb_serial_jtag` do ESP-IDF 4.4 | Sem resposta no console; depois disso, o stub do esptool deixou de responder após reset por RTS (só `--no-stub` funcionou). **Descartado** |
| E: `write` sem `flush` + espera pelo esvaziamento + um `txfifo_flush` | rodada 1: 500/500; rodada 2: 1 `OK` perdido (posição 242), picos de 33 ms; HELP 40/40 |
| E': como E, mas religando `IN_EMPTY` e `txfifo_flush` dentro do laço de espera | muito pior (100 linhas `ping` e 174 `OK` perdidos): disputa com o ISR |
| **F: TX direto na FIFO de hardware** (sem o ring/ISR do HWCDC), `flush` por bloco, mutex | **3 × 500 PING: 1500/1500 no prazo, 0 perdas, máx. 6 ms; HELP 60/60 idênticos. 2000 PING com MONITOR 100 intercalado: 2000/2000, 0 linhas malformadas, MONITOR a 101–105 ms. Porta fechada por 5 s: MONITOR seguiu regular; nenhuma tarefa travou. Captura de tela (~390 kB) em 0,6 s** |

## Causa (leitura do código, `cores/esp32/HWCDC.cpp` 2.0.17)

- `HWCDC::flush()` espera o buffer de TX esvaziar. Se passar `tx_timeout_ms` sem progresso, marca a conexão como caída e chama `flushTXBuffer(NULL, 0)`, que **descarta todo o buffer**.
- `write()` com a conexão considerada caída guarda os dados no ring buffer com política FIFO, sem descartar, salvo transbordo.
- A causa exata dos períodos sem progresso não foi isolada. É compatível com a disputa entre tarefas que agora escrevem em paralelo (`bus`, `ui`, `loop`) e com a leitura do host. A conclusão é **inferida** do código e das medições.

## Decisão

Variante F, em `firmware/src/console.cpp`:
- **RX:** HWCDC (`Serial.available/read`).
- **TX:** escrita direta na FIFO de 64 bytes (`usb_serial_jtag_ll_write_txfifo`), com `usb_serial_jtag_ll_txfifo_flush` quando a FIFO enche e ao fim de cada bloco. É o mesmo método do VFS do ESP-IDF para o console USB Serial/JTAG sem driver. Todo texto de saída passa por `console::writeLine/writeRaw`, sob mutex; nenhum código chama `Serial.print/write`.
- **Host ausente:** 50 ms sem progresso marcam o host como ausente, e as escritas seguintes desistem na hora até a FIFO aceitar dados de novo. Os bytes descartados ficam contados (`console::dropped()`).

## Consequências

- A entrada *Saída serial íntegra no USB Serial/JTAG do ESP32-S3* do engineering-handbook recomenda `write` + `flush()`. Essa recomendação **fica superada** pela medição: `flush()` pode descartar dados. A entrada deve ser corrigida.
- Gravação: com o firmware do driver IDF rodando, o stub do esptool não respondia após o reset por RTS. A gravação só funcionou com `PLATFORMIO_UPLOAD_FLAGS="--no-stub"`. Com o firmware de volta ao HWCDC, a gravação normal voltou a funcionar (verificado em todas as gravações seguintes).
- O TX direto não depende do HWCDC, mas depende de não haver outro escritor na FIFO. A `Serial` do Arduino não deve ser usada para escrever neste projeto.
- Hipótese não verificada: as perdas devem-se a corridas entre a tarefa que escreve e o ISR do HWCDC 2.0.17. O Arduino-ESP32 3.x reescreveu o HWCDC; avaliar se um dia o projeto migrar de plataforma.
