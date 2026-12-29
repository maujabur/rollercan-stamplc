#!/usr/bin/env python3
"""Teste de integridade da saída serial do firmware (somente comandos de leitura).

Uso: tools/serial_stress.py [-p /dev/ttyACM0] [--pings 500] [--helps 20]

Para cada comando, espera até 300 ms pela resposta completa ("no prazo"). Ao final, drena a porta por
2 s e conta os totais:
  atrasadas = respostas que chegaram depois do prazo; perdidas = respostas que nunca chegaram.
HELP é comparado byte a byte com o texto de referência (primeira resposta completa).
Não envia comandos de movimento. Código de saída 0 somente se perdidas = 0 e HELP íntegro.
"""
import argparse
import sys
import time

import serial


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("-p", "--port", default="/dev/ttyACM0")
    ap.add_argument("--pings", type=int, default=500)
    ap.add_argument("--helps", type=int, default=20)
    a = ap.parse_args()
    s = serial.Serial(a.port, 115200, timeout=0.001)
    time.sleep(0.3)
    s.reset_input_buffer()
    stream = b""
    on_time, lat = 0, []
    for i in range(a.pings):
        s.write(b"PING\n")
        t = time.time()
        while time.time() - t < 0.3:
            stream += s.read(4096)
            if stream.count(b"OK\r\n") >= i + 1:
                on_time += 1
                lat.append((time.time() - t) * 1000)
                break
    t = time.time()
    while time.time() - t < 2.0:
        stream += s.read(65536)
    lines = stream.split(b"\r\n")
    ping_lines = sum(1 for l in lines if l.startswith(b"ping target="))
    oks = sum(1 for l in lines if l == b"OK")
    events = sum(1 for l in lines if l.startswith(b"!"))
    resp = [l for l in lines if l.startswith(b"ping target=") or l == b"OK"]
    gaps = [i for i in range(len(resp) - 1) if resp[i].startswith(b"ping") and resp[i + 1] != b"OK"]
    if resp and resp[-1].startswith(b"ping"):
        gaps.append(len(resp) - 1)
    print("responses without OK at positions (of %d lines):" % len(resp), [g // 2 for g in gaps][:20])

    s.reset_input_buffer()
    ref, help_ok, help_bad = None, 0, 0
    for _ in range(a.helps):
        s.write(b"HELP\n")
        buf = b""
        t = time.time()
        while time.time() - t < 3.0 and not buf.endswith(b"\r\nOK\r\n"):
            buf += s.read(65536)
        body = b"\r\n".join(l for l in buf.split(b"\r\n") if not l.startswith(b"!"))
        if ref is None:
            ref = body
        if body == ref:
            help_ok += 1
        else:
            help_bad += 1
            print("HELP DIFF: %d vs %d bytes" % (len(body), len(ref)))
    s.close()

    lost = a.pings - min(ping_lines, oks)
    lat.sort()
    p = lambda q: lat[min(len(lat) - 1, int(len(lat) * q))] if lat else float("nan")
    print("PING n=%d on_time=%d late=%d lost(ping lines)=%d lost(OK)=%d events=%d"
          % (a.pings, on_time, a.pings - on_time - (a.pings - min(ping_lines, oks)), a.pings - ping_lines, a.pings - oks, events))
    print("PING latency (on time): p50 %.2f p95 %.2f max %.2f ms" % (p(0.5), p(0.95), lat[-1] if lat else 0))
    print("HELP n=%d identical=%d different=%d size=%d bytes" % (a.helps, help_ok, help_bad, len(ref or b"")))
    return 0 if lost == 0 and help_bad == 0 else 2


if __name__ == "__main__":
    sys.exit(main())
