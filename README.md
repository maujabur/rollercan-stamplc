# rollercan-stamplc

Laboratório de pesquisa em motion control com o **M5Stack Unit RollerCAN (U188)** comandado por um **M5Stack StamPLC** (ESP32-S3) via CAN.

> A tecnologia não é a protagonista. É um meio e deve passar despercebida quando não fizer parte da linguagem artística.

Objetivos de longo prazo: caracterizar movimentos muito lentos, trajetórias, PID e overshoot, feedback háptico (detentes, batentes virtuais), periféricos I²C pelo slip ring e aplicações em instalações artísticas e mecanismos cinéticos. Silêncio acústico, suavidade, previsibilidade e confiabilidade são critérios de projeto. Ver [ROADMAP.md](ROADMAP.md).

## Estado atual (Missão 001)

| Item | Estado |
| --- | --- |
| Firmware de bancada (CLI serial + CAN) | Implementado, compila, gravado no StamPLC |
| Interface local (display + 3 botões) | Missão 002: implementada; framebuffer capturado no StamPLC; validação dos botões pelo operador pendente. Ver [interface local](docs/interface-local.md) |
| Testes automatizados no host (82 casos) | Passando (`pio test -e native`) |
| CLI serial no StamPLC (HELP, INFO, erros) | **Validado em bancada** em 2026-12-28 |
| Comunicação CAN com o RollerCAN (leitura) | **Validada em bancada** em 2026-12-28 a 12 V e 1 Mbit/s: identificação, saída OFF, modo, telemetria, PID. Firmware do motor **anterior ao V3** (sem consulta de status `0x02`), tratado em modo legado. Ver [relatório](docs/experiments/2026-12-28-bancada-12v.md) |
| Testes de movimento | Executados pelo operador em 2026-12-28 (relato qualitativo): velocidade, posição, corrente, encoder, falhas. Ver [relatório](docs/experiments/2026-12-28-primeiros-movimentos.md) |

## Hardware

- StamPLC (K141), Stamp-S3A / ESP32-S3FN8, 8 MB de flash. CAN: TX GPIO 42, RX GPIO 43.
- Unit RollerCAN U188 com slip ring, modo de comunicação CAN, ID `0xA8`.
- Cabo PwrCAN (XT30 2+2). **O PWR-CAN do StamPLC repassa a tensão de entrada do StamPLC:** alimente o StamPLC com **6–16 V DC** (faixa do RollerCAN). Com USB sozinho o RollerCAN não recebe tensão suficiente.

## Início rápido

Pré-requisito: [PlatformIO Core](https://platformio.org/install/cli) 6.x. As versões da plataforma estão fixadas em [platformio.ini](platformio.ini).

```sh
pio test -e native                                   # testes no host (sem hardware)
pio run -e stamplc                                   # compila o firmware
pio run -e stamplc -t upload --upload-port /dev/ttyACM0   # grava no StamPLC
tools/rcl.py -p /dev/ttyACM0 HELP INFO STATUS        # conversa com o firmware
```

Qualquer terminal serial serve (NinjaTerm, `pio device monitor`, `picocom`). A porta é USB CDC nativa; a velocidade configurada é irrelevante. Final de linha: CR, LF ou CRLF.

Detalhes: [instalação, compilação e gravação](docs/operacao/compilar-gravar.md) · [referência da CLI](docs/cli.md) · [interface local](docs/interface-local.md) · [primeiro teste de bancada](docs/operacao/primeiro-teste.md) · [validação da interface local](docs/operacao/validacao-interface-local.md).

Interface local: A/C navegam e ajustam, B abre menus e confirma, **B mantido 0,8 s = DISABLE** em qualquer tela. Valores editados só vão ao motor após `APPLY`. `tools/screenshot.py` captura o framebuffer.

## Segurança

- A saída do motor começa **desabilitada** e nada se move sem `ENABLE` explícito.
- `ENABLE` grava antes setpoints neutros (velocidade 0, corrente 0, posição = posição atual).
- Limites iniciais conservadores: 300 RPM, 300 mA, janela de ±3600°. Tetos compilados: 1500 RPM, 500 mA.
- Na interface local, `MODE` e `ENABLE` pedem confirmação (padrão NO). O DISABLE por botão é uma parada operacional por software, **não uma parada de emergência certificada**.
- **No modo posição o motor não limita a velocidade:** só a corrente a limita. Use passos pequenos ou `LIMIT CURRENT` menor.
- O firmware nunca grava a flash do RollerCAN e nunca altera CAN ID, bitrate, calibração ou proteções do motor.
- **Limitação:** se o barramento CAN cair, um `DISABLE` pode não chegar ao motor. Nesse caso, corte a alimentação.

Ver [docs/seguranca.md](docs/seguranca.md).

## Organização

```
firmware/src/        board support, console serial, transporte CAN (TWAI), serviço (tarefa FreeRTOS), CLI, tarefa da UI
firmware/lib/rcl_core/  núcleo portátil: protocolo, driver, controller, parser, unidades, modelo da UI (testado no host)
tests/               testes Unity (ambiente native) com motor simulado
tools/               rcl.py (cliente serial para scripts), script de versão
docs/                missões, decisões, referências, experimentos, operação
```

## Licença

Código e documentação próprios: [MIT](LICENSE). Justificativa e compatibilidade em [docs/decisions/0005-licenca.md](docs/decisions/0005-licenca.md).
