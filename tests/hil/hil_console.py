#!/usr/bin/env python3
# -*- coding: ascii -*-
"""
hil_console.py - consola HIL para casa_inteligente (FEAT-001 / DES-001, T3.4).

Fuente en ASCII puro (regla RK-10 del DES): los bytes no ASCII se escriben
siempre como escapes \\xNN (por ejemplo b"s\\xc3\\xa1la" = "sala" con tilde en
la a), nunca como caracteres literales.

Requisitos:
    Python 3.8+ y pyserial.
    Instalacion:  python -m pip install pyserial
    (en el equipo de desarrollo ya esta en el venv de Renode: $RENODE_VENV)

Uso (COM6 = VCOM del MCU-Link, 115200 8N1, sin control de flujo):
    python hil_console.py --port COM6 window cocina
    python hil_console.py --port COM6 paste 100 --open sala --after-listo "ocupado sala"
    python hil_console.py --port COM6 send-hex "66 72 65 65 0d" --expect "err sin ocupacion"
    python hil_console.py --port COM6 listen 10

Cada linea recibida se imprime con la marca de tiempo del host
(reloj monotono: time.monotonic(), o time.perf_counter() si la resolucion
de monotonic es peor que 0,1 ms; en segundos desde el inicio del subcomando) y los bytes
no imprimibles como \\xNN. Con --log <archivo> la misma salida se guarda en un
archivo (en ASCII). El codigo de salida es 0 si el caso pasa, 1 si falla y
2 si hay un error de entorno (puerto, pyserial).
"""

import argparse
import os
import re
import subprocess
import sys
import time

try:
    import serial  # pyserial
except ImportError:  # pragma: no cover - depende del entorno
    serial = None

WINDOW_TICKS = 30
WINDOW_NOMINAL_S = 30.0
TOL_HIL_S = 0.5      # REQ-001-04, criterio de paso en placa
TOL_NFR_S = 0.1      # NFR-001-2, se registra (decision D-2 / O-6)
SEP_NOMINAL_S = 1.0
SEP_TOL_S = 0.05     # NFR-001-2, separacion entre lineas cuenta
LATENCY_MAX_S = 0.05 # NFR-001-3 (en placa incluye la latencia USB/VCOM)

BLOCK_MSG = "Error bloque inminente"

# Reloj del host: monotonic. En Windows con Python < 3.13 time.monotonic() tiene
# una resolucion de ~15,6 ms (GetTickCount64); en ese caso se usa
# time.perf_counter(), que tambien es monotono y tiene resolucion sub-us.
if time.get_clock_info("monotonic").resolution <= 1e-4:
    now = time.monotonic
    CLOCK_NAME = "time.monotonic"
else:
    now = time.perf_counter
    CLOCK_NAME = "time.perf_counter (monotonic con resolucion insuficiente)"


class Log(object):
    """Escribe en stdout y, opcionalmente, en un archivo. Solo ASCII."""

    def __init__(self, path):
        self.fh = open(path, "a", encoding="ascii", newline="\n") if path else None

    def __call__(self, text):
        text = text.encode("ascii", "backslashreplace").decode("ascii")
        sys.stdout.write(text + "\n")
        sys.stdout.flush()
        if self.fh:
            self.fh.write(text + "\n")
            self.fh.flush()

    def close(self):
        if self.fh:
            self.fh.close()


def show_bytes(data):
    """Representacion ASCII de una linea recibida: imprimibles tal cual, resto \\xNN."""
    out = []
    for b in bytearray(data):
        if 0x20 <= b < 0x7F and b != 0x5C:
            out.append(chr(b))
        else:
            out.append("\\x%02x" % b)
    return "".join(out)


