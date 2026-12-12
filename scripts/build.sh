#!/bin/sh
# Build HaikuRime inside the project tree.
#
# Usage: scripts/build.sh [auto|cmake|make]
#   auto  use cmake when installed, otherwise the checked-in Makefile
#
# No installation and no writes outside the project directory.
set -eu

root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$root"

mode=${1:-auto}
jobs=${JOBS:-2}

if [ "$mode" = "auto" ]; then
	if command -v cmake >/dev/null 2>&1; then
		mode=cmake
	else
		mode=make
	fi
fi

case "$mode" in
	cmake)
		mkdir -p build/cmake
		cmake -S . -B build/cmake -DCMAKE_BUILD_TYPE=RelWithDebInfo
		cmake --build build/cmake --parallel "$jobs"
		;;
	make)
		make -j "$jobs"
		;;
	*)
		echo "unknown build mode: $mode" >&2
		exit 2
		;;
esac
