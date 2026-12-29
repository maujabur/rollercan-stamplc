#!/usr/bin/env python3
"""Análise de um CSV de tools/reset_probe.py: janelas sem resposta, mudanças de estado e eventos."""
import csv
import sys


def main(path):
    rows = list(csv.reader(open(path)))
    data = [r for r in rows[1:] if r and r[1] != "EVENT"]
    ev = [r for r in rows[1:] if len(r) > 2 and r[1] == "EVENT"]
    print("rows %d, span %.1f s" % (len(data), float(data[-1][0]) - float(data[0][0])))
    last_good, start = None, None
    for r in data:
        na = r[1] == "NA"
        if na and start is None:
            start = float(r[0])
        if not na:
            if start is not None:
                lg = last_good or ["?"] * 12
                print("NO_RESPONSE %7.3f..%7.3f (%.2f s) | before pos=%s marker=%s out=%s zero=%s | after pos=%s marker=%s out=%s mode=%s zero=%s supply=%s"
                      % (start, float(r[0]), float(r[0]) - start, lg[7], lg[6], lg[1], lg[11], r[7], r[6], r[1], r[2], r[11], r[10]))
                start = None
            last_good = r
    if start is not None:
        print("NO_RESPONSE from %.3f to end" % start)
    print("supply values:", sorted(set(r[10] for r in data)))
    prev = None
    print("state changes (t, marker, zero, output, mode, pos_actual):")
    for r in data:
        if r[1] == "NA":
            continue
        k = (r[6], r[11], r[1], r[2])
        if k != prev:
            print("  ", r[0], *k, r[7])
            prev = k
    for e in ev:
        print("EVENT", e[0], e[2])


if __name__ == "__main__":
    main(sys.argv[1])
