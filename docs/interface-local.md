# Interface local (display + 3 botões do StamPLC)

Implementada na Missão 002 (firmware 0.3.x). O código fica em `firmware/lib/rcl_core/ui_model.*` e `ui_input.*` (lógica, testada no host) e em `firmware/src/ui_task.*` (desenho e leitura dos botões).

## Hardware e bibliotecas

- Display ST7789V2 de 1,14": painel 135×240, usado em paisagem com **240×135, rotação 0** do M5GFX (`INFO` → `ui.display=240x135 rotation=0`). A orientação física em relação aos botões precisa ser confirmada pelo operador.
- Botões A, B e C e backlight no expansor PI4IOE5V6408 (I²C 0x43); tensão de entrada pelo INA226 (0x40).
- Bibliotecas oficiais: **M5Unified 0.3.2 + M5GFX 0.3.2**, que detectam o StamPLC e configuram painel, botões e INA226. A biblioteca M5StamPLC não é usada: ela acrescenta relés (grava-os em OFF no `begin`), Modbus e SD, nada disso necessário aqui. Sem LVGL: texto e retângulos do M5GFX, desenhados num sprite de 240×135×16 bits (64,8 kB) e enviados inteiros ao painel só quando o conteúdo muda.

## Layout

```
+------------------------------------------------------+
| TELA          CAN UP                    [ DISABLED ] |  cabeçalho: saída sempre visível
|------------------------------------------------------|
| 6 linhas de conteúdo (moldura: ciano = menu,         |
|  amarelo = edição, vermelho = confirmação)           |
|------------------------------------------------------|
| alerta (vermelho = segurança, amarelo = aviso)        |
| [ < PREV ]   [ MENU hold:OFF ]   [ NEXT > ]           |  funções atuais de A | B | C
+------------------------------------------------------+
```

Indicador de saída: `DISABLED` (verde escuro), `ENABLED` (vermelho), `OUT ?` (magenta: estado não confirmado) e `OFF ???` (magenta: o último DISABLE não foi confirmado). Neste último caso, o alerta mostra `OFF NOT CONFIRMED: CUT POWER`.

Cores (desde 0.3.1): rótulos e unidades em cinza claro e **números em destaque**: branco para valores comandados, limites e contadores; **ciano** para telemetria medida e atual. Linha inteira em cinza escuro com `(stale)` = mais velha que 1 s ou enlace caído; `--` = nunca lida. Avisos em amarelo e perigos em vermelho, com o número em branco. Cursor dos menus em vídeo invertido (preto sobre branco). A linha em edição usa fundo cinza-azulado escuro com o número em amarelo (0.3.2); antes era preto sobre amarelo, pouco legível no display. A divisão do texto em números e rótulos (`rcl_core/ui_text`) é testada no host.

## Botões

| Estado | A | B (clique) | C | B mantido 0,8 s |
| --- | --- | --- | --- | --- |
| Navegação | tela anterior | abre o menu (telas de controle) | próxima tela | **DISABLE** |
| Menu | item anterior | seleciona | próximo item | **DISABLE** |
| Edição | diminui (repetição ao manter; acelera ×10 após 1,5 s e ×100 após 3,5 s) | menu de edição | aumenta | **DISABLE** |
| Edição: **A+C juntos** | troca o passo e continua editando (0.3.3) | | | |
| Menu de edição | item anterior | APPLY / STEP / CANCEL | próximo item | **DISABLE** |
| Confirmação | alterna NO/YES (padrão **NO**) | confirma a opção marcada | alterna | **DISABLE** |

- Debounce de 30 ms. Um clique conta ao soltar o botão. Manter A ou C pressionado repete a cada 120 ms a partir de 450 ms.
- **A+C:** vale se os dois forem pressionados juntos antes de a repetição começar (450 ms). Não gera clique nem incremento, e só tem efeito na edição.
- **DISABLE global:** B mantido por 0,8 s, em qualquer tela e estado. O comando vai para a frente da fila, a edição é cancelada e o valor editado é descartado. É uma **parada operacional por software, não uma parada de emergência certificada**.

## Telas (navegação circular)

| Tela | Conteúdo |
| --- | --- |
| STATUS | ID, modo, velocidade, posição, corrente, tensão e temperatura (do motor), falhas (`unknown(fw<V3)` neste motor) |
| SPEED | velocidade comandada e medida, limite de corrente e de velocidade, modo do motor |
| POSITION | `ABS` medida, voltas + residual, `REL` (ou `REL n/a (zero: <motivo>)`, em amarelo se foi invalidada), alvo em REL ou ABS, erro, limite de corrente, aviso **NO SPEED LIMIT IN POS MODE**. Menu: `SET REL/ABS` (REL por padrão com zero válido), `USE ABS/REL`, `ZERO`, `ZERO CLEAR` (com confirmação, saída OFF), `MODE`, `ENABLE`, `DISABLE`, `BACK` (rola; contador `item n/8`) |
| CURRENT | corrente comandada e medida, velocidade medida, limite de corrente |
| ENCODER | contador de detentes (só no modo ENCODER; ~43,8 por volta, não é ângulo), "angle: n/a (not validated)", estado do háptico (`HAPTIC ON` com saída ON no modo ENCODER) |
| LIMITS | limite de corrente, posição mín./máx. em ABS, janela em REL (com zero válido), posição do zero. Menu: `SET I LIM`, `SET POS MIN/MAX` (REL ou ABS), `CENTER LIMITS`, `USE ABS/REL`. Tudo só com a saída OFF e com confirmação mostrando o comando e os limites resultantes |
| DIAG | estado do TWAI e bitrate, quadros TX/RX, timeouts, erros de barramento, classificação do firmware do RollerCAN (`<V3`/`V3+`), versão do firmware do StamPLC, tensão de entrada do StamPLC |

