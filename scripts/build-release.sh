#!/usr/bin/env bash
# Compila el firmware (preset release) con la versión indicada y deja los
# binarios en dist/. Lo llama semantic-release (paso "prepare") con
# ${nextRelease.version}.
set -euo pipefail

VERSION="${1:?uso: build-release.sh <semver>}"
NAME="casa_inteligente"

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"

bash scripts/set-version.sh "$VERSION"
cmake --preset release --fresh
cmake --build --preset release

rm -rf dist
mkdir -p dist
for ext in elf bin hex map; do
  cp "build/release/${NAME}.${ext}" "dist/${NAME}-v${VERSION}.${ext}"
done
ls -l dist
