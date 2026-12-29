# 2026-12-29: Validação física da interface local pelo operador (Missão 002)

Executor: **operador**, seguindo [validação da interface local](../operacao/validacao-interface-local.md), sem carga e sob supervisão. Nível de evidência: **bancada (operador), relato qualitativo**; sem log nem fotos anexados.

Firmware no StamPLC durante os testes: **0.3.2**, build `00e4296` (`INFO` → `git=00e429678`), gravada às 08:35. O relatório do operador cita "v0.3.0"; as versões 0.3.1 e 0.3.2 mudaram só a apresentação (cores) e o console, não a lógica testada.

## Resultados relatados

| Passo do roteiro | Resultado |
| --- | --- |
| Boot e STATUS | OK |
| Orientação e legibilidade | OK (botões A/B/C coerentes com o rodapé; leitura adequada) |
| Navegação | OK |
| DISABLE global (B mantido) | OK |
| SPEED | OK |
| Conflito CLI × display | OK |
| POSITION | OK |
| CURRENT | OK |
| ENCODER | OK |
| Perda e recuperação do enlace | OK |

## Observações do operador e análise

| Observação | Análise |
| --- | --- |
| Não há como ajustar o limite de posição pela interface | Correto: `LIMIT POSITION` só existe na CLI. Candidato a melhoria (tela ou menu de limites, só com a saída OFF e com confirmação) |
| Mudar o passo de ajuste exige muitos cliques | Correto: hoje são 3 cliques por troca (B → C → B), em ciclo. Candidato a melhoria de ergonomia |
| 10 mA energiza mas não move; com 50 mA gira com um empurrãozinho | Dado de caracterização (sem carga): o limiar de partida está entre 30 mA ("quase roda", 2026-12-28) e 50 mA (com ajuda). Aquecimento a 10 mA: hipótese do operador, não medida; a potência dissipada nesse nível deve ser pequena, a verificar pela temperatura do MCU na caracterização |
| Deveria haver forma de zerar a posição, ou subtrair múltiplos de 360° (o número cresce muito nos modos corrente e velocidade) | O protocolo não tem comando de zero: `0x7031` é somente leitura (V2 e V3.1) e calibração está fora do escopo e proibida. Alternativas sem escrita no motor: (a) exibir volta + ângulo na volta (só apresentação); (b) offset de zero no host, aplicado de forma igual na CLI e na interface, com a janela de posição relativa ao zero. (b) muda a semântica de `POSITION`; exige decisão |
