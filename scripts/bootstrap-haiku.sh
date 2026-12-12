#!/bin/sh
# Check the Haiku build prerequisites.
#
# This script never installs packages and never writes outside the project.
# It reports what is missing and how to proceed manually.
set -eu

root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$root"

fail=0

say() { printf '%s\n' "$*"; }

say "HaikuRime prerequisite check"
say "project: $root"
say ""

case "$(uname -s)" in
	Haiku) say "OS: $(uname -a)" ;;
	*) say "OS: $(uname -a) (target is Haiku; native tests will be skipped)"; fail=1 ;;
esac

for tool in c++ make python3; do
	if command -v "$tool" >/dev/null 2>&1; then
		say "ok   $tool: $(command -v "$tool")"
	else
		say "MISS $tool"
		fail=1
	fi
done

if command -v cmake >/dev/null 2>&1; then
	say "ok   cmake: $(cmake --version | head -n 1)"
else
	say "MISS cmake (canonical build; the checked-in Makefile works without it)"
fi

if command -v haikuporter >/dev/null 2>&1; then
	say "ok   haikuporter: $(command -v haikuporter)"
else
	say "MISS haikuporter (needed only for HPKG packaging)"
fi

say ""
say "Package availability was last observed with (read-only):"
say "  pkgman search cmake boost leveldb marisa opencc yaml-cpp lua glog gflags gtest xorgproto"
say "No packages were installed by this script."

if [ "$fail" -ne 0 ]; then
	say ""
	say "Result: required native tools are missing."
	exit 1
fi

say ""
say "Result: native core can be built with 'make test' here."
