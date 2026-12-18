#!/usr/bin/env python3
# -*- coding: ascii -*-
"""
selftest_hil_console.py - autoprueba de hil_console.py SIN placa (T3.4).

Sustituye pyserial por un puerto falso y el reloj por uno virtual, y comprueba
que los veredictos de window/paste/send-hex detectan los fallos (ventana fuera
de +-0,5 s, error > 100 ms registrado como FALLO de D-2, cuenta perdida, lineas
de mas, respuesta distinta, consola sorda...).

Uso: python tests/hil/selftest_hil_console.py     (no necesita pyserial)
"""
import os
import sys, types, io, contextlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import hil_console as H

class Clock:
    t = 0.0
clk = Clock()
H.now = lambda: clk.t

class FakeSerial:
    script = []      # lista de (t, bytes) relativa al primer write
    def __init__(self, **kw):
        self.pending = []; self.t_w = None; self.rx = bytearray()
    @property
    def in_waiting(self):
        self._feed(); return len(self.rx)
    def _feed(self):
        if self.t_w is None: return
        while self.pending and self.pending[0][0] + self.t_w <= clk.t:
            self.rx.extend(self.pending.pop(0)[1])
    def read(self, n):
        clk.t += 0.0005
        self._feed()
        d = bytes(self.rx[:n]); del self.rx[:n]; return d
    def write(self, d):
        if self.t_w is None:
            self.t_w = clk.t; self.pending = list(FakeSerial.script)
    def flush(self): pass
    def reset_input_buffer(self): self.rx = bytearray()
    def close(self): pass

H.serial = types.SimpleNamespace(Serial=FakeSerial)

def window_script(room, dur30, skip=None, extra_after=False, sep_jitter=0.0):
    s = [(0.003, ("ok %s\r\n" % room).encode())]
    for k in range(1, 31):
        if k == skip: continue
        t = 0.003 + (dur30 * k / 30.0)
        s.append((t, ("cuenta %d\r\n" % k).encode()))
    s.append((s[-1][0] + 0.001, b"listo\r\n"))
    if extra_after: s.append((s[-1][0] + 1.0, b"cuenta 31\r\n"))
    return s

def run(argv):
    clk.t = 0.0
    buf = io.StringIO()
    with contextlib.redirect_stdout(buf):
        rc = H.main(argv)
    return rc, buf.getvalue()

cases = []
def check(name, script, argv, rc_exp, must=()):
    FakeSerial.script = script
    rc, out = run(argv)
    ok = rc == rc_exp and all(m in out for m in must)
    cases.append(ok)
    print("%-55s rc=%d esperado=%d %s" % (name, rc, rc_exp, "OK" if ok else "NO DETECTADO"))
    if not ok: print(out)

W = ["--port", "X", "window", "cocina", "--hold", "1"]
check("ventana 30,000 s", window_script("cocina", 30.0), W, 0, ["+-0,1 s (NFR-001-2, se registra para D-2): OK"])
check("ventana 30,150 s (+-0,5 OK, +-0,1 FALLO)", window_script("cocina", 30.15), W, 0, ["+-0,1 s (NFR-001-2, se registra para D-2): FALLO"])
check("ventana 29,890 s (+-0,1 FALLO)", window_script("cocina", 29.89), W, 0, ["D-2): FALLO"])
check("ventana 30,600 s (+-0,5 FALLO)", window_script("cocina", 30.6), W, 1, ["REQ-001-04: ventana fuera"])
check("ventana 29,400 s (+-0,5 FALLO)", window_script("cocina", 29.4), W, 1)
check("falta cuenta 17", window_script("cocina", 30.0, skip=17), W, 1, ["secuencia de cuenta incorrecta"])
check("linea extra tras listo", window_script("cocina", 30.0, extra_after=True), W, 1, ["REQ-001-06"])
check("ok de otra habitacion", window_script("sala", 30.0), W, 1)
SH = ["--port", "X", "send-hex", "66 72 65 65 0d", "--expect", "Liberado", "--listen", "0.2"]
check("send-hex respuesta correcta", [(0.002, b"Liberado\r\n")], SH, 0)
check("send-hex respuesta distinta", [(0.002, b"err sin ocupacion\r\n")], SH, 1)
check("send-hex respuesta de mas", [(0.002, b"Liberado\r\n"), (0.01, b"x\r\n")], SH, 1)
check("send-hex sin respuesta", [], SH, 1)
check("send-hex --expect-none con respuesta", [(0.002, b"x\r\n")], ["--port","X","send-hex","0d","--expect-none","--listen","0.2"], 1)
check("send-hex byte latin-1", [(0.002, b"err habitacion desconocida: sal\xe1\r\n")],
      ["--port","X","send-hex","0d","--expect","err habitacion desconocida: sal\\xe1","--listen","0.2"], 0)
PA = ["--port", "X", "paste", "100", "--in-window", "--listen", "0.3"]
check("paste 1 bloque", [(0.01, b"Error bloque inminente\r\n")], PA, 0)
check("paste 2 bloques (troceo)", [(0.01, b"Error bloque inminente\r\n"), (0.02, b"Error bloque inminente\r\n")], PA, 1)
check("paste sin respuesta (consola sorda)", [], PA, 1)
print("autoprueba: %d/%d detectados correctamente" % (sum(cases), len(cases)))
sys.exit(0 if all(cases) else 1)
