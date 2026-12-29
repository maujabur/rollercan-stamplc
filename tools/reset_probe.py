#!/usr/bin/env python3
"""Coleta para a investigação de reinício do RollerCAN (Missão 002A, §6). Somente leitura.

Uso: tools/reset_probe.py [-p /dev/ttyACM0] [-d 60] [-o probe.csv]

A cada ciclo (~100 ms) lê, pela CLI do StamPLC, parâmetros do motor com READ (somente 0x11) e grava
uma linha CSV: t_s, e para cada parâmetro o valor bruto ou "NA" (sem resposta). Eventos '!' (LINK_LOST,
LINK_RESTORED, ZERO_INVALIDATED...) também são gravados, com o horário. Enquanto roda, o operador desconecta
e reconecta o cabo PwrCAN (motor sem energia e sem CAN), mantendo o StamPLC ligado pela fonte DC.
Não envia nenhum comando que altere o motor.
"""
import argparse
import csv
import sys
import time

import serial

PARAMS = [
    ("output", 0x7004), ("mode", 0x7005), ("speed_target", 0x700A), ("pos_target", 0x7016),
    ("pos_max_current", 0x7017), ("spd_max_current", 0x7018), ("pos_actual", 0x7031), ("vin", 0x7034),
    ("rgb_brightness", 0x7052),
]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("-p", "--port", default="/dev/ttyACM0")
    ap.add_argument("-d", "--duration", type=float, default=60.0)
    ap.add_argument("-o", "--output", default="probe.csv")
    a = ap.parse_args()
    s = serial.Serial(a.port, 115200, timeout=0.002)
    time.sleep(0.3)
    s.reset_input_buffer()
    t0 = time.time()
    buf = b""
    events = []
    def status_extra():
        # Uma vez por segundo: tensão de entrada do StamPLC e estado da referência (via STATUS).
        nonlocal buf
        s.write(b"STATUS\n")
        sup, zero, t = "NA", "NA", time.time()
        while time.time() - t < 0.4:
            buf += s.read(4096)
            while b"\r\n" in buf:
                line, buf = buf.split(b"\r\n", 1)
                if line.startswith(b"!"):
                    events.append((round(time.time() - t0, 3), line.decode(errors="replace")))
                    print("%7.3f %s" % events[-1])
                elif line.startswith(b"host.supply_V="):
                    sup = line.split(b"=", 1)[1].split()[0].decode()
                elif line.startswith(b"zero.valid="):
                    zero = line.split(b"=", 1)[1].split()[0].decode()
                elif line == b"OK" or line.startswith(b"ERR"):
                    return sup, zero
        return sup, zero

    with open(a.output, "w", newline="") as f:
        w = csv.writer(f)
        w.writerow(["t_s"] + [n for n, _ in PARAMS] + ["host_supply_V", "zero_valid"])
        next_status, sup, zero = 0.0, "NA", "NA"
        while time.time() - t0 < a.duration:
            if time.time() - t0 >= next_status:
                next_status = time.time() - t0 + 1.0
                sup, zero = status_extra()
            row = [round(time.time() - t0, 3)]
            for _, idx in PARAMS:
                s.write(b"READ 0x%04X\n" % idx)
                val, t = "NA", time.time()
                while time.time() - t < 0.25:
                    buf += s.read(4096)
                    done = False
                    while b"\r\n" in buf:
                        line, buf = buf.split(b"\r\n", 1)
                        if line.startswith(b"!"):
                            events.append((round(time.time() - t0, 3), line.decode(errors="replace")))
                            print("%7.3f %s" % events[-1])
                        elif line.startswith(b"param.0x"):
                            val = line.split(b"=", 1)[1].split()[0].decode()
                        elif line == b"OK" or line.startswith(b"ERR"):
                            done = True
                            break
                    if done:
                        break
                row.append(val)
            w.writerow(row + [sup, zero])
            f.flush()
        for t, e in events:
            w.writerow([t, "EVENT", e])
    s.close()
    print("written %s (%d events)" % (a.output, len(events)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
