# Roteiro do operador: validação da interface local (Missão 002)

Sem carga mecânica, sob supervisão, com a fonte de 12 V ao alcance da mão. Terminal serial aberto em paralelo (NinjaTerm ou `tools/rcl.py`), para conferir o mesmo estado pelos dois lados. Anote o resultado de cada passo (OK / problema). Se possível, fotografe o display nos passos marcados com 📷.

A posição atual do motor está muito fora da janela de ±3600° (389720° em 2026-12-28). O `ENABLE` no modo posição será recusado (`ERR RANGE`) até a posição voltar à janela. Isso é esperado e serve como teste (passo 5).

## 1. Boot e leitura (sem movimento)

1. Ligue ou reinicie o StamPLC. A tela STATUS deve mostrar `DISABLED`, `CAN UP`, ID 0xA8, valores em ciano e `FAULT unknown(fw<V3)`. 📷
2. **Orientação:** os botões A, B e C correspondem às caixas do rodapé da esquerda para a direita? A leitura é confortável à distância de trabalho? 📷
3. Pressione A e C para percorrer as 6 telas nos dois sentidos (navegação circular). Nada deve mudar no motor; confira na serial com `STATUS`: modo e saída inalterados.
4. Na tela DIAG: contadores aumentando, `RC fw <V3`, `PLC 0.3.x`, tensão de entrada ~12 V.

## 2. DISABLE global

1. Em qualquer tela, mantenha B pressionado (~1 s). O alerta deve mostrar `DISABLE sent` e depois `DISABLE: OK`. A serial mostra `! LOCAL DISABLE -> OK`.
2. Repita dentro de um menu e durante uma edição (passo 3).

## 3. Velocidade

1. Tela SPEED → B (menu) → `MODE SPEED` se necessário → confirmar YES (A ou C alterna, B confirma).
2. Menu → `ENABLE` → **teste o NO primeiro** (B sem alternar): nada deve acontecer. Depois YES: `ENABLED` no cabeçalho, eixo parado.
3. Menu → `SET`: moldura amarela. Pressione C 5 vezes (5 RPM). **O motor não deve mudar até o APPLY.**
4. B → `APPLY` → B: o eixo gira a ~5 RPM. Compare `cmd` e `meas`. 📷
5. Menu → `SET` → B → `STEP` → B (passo 10) → B → `STEP` → B (passo 0,01). Ajuste para 0,50 com A/C → APPLY. Observe o movimento lento.
6. Mantenha C pressionado na edição: a repetição deve acelerar; o valor para no limite (300 RPM). **Não aplique**; escolha `CANCEL`.
7. Mantenha B: DISABLE.

## 4. Conflito CLI × interface

1. Com SPEED habilitado (ENABLE pelo display), abra `SET` e coloque 10 RPM, **sem aplicar**.
2. Na serial: `SPEED 2`. O display deve mostrar `CHANGED ELSEWHERE` e o menu de edição só oferece RELOAD/CANCEL. Escolha RELOAD: o valor volta para 2.
3. Abra `SET` de novo e, na serial, envie `DISABLE`. A edição fica desatualizada e o cabeçalho mostra `DISABLED`.
4. Habilite pela serial (`MODE SPEED`, `ENABLE`, `SPEED 3`) e desabilite pelo display (B mantido). A serial deve refletir `output=OFF` em `STATUS`.

## 5. Posição

1. Tela POSITION: o aviso `NO SPEED LIMIT IN POS MODE` deve aparecer. Menu → `MODE POSITION` → YES.
2. Menu → `ENABLE` → YES. Com a posição atual fora da janela, o alerta mostra `ERR RANGE ...` e a saída continua `DISABLED`. 📷
3. (Opcional, se quiser habilitar o modo posição) Na serial, com a saída OFF: `LIMIT POSITION <min> <max>` envolvendo a posição atual (mostrada em `meas`), por exemplo ±10° em torno dela, e `LIMIT CURRENT 50`. Depois ENABLE pelo display e `SET` com passos de 1°.

## 6. Corrente e encoder

1. Tela CURRENT: `MODE CURRENT` → ENABLE → `SET` 10 mA → APPLY. Observe a velocidade medida. DISABLE.
2. Tela ENCODER: `MODE ENCODER`. Com a saída OFF, gire à mão: o contador muda, `HAPTIC OFF`. ENABLE: `HAPTIC ON` e torque de detente. DISABLE. 📷

## 7. Perda de comunicação

1. Com qualquer edição aberta, desconecte o cabo PwrCAN. Esperado: `CAN LINK LOST`, edição cancelada, valores em cinza `(stale)`, o menu não abre.
2. Reconecte: `CAN UP`; se a saída estava ON, ela é forçada para OFF.

## Registro

Envie as anotações, as fotos e o log da serial. O agente registra tudo em `docs/experiments/` com o nível "bancada (operador)".
