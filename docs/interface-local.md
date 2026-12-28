# Interface local (conceito para a Missão 002)

Hardware (documentado pelo fabricante, ainda não usado): display ST7789V2 de 1,14" (135×240) via SPI (MOSI 8, SCK 7, DC 6, CS 12, RST 3; backlight no PI4IOE5V6408 P7); botões A, B e C e LED RGB no expansor PI4IOE5V6408 (I²C 0x43, SDA 13, SCL 15); buzzer no GPIO 44. Bibliotecas candidatas: M5StamPLC 1.2.1 + M5Unified/M5GFX.

## Integração

- Uma tarefa `ui` de baixa prioridade lê `service::latest()` para desenhar e chama `service::submit()` com os mesmos `Command` da CLI. Nenhuma lógica de controle na UI.
- O pressionamento longo (sugestão: 1 s em qualquer botão) envia `DISABLE` como `urgent`. A ação deve funcionar em qualquer tela e mesmo durante a edição.
- A UI e a CLI veem o mesmo estado. Mudanças feitas por uma aparecem na outra pelo `Snapshot`.

## Telas

1. **Status:** saída ON/OFF com cor de fundo inequívoca, enlace (UP/LOST, nunca "OK" quando é UNKNOWN), modo, falhas, tensão.
2. **Velocidade**, 3. **Posição**, 4. **Corrente:** alvo, valor real, limite; edição do alvo.
5. **Encoder:** contagem e graus.

## Navegação proposta

A: próxima tela · B: entrar/sair do modo de edição · C: em edição, alterna o passo (×0,1 / ×1 / ×10); com o eixo do motor como knob em modo encoder, a avaliar. Os valores editados só são enviados após confirmação, nunca a cada clique, para evitar movimentos inesperados.

Seguir o princípio do handbook *Disponibilidade funcional na linguagem do usuário*: indicar o que o operador pode fazer ("motor sem energia: alimente 6–16 V") em vez de estados internos.
