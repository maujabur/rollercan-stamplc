# Firmware interno do RollerCAN (STM32G431)

Fonte: [M5Unit-RollerCAN-Internal-FW](https://github.com/m5stack/M5Unit-RollerCAN-Internal-FW) @ `5410e37` ([versões](referencias.md)). Esta página registra só leitura de código e documentação. **Nada foi gravado no motor.**

## Conteúdo do repositório

- `code/Unit-RollerCAN` (aplicação) e `code/Unit-RollerCAN-Bootloader`: CMake + Arm GNU Toolchain; gravação/debug por J-Link (SWD).
- `firmware/`: binários V3 (2026-08-07) e V4 (2026-11-12), mais headers `app_with_flash.h`, `app_without_flash.h` e `bootloader.h` usados pelos exemplos de atualização da biblioteca.
- `protocol/`: protocolos CAN e I²C em Markdown e XLSX (V3.1).
- Controle FOC com malhas de corrente, velocidade e posição; encoder magnético (TLI5012); driver DRV8311; motor 3504 de 200 KV. Corrente de fase contínua máxima de 0,5 A e de 1 A por curto prazo, sem refrigeração forçada (README).

## Feedback háptico já existente (documentado no código, não validado)

- O modo 4, chamado "Encoder" no protocolo, é `MODE_DIAL` no código (`sys/mysys.h`). Nele o firmware executa `handle_smart_knob()` (`smartknob/smart_knob.c`), derivado do projeto [SmartKnob](https://github.com/scottbez1/smartknob) (Apache-2.0).
- A estrutura de configuração tem `position_width_radians`, `detent_strength_unit`, `endstop_strength_unit`, `snap_point`, `min_position`/`max_position` e até 5 `detent_positions` ("detentes magnéticos"). Ou seja: detentes e batentes virtuais existem no firmware.
- **Os parâmetros hápticos não aparecem no protocolo CAN V3.1.** A configuração é fixa no código (valores padrão: `max_position = -1`, isto é, sem limites; `detent_strength_unit = 2`). Ajustá-los exigiria alterar o firmware interno, o que não está autorizado.
- **Validado pelo operador em 2026-12-28:** sem torque com a saída OFF no modo ENCODER; com torque depois do ENABLE. O contador `0x7033` é o índice de detente (`current_position`), com largura de 8,2258° (~43,8 por volta segundo o código; **medido: 220 em ~5 voltas, ~44**).
- **Hipótese original (respondida acima):** `handle_smart_knob()` é chamado com o sistema em RUNNING **ou STANDBY** e chama `MotorDriverSetCurrentReal()`. Não está claro, pela leitura, se a ponte de potência fica ativa em STANDBY. O modo ENCODER pode, portanto, produzir torque de detente mesmo com a saída "desligada". Verificar em bancada, girando o eixo com a mão no modo ENCODER, com a saída OFF e depois ON.
- Alternativa sem tocar no firmware interno: detentes e batentes implementados no host, em modo corrente, a partir de posição e velocidade lidas por CAN. A latência do laço host↔motor será o fator limitante; medir antes de decidir.

## Firmware desta bancada

Anterior ao V3 (provavelmente a V2 publicada em 2024; ver [protocolo](protocolo-can.md#firmware-anterior-ao-v3-observado-nesta-bancada)). Os registradores de versão, UID e calibração por CAN não existem nele.

## Consulta da versão

Por CAN: parâmetro `0x7060` (`INFO` na CLI). Por I²C: registrador de versão do protocolo I²C. A página de uso também mostra informações no OLED do próprio motor.

## Procedimento oficial de atualização (documentado, NÃO executado)

Fonte: [STM32 internal FW upgrade](https://docs.m5stack.com/en/guide/common/stm32_internal_fw_upgrade).

1. Gravar no controlador ESP32/ESP32-S3 ("HOST") o firmware de atualização correspondente ao produto (U188/U182) via M5Burner Web.
2. Conectar HOST e RollerCAN **por I²C (Grove)**, conforme as instruções do produto, com alimentação estável.
3. O HOST cria um ponto de acesso Wi-Fi. Conectar a ele e abrir `http://192.168.4.1`.
4. Conferir o modelo do HOST e os pinos SDA/SCL; detectar o dispositivo.
5. Iniciar a atualização, confirmar "alimentação estável" e gravar. Não desligar até a página confirmar a conclusão e a verificação da versão.
6. Em caso de falha ou queda de energia: religar, repetir a detecção; se aparecer modo de recuperação/bootloader, repetir a atualização inteira.

Alternativas presentes na biblioteca (não executadas): `examples/i2c/firmware_update_can` e `firmware_update_485`, que embutem a imagem em `firmware_image.h` e gravam por I²C; e gravação direta via SWD/J-Link com o código-fonte.

Riscos: perda do modo CAN e da configuração, motor sem firmware se a gravação for interrompida, mudança de comportamento do protocolo (V3→V4). Antes de qualquer atualização: registrar a versão atual com `INFO` e fotografar o menu de configuração do motor.
