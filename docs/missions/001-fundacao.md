# Missão 001: RollerCAN + StamPLC Research Lab (fundação)

Data de início: 2026-12-28. Estado: **parcial**. O software está entregue; a validação com o motor está pendente de alimentação de 6–16 V.

## Enunciado (resumo)

Criar uma bancada de pesquisa reutilizável: repositório público `maujabur/rollercan-stamplc`, investigação técnica das referências oficiais, arquitetura em camadas (board, CAN transport, driver, control core, CLI, interface local futura, telemetria), firmware de bancada com CLI serial e CAN, segurança operacional (saída desabilitada no boot, nenhuma escrita persistente no motor), testes automatizados, gravação no StamPLC e testes **sem movimento**. Instruções de movimento ficam com o operador. Não atualizar o firmware interno do RollerCAN. Não avançar para a Missão 002.

## Equipamento

StamPLC (ESP32-S3FN8, 8 MB); RollerCAN U188 com slip ring em modo CAN, ID 0xA8, bitrate a confirmar; cabo PwrCAN.

## Resultado

| Requisito | Situação | Evidência |
| --- | --- | --- |
| Handbook consultado; AGENTS.md com orientações | feito | [AGENTS.md](../../AGENTS.md) |
| Repositório público, licença documentada antes da publicação | feito | [0005](../decisions/0005-licenca.md) |
| Investigação técnica (itens 1–10 da missão) | feito | [referências](../references/referencias.md), [protocolo](../references/protocolo-can.md), [firmware interno](../references/firmware-interno.md) |
| Decisão de plataforma e uso da biblioteca | feito | [0001](../decisions/0001-plataforma.md), [0002](../decisions/0002-biblioteca-vs-driver-proprio.md) |
| Arquitetura separada; CLI e UI compartilham o controller | feito | [arquitetura](../arquitetura.md) |
| CLI com os comandos mínimos e os adicionais | feito | [cli](../cli.md) |
| Limites e segurança | feito (em simulação) | [0003](../decisions/0003-limites-iniciais.md), [segurança](../seguranca.md) |
| Testes automatizados | feito: 43/43 no host | `pio test -e native` |
| Compilação reproduzível | feito (plataforma fixada; hash Git no binário) | [compilar-gravar](../operacao/compilar-gravar.md) |
| Gravação no StamPLC; boot, serial, HELP | **validado em bancada** | [experimento 2026-12-28](../experiments/2026-12-28-bancada-sem-movimento.md) |
| Comunicação CAN, identificação, versão e telemetria do RollerCAN; saída OFF confirmada | **pendente** | Motor sem resposta; StamPLC em 4,38 V (somente USB) |
| Instruções do primeiro teste de movimento | feito | [primeiro-teste](../operacao/primeiro-teste.md) |

Versão do firmware desenvolvido: **0.1.0**, build do commit `0e239d9` gravada no StamPLC (`INFO` → `git=0e239d9e1`). Versão do firmware do RollerCAN: **não obtida**.

## Para fechar a missão

1. O operador alimenta o StamPLC com 12 V DC.
2. Executar a seção 1 de [primeiro-teste](../operacao/primeiro-teste.md) (sem movimento) e registrar em `docs/experiments/`.
3. Atualizar o ROADMAP e esta página com a versão do RollerCAN e o bitrate confirmado.

## Avaliação de contribuição ao engineering-handbook

Somente capacidades validadas devem ser catalogadas. Na data:

- **Driver/CLI RollerCAN sobre StamPLC:** não validado com o motor. **Não catalogar ainda.** Candidato após o passo 2 acima.
- **Observação transversal validada:** no Arduino-ESP32 2.0.17 (USB Serial/JTAG do ESP32-S3), rajadas de várias `Serial.print` pequenas perdiam trechos com o terminal conectado; uma escrita por linha seguida de `flush()` resolveu (HELP de cerca de 2,4 kB íntegro). Baixar DTR/RTS após abrir a porta (pyserial) reiniciava a placa; mantê-los ativos não reinicia. Utilidade possivelmente transversal para CLIs seriais em ESP32-S3, mas a evidência vem de uma única placa e versão. Proposta: registrar no handbook como *observado*, se o coordenador julgar útil. Nada foi publicado no handbook nesta missão.
