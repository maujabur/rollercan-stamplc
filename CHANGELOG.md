# Changelog (firmware de bancada)

## 0.4.1 (2026-12-29), Missão 002A
- Política de limites revisada: a janela de posição não restringe mais a coordenada absoluta acumulada; os extremos só precisam ser representáveis pelo protocolo (±21.000.000°), e a **largura** máxima é de 72000°. Aritmética em 64 bits. ENABLE no modo POSITION continua exigindo a posição atual dentro da janela. Ver decisão 0003.

## 0.4.0 (2026-12-29), Missão 002A
- Referência de posição relativa só no host: `ZERO`, `ZERO CLEAR`, `ZERO STATUS` (ZERO/CLEAR exigem a saída OFF confirmada por leitura, enlace ativo e posição medida na hora). Nunca escrita no motor; não altera alvo nem limites.
- `RPOS [<deg>]`: posição relativa ao zero, convertida para absoluta; `ERR NO_ZERO` sem referência válida. `POSITION` continua absoluto.
- `LIMIT RPOS <min> <max>` e `LIMIT CENTER <half>`: janela definida em relativo e guardada em absoluto (um novo ZERO não desloca os limites).
- Invalidação do zero: boot, perda do enlace, mudança de TARGET e de BITRATE, com `! ZERO_INVALIDATED <motivo>`; a recuperação do enlace não restaura a referência.
- Posição em voltas + ângulo residual (`STATUS`, `POSITION`, `ZERO STATUS` e display).
- Display: tela LIMITS (corrente, posição mín./máx., CENTER LIMITS; só com a saída OFF e confirmação); tela POSITION com ABS, voltas + residual e REL; edição REL por padrão com zero válido e `USE ABS` explícito; ZERO e ZERO CLEAR com confirmação; menus longos com rolagem.
- `READ <0x70xx>`: leitura de diagnóstico (somente 0x11).
- Gesto A+C (0.3.3) consolidado; vale também na edição de limites.

## 0.3.3 (2026-12-29)
- Interface local: **A+C juntos troca o passo** durante a edição, sem sair dela. Antes, cada troca exigia B → STEP → B e devolvia à edição com o menu fechado; ir de 1 para 0,01 custava 6 cliques (observação do operador). O item STEP do menu continua disponível.

## 0.3.2 (2026-12-29)
- Interface local, só apresentação: a linha do valor em edição deixou de ser preto sobre amarelo (pouco legível no display, relato do operador). Agora usa fundo cinza-azulado escuro, rótulo cinza e número amarelo; a moldura amarela continua indicando a edição.

## 0.3.1 (2026-12-29)
- Console: depois de uma linha cortada por falta de leitor (ex.: evento de boot sem terminal), a próxima escrita começa com CRLF, para não colar as linhas.
- Interface local, só apresentação: números em destaque (branco; ciano quando medidos e atuais), rótulos e unidades em cinza claro. Linhas desatualizadas, desabilitadas e de edição continuam numa cor só.

## 0.3.0 (2026-12-28), Missão 002
- Interface local: display 240×135 e botões A/B/C (M5Unified/M5GFX 0.3.2); telas STATUS, SPEED, POSITION, CURRENT, ENCODER e DIAG; menus, edição com confirmação e passos finos (0,01 RPM), confirmação NO/YES para MODE e ENABLE, DISABLE global com B mantido por 0,8 s.
- Mesma camada de controle para CLI e interface; política de conflito por revisão (`ERR CONFLICT`); comandos locais registrados na serial como `! LOCAL ...`.
- Telemetria periódica (200 ms) no estado compartilhado; alvos deixados no motor são lidos no boot e na recuperação do enlace.
- Console serial reescrito (TX direto na FIFO do USB Serial/JTAG): sem as perdas medidas com o HWCDC (decisão 0006).
- `SCREEN`: captura do framebuffer (`tools/screenshot.py`). `INFO` mostra a geometria do display.
- Ferramentas: `tools/serial_stress.py` (integridade da serial).

## 0.2.2 (2026-12-28)
- Texto do `ENCODER`/HELP: ~43,8 detentes por volta, confirmado em bancada (220 em ~5 voltas).

## 0.2.1 (2026-12-28)
- Aviso de que o modo POSITION não tem limite de velocidade no motor (limitado só pela corrente).
- `ENCODER` reportado como índice de detente do modo háptico, não ângulo.

## 0.2.0 (2026-12-28)
- Suporte a RollerCAN com firmware anterior ao V3 (sem consulta de status `0x02`), observado nesta bancada.
- Comando `TRACE ON|OFF` (quadros CAN TX/RX).
- `ENABLE` recusado antes do envio se as respostas às escritas de neutralização indicarem falha.

## 0.1.0 (2026-12-28)
- Primeira versão: CLI serial, driver CAN (TWAI), controller com segurança, testes no host.
