#!/usr/bin/env bash
# Escribe el archivo VERSION a partir de una versión semver.
#   scripts/set-version.sh 1.2.3          -> 1.2.3
#   scripts/set-version.sh 1.3.0-dev.4    -> 1.3.0-dev.4
# CMake lee VERSION y la graba en el firmware (g_fw_version).
set -euo pipefail

VERSION="${1:?uso: set-version.sh <semver>}"
VERSION="${VERSION#v}"
VERSION="${VERSION%%+*}"            # descarta metadata de build (+...)

if ! [[ "$VERSION" =~ ^[0-9]+\.[0-9]+\.[0-9]+(-[0-9A-Za-z.-]+)?$ ]]; then
  echo "Versión semver inválida: $VERSION" >&2
  exit 1
fi

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
echo "$VERSION" > "$ROOT/VERSION"
echo "VERSION -> $VERSION"
