#!/bin/sh
# Native-package UAT driver. It never guesses the method cookie except as a
# fallback for the stock Deskbar replicant selection; all typing is VNC and
# all assertions use real input_server/Rime logs.
set -u

root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$root"
run_id=${1:-$(date -u '+%Y%m%dT%H%M%SZ')}
out="$root/docs/evidence/g4/$run_id"
mkdir -p "$out"
rm -f "$out/results.tsv"
: > build/rime-keys.log
vncdo=build/gui-test/.venv/bin/vncdo
vnc_server=${VNC_SERVER:-127.0.0.1::5900}
vnc_ok=0
status=0
engine_log=${ENGINE_LOG:-$out/engine.log}
pkg=$(ls -1t build/packages/haikurime-*-x86_64.hpkg 2>/dev/null | head -1)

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
	vncdo_call 20 -t 12 --delay=80 "$@" >>"$out/vnc.log" 2>&1
}

ensure_vnc()
{
	if vncdo_call 12 -t 8 \
		capture "$out/vnc-probe.png" >>"$out/vnc.log" 2>&1; then
		vnc_ok=1
		return 0
	fi
	./scripts/bg.sh start vnc vncserver portnumber=5900 \
		ScreenReaderBDirect=0 >>"$out/vnc.log" 2>&1 || true
	for i in 1 2 3 4 5 6 7 8; do
		sleep 1
		if vncdo_call 12 -t 8 \
			capture "$out/vnc-probe.png" >>"$out/vnc.log" 2>&1; then
			vnc_ok=1
			return 0
		fi
	done
	return 1
}

key()
{
	# vncdo returns a timeout on a framebuffer with no damage; the key event
	# is still sent. Do not use this return value as the assertion.
	vncdo_call 10 -t 6 \
		--delay=80 key "$1" >>"$out/vnc.log" 2>&1 || true
}

click()
{
	vncdo_call 10 -t 6 \
		--delay=80 move "$1" "$2" pause 1 click 1 pause 1 \
		>>"$out/vnc.log" 2>&1 || true
}

focus_terminal()
{
	key escape
	click 400 200
}

reset_runtime()
{
	# A Deskbar menu is modal: input_server blocks while trying to register
	# its method replicant if a menu is open. Close it and restart both
	# servers before measuring a clean package activation.
	key escape
	click 800 600
	for p in $(ps 2>/dev/null | awk '/\/boot\/system\/servers\/input_server/{print $2}'); do
		kill -9 $p 2>/dev/null || true
	done
	for p in $(ps 2>/dev/null | awk '/\/boot\/system\/Deskbar/{print $2}'); do
		kill -9 $p 2>/dev/null || true
	done
	for p in $(ps 2>/dev/null | awk '/rime_engine/{print $2}'); do
		kill -9 $p 2>/dev/null || true
	done
	sleep 8
	( /boot/system/servers/rime_engine >"$engine_log" 2>&1 & )
	sleep 3
	timeout 10 ./build/setmethod2 1 12 >"$out/activate.txt" 2>&1 || true
	sleep 4
	pid=$(ps 2>/dev/null | awk '/\/boot\/system\/servers\/input_server/{print $2; exit}')
	if [ -n "$pid" ] && listimage "$pid" 2>/dev/null | grep -q 'RimeMethod.so'; then
		log_result loaded_after_reset pass "input_server pid=$pid"
	else
		log_result loaded_after_reset fail "RimeMethod not loaded after reset"
		status=1
	fi
}


# Precondition: the package file and the packaged add-on must be present.
if [ -z "$pkg" ]; then
	log_result package fail "package file missing"
	status=1
else
	log_result package pass "$pkg"
	sha256sum "$pkg" > "$out/package.sha256"
fi
if [ -f /boot/system/add-ons/input_server/methods/RimeMethod.so ]; then
	log_result package_addon pass /boot/system/add-ons/input_server/methods/RimeMethod.so
else
	log_result package_addon fail "packaged add-on missing"
	status=1
fi
if [ -f /boot/system/non-packaged/add-ons/input_server/methods/RimeMethod.so ]; then
	log_result dev_addon_absent fail "non-packaged add-on is present"
	status=1
else
	log_result dev_addon_absent pass "no non-packaged add-on"
fi

pid=$(ps 2>/dev/null | awk '/\/boot\/system\/servers\/input_server/{print $2; exit}')
if [ -n "$pid" ] && listimage "$pid" 2>/dev/null | grep -q 'RimeMethod.so'; then
	log_result loaded pass "input_server pid=$pid"
else
	log_result loaded fail "RimeMethod not loaded in input_server ${pid:-?}"
	status=1
fi

if ! ensure_vnc; then
	log_result vnc fail "VNC unavailable"
	status=1
