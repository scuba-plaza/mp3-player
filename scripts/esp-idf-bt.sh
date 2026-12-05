#!/usr/bin/env bash
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
revision="$(sed -n '/^ *espIdfRevision = "\([0-9a-f]\{40\}\)";$/{s//\1/p;q;}' "$root/flake.nix")"
remote=https://github.com/espressif/esp-idf
scratch=""

if [ -z "$revision" ]; then
    echo "esp-idf-bt.sh: espIdfRevision not found in flake.nix" >&2
    exit 1
fi

cleanup() {
    if [ -n "$scratch" ]; then
        rm -rf "$scratch"
    fi
}
trap cleanup EXIT

retry() {
    local attempt=1
    while [ "$attempt" -le 3 ]; do
        if "$@"; then
            return 0
        fi
        if [ "$attempt" -lt 3 ]; then
            sleep $((attempt * 5))
        fi
        attempt=$((attempt + 1))
    done
    return 1
}

is_checkout() {
    local dir=$1 origin
    if [ "$(git -C "$dir" rev-parse --show-toplevel 2>/dev/null)" != "$(cd "$dir" && pwd -P)" ]; then
        return 1
    fi
    origin="$(git -C "$dir" remote get-url origin 2>/dev/null || true)"
    [ "${origin%.git}" = "$remote" ]
}

is_intact() {
    local dir=$1
    [ -d "$dir/components/bt" ] &&
        [ "$(git -C "$dir" rev-parse HEAD 2>/dev/null)" = "$revision" ] &&
        [ -z "$(git -C "$dir" status --porcelain 2>/dev/null)" ]
}

populate() {
    local dir=$1
    git -C "$dir" sparse-checkout set components/bt
    retry git -C "$dir" fetch -q --depth 1 --filter=blob:none origin "$revision"
    git -C "$dir" checkout -q --force FETCH_HEAD
}

fetch() {
    local dir=$1 parent
    if [ -e "$dir" ] && [ ! -d "$dir" ]; then
        echo "esp-idf-bt.sh: $dir exists and is not a directory" >&2
        return 1
    fi
    if [ -d "$dir" ] && [ -n "$(ls -A "$dir")" ]; then
        if ! is_checkout "$dir"; then
            echo "esp-idf-bt.sh: $dir is not empty and is not a checkout of $remote" >&2
            return 1
        fi
        if is_intact "$dir"; then
            return 0
        fi
        populate "$dir"
    else
        parent="$(dirname "$dir")"
        mkdir -p "$parent"
        scratch="$(mktemp -d "$parent/.esp-idf-bt.XXXXXX")"
        git init -q "$scratch"
        git -C "$scratch" remote add origin "$remote"
        populate "$scratch"
        chmod 755 "$scratch"
        if [ -d "$dir" ]; then
            rmdir "$dir"
        fi
        mv "$scratch" "$dir"
        scratch=""
    fi
    if ! is_intact "$dir"; then
        echo "esp-idf-bt.sh: $dir is not a clean checkout of $revision after fetching" >&2
        return 1
    fi
}

usage() {
    echo "usage: esp-idf-bt.sh revision | fetch DIR | env DIR" >&2
    exit 2
}

case "${1:-}" in
revision)
    echo "$revision"
    ;;
fetch)
    if [ -z "${2:-}" ]; then
        usage
    fi
    fetch "$2"
    ;;
env)
    if [ -z "${2:-}" ]; then
        usage
    fi
    echo "ESP_IDF_BT=$2/components/bt"
    echo "ESP_IDF_REV=$revision"
    ;;
*)
    usage
    ;;
esac
