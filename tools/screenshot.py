#!/usr/bin/env python3
"""Captura o framebuffer da interface local do StamPLC e grava um PNG.

Uso: tools/screenshot.py [-p /dev/ttyACM0] [-o tela.png] [--scale 2]

Envia SCREEN e lê as linhas "SCR BEGIN w h RGB888", "SCR <y> <hex>", "SCR END" e "OK".
Linhas de outros tipos (eventos '!') são ignoradas.

Importante: é a imagem que o firmware enviou ao painel, não uma fotografia do display. Ela não prova
legibilidade física, cores reais nem orientação do painel; para isso, fotografar o equipamento.
Somente biblioteca padrão + pyserial.
"""
import argparse
import struct
import sys
import time
import zlib

import serial


def write_png(path, w, h, rows, scale):
    raw = bytearray()
    for y in range(h):
        line = rows[y]
        if scale > 1:
            line = b"".join(line[x * 3:x * 3 + 3] * scale for x in range(w))
        for _ in range(scale):
            raw += b"\x00" + line

    def chunk(kind, data):
        c = struct.pack(">I", len(data)) + kind + data
        return c + struct.pack(">I", zlib.crc32(kind + data) & 0xFFFFFFFF)

    png = b"\x89PNG\r\n\x1a\n"
    png += chunk(b"IHDR", struct.pack(">IIBBBBB", w * scale, h * scale, 8, 2, 0, 0, 0))
    png += chunk(b"IDAT", zlib.compress(bytes(raw), 9))
    png += chunk(b"IEND", b"")
    with open(path, "wb") as f:
        f.write(png)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("-p", "--port", default="/dev/ttyACM0")
    ap.add_argument("-o", "--output", default="screen.png")
    ap.add_argument("--scale", type=int, default=2)
    ap.add_argument("-t", "--timeout", type=float, default=15.0)
    args = ap.parse_args()

    ser = serial.Serial(args.port, baudrate=115200, timeout=0.2)  # DTR/RTS padrão: não reinicia a placa
    ser.reset_input_buffer()
    ser.write(b"SCREEN\n")
    ser.flush()
    w = h = None
    rows = {}
    buf = b""
    deadline = time.time() + args.timeout
    done = False
    while time.time() < deadline and not done:
        buf += ser.read(65536)
        while b"\n" in buf:
            line, buf = buf.split(b"\n", 1)
            line = line.rstrip(b"\r")
            if line.startswith(b"SCR BEGIN"):
                _, _, sw, sh, _fmt = line.split()
                w, h = int(sw), int(sh)
            elif line == b"SCR END":
                done = True
            elif line.startswith(b"SCR ") and w:
                _, sy, hexdata = line.split(b" ", 2)
                rows[int(sy)] = bytes.fromhex(hexdata.decode())
    ser.close()
    if not done or w is None or len(rows) != h or any(len(r) != w * 3 for r in rows.values()):
        print(f"incomplete capture: {len(rows)}/{h} rows", file=sys.stderr)
        return 2
    write_png(args.output, w, h, [rows[y] for y in range(h)], args.scale)
    print(f"{args.output}: {w}x{h} (x{args.scale})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