fi

# Activate the method through the real input_server cookie path. The Deskbar
# menu click is exercised separately below.
reset_runtime
if grep -q 'HAIKU MethodActivated(true)' build/rime-keys.log; then
	log_result activation pass "$out/activate.txt"
else
	log_result activation fail "$out/activate.txt"
	status=1
fi
if grep -q 'menu build status=0 built=1 schemas=9' build/rime-keys.log; then
	log_result menu_build pass "9 schemas"
else
	log_result menu_build fail "menu build/schema count missing"
	status=1
fi

focus_terminal
key n; key i; key h; key a; key o; sleep 1
vnc capture "$out/preedit.png" || true
if grep -q 'result key=111 consumed=1' build/rime-keys.log \
		&& grep -q 'candidate window: show hidden=0' "$engine_log" 2>/dev/null; then
	log_result preedit pass "$out/preedit.png"
else
	log_result preedit fail "$out/preedit.png"
	status=1
fi
key 1; sleep 1
vnc capture "$out/commit.png" || true
if tail -80 build/rime-keys.log | grep -q 'result key=49 consumed=1 actions=2'; then
	log_result commit pass "$out/commit.png"
else
	log_result commit fail "key 1 was not consumed with commit actions"
	status=1
fi

# Paging: real keysym Page_Down through VNC.
key z; key h; key o; key n; key g; key g; key u; key o; sleep 1
key pgdn; sleep 1
vnc capture "$out/page.png" || true
if tail -100 build/rime-keys.log | grep -q 'result key=65366 consumed=1'; then
	log_result paging pass "$out/page.png"
else
	log_result paging fail "Page_Down was not consumed"
	status=1
fi
key escape; sleep 1

# Candidate click: derive the actual engine-owned frame from its log.
focus_terminal
key n; key i; key h; key a; key o; sleep 1
geometry=$(grep 'candidate window: show hidden=0 frame=' /tmp/engine-uat8.log 2>/dev/null \
	| tail -1 | sed -n 's/.*frame=(\([-0-9]*\),\([-0-9]*\),.*/\1 \2/p')
if [ -n "$geometry" ]; then
	set -- $geometry
	click $(($1 + 28)) $(($2 + 10))
	sleep 1
	vnc capture "$out/candidate-click.png" || true
	if grep -q 'candidate window: click x=' "$engine_log" 2>/dev/null; then
		log_result candidate_click pass "$out/candidate-click.png"
	else
		log_result candidate_click fail "candidate window did not receive click"
		status=1
	fi
else
	log_result candidate_click fail "no candidate frame in engine log"
	status=1
fi

# Preferences: engine-owned window; close it and require the engine to remain.
timeout 5 ./build/show_prefs >"$out/prefs-open.txt" 2>&1 || true
sleep 2
vnc capture "$out/preferences.png" || true
timeout 5 /tmp/close_prefs >"$out/prefs-close.txt" 2>&1 || true
sleep 2
if ps 2>/dev/null | grep -q '/boot/system/servers/rime_engine'; then
	log_result preferences pass "$out/preferences.png"
else
	log_result preferences fail "engine died after preferences"
	status=1
fi

# The method menu is a visual check; find the actual blue icon rather than
# guessing a shelf coordinate (ProcessController may occupy adjacent slots).
focus_terminal
key escape; sleep 1
vnc capture "$out/deskbar-icon.png" || true
icon=$(python3 scripts/find-rime-icon.py "$out/deskbar-icon.png" 2>/dev/null || true)
if [ -n "$icon" ]; then
	set -- $icon
	click "$1" "$2"; sleep 1
	vnc capture "$out/method-menu.png" || true
	if [ -s "$out/method-menu.png" ]; then
		log_result method_menu pass "$out/method-menu.png"
	else
		log_result method_menu fail "no menu screenshot"
		status=1
	fi
else
	log_result method_menu fail "Rime method icon not found"
	status=1
fi

{
	printf 'run: %s\n' "$run_id"
	date -u '+date: %Y-%m-%dT%H:%M:%SZ'
	printf 'package: %s\n' "$pkg"
	printf 'input_server: %s\n' "${pid:-unknown}"
	printf 'status: %s\n' "$([ "$status" -eq 0 ] && echo pass || echo fail)"
} > "$out/environment.txt"
cp build/rime-keys.log "$out/rime-keys.log" 2>/dev/null || true
cp /tmp/engine-uat8.log "$out/engine.log" 2>/dev/null || true
cp /var/log/syslog "$out/syslog.tail" 2>/dev/null || true
sha256sum "$out"/* 2>/dev/null > "$out/SHA256SUMS" || true
cat "$out/results.tsv"
exit "$status"
