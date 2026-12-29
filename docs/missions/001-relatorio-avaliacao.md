# Relatório de avaliação: Missão 001 (RollerCAN + StamPLC Research Lab)

Data: 2026-12-28. **Estado: aprovada** (§0). Repositório: <https://github.com/maujabur/rollercan-stamplc>. Firmware gravado no StamPLC: **0.2.1** (`551f9d1`). Publicado: 0.2.2 (`a16c5cd`), que só muda um texto da CLI e não foi gravada por decisão do operador.

## 0. Aprovação

**Aprovada pelo avaliador em 2026-12-28**, com as limitações experimentais registradas na §7. Orientações recebidas com a aprovação e o que foi feito:

| Orientação | Atendimento |
| --- | --- |
| Registrar a aprovação no relatório e no roadmap | Esta seção; `ROADMAP.md` |
| Publicar no handbook as três contribuições da §8, com níveis de evidência e referências à origem | Publicadas em [`faeace3`](https://github.com/maujabur/engineering-handbook/commit/faeace370da351a2876881277ec932d8bd0864ea) (§8) |
| Avaliar uma quarta contribuição sobre detecção de capacidades e firmware legado | Avaliada: candidata a princípio no engineering-principles; proposta pronta, não publicada ([proposta](../proposals/principio-deteccao-capacidades.md)) |
| Roadmap: controle externo de posição pelo modo velocidade | Incluído em *Trajetórias avançadas* |
| Atualização do firmware interno depois da caracterização instrumentada e antes das trajetórias avançadas | Roadmap reorganizado nessa ordem |
| Diretório `mechanical/` quando houver os primeiros modelos | Registrado no roadmap e no AGENTS.md; ainda não criado (não há modelos) |
| Manter a 0.2.1 no StamPLC; não gravar a 0.2.2; não atualizar o RollerCAN | Respeitado; nada foi gravado depois da aprovação |

## 1. Resumo

A missão entregou uma bancada funcional e documentada: firmware para o StamPLC com CLI serial e comunicação CAN com o RollerCAN, núcleo de controle testável no host, política de segurança explícita, documentação de referência e registros de bancada. A comunicação foi validada em bancada pelo agente, somente com comandos de leitura. Os primeiros movimentos foram feitos pelo operador, com resultados qualitativos.

Fatos relevantes descobertos durante a missão:

1. **Alimentação:** com o StamPLC alimentado só por USB, o PWR-CAN fornece 4,38 V (medidos pelo INA226 da placa). Isso está abaixo dos 6 V mínimos do RollerCAN, que não responde. A 12 V, funciona.
2. **Firmware do RollerCAN anterior ao V3:** o motor não responde à consulta de status `0x02` nem aos registradores de versão e UID (`0x7060+`), que existem a partir do V3. O comportamento observado nos quadros é idêntico ao do código V2 publicado. O firmware da bancada passou a detectar e tratar esse caso.
3. **O modo posição do motor não limita a velocidade:** a velocidade depende apenas do limite de corrente. Isso foi observado pelo operador e explicado pelo código do firmware interno.
4. **O contador do modo ENCODER é o índice de detente do modo háptico,** não um ângulo: cerca de 44 por volta, medido em bancada e coerente com os 43,8 do código.

## 2. Níveis de evidência usados

| Nível | Significado |
| --- | --- |
| **Bancada (agente)** | Executado pelo agente no hardware, com log no repositório |
| **Bancada (operador)** | Relatado pelo operador; com log quando indicado, senão qualitativo |
| **Simulado** | Testes no host contra um motor simulado, modelado pela documentação e pelo código do fabricante |
| **Documentado** | Informação do fabricante, não verificada |
| **Inferido** | Conclusão a partir de evidência indireta |

## 3. Cumprimento por seção da missão

| § | Requisito | Situação | Evidência |
| --- | --- | --- | --- |
| 2 | Consultar o handbook; incorporar as orientações ao AGENTS.md | Feito | `AGENTS.md` (trecho do handbook `df5ca6c` e seções pertinentes) |
| 3 | Referências oficiais com versões e commits; protocolo CAN localizado | Feito | `docs/references/referencias.md` (commits, sha256 dos PDFs, divergências entre fontes) |
| 3 | Separar documentado, hipótese e validado | Feito | Níveis explícitos em todos os registros de `docs/experiments/` |
| 4 | Repositório público, sem sobrescrever conteúdo remoto | Feito | Inexistência verificada antes de `gh repo create` |
| 4 | Estrutura, documentação em português, missão registrada | Feito | `README.md`, `ROADMAP.md`, `docs/missions/001-fundacao.md` |
| 4 | Licença avaliada antes da publicação | Feito: MIT | `docs/decisions/0005-licenca.md` |
| 4 | Não publicar segredos ou backups | Feito | Varredura de MAC, caminhos locais e tokens antes do 1º commit; `.gitignore` bloqueia binários e backups |
| 5 | Itens 1–10 da investigação técnica | Feito | `docs/references/protocolo-can.md`, `firmware-interno.md`; pinagem CAN TX 42 / RX 43 confirmada em duas fontes e na bancada |
| 5 | Procedimento oficial de atualização do firmware interno, sem executar | Documentado, **não executado** | `docs/references/firmware-interno.md` |
| 5 | Decisão Arduino/PlatformIO × ESP-IDF; uso da biblioteca oficial | Feito | `docs/decisions/0001`, `0002` (ver §5 deste relatório) |
| 6 | Arquitetura em camadas; CLI e UI no mesmo controller; sem bloqueios longos | Feito | `docs/arquitetura.md`; timeouts de 50 ms × 2 tentativas; tarefa FreeRTOS dedicada ao barramento |
| 7 | CLI com os 13 comandos mínimos | Feito | `docs/cli.md` |
| 7 | Comandos adicionais avaliados | Feito: `LIMIT`, `PID` (leitura), `ERRORS`, `CLEAR`, `CAN`, `BITRATE` (só no host), `PING`, `TARGET`, `WATCHDOG`, `TRACE` (quadros TX/RX) | `docs/cli.md` |
| 7 | Unidades físicas, sintaxe, faixas, erros, HELP com exemplos, uso por script | Feito | Contrato `OK`/`ERR <CÓDIGO>`; `tools/rcl.py` com códigos de saída |
| 8 | Saída desabilitada no boot; nenhum movimento automático | Feito: simulado; bancada (agente: saída OFF lida após boot) | Testes `test_boot_*` |
| 8 | Sequências de movimento dos exemplos não copiadas | Feito | Nenhum código dos exemplos foi reutilizado |
| 8 | Mudança de modo só com saída OFF; setpoints neutralizados | Feito: simulado; bancada (operador, uso normal) | `test_mode_*`, `test_enable_neutralizes_*` |
| 8 | Limites conservadores fundamentados | Feito: 300 RPM, 300 mA, ±3600°; tetos de 1500 RPM e 500 mA | `docs/decisions/0003` |
| 8 | Nenhuma escrita persistente nem alteração de ID, bitrate, calibração ou proteções | Feito | Lista de permissão + teste que percorre todos os comandos e falha diante de quadro proibido; `docs/decisions/0004` |
| 8 | Timeout e perda de comunicação; limitação do DISABLE documentada | Feito: simulado; bancada (operador, qualitativo: "testes de falha funcionaram") | `docs/seguranca.md` |
| 8 | Faixa de 6–16 V | Feito: medição da entrada do StamPLC (INA226) e da tensão informada pelo motor, com avisos | Bancada (agente): 4,38 V com USB e 11,98 V com fonte |
| 9 | Preparar a interface local | Arquitetura pronta (`service::submit/latest`) e conceito documentado; implementação deixada para a Missão 002, conforme pedido | `docs/interface-local.md` |
| 10 | Testes automatizados | 50 testes no host, passando | `pio test -e native` |
| 10 | Compilação reproduzível | Plataforma fixada (`espressif32@6.9.0`); hash Git embutido e reportado por `INFO` | `docs/operacao/compilar-gravar.md` |
| 10 | Porta e procedimento de gravação | Feito (USB Serial/JTAG `303a:1001`) | idem |
| 10 | Testes sem movimento após a gravação | Feito: bancada (agente) | `docs/experiments/2026-12-28-bancada-sem-movimento.md`, `...-bancada-12v.md` |
| 10 | Instruções para o primeiro teste de movimento | Feito; executado pelo operador | `docs/operacao/primeiro-teste.md`, `docs/experiments/2026-12-28-primeiros-movimentos.md` |
| 11 | Versão do firmware desenvolvido e do RollerCAN | 0.2.1 gravada. RollerCAN: **anterior ao V3** (inferido pelos quadros; o número exato não pode ser lido por CAN) | `CHANGELOG.md`, relatório de 12 V |
| 11 | Commit, push, roadmap | Feito | `ROADMAP.md` |
| 11 | Avaliação de contribuição ao handbook | Avaliada; proposta registrada, **nada publicado** (ver §8) | `docs/missions/001-fundacao.md` |
| — | Não avançar para a Missão 002 | Respeitado | — |

## 4. Resultados de bancada

| Item | Resultado | Nível |
| --- | --- | --- |
| Gravação e boot do StamPLC (ESP32-S3, 8 MB) | OK; hash verificado em todas as gravações | Bancada (agente) |
| CLI: HELP, INFO, erros de sintaxe | OK, após correção da perda de dados na serial (§6) | Bancada (agente) |
| Alimentação somente por USB | PWR-CAN em 4,38 V; motor sem resposta | Bancada (agente) |
| CAN a 12 V | 1 Mbit/s, ID 0xA8; `PING` com RTT de 0,3–2 ms; 2 timeouts em 5700 quadros em ~8 min; `bus_errors=0` | Bancada (agente + log do operador) |
| Firmware do RollerCAN | Sem resposta a `0x02`; `0x7060+` retorna dados zerados sem eco do índice; idêntico ao V2 | Bancada (agente, TRACE) + leitura de código |
| Telemetria em repouso | 0 RPM, 1–4 mA, VIN 11,96 V, MCU 45–46 °C | Bancada (agente) |
| PID de fábrica | Velocidade 15 / 0,01 / 400; posição 15 / 0,000003 / 400 | Bancada (agente) |
| Velocidade baixa | "Inconstante" | Bancada (operador, qualitativo) |
| Posição | "Gira bem rápido": não há limite de velocidade no motor nesse modo | Bancada (operador) + código |
| Corrente | "Com 30 mA quase roda" | Bancada (operador, qualitativo) |
| Modo ENCODER | Sem torque com a saída OFF; torque de detente com ON. 220 detentes em ~5 voltas (~44 por volta; código: 43,8) | Bancada (operador, com log) |
| Perda de cabo, watchdog, corte de energia | "Funcionaram"; sem energia o motor para | Bancada (operador, qualitativo, sem log) |

## 5. Decisões técnicas principais

- **PlatformIO + Arduino-ESP32 2.0.17:** bibliotecas oficiais em Arduino, ambiente local pronto, testes no host sem infraestrutura adicional. O núcleo não depende de Arduino, então uma migração futura para ESP-IDF fica restrita a quatro arquivos.
- **Driver próprio mínimo em vez da classe `UnitRollerCAN`.** A missão pedia para não reimplementar o protocolo se a biblioteca atendesse. A biblioteca foi inspecionada e não atendia a requisitos da própria missão:
  - bloqueia por até ~2 s por transmissão e mais de 600 ms por operação, quando a missão pede para evitar bloqueios prolongados;
  - mistura códigos de erro com valores, então −2 pode ser timeout ou −2 RPM;
  - aborta o ESP32 em falha de inicialização;
  - só aceita RPM inteiros, o que impede o movimento lento;
  - expõe operações persistentes, usadas pelos exemplos.

  O subconjunto implementado tem 7 comandos e é validado contra os quadros de exemplo do PDF oficial. A decisão é revisável (`docs/decisions/0002`).
- **Escrita com confirmação e lista de permissão:** toda escrita é lida de volta, porque o protocolo não confirma escritas, e só índices de RAM operacionais são permitidos.
- **ENABLE neutro:** antes de habilitar, os setpoints são zerados ou igualados à posição atual. O protocolo documenta que o DISABLE não apaga os alvos, então reabilitar sem neutralizar retomaria um movimento antigo.

## 6. Problemas encontrados durante a execução e correções

| Problema | Causa | Correção |
| --- | --- | --- |
| HELP chegava truncado no terminal | HWCDC do Arduino-ESP32 2.0.17 com rajadas de escritas pequenas (confirmado por leitura bruta da porta) | Uma escrita por linha + `flush()`, buffer de 4 kB |
| `tools/rcl.py` reiniciava a placa ao abrir a porta | Baixar DTR/RTS após a abertura (pyserial) | Manter o estado padrão |
| Mensagem de DISABLE truncada | Buffer de 144 bytes | 200 bytes |
| `LINK_LOST` com o motor respondendo (relatado pelo operador) | **Premissa do agente:** assumi que todo firmware responde a `0x02`, como documentado para o V3 | Detecção de firmware legado (0.2.0); diagnóstico pelo novo `TRACE` |
| Durante a correção acima, a detecção de mudança de modo e de retorno do enlace teria sido anulada | Variáveis capturadas depois da função que as atualiza | Encontrado na revisão antes do commit; corrigido e coberto por teste |
| Texto da CLI convertia o contador do encoder com 36000 contagens por volta | Documentação de uso refere-se à posição, não ao contador | Texto corrigido (0.2.1/0.2.2) após leitura do código e medição |

## 7. Limitações e riscos remanescentes

- **Um DISABLE pode não chegar ao motor** se o barramento cair; a parada garantida é cortar a alimentação de 6–16 V. Documentado e exibido na CLI.
- **Firmware legado:** com a saída OFF, os bits de falha atuais são desconhecidos. Com a saída ON, a detecção de stall depende de uma regravação idempotente do limite de corrente a cada verificação de saúde (escolha feita a partir do código V2, não exigida pela missão). Ela foi **testada só em simulação**; nenhum stall foi provocado em bancada.
- **Modo posição sem limite de velocidade:** a mitigação atual são avisos e a redução do limite de corrente. Trajetória gerada no host está no roadmap.
- Os eventos de boot (`BOOT ... output OFF (confirmed)`) não foram capturados no hardware, porque a porta USB reenumera durante o boot. O estado OFF após o boot foi confirmado por leitura posterior.
- Os testes de falha e de watchdog foram relatados pelo operador, sem log.
- A latência de comando no pior caso foi estimada e não medida.
- Alguns terminais reiniciam a placa ao abrir a porta, por manipularem DTR/RTS; ver `docs/operacao/compilar-gravar.md`.

## 8. Engineering Handbook

Consultado no início (`df5ca6c`): o princípio de interfaces de comando compactas foi aplicado à CLI (mnemônicos curtos, respostas previsíveis), e o `esp-recover` foi identificado mas não foi necessário.

**Atualização pós-aprovação:** as três propostas abaixo foram publicadas em [`faeace3`](https://github.com/maujabur/engineering-handbook/commit/faeace370da351a2876881277ec932d8bd0864ea), com evidências apontando para o commit fixo `4099ffb` deste repositório e uso apontando para `main`:
[RollerCAN via StamPLC](https://github.com/maujabur/engineering-handbook/blob/faeace370da351a2876881277ec932d8bd0864ea/COMPONENTS.md#m5stack-unit-rollercan-u188-por-can-a-partir-do-stamplc),
[StamPLC: PWR-CAN e PWR-485](https://github.com/maujabur/engineering-handbook/blob/faeace370da351a2876881277ec932d8bd0864ea/COMPONENTS.md#stamplc-pwr-can-e-pwr-485-alimentados-pela-entrada-dc),
[saída serial no ESP32-S3](https://github.com/maujabur/engineering-handbook/blob/faeace370da351a2876881277ec932d8bd0864ea/PROCEDURES.md#saída-serial-íntegra-no-usb-serialjtag-do-esp32-s3-arduino-esp32-20x).
A quarta contribuição (detecção de capacidades) foi avaliada e ficou como [proposta](../proposals/principio-deteccao-capacidades.md) para os mantenedores do engineering-principles.

Propostas originais:

1. *Componentes e protocolos:* "RollerCAN U188 via CAN a partir do StamPLC". Cobre o driver e a CLI, a detecção de firmware < V3, o modo posição sem limite de velocidade e o contador do encoder como índice de detente. Estado: comunicação validada; movimento validado só qualitativamente.
2. *Procedimentos/observações:* perda de saída do USB Serial/JTAG do ESP32-S3 com o Arduino-ESP32 2.0.17 e a correção aplicada. Também o reset ao baixar DTR/RTS após abrir a porta. Observado em uma placa e uma versão.
3. *Componentes:* o PWR-CAN do StamPLC repassa a entrada; só com USB não alimenta periféricos CAN. Isso é documentado pelo fabricante e foi medido aqui.

## 9. Recomendações para as próximas missões

1. Ensaios instrumentados com `MONITOR` (roteiro em `docs/experiments/2026-12-28-primeiros-movimentos.md`): menor velocidade estável, corrente de partida e cogging, passos de posição com corrente reduzida.
2. Trajetória gerada no host para o modo posição, antes de qualquer uso com carga.
3. Avaliar, com autorização específica, a atualização do firmware interno para V4, que traz consulta de status, UID, versão e posição estendida. Antes disso, registrar o estado atual e o menu do motor.
4. Missão 002 (interface local) sobre a camada `service` existente.

## 10. Histórico de commits

| Commit | Conteúdo |
| --- | --- |
| `0e239d9` | Fundação: firmware 0.1.0, núcleo, testes, documentação |
| `6d1f3cc` | Evidência da build 0.1.0 gravada |
| `1fec12f` | Suporte a firmware < V3 e `TRACE` |
| `3b4b014` | Firmware 0.2.0 e CHANGELOG |
| `7cd1fa4` | Evidência da build 0.2.0 |
| `101a71f` | 0.2.1: avisos de modo posição e encoder; registro dos primeiros movimentos |
| `551f9d1`, `a7fb37b` | Estado e evidência da gravação da 0.2.1 |
| `a16c5cd` | Medição de detentes por volta; 0.2.2 (texto) |
