#!/usr/bin/env bash
# Builds the mod and copies it into PengVIn's mods folder. --build-only skips the copy.
set -euo pipefail
cd "$(dirname "$0")"
cargo build --release --locked
[[ ${1:-} == --build-only ]] && exit
d=${XDG_DATA_HOME:-$HOME/.local/share}/PengVIn/mods/explosion-illumination
mkdir -p "$d"
cp mod.toml icon.svg README.md "$d/"
cp target/release/libexplosion_illumination.so "$d/.new" && mv "$d/.new" "$d/libexplosion_illumination.so"
echo "installed in $d"