Edições de limite: `APPLY (confirm)` abre uma confirmação NO/YES com o comando e os limites resultantes. Uma mudança de zero, limite ou estado durante a edição a deixa desatualizada (RELOAD/CANCEL); se o zero sumir, uma edição REL é cancelada.

Menu das telas de controle: `SET` (editar setpoint), `MODE <modo da tela>`, `ENABLE`, `DISABLE`, `BACK`. Itens indisponíveis aparecem em cinza e, se selecionados, explicam o motivo sem agir. Exemplos: `SET needs ENABLE first`, `MODE needs output OFF`, `ENABLE: select MODE first`.

## Regras de segurança

- Nenhum movimento ou habilitação no boot ou ao entrar numa tela. **Navegar nunca muda o modo do motor.**
- `MODE` e `ENABLE` exigem confirmação, com NO como padrão. Seguem as regras do núcleo: MODE só com a saída OFF, setpoints neutros e ENABLE neutro.
- Valores em edição **não são enviados** ao motor. Só `APPLY` envia, uma única vez, e com o mesmo comando que a CLI usaria (`SPEED 0.05`, por exemplo).
- `SET` só abre com a saída ON e no modo da tela. A edição começa no alvo atual e fica limitada aos limites do host (velocidade, corrente, janela de posição).
- Passos: velocidade 0,01 / 0,1 / 1 / 10 RPM; posição 0,1 / 1 / 10 / 90°; corrente 0,1 / 1 / 10 mA. **A+C** troca o passo na própria edição (o item `STEP` do menu de edição também troca e volta à edição).
- Perda do enlace: edição, menu e confirmação são cancelados (`LINK LOST: edit cancelled`) e o menu não abre sem enlace.
- Alvos deixados no motor por uma sessão anterior são **lidos** no boot e na recuperação do enlace. A tela mostra o valor real, não um zero presumido.

## Convivência com a CLI e política de conflitos

- Interface local e CLI enviam comandos à mesma fila (`service::submit`) e ao mesmo `Controller`. A interface lê apenas o `Snapshot` publicado (`service::latest`). **Desenhar não gera tráfego CAN**: a telemetria é adquirida pela tarefa de barramento a cada 200 ms.
- Comandos locais aparecem na serial como evento `! LOCAL <comando> -> <resultado>`. As linhas de resposta (`OK`/`ERR`) não são impressas na serial, para preservar o contrato de scripts.
- **Revisão de controle (`Snapshot::rev`):** muda quando saída, modo, alvos, limites, ID-alvo ou enlace mudam, por qualquer origem. A telemetria não altera a revisão.
- **Política determinística:** vale o primeiro comando processado pela tarefa de barramento. Uma edição local guarda a revisão do início.
  - Se o estado mudar antes da confirmação (por exemplo, `SPEED 2` ou `DISABLE` pela serial), a edição é marcada como desatualizada. O menu de edição passa a oferecer só `RELOAD` (recomeça a partir do valor atual) e `CANCEL`.
  - Se a mudança ocorrer na janela entre o `APPLY` e o processamento, o Controller rejeita o comando local com `ERR CONFLICT` e nada é aplicado.
  - Confirmações pendentes (ENABLE/MODE) são canceladas se o estado mudar.
  - `DISABLE` nunca é condicionado.

## Desempenho

| Atividade | Tarefa / núcleo | Período |
| --- | --- | --- |
| CAN: comandos, verificação de saúde, watchdog | `bus`, núcleo 0, prioridade 2 | por comando; saúde a 250 ms |
| Telemetria para o Snapshot | `bus` | 200 ms (6 leituras `0x11`) |
| Botões (M5Unified, I²C) | `ui`, núcleo 1, prioridade 1 | 10 ms |
| Desenho | `ui` | até 10 Hz, só quando a View muda |
| INA226 (entrada do StamPLC) | `ui` | 1 s |
| Leitura serial | `loop`, núcleo 1 | contínua |

O barramento I²C interno é usado só pela tarefa `ui`. A tensão de entrada fica num cache que o Controller lê.

## Captura de tela

`tools/screenshot.py -o tela.png` envia `SCREEN` e grava o **framebuffer** que o firmware enviou ao painel. É evidência do conteúdo desenhado, **não** da legibilidade física, das cores reais ou da orientação do painel. Para isso, fotografar o display.
