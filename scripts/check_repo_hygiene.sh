#!/usr/bin/env bash
# Chequeos de higiene del repo (CI-04, CI-05 y CI-06 de DES-001).
#
#   scripts/check_repo_hygiene.sh [archivo.elf ...]
#
# CI-04 (autocontención, NFR-001-8): ningún archivo versionado fuera de docs/
#       referencia rutas de otros repos (D:\MCU, frdm_mcxn947_baremetal...).
# CI-05 (REQ-001-08, sin touch): sin fsl_tsi* en el árbol, sin "tsi" en
#       src/, board/ y CMakeLists.txt, y sin símbolos *tsi* en los ELF dados.
#       Los símbolos *_IRQHandler quedan excluidos de la revisión de nm: el
#       startup de NXP (sin modificar) define TSI_*_IRQHandler en la tabla de
#       vectores.
# CI-06 (NFR-001-6, solo SysTick): sin EnableIRQ (incluye NVIC_EnableIRQ) ni
#       TransferCreateHandle en src/ y board/.
set -uo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"

fail=0
err() { echo "ERROR: $*" >&2; fail=1; }

git rev-parse --is-inside-work-tree >/dev/null 2>&1 || { echo "Debe ejecutarse dentro del repo git" >&2; exit 2; }

# --- CI-04 -----------------------------------------------------------------
# docs/ y este script quedan fuera: los documentos citan el repo de referencia.
pattern='[A-Za-z]:[\\/]+MCU|frdm_mcxn947_baremetal|TestMCXN947_Zephyr_LED'
hits="$(git grep -n -I -i -E "$pattern" -- . ':!docs' ':!scripts/check_repo_hygiene.sh' || true)"
if [ -n "$hits" ]; then
  err "CI-04: rutas o nombres de otros repos en archivos versionados:"
  echo "$hits" >&2
else
  echo "CI-04 OK: sin rutas externas"
fi

# --- CI-05 -----------------------------------------------------------------
tsi_files="$(git ls-files | grep -i -E '(^|/)fsl_tsi[^/]*$' || true)"
if [ -n "$tsi_files" ]; then
  err "CI-05: archivos fsl_tsi* en el árbol:"
  echo "$tsi_files" >&2
else
  echo "CI-05 OK: sin fsl_tsi* en el árbol"
fi

tsi_src="$(git grep -n -I -i 'tsi' -- src board CMakeLists.txt || true)"
if [ -n "$tsi_src" ]; then
  err "CI-05: 'tsi' en src/, board/ o CMakeLists.txt:"
  echo "$tsi_src" >&2
else
  echo "CI-05 OK: sin 'tsi' en src/, board/ ni CMakeLists.txt"
fi

# --- CI-06 -----------------------------------------------------------------
irq_hits="$(git grep -n -I -E 'EnableIRQ|TransferCreateHandle' -- src board || true)"
if [ -n "$irq_hits" ]; then
  err "CI-06: EnableIRQ/TransferCreateHandle en src/ o board/ (la única IRQ es SysTick):"
  echo "$irq_hits" >&2
else
  echo "CI-06 OK: sin EnableIRQ ni TransferCreateHandle en src/ ni board/"
fi

NM="${NM:-arm-none-eabi-nm}"
for elf in "$@"; do
  if [ ! -f "$elf" ]; then
    err "CI-05: no existe el ELF $elf"
    continue
  fi
  if ! syms="$("$NM" "$elf" 2>&1)"; then
    err "CI-05: falló $NM sobre $elf: $syms"
    continue
  fi
  # Nombre del símbolo = último campo; se descartan los *_IRQHandler.
  bad="$(printf '%s\n' "$syms" | awk 'NF>=3 {print $NF}' | grep -i 'tsi' | grep -v -E '_IRQHandler$' || true)"
  if [ -n "$bad" ]; then
    err "CI-05: símbolos *tsi* en $elf:"
    echo "$bad" >&2
  else
    echo "CI-05 OK: sin símbolos *tsi* en $elf"
  fi
done

if [ "$fail" -ne 0 ]; then
  echo "Higiene del repo: FALLÓ" >&2
  exit 1
fi
echo "Higiene del repo: OK"
