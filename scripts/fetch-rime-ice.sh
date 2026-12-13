#!/bin/sh
# Fetch the pinned rime-ice data snapshot for local deployment tests.
# Data is build-only; redistribution requires a separate license audit.
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$root"

rime_ice_commit=31ab2d1b4d0b12e94ec7346d9994998c4b02ff25
dest=build/data/rime-ice

if [ ! -d "$dest/.git" ]; then
	git clone --depth 1 https://github.com/iDvel/rime-ice.git "$dest"
fi
git -C "$dest" fetch --depth 1 origin "$rime_ice_commit"
git -C "$dest" checkout --detach "$rime_ice_commit"
echo "rime-ice data at $dest ($rime_ice_commit)"
