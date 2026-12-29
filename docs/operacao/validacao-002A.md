# Roteiro do operador: Missão 002A (zero relativo, limites, voltas)

Sem carga, sob supervisão, com a fonte ao alcance. Terminal serial em paralelo. Para usar `tools/` ou gravar firmware, feche o NinjaTerm: dois programas na mesma porta dividem os dados. Firmware esperado: `INFO` → `version=0.4.0`.

## 1. Voltas + ângulo (sem movimento)
1. Tela POSITION: `ABS <x> deg`, abaixo `<n> rev + <resto>` e `REL n/a (zero: boot)`.
2. Gire o eixo à mão (saída OFF) e confira se o residual acompanha (0–360) e se as voltas mudam ao passar por 0/360.

## 2. ZERO
1. POSITION → menu → `ZERO` → NO (nada muda) → de novo → YES. `REL 0.00 deg`. Na serial: `ZERO STATUS`.
2. Gire à mão: REL acompanha a diferença.
3. Com a saída ON (qualquer modo), `ZERO` e `ZERO CLEAR` ficam cinza e explicam o motivo.
4. `ZERO CLEAR` (saída OFF) → YES: `REL n/a (zero: cleared)`.

## 3. Limites (tela LIMITS, saída OFF)
1. `SET I LIM`: altere com A/C (A+C troca o passo) → APPLY → confirmação. Teste NO e depois YES; confira em `LIMIT` na serial.
2. Com ZERO válido: `CENTER LIMITS` → APPLY com 0 é recusado → largura 90 → APPLY → confirmação mostra `abs ..` e `rel -90..90` → YES.
3. Defina um novo ZERO em outra posição: os limites ABS **não** mudam; os REL mostrados mudam.
4. Com a saída ON: itens de LIMITS cinza, `LIMITS need output OFF`.

## 4. Movimento relativo (modo POSITION)
1. Com ZERO e `CENTER LIMITS` 90: `MODE POSITION` → ENABLE.
2. `SET REL` → +10 → APPLY: o eixo vai a REL 10. Serial: `RPOS` mostra o alvo relativo.
3. Menu → `USE ABS` → `SET ABS`: edita em absoluto. Volte com `USE REL`.
4. Tente passar da janela: o valor para no limite.
5. B mantido: DISABLE.

## 5. Invalidação
1. Com ZERO válido, desconecte o cabo PwrCAN e espere `CAN LINK LOST`; reconecte. `REL n/a (zero: link lost)` em amarelo; a serial mostra `! ZERO_INVALIDATED link lost`. O zero **não** volta sozinho.
2. Na serial, com ZERO válido: `ZERO`, depois `RPOS 5` sem zero (após `ZERO CLEAR`) → `ERR NO_ZERO`.

## 6. Investigação de reinício do motor (com o agente)
Combinar com o agente, que registra pela serial (com o NinjaTerm fechado):
1. Desconectar o PwrCAN por ~5 s e reconectar.
2. Desconectar e reconectar o mais rápido possível (< 1 s), algumas vezes.
