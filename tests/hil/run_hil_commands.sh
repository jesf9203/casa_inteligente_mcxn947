#!/usr/bin/env bash
# run_hil_commands.sh - parte automatica de HIL-02, HIL-05, HIL-07 y bloqueo
# (REQ-001-02, -05, -07, -09, -10) por consola. ASCII puro: los bytes no ASCII
# van en hexadecimal (regla RK-10 del DES-001).
#
# Uso (Git Bash, placa recien arrancada o en reposo SIN ocupacion):
#   PY=python PORT=COM6 tests/hil/run_hil_commands.sh
# Requiere Python 3 + pyserial (python -m pip install pyserial).
# Escribe los logs en tests/hil/results/. Codigo de salida = numero de fallos.
set -u
HERE="$(cd "$(dirname "$0")" && pwd)"
PY="${PY:-python}"
PORT="${PORT:-COM6}"
OUT="${OUT:-$HERE/results}"
mkdir -p "$OUT"
FAILS=0

hx() {  # hx <log> <hex> [opciones de send-hex...]
    local log="$1"; shift
    local hex="$1"; shift
    "$PY" "$HERE/hil_console.py" --port "$PORT" --log "$OUT/$log" send-hex "$hex" "$@" \
        || FAILS=$((FAILS + 1))
}

OCU_COCINA="6f 63 75 70 61 64 6f 20 63 6f 63 69 6e 61 0d"      # ocupado cocina\r
OCU_SALA="6f 63 75 70 61 64 6f 20 73 61 6c 61 0d"              # ocupado sala\r
OCU_COMEDOR="6f 63 75 70 61 64 6f 20 63 6f 6d 65 64 6f 72 0d"  # ocupado comedor\r
FREE="66 72 65 65 0d"                                          # free\r
FREE_COCINA="66 72 65 65 20 63 6f 63 69 6e 61 0d"              # free cocina\r

# --- HIL-05 (a): free sin ocupacion --------------------------------------
hx HIL-05_free.log "$FREE" --expect "err sin ocupacion"

# --- REQ-001-02 / REQ-001-07: errores en reposo --------------------------
hx HIL-02_comandos.log "6f 63 75 70 61 64 6f 0d" --expect "err uso: ocupado <cocina|sala|comedor>"
hx HIL-02_comandos.log "6f 63 75 70 61 64 6f 20 63 6f 63 69 6e 61 20 73 61 6c 61 0d" \
    --expect "err uso: ocupado <cocina|sala|comedor>"                     # ocupado cocina sala
hx HIL-02_comandos.log "6f 63 75 70 61 64 6f 20 67 61 72 61 6a 65 0d" \
    --expect "err habitacion desconocida: garaje"                         # ocupado garaje
hx HIL-02_comandos.log "6c 65 64 20 72 20 31 0d" --expect "err comando desconocido: led"
hx HIL-02_comandos.log "0d" --expect-none                                 # linea vacia

# --- HIL-02: las tres habitaciones (el color lo observa la persona) ------
hx HIL-02_comandos.log "$OCU_COCINA"  --expect "ok cocina"  --listen 0.5
hx HIL-02_comandos.log "$FREE"        --expect "Liberado" --ignore-cuenta
hx HIL-02_comandos.log "$OCU_SALA"    --expect "ok sala"    --listen 0.5
hx HIL-02_comandos.log "$FREE"        --expect "Liberado" --ignore-cuenta
hx HIL-02_comandos.log "$OCU_COMEDOR" --expect "ok comedor" --listen 0.5
# bloqueo (REQ-001-05): 5 comandos seguidos en una sola escritura
#   ocupado sala\r led r 1\r free cocina\r OCUPADO   Sala  \r hola\r
hx HIL-02_comandos.log "6f 63 75 70 61 64 6f 20 73 61 6c 61 0d 6c 65 64 20 72 20 31 0d 66 72 65 65 20 63 6f 63 69 6e 61 0d 4f 43 55 50 41 44 4f 20 20 20 53 61 6c 61 20 20 0d 68 6f 6c 61 0d" \
    --ignore-cuenta --listen 1.0 \
    --expect "Error bloque inminente" --expect "Error bloque inminente" \
    --expect "Error bloque inminente" --expect "Error bloque inminente" \
    --expect "Error bloque inminente"
hx HIL-02_comandos.log "$FREE" --expect "Liberado" --ignore-cuenta
# OCUPADO   Sala   (mayusculas y espacios, REQ-001-02)
hx HIL-02_comandos.log "4f 43 55 50 41 44 4f 20 20 20 53 61 6c 61 20 20 0d" --expect "ok sala" --listen 0.5
hx HIL-02_comandos.log "$FREE" --expect "Liberado" --ignore-cuenta

# --- HIL-07: tildes UTF-8 como bytes explicitos (REQ-001-10) -------------
hx HIL-07_tildes.log "6f 63 75 70 61 64 6f 20 73 c3 a1 6c 61 0d" --expect "ok sala" --listen 0.5
hx HIL-07_tildes.log "66 72 c3 a9 c3 a9 0d" --expect "Liberado" --ignore-cuenta      # fr\xc3\xa9\xc3\xa9
hx HIL-07_tildes.log "4f 63 75 70 c3 a1 64 6f 20 43 4f 4d c3 89 44 4f 52 0d" \
    --expect "ok comedor" --listen 0.5                                              # Ocup\xc3\xa1do COM\xc3\x89DOR
hx HIL-07_tildes.log "$FREE" --expect "Liberado" --ignore-cuenta
hx HIL-07_tildes.log "6f 63 75 70 61 64 6f 20 73 61 6c e1 0d" \
    --expect 'err habitacion desconocida: sal\xe1'                                  # Latin-1, no se normaliza

# --- HIL-05 (b): free con ocupacion en reposo y free cocina ---------------
hx HIL-05_free.log "$OCU_COMEDOR" --listen 31.5     # ventana completa hasta listo
hx HIL-05_free.log "$FREE_COCINA" --expect "err uso: free"
hx HIL-05_free.log "$FREE" --expect "Liberado"
hx HIL-05_free.log "$FREE" --expect "err sin ocupacion"

# --- HIL-05 (c): free en ventana en cuenta 12, sin mas cuenta en 35 s -----
hx HIL-05_free.log "$OCU_COCINA" --listen 12.3
hx HIL-05_free.log "$FREE" --no-drain --listen 35 --expect "Liberado"
hx HIL-05_free.log "$OCU_SALA" --listen 1.3 --expect "ok sala" --expect "cuenta 1"

# --- HIL-05 (d): free cocina en ventana -> Error bloque inminente ----------
hx HIL-05_free.log "$FREE_COCINA" --ignore-cuenta --expect "Error bloque inminente"
hx HIL-05_free.log "$FREE" --ignore-cuenta --expect "Liberado"

echo "run_hil_commands.sh: fallos = $FAILS"
exit "$FAILS"
