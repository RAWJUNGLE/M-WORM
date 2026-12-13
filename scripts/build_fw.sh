#!/bin/sh
# M-WORM: обе прошивки одной командой — scripts/build_fw.sh
#   m-worm.fwsc      без зеркала экрана (FM1B_MIRROR=0), с COMB-фильтром (WORM_COMB)
#   m-worm_MRR.fwsc  с зеркалом экрана (FM1B_MIRROR=1), без COMB (пул занят зеркалом)
# Нужно: python3 с Pillow ($PYTHON), colima+docker на macOS, SDK и тулчейн ниже.
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
SDK="${AC79_SDK:-$HOME/fw-AC79_AIoT_SDK}"
TC="${JIELI_TOOLCHAIN:-/Users/rawjungle/Desktop/M-WORM/.toolchain/toolchains/jieli-linux-toolchains-20260730.1}"
PY="${PYTHON:-python3}"
[ -d "$SDK" ] || { echo "build_fw: SDK не найден: $SDK (задай AC79_SDK)" >&2; exit 1; }
[ -d "$TC" ] || { echo "build_fw: тулчейн не найден: $TC (задай JIELI_TOOLCHAIN)" >&2; exit 1; }
cd "$ROOT/src/fm1-base"

build_variant() {  # $1 = FM1B_MIRROR (0/1), $2 = FM1B_POOL_SPARE, $3 = имя файла в корне репозитория
  echo "=== build_fw: mirror=$1 -> $3"
  if ! FM1B_MIRROR=$1 FM1B_POOL_SPARE=$2 JIELI_TOOLCHAIN="$TC" "$PY" tools/build.py mworm --sdk "$SDK" > /tmp/build_fw.log 2>&1; then
    grep -E "FAIL|error|Error|cannot" /tmp/build_fw.log | head -20
    echo "build_fw: сборка $3 провалена — старый файл не трогаю" >&2; exit 1
  fi
  grep -E "^  ok|package" /tmp/build_fw.log || true
  cp mworm/build/m-worm.fwsc "$ROOT/$3"
  echo "== $3: $(shasum -a 256 "$ROOT/$3" | cut -c1-16)…"
}

# FM1B_POOL_SPARE: минимальный запас пула, который build.py требует оставить (платформенный рубильник).
# Зеркало тратит запас почти в ноль, COMB-кольца — тоже заметно; фактический запас виден в логе сборки.
build_variant 0 3500 m-worm.fwsc
build_variant 1 440 m-worm_MRR.fwsc
echo "build_fw: готово — m-worm.fwsc (COMB, без зеркала), m-worm_MRR.fwsc (зеркало, без COMB)"
