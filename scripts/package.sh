#!/bin/sh
# Build the HPKG set.
#
# There is no recipe yet and haikuporter is not installed. This script is a
# guard: it explains what is missing instead of producing an unverified or
# unlicensed package.
set -eu

root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$root"

if ! command -v haikuporter >/dev/null 2>&1; then
	echo "haikuporter is not installed; cannot build an HPKG here." >&2
	echo "Recipes under ports/ are not present yet (librime, lua plugin," >&2
	echo "schema data and frontend still need to be written and audited)." >&2
	exit 2
fi

if [ ! -d ports ]; then
	echo "ports/ is missing; no recipes to build." >&2
	exit 2
fi

echo "recipes present but this script has not been validated on a clean VM." >&2
echo "Refusing to claim a package build." >&2
exit 2
