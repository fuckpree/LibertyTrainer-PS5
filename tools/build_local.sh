#!/usr/bin/env bash
# Build the trainer against an already configured, local source tree.
# Does not download/install a game, copy game data, or upload anything.
set -euo pipefail
if [[ $# -ne 3 ]]; then
  echo "Usage: bash tools/build_local.sh <configured-checkout> <built-plume-sdk> <new-output-dir>" >&2
  exit 2
fi
here="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
checkout="$(realpath -e -- "$1")"
plume="$(realpath -e -- "$2")"
output="$(realpath -m -- "$3")"
jobs="${BUILD_JOBS:-2}"
[[ "$jobs" =~ ^[1-9][0-9]*$ ]] || { echo "Positive integer BUILD_JOBS required." >&2; exit 2; }
[[ -f "$checkout/out/ps5/build.ninja" && -f "$checkout/out/ps5/CMakeCache.txt" ]] ||
  { echo "Configure the existing PS5 checkout first (see upstream PS5 build guide)." >&2; exit 1; }
[[ -d "$plume/.deps/native/ps5-payload-sdk" ]] ||
  { echo "Built PS5 SDK not found in specified Plume directory." >&2; exit 1; }
[[ ! -e "$output" ]] || { echo "Choose a new output directory; refusing overwrite." >&2; exit 1; }
# This script deliberately reuses your existing configured compiler/toolchain.
python3 "$here/apply_current.py" "$checkout" --apply
cd -- "$checkout"
ninja -C out/ps5 -j "$jobs" gta4
PS5_LTO_JOBS="$jobs" bash ps5/tools/ps5_package.sh out/ps5 "$plume"
src="$checkout/out/ps5/ps5-app/PPSA94004/eboot.bin"
[[ -s "$src" ]] || { echo "Expected eboot.bin not produced." >&2; exit 1; }
mkdir -p -- "$(dirname -- "$output")"
mkdir -- "$output"
cp -- "$src" "$output/eboot.bin"
(cd "$output" && sha256sum eboot.bin > SHA256SUMS.txt)
echo "Local executable only: $output/eboot.bin"
echo "Keep game files and built executable private; do not publish them."
