#!/bin/sh
# Headless verification for the Rime adapter, engine CLI and unit tests.
#
# This script never starts/stops input_server or the live engine service.
# It creates fresh disposable Rime user directories so results do not depend
# on the developer's learning data.
#
# Usage: scripts/verify-headless.sh [--record RUN_ID]
set -u

root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$root"

run_id=${2:-$(date -u '+%Y%m%dT%H%M%SZ')}
out="build/verify/$run_id"
mkdir -p "$out"
status=0

section()
{
	printf '\n== %s ==\n' "$1" | tee -a "$out/summary.txt"
}

record_result()
{
	# name exit_code log
	printf '%s\t%s\t%s\n' "$1" "$2" "$3" >> "$out/results.tsv"
}

section "portable and Haiku protocol tests"
if timeout 60 ctest --test-dir build/cmake --output-on-failure >"$out/ctest.log" 2>&1; then
	rc=0
else
	rc=$?
	status=1
fi
record_result ctest "$rc" "$out/ctest.log"
cat "$out/ctest.log" | tail -8

section "luna_pinyin CLI"
luna_user=$(mktemp -d "$root/build/data/user-verify-luna.XXXXXX")
timeout 90 env RIME_KEYS='ni hao ' ./build/cmake/rime_smoke \
	build/data/rime-data "$luna_user" luna_pinyin \
	>"$out/rime-luna.log" 2>&1
rc=$?
if [ "$rc" -eq 0 ] && grep -q 'PASS:' "$out/rime-luna.log"; then
	result=pass
else
	result=fail
	status=1
fi
record_result luna_pinyin "$rc" "$out/rime-luna.log"
printf 'luna_pinyin: %s (rc=%s)\n' "$result" "$rc"
tail -4 "$out/rime-luna.log"
rm -rf "$luna_user"

section "rime_ice Lua date translator"
if [ -d build/data/rime-ice ] && [ -d build/data/user-ice ] \
		&& [ -x build/cmake/rime_smoke ]; then
	ice_user=$(mktemp -d "$root/build/data/user-verify-ice.XXXXXX")
	cp -R build/data/user-ice/. "$ice_user/"
	timeout 90 env RIME_KEYS='rq' ./build/cmake/rime_smoke \
		build/data/rime-ice "$ice_user" rime_ice \
		>"$out/rime-ice.log" 2>&1
	rc=$?
	if [ "$rc" -eq 0 ] && grep -q 'candidate 0: 2026-' "$out/rime-ice.log"; then
		result=pass
	else
		result=fail
		status=1
	fi
	record_result rime_ice_lua "$rc" "$out/rime-ice.log"
	printf 'rime_ice Lua: %s (rc=%s)\n' "$result" "$rc"
	tail -8 "$out/rime-ice.log"
	rm -rf "$ice_user"
else
	printf 'rime_ice Lua: not_run (data or binary missing)\n' | tee -a "$out/summary.txt"
	record_result rime_ice_lua not_run "$out/rime-ice.log"
fi

section "live engine handshake (optional)"
if [ -x build/cmake/engine_ping ] && timeout 10 build/cmake/engine_ping \
		>"$out/engine-ping.log" 2>&1; then
	rc=0
	printf 'engine_ping: pass\n'
else
	rc=$?
	printf 'engine_ping: not_running (rc=%s)\n' "$rc"
fi
record_result engine_ping "$rc" "$out/engine-ping.log"
cat "$out/engine-ping.log"

{
	printf 'run: %s\n' "$run_id"
	date -u '+date: %Y-%m-%dT%H:%M:%SZ'
	printf 'status: %s\n' "$([ "$status" -eq 0 ] && echo pass || echo fail)"
} > "$out/environment.txt"

printf '\nresults: %s\n' "$out/results.tsv"
cat "$out/results.tsv"
exit "$status"
