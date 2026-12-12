#!/bin/sh
# Fail if source code logs user input content or looks like it embeds
# credentials. This is a coarse guard, not a substitute for review.
set -eu

root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$root"

status=0

if rg -n --glob '*.cpp' --glob '*.h' \
	'(printf|debug_printf|fprintf)[^;]*(preedit|commit|be:string|\.text)' \
	src tests 2>/dev/null; then
	echo "possible input-content logging found (review the lines above)" >&2
	status=1
fi

if rg -n --glob '!build/**' --glob '!docs/evidence/**' \
	'(BEGIN (RSA|OPENSSH|EC) PRIVATE KEY|password[[:space:]]*=[[:space:]]*["'"'"']|api[_-]?key[[:space:]]*=[[:space:]]*["'"'"'])' \
	. 2>/dev/null; then
	echo "possible embedded secret found" >&2
	status=1
fi

if [ "$status" -eq 0 ]; then
	echo "privacy/secret guard: no obvious violations"
fi

exit "$status"
