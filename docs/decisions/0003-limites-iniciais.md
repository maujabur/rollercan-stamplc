# 0003: Limites operacionais iniciais

Data: 2026-12-28. Estado: aceita para os primeiros ensaios sem carga.

| Limite | Padrão no boot | Teto compilado | Fundamento |
| --- | --- | --- | --- |
| Corrente (modo corrente; corrente máxima dos modos velocidade e posição) | 300 mA | 500 mA | README do firmware interno: corrente de fase contínua máx. 0,5 A e 1 A por curto prazo, sem refrigeração forçada. 300 mA dá 40 % de margem sobre o contínuo; o protocolo aceita até ±1200 mA |
| Velocidade | 300 RPM | 1500 RPM | Motor de 200 KV; o exemplo do protocolo indica cerca de 2340 RPM reais a 16 V. 300 RPM fica perto de 1/8 do máximo, suficiente para verificar o sentido de giro |
| Janela de posição (absoluta) | −3600° a +3600° (±10 voltas) | ±36000° | Evita alvos acidentais muito distantes (ex.: digitar 36000 pensando em contagens). A proteção de faixa do motor (±2,1·10⁹) continua ativa |
| Tensão | 6–16 V (aviso) | – | Faixa do RollerCAN via XT30. O PWR-CAN do StamPLC repassa sua entrada (6–36 V), então o StamPLC deve ser alimentado dentro de 6–16 V |

- **O limite de velocidade só vale no modo SPEED.** No modo posição o motor não tem limite de velocidade; a corrente máxima é o único freio (observado em 2026-12-28).
- Os limites são do host e ficam em RAM. `LIMIT` os altera só com a saída OFF e nunca acima do teto, que só muda recompilando.
- O limite de corrente é gravado no motor (`0x7017`/`0x7018`, RAM) em cada `ENABLE` e `MODE`.
- As proteções internas do motor (stall, sobretensão, faixa) não são alteradas.
- Hipóteses a validar em bancada: se a corrente do protocolo é corrente de fase (o README fala em corrente de fase); e o consumo real sem carga, que o exemplo do fabricante indica em 80–100 mA.
