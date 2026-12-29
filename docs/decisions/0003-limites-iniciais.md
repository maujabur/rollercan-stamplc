# 0003: Limites operacionais iniciais

Data: 2026-12-28. Estado: aceita para os primeiros ensaios sem carga.

| Limite | Padrão no boot | Teto compilado | Fundamento |
| --- | --- | --- | --- |
| Corrente (modo corrente; corrente máxima dos modos velocidade e posição) | 300 mA | 500 mA | README do firmware interno: corrente de fase contínua máx. 0,5 A e 1 A por curto prazo, sem refrigeração forçada. 300 mA dá 40 % de margem sobre o contínuo; o protocolo aceita até ±1200 mA |
| Velocidade | 300 RPM | 1500 RPM | Motor de 200 KV; o exemplo do protocolo indica cerca de 2340 RPM reais a 16 V. 300 RPM fica perto de 1/8 do máximo, suficiente para verificar o sentido de giro |
| Janela de posição (absoluta) | −3600° a +3600° (±10 voltas) | **largura ≤ 72000°**; extremos em qualquer valor representável pelo protocolo (±21.000.000°) | Evita alvos acidentais muito distantes (ex.: digitar 36000 pensando em contagens). A proteção de faixa do motor (±2,1·10⁹) continua ativa. Revisado em 2026-12-29 (abaixo) |
| Tensão | 6–16 V (aviso) | – | Faixa do RollerCAN via XT30. O PWR-CAN do StamPLC repassa sua entrada (6–36 V), então o StamPLC deve ser alimentado dentro de 6–16 V |

- **O limite de velocidade só vale no modo SPEED.** No modo posição o motor não tem limite de velocidade; a corrente máxima é o único freio (observado em 2026-12-28).
- Os limites são do host e ficam em RAM. `LIMIT` os altera só com a saída OFF e nunca acima do teto, que só muda recompilando.
- O limite de corrente é gravado no motor (`0x7017`/`0x7018`, RAM) em cada `ENABLE` e `MODE`.
- As proteções internas do motor (stall, sobretensão, faixa) não são alteradas.
- Hipóteses a validar em bancada: se a corrente do protocolo é corrente de fase (o README fala em corrente de fase); e o consumo real sem carga, que o exemplo do fabricante indica em 80–100 mA.

## Revisão de 2026-12-29 (Missão 002A): teto da janela de posição

**Antes:** extremos da janela limitados a ±36000° absolutos. **Problema:** a coordenada absoluta do motor acumula voltas (387.643° observados depois de rodar nos modos SPEED/CURRENT). Com o teto absoluto, não havia como criar janela onde o motor estava, nem com `LIMIT CENTER`, e o modo POSITION ficava inutilizável.

**Agora** (decisão do coordenador):
- A largura da janela (`max − min`) é de no máximo **72000°**, a mesma amplitude antes permitida (−36000..36000).
- Os extremos só precisam ser representáveis pelo protocolo e pelos tipos usados: ±2.100.000.000 centigraus. Todas as conversões e diferenças são feitas em 64 bits.
- Continua obrigatório que a posição atual esteja dentro da janela para o ENABLE no modo POSITION.
- Os limites são guardados em absoluto e não se deslocam quando o ZERO é redefinido.
- A janela padrão continua −3600..3600°. Nenhuma janela é criada ou deslocada automaticamente.

**Largura da janela ≠ deslocamento máximo de um comando.** A janela limita **onde** o alvo pode estar, não **quanto** o eixo anda num único comando. Com a janela máxima, um único `POSITION`/`RPOS` pode pedir até 72000° de deslocamento. No modo POSITION do firmware atual não há limite de velocidade (só de corrente), então esse deslocamento é feito tão rápido quanto a corrente permite. Na missão de planejamento de trajetórias, avaliar:
- um limite próprio de deslocamento por comando;
- ou alvos intermediários gerados no host;
- ou controle externo de posição pelo modo velocidade (ROADMAP).
