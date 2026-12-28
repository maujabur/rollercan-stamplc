# 0001: Arduino-ESP32 via PlatformIO

Data: 2026-12-28. Estado: aceita.

## Contexto

Opções avaliadas: Arduino/PlatformIO e ESP-IDF puro. Ambiente local: PlatformIO Core 6.2.0 com as plataformas `espressif32` 6.9.0 e 8.0.0 já instaladas; ESP-IDF standalone não instalado (sem `idf.py`).

## Comparação

| Critério | Arduino/PlatformIO | ESP-IDF |
| --- | --- | --- |
| Bibliotecas oficiais (M5Unit-Roller, M5StamPLC, M5Unified/M5GFX) | todas são bibliotecas Arduino | exigiriam porte ou componente Arduino |
| Driver CAN (TWAI) | o mesmo do IDF (`driver/twai.h`) disponível | nativo |
| Testes no host | `pio test -e native` com Unity, sem instalar nada | possível, com mais configuração |
| Ambiente local | pronto | instalação nova |
| Controle de tarefas e timeouts | FreeRTOS disponível | idem |

## Decisão

PlatformIO + framework Arduino, `platform = espressif32@6.9.0` (Arduino-ESP32 2.0.17, IDF 4.4), com o board `esp32-s3-devkitc-1` do exemplo oficial do StamPLC, ajustado para 8 MB de flash. A plataforma 6.9.0 mantém a API TWAI clássica usada pelas bibliotecas M5. A M5StamPLC exige M5Unified ≥ 0.2.21, que será avaliada na Missão 002.

A versão da plataforma fica fixada em `platformio.ini`. O hash Git é embutido no binário (`tools/pio_version.py`) e reportado por `INFO`.

## Consequências

- O núcleo (`rcl_core`) é C++17 sem Arduino, então migrar para ESP-IDF depois exige reescrever só `board`, `can_transport`, `service` e `main`.
- A compilação é reproduzível desde que o PlatformIO baixe a mesma plataforma; o Unity é baixado automaticamente para os testes.
