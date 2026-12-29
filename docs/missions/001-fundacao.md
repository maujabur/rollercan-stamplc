# Missão 001: RollerCAN + StamPLC Research Lab (fundação)

Data de início: 2026-12-28. Estado: **aprovada pelo avaliador em 2026-12-28**, com as limitações experimentais registradas. Testes sem movimento pelo agente; primeiros testes de movimento pelo operador (relato qualitativo).

Relatório para avaliação: [001-relatorio-avaliacao.md](001-relatorio-avaliacao.md).

## Enunciado (resumo)

Criar uma bancada de pesquisa reutilizável: repositório público `maujabur/rollercan-stamplc`, investigação técnica das referências oficiais, arquitetura em camadas (board, CAN transport, driver, control core, CLI, interface local futura, telemetria), firmware de bancada com CLI serial e CAN, segurança operacional (saída desabilitada no boot, nenhuma escrita persistente no motor), testes automatizados, gravação no StamPLC e testes **sem movimento**. Instruções de movimento ficam com o operador. Não atualizar o firmware interno do RollerCAN. Não avançar para a Missão 002.

## Equipamento

StamPLC (ESP32-S3FN8, 8 MB); RollerCAN U188 com slip ring em modo CAN, ID 0xA8, bitrate a confirmar; cabo PwrCAN.

## Resultado

| Requisito | Situação | Evidência |
| --- | --- | --- |
| Handbook consultado; AGENTS.md com orientações | feito | [AGENTS.md](../../AGENTS.md) |
| Repositório público, licença documentada antes da publicação | feito | [0005](../decisions/0005-licenca.md) |
| Investigação técnica (itens 1–10 da missão) | feito | [referências](../references/referencias.md), [protocolo](../references/protocolo-can.md), [firmware interno](../references/firmware-interno.md) |
| Decisão de plataforma e uso da biblioteca | feito | [0001](../decisions/0001-plataforma.md), [0002](../decisions/0002-biblioteca-vs-driver-proprio.md) |
| Arquitetura separada; CLI e UI compartilham o controller | feito | [arquitetura](../arquitetura.md) |
| CLI com os comandos mínimos e os adicionais | feito | [cli](../cli.md) |
| Limites e segurança | feito (em simulação) | [0003](../decisions/0003-limites-iniciais.md), [segurança](../seguranca.md) |
| Testes automatizados | feito: 50/50 no host | `pio test -e native` |
| Compilação reproduzível | feito (plataforma fixada; hash Git no binário) | [compilar-gravar](../operacao/compilar-gravar.md) |
| Gravação no StamPLC; boot, serial, HELP | **validado em bancada** | [experimento 2026-12-28](../experiments/2026-12-28-bancada-sem-movimento.md) |
| Comunicação CAN, identificação, versão e telemetria do RollerCAN; saída OFF confirmada | **validado em bancada** (a 12 V; com USB só, 4,38 V, o motor não respondia) | [experimento 12 V](../experiments/2026-12-28-bancada-12v.md) |
| Instruções do primeiro teste de movimento | feito | [primeiro-teste](../operacao/primeiro-teste.md) |
| Primeiros testes de movimento (operador) | feito, qualitativo | [primeiros movimentos](../experiments/2026-12-28-primeiros-movimentos.md) |

Versão do firmware desenvolvido: **0.2.1** ([CHANGELOG](../../CHANGELOG.md)). Gravada no StamPLC em 2026-12-28T21:14 (0.2.1, build do commit `551f9d1`; `INFO` → `git=551f9d1e3`). Versão do firmware do RollerCAN: **anterior ao V3**, comportamento idêntico ao da V2 publicada (inferido por TRACE; o número exato não é legível por CAN).

## Pendências

1. Ensaios instrumentados (MONITOR) sugeridos em [primeiros movimentos](../experiments/2026-12-28-primeiros-movimentos.md#próximos-ensaios-sugeridos-não-executados).
2. Conferir no OLED/menu do RollerCAN se a versão do firmware aparece.

## Avaliação de contribuição ao engineering-handbook

Somente capacidades validadas devem ser catalogadas. Na data:

- **Driver/CLI RollerCAN sobre StamPLC:** comunicação validada; movimento validado só qualitativamente pelo operador. Candidato a registro em *Componentes e protocolos* com estado "observado em bancada, qualitativo"; proposta abaixo, não publicada.
- **RollerCAN com firmware < V3 não responde ao status `0x02`:** observado com evidência de quadros e explicado pelo código público. Útil a qualquer projeto com RollerCAN. Proposta de registro junto com o driver.
- **Modo posição do RollerCAN sem limite de velocidade** e **contador do modo encoder = índice de detente**: confirmados pelo código e pela bancada (contador: ~44 detentes por volta medidos). Entram no mesmo registro.
- **Observação transversal validada:** no Arduino-ESP32 2.0.17 (USB Serial/JTAG do ESP32-S3), rajadas de várias `Serial.print` pequenas perdiam trechos com o terminal conectado; uma escrita por linha seguida de `flush()` resolveu (HELP de cerca de 2,4 kB íntegro). Baixar DTR/RTS após abrir a porta (pyserial) reiniciava a placa; mantê-los ativos não reinicia. Utilidade possivelmente transversal para CLIs seriais em ESP32-S3, mas a evidência vem de uma única placa e versão. Publicado no handbook após a aprovação (`faeace3`), junto com as entradas do RollerCAN e da alimentação do PWR-CAN; ver §8 do [relatório](001-relatorio-avaliacao.md).
