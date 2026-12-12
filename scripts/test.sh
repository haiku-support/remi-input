#!/bin/sh
# Run all tests that this machine can run and print a summary.
#
# Usage: scripts/test.sh [--record RUN_ID]
#   --record writes build/test.log and docs/evidence/<RUN_ID>/ inside the
#   project. No secrets or user input are collected.
set -eu

root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$root"

record=
if [ "${1:-}" = "--record" ]; then
	record=${2:?run id required}
fi

status=0

if command -v cmake >/dev/null 2>&1 && [ -f build/cmake/CTestTestfile.cmake ]; then
	ctest --test-dir build/cmake --output-on-failure || status=$?
else
	make test || status=$?
fi

if [ -n "$record" ]; then
	mkdir -p "docs/evidence/$record"
	{
		echo "run: $record"
		date -u '+date: %Y-%m-%dT%H:%M:%SZ'
		echo "test exit: $status"
	} > "docs/evidence/$record/summary.txt"
fi

exit "$status"
