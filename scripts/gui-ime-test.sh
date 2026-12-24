#!/bin/sh
# Real input_server + VNC smoke test for inline and Bottomline paths.
#
# Preconditions:
#   - Rime is the active input method (the script refuses to guess a cookie)
#   - VNC server is reachable (default 127.0.0.1::5900)
#   - set VNC_PASSWORD if the server requires authentication
#   - the engine is running with UI enabled for the candidate check
#
# The script never blocks on VNC or the harness: it polls bounded logs and
# stops only processes it started itself.
set -u

root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$root"
run_id=${2:-$(date -u '+%Y%m%dT%H%M%SZ')}
out="build/verify/gui-$run_id"
mkdir -p "$out"
vncdo=build/gui-test/.venv/bin/vncdo
vnc_server=${VNC_SERVER:-127.0.0.1::5900}
status=0
vnc_pid=

log_result()
{
	printf '%s\t%s\t%s\n' "$1" "$2" "$3" >> "$out/results.tsv"
}

vncdo_call()
{
	vnc_timeout=$1
	shift
	if [ -n "${VNC_PASSWORD:-}" ]; then
		timeout "$vnc_timeout" "$vncdo" -s "$vnc_server" \
			-p "$VNC_PASSWORD" "$@"
	else
		timeout "$vnc_timeout" "$vncdo" -s "$vnc_server" "$@"
	fi
}

vnc()
{
	vncdo_call 30 -t 20 --localcursor --delay=80 "$@" \
		>>"$out/vnc.log" 2>&1
}

ensure_vnc()
{
	if vncdo_call 15 -t 8 \
			capture "$out/vnc-probe.png" >>"$out/vnc.log" 2>&1; then
		return 0
	fi
	nohup vncserver portnumber=5900 ScreenReaderBDirect=0 \
		</dev/null >"$out/vnc-server.log" 2>&1 &
	echo $! >"$out/vnc.pid"
	for i in 1 2 3 4 5 6 7 8 9 10; do
		sleep 1
		if vncdo_call 15 -t 8 \
				capture "$out/vnc-probe.png" >>"$out/vnc.log" 2>&1; then
			return 0
		fi
	done
	return 1
}

wait_harness()
{
	for i in 1 2 3 4 5 6 7 8 9 10; do
		if grep -q 'harness: ready' "$1" 2>/dev/null; then
			return 0
		fi
		sleep 1
	done
	return 1
}

stop_test_harness()
{
	./scripts/bg.sh stop harness >/dev/null 2>&1 || true
	./scripts/bg.sh stop noime >/dev/null 2>&1 || true
}

# Refuse to guess the active method: the user must have selected Rime once.
last_method=$(grep 'HAIKU MethodActivated' build/rime-keys.log 2>/dev/null | tail -1)
if ! printf '%s' "$last_method" | grep -q 'MethodActivated(true)'; then
	printf 'Rime method is not active: %s\n' "${last_method:-no activation log}" \
		| tee "$out/precondition.txt"
	log_result precondition fail "$out/precondition.txt"
	exit 2
fi
if ! ensure_vnc; then
	echo "VNC unavailable" | tee "$out/precondition.txt"
	log_result vnc fail "$out/vnc.log"
	exit 3
fi

stop_test_harness
HARNESS_NO_IME= ./scripts/bg.sh start harness ./build/cmake/ime_harness \
	>"$out/harness-start.txt" 2>&1
if ! wait_harness build/bg/harness.log; then
	log_result inline_harness fail "$out/harness-start.txt"
	status=1
else
	vnc move 300 220 pause 1 click 1 pause 2
	vnc key space pause 1 key escape pause 1
	vnc type 'nihao' pause 2 capture "$out/inline-preedit.png"
	if grep -q 'view opcode=2 string="ni hao"' build/bg/harness.log; then
		log_result inline_preedit pass "$out/inline-preedit.png"
	else
		log_result inline_preedit fail build/bg/harness.log
		status=1
	fi
	vnc key space pause 1 capture "$out/inline-commit.png"
	if grep -q 'view opcode=2 string="你好"' build/bg/harness.log \
			&& grep -q 'confirmed=1' build/bg/harness.log; then
		log_result inline_commit pass "$out/inline-commit.png"
	else
		log_result inline_commit fail build/bg/harness.log
		status=1
	fi