class Console(object):
    """Lector de lineas con marca de tiempo del host por linea."""

    def __init__(self, port, baud, log):
        self.log = log
        self.ser = serial.Serial(port=port, baudrate=baud, bytesize=8, parity="N",
                                 stopbits=1, timeout=0.005, xonxoff=False,
                                 rtscts=False, dsrdtr=False)
        self.t0 = now()
        self.buf = bytearray()
        self.lines = []   # lista de (t, texto)

    def rel(self, t=None):
        return (now() if t is None else t) - self.t0

    def drain(self, quiet_s=0.3):
        """Descarta lo que haya en curso hasta quiet_s sin datos."""
        last = now()
        while now() - last < quiet_s:
            if self.ser.read(256):
                last = now()
        self.ser.reset_input_buffer()
        self.buf = bytearray()

    def send(self, data, label=None):
        t = now()
        self.ser.write(data)
        self.ser.flush()
        self.log("[%10.6f] >> %s%s" % (self.rel(t), show_bytes(data),
                                      ("   (" + label + ")") if label else ""))
        return t

    def poll(self):
        """Lee lo disponible; devuelve la lista de (t, texto) completas nuevas."""
        new = []
        n = self.ser.in_waiting
        chunk = self.ser.read(n if n > 0 else 1)
        if not chunk:
            return new
        t = now()
        self.buf.extend(chunk)
        while True:
            i = self.buf.find(b"\n")
            if i < 0:
                break
            raw = bytes(self.buf[:i])
            del self.buf[:i + 1]
            if raw.endswith(b"\r"):
                raw = raw[:-1]
            text = raw.decode("latin-1")
            self.log("[%10.6f] << %s" % (self.rel(t), show_bytes(raw)))
            self.lines.append((t, text))
            new.append((t, text))
        return new

    def wait_line(self, predicate, timeout_s):
        """Espera una linea que cumpla predicate. Devuelve (t, texto) o None."""
        end = now() + timeout_s
        while now() < end:
            for t, text in self.poll():
                if predicate(text):
                    return (t, text)
        return None

    def listen(self, seconds):
        """Recoge lineas durante seconds. Devuelve la lista de (t, texto)."""
        got = []
        end = now() + seconds
        while now() < end:
            got.extend(self.poll())
        return got

    def close(self):
        self.ser.close()


def verdict(ok):
    return "OK" if ok else "FALLO"


# --------------------------------------------------------------------------
# window <hab>: HIL-03 (REQ-001-04, REQ-001-06, NFR-001-2)
# --------------------------------------------------------------------------
def cmd_window(con, log, args):
    room = args.room.encode("ascii")
    con.drain()
    t_send = con.send(b"ocupado " + room + b"\r")
    ok = con.wait_line(lambda s: s == "ok " + args.room, 2.0)
    if ok is None:
        log("FALLO: no llego 'ok %s' en 2 s (REQ-001-02)" % args.room)
        return 1
    t_ok = ok[0]
    log("latencia ok (host, incluye USB/VCOM): %.1f ms" % ((t_ok - t_send) * 1000.0))

    cuentas = []   # (k, t)
    others = []
    t_listo = None
    end = t_ok + WINDOW_NOMINAL_S + 5.0
    while now() < end and t_listo is None:
        for t, text in con.poll():
            m = re.match(r"^cuenta (\d+)$", text)
            if m:
                cuentas.append((int(m.group(1)), t))
            elif text == "listo":
                t_listo = t
            else:
                others.append((t, text))
    # LED mantenido 5 s tras listo: el script solo comprueba que no hay mas lineas;
    # el color del LED lo observa la persona (REQ-001-06).
    after = con.listen(args.hold) if t_listo is not None else []

    log("")
    log("=== HIL-03 resumen (window %s) ===" % args.room)
    fails = []
    ks = [k for k, _ in cuentas]
    seq_ok = ks == list(range(1, WINDOW_TICKS + 1))
    log("secuencia cuenta 1..30 completa y en orden: %s (recibidas %d)" % (verdict(seq_ok), len(ks)))
    if not seq_ok:
        fails.append("REQ-001-04: secuencia de cuenta incorrecta: %r" % ks)
    if t_listo is None:
        fails.append("REQ-001-04: no llego 'listo'")
    if others:
        fails.append("REQ-001-04: lineas inesperadas durante la ventana: %r"
                     % [x[1] for x in others])

    if cuentas and cuentas[-1][0] == WINDOW_TICKS:
        t30 = cuentas[-1][1]
        dur = t30 - t_ok
        err_ms = (dur - WINDOW_NOMINAL_S) * 1000.0
        log("duracion ok -> cuenta 30 : %.6f s" % dur)
        log("error frente a 30 s     : %+.1f ms (%+.3f %%)" % (err_ms, err_ms / 300.0))
        in_hil = abs(dur - WINDOW_NOMINAL_S) <= TOL_HIL_S
        in_nfr = abs(dur - WINDOW_NOMINAL_S) <= TOL_NFR_S
        log("veredicto +-0,5 s (REQ-001-04, criterio HIL): %s" % verdict(in_hil))
        log("veredicto +-0,1 s (NFR-001-2, se registra para D-2): %s" % verdict(in_nfr))
        if not in_hil:
            fails.append("REQ-001-04: ventana fuera de 30 s +- 0,5 s (%.3f s)" % dur)
        if t_listo is not None:
            log("cuenta 30 -> listo      : %.1f ms" % ((t_listo - t30) * 1000.0))

    times = [t_ok] + [t for _, t in cuentas]
    seps = [b - a for a, b in zip(times, times[1:])]
    if seps:
        smin, smax = min(seps), max(seps)
        log("separaciones (ok->cuenta1 ... cuenta29->cuenta30): min %.1f ms, max %.1f ms"
            % (smin * 1000.0, smax * 1000.0))
        sep_ok = all(abs(s - SEP_NOMINAL_S) <= SEP_TOL_S for s in seps)
        log("separaciones 1000 +- 50 ms (NFR-001-2, informativo en placa): %s" % verdict(sep_ok))
        drift = [(k, (t - t_ok) - k) for k, t in cuentas]
        worst = max(drift, key=lambda x: abs(x[1]))
        log("peor desviacion de cuenta k frente a k s: cuenta %d %+.1f ms"
            % (worst[0], worst[1] * 1000.0))
    if after:
        fails.append("REQ-001-06: lineas tras 'listo' sin enviar nada: %r" % [x[1] for x in after])
    log("lineas en los %.1f s posteriores a listo: %d (esperado 0; el LED lo observa la persona)"
        % (args.hold, len(after)))
    for f in fails:
        log("FALLO " + f)
    log("RESULTADO HIL-03 (parte automatica): %s" % verdict(not fails))
    return 0 if not fails else 1


