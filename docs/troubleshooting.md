# Troubleshooting (development)

This file covers only the current development tree. There is no released
package and no supported installation yet.

## `make test` fails to build

- Confirm you are on Haiku x86_64 with g++ 15.x and GNU Make.
- `scripts/bootstrap-haiku.sh` prints the tool status. It does not install
  anything.
- The canonical CMake build requires cmake; the checked-in Makefile does
  not.

## "engine did not register its signature"

- `build/rime_engine` is a `BApplication`; it needs a running app_server
  session.
- Run `make live-test` (bounded by `timeout 60`). It forks the service
  directly, so no roster lookup is needed for startup.
- Check that a previous run did not leave `rime_engine` running:
  `ps -a | grep rime`. Stop only the process you started.

## `make live-test` appears to hang / prints nothing

- The first version of the live test constructed a `BApplication` and used
  `be_roster->Launch()`; it could block inside the roster handshake without
  printing anything. That version is gone.
- The current test forks `build/rime_engine --fake-engine` directly, prints
  every step to stderr (unbuffered) and bounds every wait and IPC call. The
  Makefile wraps it in `timeout 60`.
- Expected output:

  ```
  live_ipc: starting engine process
  live_ipc: engine registered; hello
  live_ipc: activate
  live_ipc: commit
  live_ipc: shutdown
  live_ipc: engine exited
  live_ipc PASS: generation=1 session=1 version=fake-1
  ```

- If it stops at a step, the last printed line identifies the blocked call.
  Check for a leftover `rime_engine` process (`ps -a | grep rime`) and stop
  only the process started by the test.

## Every key passes through

- This is the expected default when librime is not built: the service
  reports `ready = false` (UnavailableEngine) and the add-on must not
  consume input.
- `--fake-engine` is for IPC tests only. It is never a substitute for the
  real engine and must not be packaged.

## The add-on has never been loaded

Correct. Loading it into a live input_server is a G2 operation and requires
a VM snapshot plus a tested recovery path. The install scripts refuse
`--user` writes unless `HAR_ALLOW_SYSTEM_WRITE=1` is set explicitly, and
`scripts/package.sh` refuses until recipes exist.

## Input_server recovery (to be verified on the target)

Do not guess restart commands. The G2 run must record, on the fixed target
version, how to stop/start input_server or which logout/reboot sequence is
safe, and rehearse it once before loading any add-on. This has not been
done in this tree.
