# Relatório de avaliação: Missão 002 (Interface local)

Data: 2026-12-28; validação física em 2026-12-29 (§0). **Estado: aprovada pelo avaliador em 2026-12-29**, após a validação física dos dez passos na versão 0.3.2. Repositório: <https://github.com/maujabur/rollercan-stamplc>. Firmware gravado no StamPLC: **0.3.0**, build do commit `34d6d15` (`INFO` → `git=34d6d1531`).

## 0. Atualização de 2026-12-29: validação física pelo operador

O operador validou no hardware os 10 passos do roteiro, todos OK: boot, orientação e legibilidade, navegação, DISABLE global, SPEED, conflito CLI × display, POSITION, CURRENT, ENCODER e perda/recuperação do enlace. Firmware 0.3.2 (`00e4296`). Nível: **bancada (operador), qualitativo**. Ver [registro](../experiments/2026-12-29-validacao-operador-ui.md).

Também depois da entrega, a pedido do operador e só na apresentação: números em destaque (0.3.1) e linha de edição legível (0.3.2). O console passou a terminar linhas cortadas por falta de leitor (0.3.1).

Observações do operador para trabalho futuro: ajuste do limite de posição pela interface, troca de passo com menos cliques, zero de posição ou exibição por volta (sem comando de zero no protocolo; só no host). Limiar de partida no modo corrente sem carga entre 30 e 50 mA.

A limitação "fluxos com botões não verificados fisicamente" (§7) **fica resolvida** pela validação do operador, no nível qualitativo.

## 1. Resumo

A interface local foi implementada sobre a mesma camada de controle da CLI:
- seis telas;
- menus, edição com confirmação explícita e passos de 0,01 RPM a 90°;
- confirmação NO/YES para MODE e ENABLE;
- DISABLE global com B mantido por 0,8 s;
- política de conflito por revisão, verificada na UI e no Controller.

A lógica é pura e testada no host: 33 testes novos, 83 no total. O firmware foi gravado, e o agente fez as verificações sem movimento por USB, com capturas do framebuffer. **Os fluxos com botões não foram verificados fisicamente**: o agente não tem acesso aos botões. O roteiro do operador cobre esses pontos.

Durante a missão, um teste de estresse novo revelou que a saída serial perdia linhas sob carga. O problema já existia em menor grau na 0.2.1. A solução "write + flush" da Missão 001 (e da entrada do handbook) foi superada por escrita direta na FIFO do USB Serial/JTAG, com 0 perdas em 3500 respostas medidas.

## 2. Níveis de evidência

Os mesmos da Missão 001: **bancada (agente)**, **bancada (operador)**, **framebuffer** (imagem gerada pelo firmware em execução, não fotografia), **simulado** (testes no host), **documentado**, **inferido**.

## 3. Cumprimento por seção

| § | Requisito | Situação | Evidência |
| --- | --- | --- | --- |
| 2 | Ler AGENTS, ROADMAP, arquitetura, relatório 001; estado do repo e da bancada | Feito | repositório limpo em `c8de0d9`; bancada a 12 V, enlace UP |
| 2 | Consultar exemplos oficiais de display e botões | Feito: M5StamPLC (`examples/Basic/Button`, `Display`), M5Unified (suporte ao StamPLC) e M5GFX (dados do painel) | `docs/interface-local.md` |
| 2 | Reutilizar `service::submit/latest` e o núcleo; sem segunda implementação de CAN/controle | Feito: a UI gera texto de comando → `parseLine` → mesma fila → mesmo `Controller` | `ui_task.cpp`, `ui_model.cpp` |
| 3 | Bibliotecas leves; sem LVGL | Feito: M5Unified/M5GFX 0.3.2, sprite 240×135 | framebuffer |
| 3 | Resolução e orientação efetivas | Resolução **verificada** (`ui.display=240x135 rotation=0`); orientação física em relação aos botões **pendente** (operador) | bancada (agente) |
| 4 | Seis telas com o conteúdo pedido | Feito. ENCODER não mostra ângulo (0x7031 não validado), conforme pedido. DIAG mostra a classificação `<V3`/`V3+`, as versões e os contadores; a falha legada aparece como `unknown` ou `(last cmd)` | simulado; STATUS em framebuffer |
| 5 | Navegação circular; navegação × edição; cancelamento; passos; repetição/aceleração; debounce; hints | Feito | simulado (`test_ui`) |
| 5 | Valores só após confirmação; navegar não muda o modo; modo só por ação explícita | Feito: APPLY, confirmação NO/YES | simulado |
| 6 | Sem movimento/habilitação no boot ou ao entrar em telas; sem retomada de setpoints | Feito: ENABLE neutro do núcleo; os alvos herdados são lidos, mas nunca reaplicados | bancada (agente): boot com saída OFF; simulado |
| 6 | Saída sempre visível; DISABLE global prioritário; edição cancelada em perda de enlace; telemetria desatualizada marcada | Feito | simulado; cabeçalho em framebuffer |
| 6 | Informar "cortar alimentação" se o DISABLE não for confirmado | Feito: `OFF ???` + `OFF NOT CONFIRMED: CUT POWER` | simulado |
| 7 | Seis cenários de convivência | Serial → display: **bancada (agente)**. Os demais: **simulado** (5 testes); físico pendente | `test_ui` |
| 7 | Política determinística de conflitos | Feito: revisão de controle; edição desatualizada (RELOAD/CANCEL); `ERR CONFLICT` no Controller. Duas mutações confirmaram que os testes detectam a remoção de cada camada | simulado |
| 8 | Frequências separadas; sem cintilação; sem consultas CAN para desenhar | Feito: botões a 10 ms, desenho ≤ 10 Hz só quando a View muda, telemetria a 200 ms, INA226 a 1 s; teste prova 0 quadros CAN ao desenhar | bancada (agente): MONITOR a 101–105 ms com a UI ativa; simulado |
| 9 | Testes automatizados | 83/83 | `pio test -e native` |
| 9 | Gravar; testes físicos sem movimento; capturas | Feito | experimento + 4 capturas de framebuffer |
| 9 | Roteiro curto do operador | Feito | `docs/operacao/validacao-interface-local.md` |
| 10 | Roadmap: caracterização só com recursos existentes; mecânica adiada; sem scripts agora | Feito | `ROADMAP.md` |
| 11 | Fora do escopo respeitado | Sim. Nenhuma atualização de firmware do motor, nenhuma escrita persistente | — |

