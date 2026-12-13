#!/bin/sh
# Run long-lived development/test processes without blocking the agent.
#
# Usage:
#   scripts/bg.sh start NAME COMMAND [ARGS...]
#   scripts/bg.sh status NAME
#   scripts/bg.sh tail NAME [LINES]
#   scripts/bg.sh stop NAME
#
# PIDs and logs live under build/bg/.  Callers must poll with short,
# bounded commands; never wait on a GUI/server process in the foreground.
set -u

root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$root"
state=build/bg
mkdir -p "$state"

name=${2:-}
[ -n "$name" ] || { echo "usage: $0 start|status|tail|stop NAME ..." >&2; exit 2; }
pidfile="$state/$name.pid"
logfile="$state/$name.log"

case "${1:-}" in
start)
	shift 2
	[ "$#" -gt 0 ] || { echo "missing command" >&2; exit 2; }
	nohup "$@" </dev/null >"$logfile" 2>&1 &
	pid=$!
	echo "$pid" >"$pidfile"
	echo "$name started pid=$pid log=$logfile"
	;;
status)
	if [ -f "$pidfile" ] && kill -0 "$(cat "$pidfile")" 2>/dev/null; then
		echo "$name running pid=$(cat "$pidfile") log=$logfile"
		exit 0
	fi
	echo "$name not running log=$logfile"
	exit 1
	;;
tail)
	lines=${3:-20}
	tail -n "$lines" "$logfile" 2>/dev/null || true
	;;
stop)
	if [ -f "$pidfile" ]; then
		pid=$(cat "$pidfile")
		kill "$pid" 2>/dev/null || true
		for i in 1 2 3 4 5; do
			kill -0 "$pid" 2>/dev/null || break
			sleep 1
		done
		kill -9 "$pid" 2>/dev/null || true
		rm -f "$pidfile"
		echo "$name stopped"
	else
		echo "$name has no pid file"
	fi
	;;
*)
	echo "usage: $0 start|status|tail|stop NAME ..." >&2
	exit 2
	;;
esac
