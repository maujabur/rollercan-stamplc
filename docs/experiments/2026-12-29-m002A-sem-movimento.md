# 2026-12-29: Missão 002A, gravação e testes sem movimento

Executor: agente, por USB. Saída OFF confirmada antes da gravação. **Nenhum ENABLE, nenhum movimento.** Escritas no motor: apenas `MODE SPEED` (RAM, saída OFF; grava `0x700A=0` e `0x7018=30000`), para armar o canário da investigação de reinício.

Firmware gravado: **0.4.1**, build `71aefac` (`INFO` → `git=71aefacea`), às 11:02 (-03:00).

| Verificação | Resultado |
| --- | --- |
| `RPOS 10`, `LIMIT RPOS -10 10`, `LIMIT CENTER 90` sem referência | `ERR NO_ZERO ... (boot)` |
| `ZERO` com a saída OFF | `zero.abs_deg=-5.50`; limites absolutos inalterados (−3600..3600 abs = −3594,50..3605,50 rel) |
| `ZERO STATUS` | `turns=-1 residual=354.50 rel=0.00` |
| `LIMIT CENTER 3600` | janela absoluta −3605,50..3594,50 |
| `LIMIT CENTER 36000.01` / `LIMIT RPOS -40000 40000` | `ERR RANGE window width 72000.02 / 80000.00 deg exceeds max 72000.00` |
| Novo `ZERO` (posição −5,39) | limites absolutos mantidos; relativo passou a −3600,11..3599,89 |
| `RPOS 10` com a saída OFF | conversão mostrada (−5,39 + 10 = 4,61 abs) e `ERR STATE` (exige ENABLE) |
| `READ 0x7017/0x7018/0x7052/0x7031` | 100000 / 100000 / 100 / −550 |
| Tela STATUS | [framebuffer](img/m002A-status.png) |

Observações:
- Com a saída OFF, a posição oscilou entre −5,39 e −5,50° (ruído de ~0,1°, sem interpretação).
- `0x7017` e `0x7018` estavam em 100000 (1000 mA), não no 30000 que o host grava em `MODE`/`ENABLE`. Hipótese: o motor reiniciou desde a última escrita do host (o operador fez testes de perda de enlace) e o valor voltou ao padrão da flash. Base do "canário" testado na investigação de reinício.
- Telas LIMITS e POSITION novas: a captura depende de navegação pelos botões (operador).