fi
cp build/bg/harness.log "$out/harness.log" 2>/dev/null || true
stop_test_harness

HARNESS_NO_IME=1 ./scripts/bg.sh start noime ./build/cmake/ime_harness \
	>"$out/noime-start.txt" 2>&1
if ! wait_harness build/bg/noime.log; then
	log_result bottomline_harness fail "$out/noime-start.txt"
	status=1
else
	vnc move 300 220 pause 1 click 1 pause 2
	vnc key space pause 1 key escape pause 1
	vnc type 'nihao' pause 2 capture "$out/bottomline-preedit.png"
	if grep -q 'view opcode=2' build/bg/noime.log; then
		log_result bottomline_no_inline fail build/bg/noime.log
		status=1
	else
		log_result bottomline_no_inline pass "$out/bottomline-preedit.png"
	fi
	vnc key space pause 1 capture "$out/bottomline-commit.png"
	if grep -q 'inserted "你"' build/bg/noime.log \
			&& grep -q 'inserted "好"' build/bg/noime.log; then
		log_result bottomline_commit pass "$out/bottomline-commit.png"
	else
		log_result bottomline_commit fail build/bg/noime.log
		status=1
	fi
fi
cp build/bg/noime.log "$out/noime.log" 2>/dev/null || true
stop_test_harness

# Candidate UI is engine-owned. Require a *new* log entry, not a stale one.
before_candidate=$(grep -c 'candidate window: first label=' build/bg/engine.log 2>/dev/null || true)
HARNESS_NO_IME= ./scripts/bg.sh start harness ./build/cmake/ime_harness \
	>"$out/candidate-harness-start.txt" 2>&1
if wait_harness build/bg/harness.log; then
	vnc move 300 220 pause 1 click 1 pause 2
	vnc key space pause 1 key escape pause 1
	vnc type 'nihao' pause 2
	screenshot -s -f png "$out/candidate.png" >/dev/null 2>&1 || true
	after_candidate=$(grep -c 'candidate window: first label=' build/bg/engine.log 2>/dev/null || true)
	if [ "${after_candidate:-0}" -gt "${before_candidate:-0}" ] \
			&& tail -80 build/bg/engine.log \
				| grep -q 'candidate window: show hidden=0' \
			&& [ -s "$out/candidate.png" ]; then
		log_result candidate_window pass "$out/candidate.png"
	else
		log_result candidate_window fail build/bg/engine.log
		status=1
	fi
	# Click the first row using the frame reported by the candidate window.
	geometry=$(sed -n 's/.*show hidden=0 frame=(\([-0-9]*\),\([-0-9]*\),.*/\1 \2/p' \
		build/bg/engine.log | tail -1)
	if [ -n "$geometry" ]; then
		set -- $geometry
		candidate_x=$(($1 + 12))
		candidate_y=$(($2 + 12))
		before_select=$(grep -c 'req=13 ' build/bg/engine.log 2>/dev/null || true)
		vnc move "$candidate_x" "$candidate_y" pause 1 click 1 pause 2
		after_select=$(grep -c 'req=13 ' build/bg/engine.log 2>/dev/null || true)
		if [ "${after_select:-0}" -gt "${before_select:-0}" ] \
				&& grep -q 'view opcode=2 string="你好" sel=0,0 confirmed=1' \
					build/bg/harness.log; then
			log_result candidate_click pass "$out/candidate.png"
		else
			log_result candidate_click fail build/bg/harness.log
			status=1
		fi
	else
		log_result candidate_click fail build/bg/engine.log
		status=1
	fi
	cp build/bg/engine.log "$out/engine.log" 2>/dev/null || true
fi
stop_test_harness

{
	printf 'run: %s\n' "$run_id"
	date -u '+date: %Y-%m-%dT%H:%M:%SZ'
	printf 'status: %s\n' "$([ "$status" -eq 0 ] && echo pass || echo fail)"
} > "$out/environment.txt"
exit "$status"
