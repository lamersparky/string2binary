#!/usr/bin/env bash
set -euo pipefail

SOURCE_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
DEST="${STRING2BINARY_DEST:-/home/delta/gut/string2binary}"
PARENT="$(dirname -- "$DEST")"
STAGE=""

cleanup() {
    if [[ -n "$STAGE" && -d "$STAGE" ]]; then
        rm -rf -- "$STAGE"
    fi
}
trap cleanup EXIT
trap 'exit 130' INT
trap 'exit 143' TERM

if [[ -e "$DEST" || -L "$DEST" ]]; then
    printf 'Refusing to install: destination already exists: %s\n' "$DEST" >&2
    printf 'No destination files were changed. Inspect the existing directory before proceeding.\n' >&2
    exit 1
fi

mkdir -p -- "$PARENT"
STAGE="$(mktemp -d "$PARENT/.string2binary-install.XXXXXX")"
cp -a -- "$SOURCE_DIR/." "$STAGE/"
make -C "$STAGE"

# Recheck immediately before publishing. -n prevents clobbering a raced-in path.
if [[ -e "$DEST" || -L "$DEST" ]]; then
    printf 'Refusing to publish: destination appeared during installation: %s\n' "$DEST" >&2
    exit 1
fi
mv -T -n -- "$STAGE" "$DEST"
if [[ -d "$STAGE" ]]; then
    printf 'Installation was not published because the destination already exists.\n' >&2
    exit 1
fi

printf '\nInstalled string2binary at %s\n' "$DEST"
printf 'Run: %s/build/string2binary --help\n' "$DEST"
