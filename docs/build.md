# Building and testing

## Current verified environment

- Haiku R1~beta6 `hrev59866+101`, x86_64
- g++ 15.3.0, GNU Make 4.4.1
- cmake and haikuporter are **not installed**; no packages were installed
  during this run
- All builds and tests write only below this project directory

## Local build (works today)

```sh
cd /boot/home/workspace/project/sofware/input
make clean
make test -j2
```

Outputs:

```
build/RimeMethod.so        native input_server method add-on
build/rime_engine          engine service (defaults to unavailable engine)
build/tests/portable_tests 46 tests / 319 checks
build/tests/haiku_tests    6 tests / 78 checks
```

`make test` exits non-zero on any test failure. It also checks that the
add-on exports `instantiate_input_method`. Last run: exit 0 (see
`docs/evidence/g0/2026-12-12-devbox/`).

Note: `BInputServerMethod` symbols are intentionally undefined in the
add-on; input_server provides them at load time, exactly like BeCJK.

## CMake build (not executed here)

The canonical build is CMake:

```sh
cmake -S . -B build/haiku -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build/haiku --parallel 2
ctest --test-dir build/haiku --output-on-failure
```

It was not run because cmake is missing. Do not record it as passing until
it has been executed with the real toolchain.

## Enabling the real engine

`HAIKURIME_WITH_RIME=ON` makes `RimeAdapter.cpp` compile and links
`librime` through `pkg-config rime`. It requires the fixed dependency set
in `docs/dependencies.lock` and has not been attempted. Without it the
service builds an `UnavailableEngine` and the add-on passes every key
through; that is an honest "engine not available" state, not a fake
success.

## Not implemented yet

- native candidate window and location display
- preferences application
- storage/backup/migration
- HaikuPorts recipes and HPKG
- install-dev/rollback against a real user directory

`scripts/package.sh` and the install scripts refuse to pretend these
exist; they check prerequisites and exit with an explanation.

## Safety

Do not load the add-on into a working input_server until:

1. a VM snapshot and console/SSH recovery path are verified;
2. the pure passthrough add-on has been activated, deactivated and
   unloaded successfully;
3. the G2 failure-injection matrix (engine kill, timeout, focus crossing)
   has run.

The current binary has never been loaded by input_server.
