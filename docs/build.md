# Building and testing

## Current verified environment

- Haiku R1~beta6 `hrev59866+101`, x86_64
- g++ 15.3.0, GNU Make 4.4.1, CMake 4.5.0
- Installed with `pkgman install -y`: cmake, boost 1.83,
  leveldb 1.23, marisa 0.2.6, opencc 1.1.4, glog 0.7.1, gflags 2.2.2,
  gtest 1.17.0, lua 5.4.9, xorgproto 2022.2
- yaml-cpp 0.8.0 and librime 1.18.0 are built below `build/` only
- haikuporter is still missing; no HPKG exists yet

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

## librime + real CMake build

```sh
scripts/build-librime.sh
cmake -S . -B build/cmake -DCMAKE_BUILD_TYPE=RelWithDebInfo   -DHAIKURIME_WITH_RIME=ON -DCMAKE_PREFIX_PATH=$PWD/build/deps/prefix
cmake --build build/cmake --parallel 2
ctest --test-dir build/cmake --output-on-failure
```

`scripts/build-librime.sh` downloads and verifies the pinned tarballs,
builds yaml-cpp 0.8.0 locally, copies the bundled spdlog 1.15.3 into the
librime tree, configures/builds unmodified librime 1.18.0 and installs it
into `build/deps/prefix`.

Verified upstream result: `ctest --test-dir build/librime -V` passed
201/201 once. A repeat hung in the gtest death test
`LoggingTest.FatalFlushesAndAborts`; the other 200 tests pass with
`--gtest_filter=-LoggingTest.FatalFlushesAndAborts`. This upstream
fork/death-test limitation must be approved or fixed before U01.

Real-engine smoke (luna_pinyin data): `rime_smoke` commits `你`; the live
IPC test `live_ipc <rime_engine> --real` also passes.

## Enabling the real engine

`HAIKURIME_WITH_RIME=ON` compiles `RimeAdapter.cpp` and links librime.
librime 1.18 installs a CMake config but no `rime.pc`, so the project
falls back to `find_path`/`find_library`. Without the option the service
builds an `UnavailableEngine` and every key passes through; that is an
honest "engine not available" state, not a fake success.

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

## Lua plugin and rime-ice probe

`scripts/build-librime.sh` now pins and merges
`librime-lua` (commit in `docs/dependencies.lock`) into librime via
`plugins/lua`. The merged library registers the `lua` module.

For local rime-ice testing:

```sh
scripts/fetch-rime-ice.sh
RIME_KEYS=rq ./build/cmake/rime_smoke \
  build/data/rime-ice build/data/user-lua3 rime_ice
```

Expected: candidates such as `2026-12-13`, `2026年12月13日`, proving the
`date_translator` Lua component loaded. This is a probe, not an F06/F07
acceptance result; rime-ice licensing and the full Lua component matrix
remain open.
