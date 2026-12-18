# Ayudas para las suites Robot de este repo. Se cargan en el monitor de Renode con
#   Execute Command    include @${CURDIR}${/}sim_helpers.py
# despues de "Crear Placa" (una vez por test: cada test crea una maquina nueva).
#
# - Registro de eventos de los LEDs: cada cambio de estado de led_red, led_green y
#   led_blue se anota en orden exacto (es el orden en que el firmware escribe los
#   pines), con la marca de tiempo virtual de la maquina. Sirve para comprobar que
#   "en ningun instante hay dos LEDs encendidos" (REQ-001-03) y que un LED no
#   parpadea, cosas que un muestreo periodico no puede garantizar.
# - send_hex: escribe bytes exactos en la RX del LPUART4 (UTF-8, Latin-1, \r, \n).
#
# Fuente en ASCII puro a proposito.
import System
from Antmicro.Renode.Core import EmulationManager

_m = EmulationManager.Instance.CurrentEmulation.Machines[0]
_LEDS = (('R', 'sysbus.gpio0.led_red'), ('G', 'sysbus.gpio0.led_green'), ('B', 'sysbus.gpio1.led_blue'))
led_ev = []
_marks = {}


def _now():
    return _m.ElapsedVirtualTime.TimeElapsed.TotalSeconds


def _make(name):
    def handler(led, state):
        led_ev.append((_now(), name, bool(state)))
    return handler


for _n, _p in _LEDS:
    _m[_p].StateChanged += _make(_n)


def led_mark():
    """Imprime un indice de marca y guarda el estado actual de los tres LEDs."""
    idx = len(led_ev)
    _marks[idx] = dict((n, bool(_m[p].State)) for n, p in _LEDS)
    print(idx)


def led_changes(idx):
    """Desde la marca idx imprime 'cambios|max_encendidos|secuencia'.

    cambios: transiciones reales (un evento con el mismo estado no cuenta).
    max_encendidos: maximo de LEDs encendidos a la vez en cualquier instante,
    incluido el estado de la marca.
    """
    st = dict(_marks[idx])
    mx = sum(1 for v in st.values() if v)
    chg = 0
    seq = []
    for t, n, s in led_ev[idx:]:
        if st[n] == s:
            continue
        st[n] = s
        chg += 1
        mx = max(mx, sum(1 for v in st.values() if v))
        seq.append('%s%s@%.6f' % (n, '+' if s else '-', t))
    print('%d|%d|%s' % (chg, mx, ' '.join(seq) or '-'))


def send_hex(h):
    """Escribe en la RX del LPUART4 los bytes dados en hexadecimal ('6f 63 0d')."""
    u = _m['sysbus.lpuart4']
    for b in bytearray.fromhex(h):
        u.WriteChar(System.Byte(b))
