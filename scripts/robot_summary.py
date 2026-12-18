#!/usr/bin/env python3
"""Resumen en Markdown por suite de un robot_output.xml (T3.3, REQ-001-12).

    python3 scripts/robot_summary.py build/renode-results/robot_output.xml

Imprime una tabla (suite, casos, pasados, fallidos, estado) apta para
$GITHUB_STEP_SUMMARY. Sale con 1 si falta una de las suites esperadas, si no hay
casos o si algún caso falla; así un XML incompleto no pasa por verde.
"""
import sys
import xml.etree.ElementTree as ET

ESPERADAS = ("boot", "commands", "window_30s")


def hojas(suite):
    """Suites sin subsuites (los archivos .robot)."""
    sub = suite.findall("suite")
    if not sub:
        yield suite
    for s in sub:
        yield from hojas(s)


def main(path):
    raiz = ET.parse(path).getroot()
    filas = {}
    for s in hojas(raiz.find("suite")):
        pruebas = [t.find("status").get("status") for t in s.iter("test")]
        filas[s.get("name")] = (len(pruebas), pruebas.count("PASS"), pruebas.count("FAIL"))

    ok = True
    print("## Renode tests (SIL): resultado por suite\n")
    print("| Suite | Casos | Pasados | Fallidos | Estado |")
    print("|---|---:|---:|---:|---|")
    for nombre in ESPERADAS + tuple(sorted(set(filas) - set(ESPERADAS))):
        if nombre not in filas:
            print(f"| {nombre} | - | - | - | FALTA |")
            ok = False
            continue
        n, p, f = filas[nombre]
        bien = n > 0 and f == 0 and p == n
        ok &= bien
        print(f"| {nombre} | {n} | {p} | {f} | {'OK' if bien else 'FALLO'} |")
    return 0 if ok else 1


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit("uso: robot_summary.py robot_output.xml")
    sys.exit(main(sys.argv[1]))
