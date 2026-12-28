#!/usr/bin/env python3
"""Cliente serial de linha de comando para o firmware da bancada (para scripts e testes de bancada).

Uso:
  tools/rcl.py [-p /dev/ttyACM0] [-t 3] CMD [CMD ...]      envia cada comando e imprime a resposta
  tools/rcl.py -p /dev/ttyACM0 --listen 5                  só escuta (eventos '!' e amostras 'M')

Cada comando termina em uma linha 'OK' ou 'ERR <CODE> ...'. Linhas '!' (eventos) e 'M' (MONITOR)
podem aparecer a qualquer momento e são impressas, mas não encerram o comando.
Código de saída: 0 se todos os comandos terminaram em OK; 2 se algum terminou em ERR; 3 se houve timeout.

Requer pyserial (pip install pyserial; já presente no ambiente do PlatformIO).
Abrir a porta não deve reiniciar a placa (ver open_port); confirme pela ausência do banner ESP-ROM.
"""
import argparse
import sys
import time

import serial


def open_port(path, baud=115200):
    # Mantém DTR/RTS no estado padrão do Linux (ativos). No USB Serial/JTAG do ESP32-S3, baixar
    # DTR/RTS após abrir a porta foi observado reiniciando a placa.
    return serial.Serial(path, baudrate=baud, timeout=0.1)


def read_lines(ser, deadline):
    buf = b""
    while time.time() < deadline:
        chunk = ser.read(256)
        if chunk:
            buf += chunk
            while b"\n" in buf:
                line, buf = buf.split(b"\n", 1)
                yield line.decode("utf-8", "replace").rstrip("\r")
        else:
            yield None


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("-p", "--port", default="/dev/ttyACM0")
    ap.add_argument("-t", "--timeout", type=float, default=3.0, help="segundos por comando")
    ap.add_argument("--listen", type=float, default=0.0, help="apenas escutar por N segundos")
    ap.add_argument("commands", nargs="*")
    args = ap.parse_args()

    ser = open_port(args.port)
    status = 0
    try:
        ser.reset_input_buffer()
        if args.listen:
            for line in read_lines(ser, time.time() + args.listen):
                if line is not None:
                    print(line)
            return 0
        for cmd in args.commands:
            print(f">>> {cmd}")
            ser.write((cmd + "\n").encode())
            ser.flush()
            done = False
            for line in read_lines(ser, time.time() + args.timeout):
                if line is None:
                    continue
                print(line)
                if line == "OK" or line.startswith("OK ") or line.startswith("ERR"):
                    if line.startswith("ERR"):
                        status = max(status, 2)
                    done = True
                    break
            if not done:
                print(f"TIMEOUT waiting for reply to '{cmd}'", file=sys.stderr)
                status = 3
                break
    finally:
        ser.close()
    return status


if __name__ == "__main__":
    sys.exit(main())
