#!/usr/bin/env bash
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
revision="$(sed -n 's/^ *espIdfRevision = "\([0-9a-f]\{40\}\)";$/\1/p' "$root/flake.nix")"

if [ -z "$revision" ]; then
    echo "esp-idf-bt.sh: espIdfRevision not found in flake.nix" >&2
    exit 1
fi

fetch() {
    local dir=$1
    if [ -d "$dir/components/bt" ] && [ "$(git -C "$dir" rev-parse HEAD 2>/dev/null)" = "$revision" ]; then
        return 0
    fi
    rm -rf "$dir"
    git init -q "$dir"
    git -C "$dir" remote add origin https://github.com/espressif/esp-idf
    git -C "$dir" sparse-checkout set components/bt
    git -C "$dir" fetch -q --depth 1 --filter=blob:none origin "$revision"
    git -C "$dir" checkout -q FETCH_HEAD
}

case "${1:-}" in
revision)
    echo "$revision"
    ;;
fetch)
    fetch "${2:?usage: esp-idf-bt.sh fetch DIR}"
    ;;
env)
    dir="${2:?usage: esp-idf-bt.sh env DIR}"
    echo "ESP_IDF_BT=$dir/components/bt"
    echo "ESP_IDF_REV=$revision"
    ;;
*)
    echo "usage: esp-idf-bt.sh revision | fetch DIR | env DIR" >&2
    exit 2
    ;;
esac
