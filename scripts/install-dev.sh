#!/bin/sh
# Stage a development install inside the project.
#
# By default this only writes build/stage/ and a manifest. It does NOT
# touch the running input_server or any system/user directory.
#
# Usage:
#   scripts/install-dev.sh              # stage only (safe)
#   HAR_ALLOW_SYSTEM_WRITE=1 \
#     scripts/install-dev.sh --user     # copy the add-on to the user
#                                       # non-packaged add-on directory
#
# The --user mode is UNVERIFIED: the add-on has never been loaded by
# input_server, and the engine service discovery is not complete. Use only
# on a disposable VM with a tested recovery path.
set -eu

root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$root"

mode=stage
if [ "${1:-}" = "--user" ]; then
	mode=user
fi

addon=build/RimeMethod.so
engine=build/rime_engine
[ -f "$addon" ] || { echo "missing $addon; run make test first" >&2; exit 1; }
[ -f "$engine" ] || { echo "missing $engine; run make test first" >&2; exit 1; }

if [ "$mode" = "stage" ]; then
	stage=build/stage
	rm -rf "$stage"
	mkdir -p "$stage/add-ons/input_server/methods" "$stage/servers"
	cp "$addon" "$stage/add-ons/input_server/methods/RimeMethod.so"
	cp "$engine" "$stage/servers/rime_engine"
	{
		echo "# files staged by scripts/install-dev.sh"
		echo "add-ons/input_server/methods/RimeMethod.so"
		echo "servers/rime_engine"
	} > "$stage/MANIFEST"
	echo "staged: $stage (nothing was installed)"
	exit 0
fi

if [ "${HAR_ALLOW_SYSTEM_WRITE:-0}" != "1" ]; then
	echo "refusing --user without HAR_ALLOW_SYSTEM_WRITE=1" >&2
	echo "this path is unverified; see docs/build.md" >&2
	exit 2
fi

addons=$(finddir B_USER_NONPACKAGED_ADDONS_DIRECTORY)
[ -n "$addons" ] || { echo "cannot resolve user add-ons directory" >&2; exit 1; }
dest="$addons/input_server/methods"
mkdir -p "$dest"
cp "$addon" "$dest/RimeMethod.so"
mkdir -p build/stage
{
	echo "# files installed by scripts/install-dev.sh --user"
	echo "$dest/RimeMethod.so"
} > build/stage/USER_MANIFEST
echo "installed add-on: $dest/RimeMethod.so"
echo "engine service was NOT installed; engine discovery is unverified."
echo "input_server must be restarted or the system rebooted by an operator."