# --------------------------------------------------------------------------
# paste <n>: HIL-06 (NFR-001-4)
# --------------------------------------------------------------------------
def cmd_paste(con, log, args):
    con.drain()
    fails = []
    if args.open:
        room = args.open
        con.send(b"ocupado " + room.encode("ascii") + b"\r")
        if con.wait_line(lambda s: s == "ok " + room, 2.0) is None:
            log("FALLO: no llego 'ok %s'" % room)
            return 1
        # dejamos pasar un par de cuentas para pegar en mitad de la ventana
        con.wait_line(lambda s: s == "cuenta 2", 3.0)
    payload = b"a" * args.n + b"\r"
    t_send = con.send(payload, label="%d x 'a' + CR en una sola escritura" % args.n)
    got = con.listen(args.listen)
    blocks = [x for x in got if x[1] == BLOCK_MSG]
    errs = [x for x in got if x[1].startswith("err ")]
    log("respuestas '%s': %d, 'err ...': %d" % (BLOCK_MSG, len(blocks), len(errs)))
    if blocks:
        log("latencia del primer '%s' desde el fin del envio (host): %.1f ms"
            % (BLOCK_MSG, (blocks[0][0] - t_send) * 1000.0))
    if args.open or args.in_window:
        if len(blocks) != 1 or errs:
            fails.append("NFR-001-4: en ventana se esperaba exactamente 1 '%s' y 0 'err', "
                         "llegaron %d y %d" % (BLOCK_MSG, len(blocks), len(errs)))
    if args.after_listo:
        seen = [x for x in con.lines if x[1] == "listo" and x[0] >= t_send]
        if not seen:
            if con.wait_line(lambda s: s == "listo", WINDOW_NOMINAL_S + 3.0) is None:
                fails.append("REQ-001-04: no llego 'listo' tras el pegado")
        cmd = args.after_listo.encode("ascii")
        t2 = con.send(cmd + b"\r")
        word = args.after_listo.split()
        expect = ("ok " + word[1]) if len(word) == 2 and word[0] == "ocupado" else None
        r = con.listen(args.listen)
        if expect:
            hit = [x for x in r if x[1] == expect]
            if hit:
                log("'%s' aceptado tras listo: OK (latencia host %.1f ms)"
                    % (args.after_listo, (hit[0][0] - t2) * 1000.0))
            else:
                fails.append("NFR-001-4: tras listo '%s' no respondio '%s' (consola sorda?)"
                             % (args.after_listo, expect))
        if args.free_after:
            con.send(b"free\r")
            con.listen(0.5)
    for f in fails:
        log("FALLO " + f)
    log("RESULTADO paste %d (parte automatica): %s" % (args.n, verdict(not fails)))
    return 0 if not fails else 1


