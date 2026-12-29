# Missão 002A: Consolidação da interface local e referência de posição relativa

Estado: **instrução definitiva recebida em 2026-12-29; implementada (0.4.0, commit `c79b7fb`).** Gravação, testes físicos e investigação do reinício do motor em andamento. Relatório: [002A-relatorio-avaliacao.md](002A-relatorio-avaliacao.md) (a escrever).

Decisões do coordenador sobre as perguntas abaixo: versão 0.4.0; ZERO e ZERO CLEAR só com a saída OFF confirmada; `RPOS` e `LIMIT RPOS` recusados sem zero (`ERR NO_ZERO`); edição REL por padrão, com opção ABS explícita; sem janela automática, mas com `LIMIT CENTER <half>` e CENTER LIMITS no display, com confirmação; invalidação também por "evidência confiável de reinicialização", sem heurística arbitrária de saltos, a investigar experimentalmente.

## Escopo preliminar (do coordenador)

- Consolidar o gesto A+C para alterar o incremento durante a edição.
- Preservar o DISABLE global e as demais regras de segurança.
- Configurar os limites de posição e corrente pela interface local, só com a saída desabilitada e com confirmação explícita.
- Exibir a posição absoluta também como voltas completas + ângulo residual.
- Referência de posição relativa mantida só no StamPLC: ZERO, consulta e remoção, pela CLI e pelo display.
- Preservar a semântica dos comandos absolutos e distinguir explicitamente as operações relativas.
- Limites definidos em coordenadas relativas e convertidos internamente para absolutas.
- Uma redefinição do zero não pode deslocar silenciosamente os limites de segurança.
- A referência relativa é invalidada após reinicialização ou perda do enlace.
- Arquitetura compartilhada entre CLI e interface local preservada.
- Proibido: alterar o firmware interno, calibrar, gravar parâmetros persistentes no motor. A caracterização fica para a Missão 003.

## Restrições técnicas já conhecidas

- O protocolo não tem comando de zero: `0x7031` (posição real) é somente leitura, na V2 e na V3.1. A referência só pode existir no host.
- O contador de posição do motor reinicia quando o motor é desligado. Isso coincide com a perda do enlace quando a energia cai, mas talvez não num reset breve do motor sem perda detectada (hipótese, a verificar).

## Proposta de projeto para discussão (não implementada)

1. **Estado no Controller** (um só para CLI e display): `zeroValid`, `zeroAbs` (centigraus absolutos). Limites guardados **sempre em absoluto**: a conversão relativa→absoluta acontece uma vez, na definição. ZERO não altera os limites; só muda como são exibidos em relativo. Qualquer mudança de zero ou limite incrementa `Snapshot::rev` (edições locais ficam desatualizadas).
2. **CLI**, absolutos inalterados:
   - `ZERO` (define a referência na posição atual), `ZERO?` / `ZERO` sem argumento (consulta) e `ZERO CLEAR`;
   - `RPOS <deg>`, posição relativa ao zero, convertida para absoluta; recusada se não houver zero;
   - `LIMIT RPOS <min> <max>`, janela relativa convertida e guardada em absoluto; `LIMIT` mostra as duas formas.
   - Nomes provisórios, no estilo dos mnemônicos atuais.
3. **Invalidação do zero:** boot, `LINK_LOST`, `TARGET`, `BITRATE`. Proposta adicional: um salto de posição incompatível com a velocidade medida (indício de reset do motor) também invalida, com evento `! ZERO_INVALIDATED <motivo>`.
4. **Voltas + ângulo:** `turns = floor(pos/360)`, `residual ∈ [0, 360)` (ex.: −1,5 volta = `-2 rev + 180.00°`), exibido junto da posição absoluta na CLI (`STATUS`, `POSITION`) e no display.
5. **Display:** nova tela `LIMITS` (corrente, posição mín./máx., absoluto ou relativo), editável só com a saída OFF, com confirmação NO/YES. ZERO, ZERO CLEAR e SET relativo no menu da tela POSITION, mostrando `abs`, `rel` e `rev + °`.

## Perguntas para a instrução definitiva

1. ZERO só com a saída OFF, ou também com a saída ON? (Não move o motor, mas muda a referência de comandos em curso.)
2. Quando não houver zero, `RPOS` deve ser recusado (proposto) ou usar o zero absoluto?
3. Na tela POSITION, o SET deve editar em relativo quando houver zero (proposto), em absoluto sempre, ou ter uma opção?
4. Ao definir ZERO, criar automaticamente uma janela de posição em torno dele? Isso resolve o ENABLE recusado quando a posição absoluta é enorme, mas é uma mudança de limite e exigiria confirmação. Proposta: não automática; atalho opcional no display, com confirmação.
5. A invalidação por salto de posição (item 3) entra no escopo?
6. Versão de firmware: 0.4.0 (proposta), por mudar a CLI.
