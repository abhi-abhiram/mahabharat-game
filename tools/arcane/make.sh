#!/bin/sh
# Builds the Arcane elephant. Stages can be rerun alone, for example: make.sh 1.0 4096 "paint join"
#   make.sh [voxel size] [texture size] [stages] [texture sets]
set -eu
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../.." && pwd)
work="$root/build/arcane"
out="$root/assets/models/arcane_elephant"
voxel=${1:-1.0} size=${2:-4096} stages=${3:-"sculpt bake paint join"} sets=${4:-"hide dress"}
mkdir -p "$work" "$out/textures"

# One texture set at a time: two 4K bakes together don't fit in 16 GB.
both() { for set in $sets; do "$1" "$set"; done; }

# Past this limit the build is killed instead of the desktop.
capped() {
  if command -v systemd-run >/dev/null; then
    systemd-run --user --scope -q -p MemoryMax=7G -p MemorySwapMax=0 "$@"
  else
    "$@"
  fi
}

bake() {
  capped blender -b --python-exit-code 1 -P "$here/finish.py" -- bake "$work/parts" "$work" "$1" "$size" >"$work/$1.log" 2>&1 ||
    { tail -20 "$work/$1.log"; return 1; }
  grep -E "^$1 " "$work/$1.log"
}

paint() {
  capped "$work/brush" "$work/$1" "$size"
  python3 "$here/pack.py" "$work/$1" "$size" "$out/textures/$1"
}

for stage in $stages; do
  began=$(date +%s)
  case $stage in
    sculpt) python3 "$here/build.py" "$work/parts" "$voxel" ;;
    bake) both bake ;;
    paint)
      c++ -std=c++23 -O3 -march=native -Wall -Wextra "$here/brush.cpp" -o "$work/brush"
      both paint ;;
    join) blender -b --python-exit-code 1 -P "$here/finish.py" -- join "$work" "$out" >"$work/join.log" 2>&1 ||
      { tail -20 "$work/join.log"; exit 1; } ;;
    *) echo "unknown stage: $stage" >&2; exit 2 ;;
  esac
  echo "$stage took $(($(date +%s) - began))s"
done
