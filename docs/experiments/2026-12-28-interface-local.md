# 2026-12-28: Interface local e console serial (Missão 002), verificações sem movimento

Executor: agente, por USB, sem acesso físico aos botões. **Nenhum ENABLE e nenhum movimento.** Escritas no motor: apenas `MODE SPEED` seguido de `MODE ENCODER` (RAM, saída OFF), para verificar a convivência entre CLI e display. O motor foi deixado no modo em que estava (ENCODER, saída OFF).

Hardware: StamPLC (fonte de 12 V, 11,98 V na entrada) + RollerCAN 0xA8 a 1 Mbit/s, firmware do motor < V3. Firmware do StamPLC: 0.3.0, build final `34d6d15` (`INFO` → `git=34d6d1531`).

## Resultados

| Verificação | Resultado | Nível |
| --- | --- | --- |
| Compilação com M5Unified/M5GFX 0.3.2 em `espressif32@6.9.0` | OK, sem avisos nos arquivos do projeto | build |
| Gravação | OK. Upload normal, exceto durante a variante com driver IDF (§ console) | bancada (agente) |
| Boot: saída e enlace | `output=OFF`, `link=UP`, tela STATUS com `DISABLED` e `CAN UP` | bancada (agente) + framebuffer |
| Geometria do display | `ui.display=240x135 rotation=0` (M5GFX); orientação física em relação aos botões **não verificada** | bancada (agente) |
| CLI → display | `MODE SPEED` pela serial; a tela STATUS passou a `mode SPEED` | bancada (agente) + framebuffer |
| Alvos deixados no motor | `speed.target_rpm=5.00`, sobra da sessão anterior do operador, lido e exibido (antes, o host presumia 0) | bancada (agente) |
| Falha no firmware legado | `unknown(fw<V3)` após o boot; `none (last cmd)` após uma escrita (corrigido nesta missão: antes aparecia `none`) | bancada (agente) + framebuffer |
| Integridade da serial (500 PING + 20 HELP) | 500/500 no prazo, 0 perdas, p50 2,2 ms, máx. 8 ms; HELP 20/20 idênticos | bancada (agente) |
| 2000 PING com `MONITOR 100` | 2000/2000; 0 linhas malformadas; MONITOR a 101–105 ms | bancada (agente) |
| Porta fechada por 5 s com MONITOR ativo | MONITOR seguiu regular ao reabrir (102–105 ms); `bus_errors=0` | bancada (agente) |
| Cadência de telemetria com a UI ativa | `MONITOR 100`: 48 amostras em 5 s, mediana de 105 ms | bancada (agente) |
| Captura de tela | `SCREEN` → PNG em ~0,6 s | bancada (agente) |
| Botões, menus, edição, DISABLE por botão, conflitos via botões, perda de cabo | **não verificados fisicamente**; cobertos por 33 testes simulados | simulado |

## Capturas do framebuffer

São imagens que o firmware enviou ao painel (`tools/screenshot.py`), **não fotografias**. Não provam legibilidade, cores nem orientação física.

- [STATUS no boot (antes da leitura de alvos)](img/m002-status-boot.png)
- [STATUS, modo ENCODER](img/m002-status-encoder.png)
- [STATUS após `MODE SPEED` pela serial](img/m002-status-after-serial-mode.png) (versão ainda com `FAULT none` sem qualificação)
- [STATUS, build final](img/m002-status.png)

## Console serial: problema encontrado e corrigido

O teste de estresse mostrou perda real de linhas com a solução da Missão 001 (`write` + `flush` no HWCDC). Em 300 PING, 280 linhas `ping` e 299 `OK` chegaram. Variantes, medições e decisão em [0006](../decisions/0006-console-usb-serial-jtag.md). A versão final escreve diretamente na FIFO do USB Serial/JTAG.

Efeito colateral observado: com o firmware experimental que instalava o driver `usb_serial_jtag` do ESP-IDF, o console não respondia e o stub do esptool deixou de responder após o reset por RTS. A gravação só funcionou com `--no-stub`; voltando ao HWCDC, a gravação normal voltou.

## Observações sem interpretação

- `position.actual_deg` foi de 389720,68 (22:15) para 387585,00 (22:51) e 387643,00 (22:53), com a saída OFF no modo ENCODER. Pode ser rotação manual do eixo ou comportamento do contador; investigar na caracterização.
- A janela de posição do host (±3600°) recusará ENABLE no modo posição até a posição voltar à faixa ou a janela ser ajustada.

## 2026-12-29: firmware 0.3.1 (destaque de números)

Pedido do operador: destacar os números na interface, só como mudança de exibição. Gravado às 08:28 (-03:00).

- [STATUS com números em destaque](img/m002-status-v031.png) (framebuffer)
- **Ocorrência:** a regravação reiniciou o StamPLC enquanto o motor estava com a saída ligada, no modo POSITION, numa sessão do operador. O boot detectou isso e enviou DISABLE (`! BOOT motor output was ON (left by an earlier session); sent DISABLE`), comportamento projetado e no sentido seguro. O agente deveria ter confirmado antes com o operador; a partir daqui, nenhuma regravação sem confirmação.
- **Defeito observado:** esse evento de boot saiu cortado (`...sent DI`), sem terminação, e colado à primeira linha da resposta seguinte. Causa: no boot não havia terminal lendo; o console descartou o resto da linha, como projetado, mas não a terminou. Corrigido no código (a próxima escrita começa com CRLF); **ainda não gravado**, à espera da confirmação do operador.
- O binário gravado às 08:28 foi compilado da árvore de trabalho antes do commit (`INFO` → `git=c8cd3aa48-dirty`): tem o destaque de números, mas não a correção acima.

## 2026-12-29: firmware 0.3.2 (legibilidade da edição)

Relato do operador (bancada, qualitativo): o destaque de números da 0.3.1 melhorou a leitura, mas o texto preto sobre amarelo da linha em edição (SET de POSITION) ficou difícil de ler. A 0.3.2 usa fundo cinza-azulado escuro, rótulo cinza e número amarelo nessa linha.

- Antes de gravar (08:35), com a confirmação do operador de que havia parado os testes, a saída estava ON no modo POSITION. O agente enviou `DISABLE` (confirmado, `output=OFF`) e só então gravou.
- Build `00e4296` (`INFO` → `git=00e429678`, sem `dirty`); inclui a correção da linha cortada no console.
- Serial após a gravação: 500/500 PING no prazo, 0 perdas, máx. 4 ms; HELP 20/20 idênticos.
- A tela de edição não foi capturada: exige abrir o SET pelos botões. Pode ser capturada com `tools/screenshot.py` enquanto o operador estiver nela.
- Captura da tela de edição feita a pedido do operador, com o SET de POSITION aberto e a saída ON (08:4x, -03:00): [edição na 0.3.2](img/m002-edit-v032.png) (framebuffer). Linha `NEW 0.00 deg` com rótulo cinza e número amarelo sobre fundo escuro; moldura amarela; `ENABLED` no cabeçalho; rodapé `- DEC | MENU | INC +`. A legibilidade física fica com o operador.
- Observação para a caracterização (sem interpretação): no modo posição, em repouso, `cmd 0.00` e `meas -1.00 deg`, ou seja, erro de ~1°.
