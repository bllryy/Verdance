#!/bin/sh
# Run the local Rosetta benchmark against a fresh Release build of Verdance.CLI.
# Results stay on this machine: --upload is deliberately never passed.
# Usage: scripts/rosetta.sh [correct|hostile|recovery|malformed] [--quick|--resume|--gallery ...]
set -eu
root=$(cd "$(dirname "$0")/.." && pwd)
rosetta=${ROSETTA_DIR:-$root/../rosetta}
tier=${1:-correct}
[ $# -eq 0 ] || shift
for arg; do
	case $arg in
	--up*) echo "refusing $arg: results must stay local" >&2; exit 2 ;;
	esac
done

cmake --build "$root/cmake-build-release" --target Verdance.CLI -j"$(nproc)"
cargo build --release --manifest-path "$rosetta/Cargo.toml"

out=$root/cmake-build-release/rosetta-results
mkdir -p "$out"
cd "$rosetta"
./target/release/rosetta bench --tier "$tier" \
	--decompiler "verdance=$root/cmake-build-release/Verdance.CLI --vanilla-file {} -o /dev/stdout" \
	--version "verdance=$(git -C "$root" describe --always --dirty)" \
	--out "$out" "$@"