# --------------------------------------------------------------------------
# send-hex "<bytes>": comandos (HIL-02, HIL-05, HIL-07, ...)
# --------------------------------------------------------------------------
def parse_hex(text):
    clean = re.sub(r"(0x|[\s,:])", "", text, flags=re.IGNORECASE)
    if not clean or len(clean) % 2 or not re.match(r"^[0-9a-fA-F]+$", clean):
        raise ValueError("hexadecimal invalido: %r" % text)
    return bytes(bytearray(int(clean[i:i + 2], 16) for i in range(0, len(clean), 2)))


def cmd_send_hex(con, log, args):
    try:
        data = parse_hex(args.hex)
    except ValueError as e:
        log("ERROR: %s" % e)
        return 2
    if not args.no_drain:
        con.drain()
    t_send = con.send(data)
    got = con.listen(args.listen)
    for t, text in got:
        log("    +%.1f ms  %s" % ((t - t_send) * 1000.0, show_bytes(text.encode("latin-1"))))
    if args.ignore_cuenta:
        got = [x for x in got if not re.match(r"^(cuenta \d+|listo)$", x[1])]
    # Se compara la representacion ASCII (bytes no imprimibles como \xNN), asi
    # --expect "err habitacion desconocida: sal\xe1" se escribe en ASCII puro.
    texts = [show_bytes(x[1].encode("latin-1")) for x in got]
    if args.expect_none:
        args.expect = []
    if args.expect is None:
        return 0
    ok = texts == args.expect
    if not ok:
        log("FALLO: esperado %r, recibido %r" % (args.expect, texts))
    elif got:
        lat = (got[0][0] - t_send) * 1000.0
        log("latencia de la primera respuesta (host, incluye USB/VCOM): %.1f ms" % lat)
    log("RESULTADO send-hex: %s" % verdict(ok))
    return 0 if ok else 1


# --------------------------------------------------------------------------
# listen <s>: captura pasiva (HIL-01 tras un reset, observacion general)
# --------------------------------------------------------------------------
def cmd_listen(con, log, args):
    got = []
    t_exec_start = None
    t_exec_end = None
    if args.exec_cmd:
        # Ejecuta un comando (p. ej. J-Link con r/g/q) con el puerto ya abierto, para
        # medir el arranque desde el final del reset. Las lineas se siguen recogiendo.
        t_a = t_exec_start = now()
        log("[%10.6f] exec: %s" % (con.rel(t_a), args.exec_cmd))
        proc = subprocess.Popen(args.exec_cmd, shell=True, stdout=subprocess.DEVNULL,
                                stderr=subprocess.DEVNULL)
        while proc.poll() is None:
            got.extend(con.poll())
        t_exec_end = now()
        log("[%10.6f] exec terminado (rc=%d, %.1f ms)"
            % (con.rel(t_exec_end), proc.returncode, (t_exec_end - t_a) * 1000.0))
    got.extend(con.listen(args.seconds))
    if args.expect_boot:
        texts = [x[1] for x in got]
        banner = [i for i, s in enumerate(texts) if s.startswith("casa_inteligente v")]
        ok = bool(banner) and banner[0] + 1 < len(texts) and texts[banner[0] + 1] == "ready"
        if ok:
            t_b = got[banner[0]][0]
            log("banner '%s' y 'ready' recibidos (ready %.1f ms tras el banner)"
                % (texts[banner[0]], (got[banner[0] + 1][0] - t_b) * 1000.0))
            if t_exec_end is not None:
                t_r = got[banner[0] + 1][0]
                hi = t_r - t_exec_start
                lo = t_r - t_exec_end
                log("reset -> 'ready': entre %.1f ms (desde el fin del comando) y %.1f ms"
                    " (desde su inicio, cota superior conservadora); limite REQ-001-01: 3000 ms"
                    % (lo * 1000.0, hi * 1000.0))
                ok = ok and hi <= 3.0
        log("RESULTADO arranque (banner + ready): %s" % verdict(ok))
        return 0 if ok else 1
    return 0


