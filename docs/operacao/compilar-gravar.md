# Instalação, compilação e gravação

## Requisitos

- Linux (testado), PlatformIO Core 6.x (`pip install platformio` ou o instalador oficial). Na primeira compilação, o PlatformIO baixa `espressif32@6.9.0`, o toolchain e as bibliotecas M5Unified/M5GFX 0.3.2 (`lib_deps`).
- Usuário no grupo `dialout` para acessar `/dev/ttyACM*`.
- `tools/rcl.py` usa `pyserial`, já incluso no ambiente Python do PlatformIO (`~/.platformio/penv/bin/python3`).

## Compilar e testar

```sh
pio test -e native     # 82 testes no host, sem hardware
pio run -e stamplc     # firmware -> .pio/build/stamplc/firmware.bin
```

## Identificar a porta

O StamPLC usa o USB Serial/JTAG nativo do ESP32-S3: VID:PID `303a:1001`, descrito como "Espressif USB JTAG/serial debug unit". O número de série é o MAC do chip.

```sh
ls /dev/ttyACM*
udevadm info -q property -n /dev/ttyACM0 | grep -E 'ID_VENDOR_ID|ID_MODEL_ID|ID_SERIAL'
```

Para confirmar o chip sem gravar nada: `python3 ~/.platformio/packages/tool-esptoolpy/esptool.py --port /dev/ttyACM0 flash_id` (deve mostrar ESP32-S3 e 8 MB). Esse comando deixa a placa no bootloader; reinicie-a com o botão RESET ou regravando.

## Gravar

```sh
pio run -e stamplc -t upload --upload-port /dev/ttyACM0
```

O reset automático pelo USB funcionou nesta bancada. Se a placa não entrar em modo download: mantenha o botão RESET/BOOT pressionado até o LED vermelho interno acender e solte; o LED apaga e a placa fica em modo download (procedimento do fabricante). Se depois disso ela ficar presa na ROM, veja o procedimento *Recuperação remota de ESP32-S3* e a ferramenta `esp-recover` do engineering-handbook.

Restaurar o firmware original do StamPLC: usar o backup do operador (fora deste repositório) ou o "StamPLC Restore Factory Firmware" via M5Burner/Easyloader indicado na página do produto.

## Conectar

Qualquer terminal (NinjaTerm, `pio device monitor -p /dev/ttyACM0`, `picocom /dev/ttyACM0`). A velocidade é ignorada pelo USB CDC. Configure o envio com LF ou CR. Ao abrir, a placa não deve reiniciar; se aparecer o banner `ESP-ROM:...`, o terminal está mexendo em DTR/RTS (desative o controle de fluxo por hardware ou deixe DTR e RTS ativos).

## Se o esptool falhar depois de "Stub running..."

Observado em 2026-12-28 com um firmware experimental que instalava o driver `usb_serial_jtag` do ESP-IDF: a ROM respondia, mas o stub não. A gravação funcionou sem stub:

```sh
PLATFORMIO_UPLOAD_FLAGS="--no-stub" pio run -e stamplc -t upload --upload-port /dev/ttyACM0
```

Com o firmware atual, a gravação normal funciona.
