#!/usr/bin/env bash
# Comprueba que cada requisito verificable en unit tests tiene al menos un test etiquetado.
#
# Lista esperada: REQ-001-02 .. REQ-001-10. Origen: DES-001 (hito H2 y nota O-4):
# "cada REQ-001-02..10 con al menos un unit test" (filas UT de la matriz de trazabilidad).
# REQ-001-01 (extra en test_rooms.c), REQ-001-11 y REQ-001-12 no se exigen aquí.
# Cambia REQ_FIRST/REQ_LAST si el DES cambia ese rango.
#
# Una etiqueta es la definición de una función C test_REQ_001_NN_*  en tests/*.c
# (nombre de REQ-001-NN con guiones bajos). Una mención en un comentario no cuenta.
#
# Uso: scripts/check_req_tags.sh [directorio_de_tests]   (por defecto: <repo>/tests)
set -euo pipefail

REQ_FIRST=2
REQ_LAST=10

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
tests_dir="${1:-$root/tests}"

shopt -s nullglob
files=("$tests_dir"/*.c)
if [ "${#files[@]}" -eq 0 ]; then
  echo "ERROR: no hay archivos .c en $tests_dir" >&2
  exit 1
fi

missing=0
for ((n = REQ_FIRST; n <= REQ_LAST; n++)); do
  id="$(printf '%02d' "$n")"
  if grep -E -q "^[[:space:]]*(static[[:space:]]+)?void[[:space:]]+test_REQ_001_${id}(_[A-Za-z0-9_]*)?[[:space:]]*\(" "${files[@]}"; then
    echo "OK    REQ-001-$id"
  else
    echo "FALTA REQ-001-$id: ninguna función test_REQ_001_${id}_* en $tests_dir/*.c" >&2
    missing=1
  fi
done

if [ "$missing" -ne 0 ]; then
  echo "ERROR: hay requisitos sin test etiquetado (REQ-001-12)" >&2
  exit 1
fi
echo "Todos los REQ-001-$(printf '%02d' "$REQ_FIRST")..$(printf '%02d' "$REQ_LAST") tienen test etiquetado"