def main(argv=None):
    p = argparse.ArgumentParser(description="Consola HIL de casa_inteligente (DES-001, T3.4)")
    p.add_argument("--port", default="COM6")
    p.add_argument("--baud", type=int, default=115200)
    p.add_argument("--log", help="archivo donde se anade la salida (ASCII)")
    sub = p.add_subparsers(dest="cmd")

    w = sub.add_parser("window", help="HIL-03: ocupado <hab> y medida de la ventana de 30 s")
    w.add_argument("room", choices=["cocina", "sala", "comedor"])
    w.add_argument("--hold", type=float, default=5.0,
                   help="segundos de escucha tras listo (LED mantenido, REQ-001-06)")

    pa = sub.add_parser("paste", help="HIL-06: n bytes 'a' + CR en una sola escritura")
    pa.add_argument("n", type=int)
    pa.add_argument("--open", choices=["cocina", "sala", "comedor"],
                    help="abre antes una ventana con 'ocupado <hab>' y pega tras 'cuenta 2'")
    pa.add_argument("--in-window", action="store_true",
                    help="la ventana ya esta abierta: exige exactamente 1 'Error bloque inminente'")
    pa.add_argument("--after-listo", help="comando a enviar tras 'listo' (p. ej. 'ocupado sala')")
    pa.add_argument("--free-after", action="store_true", help="envia 'free' al final")
    pa.add_argument("--listen", type=float, default=1.5)

    sh = sub.add_parser("send-hex", help="envia bytes en hexadecimal y muestra las respuestas")
    sh.add_argument("hex", help='p. ej. "6f 63 75 70 61 64 6f 20 73 c3 a1 6c 61 0d"')
    sh.add_argument("--expect", action="append",
                    help="linea esperada (repetible, en orden; lista exacta)")
    sh.add_argument("--listen", type=float, default=0.8)
    sh.add_argument("--no-drain", action="store_true")
    sh.add_argument("--expect-none", action="store_true",
                    help="exige que no llegue ninguna linea (p. ej. linea vacia)")
    sh.add_argument("--ignore-cuenta", action="store_true",
                    help="excluye 'cuenta N' y 'listo' de la comparacion con --expect")

    li = sub.add_parser("listen", help="escucha pasiva durante <s> segundos")
    li.add_argument("seconds", type=float)
    li.add_argument("--expect-boot", action="store_true",
                    help="exige 'casa_inteligente v...' seguido de 'ready'")
    li.add_argument("--exec", dest="exec_cmd",
                    help="comando a ejecutar con el puerto abierto (p. ej. reset por J-Link)")

    args = p.parse_args(argv)
    if not args.cmd:
        p.print_help()
        return 2
    if serial is None:
        sys.stderr.write("ERROR: falta pyserial. Instala con: python -m pip install pyserial\n")
        return 2

    log = Log(args.log)
    cmdline = " ".join(sys.argv[1:] if argv is None else argv)
    if args.log:  # sin rutas absolutas del equipo en la evidencia (CI-04)
        cmdline = cmdline.replace(args.log, os.path.basename(args.log))
    log("# hil_console.py %s  port=%s baud=%d  host=%s" % (
        cmdline, args.port, args.baud,
        time.strftime("%Y-%m-%d %H:%M:%S")))
    log("# reloj: %s" % CLOCK_NAME)
    try:
        con = Console(args.port, args.baud, log)
    except Exception as e:  # serial.SerialException y similares
        log("ERROR de entorno al abrir %s: %s" % (args.port, e))
        log.close()
        return 2
    try:
        handler = {"window": cmd_window, "paste": cmd_paste,
                   "send-hex": cmd_send_hex, "listen": cmd_listen}[args.cmd]
        return handler(con, log, args)
    finally:
        con.close()
        log.close()


if __name__ == "__main__":
    sys.exit(main())