## 4. Resultados de bancada (agente, sem movimento)

| Item | Resultado |
| --- | --- |
| Boot | `DISABLED`, `CAN UP`; telemetria em ciano (atual) |
| CLI → display | `MODE SPEED` pela serial refletido na tela STATUS |
| Alvos herdados | `speed.target_rpm=5.00` deixado pela sessão anterior, lido e exibido; ENABLE continua neutralizando (simulado) |
| Serial: 500 PING + 20 HELP (×4 rodadas finais) | 0 perdas; p50 2,2 ms, máx. 8 ms; HELP íntegros |
| Serial: 2000 PING + MONITOR 100 | 2000/2000; MONITOR a 101–105 ms |
| Porta fechada por 5 s | nenhuma tarefa travou; MONITOR regular ao reabrir |
| Captura de tela | ~0,6 s |
| CAN | `bus_errors=0` nas leituras de `CAN` durante os testes |

## 5. Decisões

- **M5Unified/M5GFX direto, sem a biblioteca M5StamPLC:** a M5StamPLC grava os relés em OFF no `begin` e traz Modbus e SD, nada disso necessário. O I²C interno ficou restrito à tarefa `ui`. O `Wire` da Missão 001, que usava os mesmos pinos noutra porta I²C, foi removido.
- **UI pura e testável** (`ui_model`, `ui_input`), com desenho separado (`ui_task`).
- **Conflitos:** vale o primeiro comando processado pela tarefa de barramento. Edições locais carregam a revisão do início; o DISABLE nunca é condicionado.
- **Console serial** ([0006](../decisions/0006-console-usb-serial-jtag.md)): TX direto na FIFO, RX pelo HWCDC.

## 6. Problemas encontrados e correções

| Problema | Correção |
| --- | --- |
| Saída serial perdia linhas sob carga (e um pouco já na 0.2.1) | Console com TX direto na FIFO; 0 perdas medidas |
| Driver IDF `usb_serial_jtag` testado como alternativa deixou o stub do esptool sem resposta | Descartado; gravação com `--no-stub` documentada |
| Alvos herdados exibidos como 0 | Leitura no boot e na recuperação do enlace |
| Falha legada exibida como `none` sem qualificação | `none (last cmd)` |
| Ergonomia: após trocar o passo, não havia como voltar a editar | `STEP` volta à edição |
| Teste mal escrito (navegação dentro do menu) | Corrigido; `goTo` agora exige o modo de navegação |

## 7. Limitações e riscos remanescentes

- **Botões, menus, edição, DISABLE por botão e conflitos via botões não foram verificados no hardware.** A evidência desses fluxos é simulada.
- A orientação física do display, a legibilidade e o conforto dos tempos (0,8 s para DISABLE, 450/120 ms de repetição) dependem da avaliação do operador.
- O DISABLE por botão é uma parada operacional por software, **não uma parada de emergência certificada**. Com o barramento caído, ele não chega ao motor.
- A causa interna das perdas no HWCDC é **inferida**; a correção é empírica, mas medida.
- A posição real do motor está fora da janela de ±3600° (~387600°); o ENABLE no modo posição será recusado até ajuste.
- A orientação, o contraste e as cores reais só podem ser confirmados por fotografia.

## 8. Engineering Handbook

- **Correção obrigatória:** a entrada *Saída serial íntegra no USB Serial/JTAG do ESP32-S3*, publicada após a Missão 001, recomendava `write` + `flush()`. A medição desta missão mostrou que isso perde dados. A entrada foi atualizada com o novo procedimento, as medições e a observação sobre o driver IDF e o stub do esptool: handbook [`b74a398`](https://github.com/maujabur/engineering-handbook/commit/b74a3980bae696fe00ed4433b375c0df5ea25389), evidências fixadas no commit `dfd7b5c` deste repositório.
- **Avaliado, não publicado:** a interface local é específica do projeto e não tem utilidade transversal suficiente. O padrão de revisão de controle para conflitos entre interfaces é próximo da proposta de princípio ainda pendente e de P001; fica como candidato, sem duplicar.

## 9. Recomendações

1. O operador executa o [roteiro](../operacao/validacao-interface-local.md), com fotos do display, e ajusta tempos e passos se necessário.
2. Missão de caracterização instrumentada (roadmap), usando `MONITOR`, `tools/rcl.py` e o console agora íntegro.
