#!/bin/sh
# Build the current development snapshot into a local HPKG for UAT.
#
# This is not a HaikuPorts release package: it is a reproducible staging
# package used to install the same files that were tested, instead of copying
# them into non-packaged directories by hand.
set -eu

root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$root"

version=0.0.2-1
out=${1:-build/packages}
if [ "${HAIKURIME_TEST_PACKAGE:-0}" = "1" ]; then
	package_name=haikurime
	version=0.0.2-1
	method_binary=build/cmake-test/RimeMethod.so
	package=$out/$package_name-$version-x86_64.hpkg
	stage=$out/stage-haikurime-test
else
	package_name=haikurime
	method_binary=build/cmake/RimeMethod.so
	package=$out/$package_name-$version-x86_64.hpkg
	stage=$out/stage-haikurime
fi

[ -f "$method_binary" ] || { echo "missing add-on $method_binary; build first" >&2; exit 1; }
[ -f build/cmake/rime_engine ] || { echo "missing engine; build first" >&2; exit 1; }
[ -d build/data/rime-ice ] || { echo "missing rime-ice data" >&2; exit 1; }

rm -rf "$stage"
mkdir -p "$stage/add-ons/input_server/methods" \
	"$stage/servers" "$stage/lib" "$stage/data/rime-data"

cp "$method_binary" "$stage/add-ons/input_server/methods/RimeMethod.so"
cp build/cmake/rime_engine "$stage/servers/"
cp -a build/deps/prefix/lib/librime.so* "$stage/lib/"
cp -a build/deps/prefix/lib/libyaml-cpp.so* "$stage/lib/"

# Copy the immutable schema/data tree; never copy git metadata or the
# user's build/learning data.
(cd build/data/rime-ice && tar --exclude=.git --exclude=.github \
	--exclude=.gitignore -cf - .) | (cd "$stage/data/rime-data" && tar -xf -)

# Ship a prebuilt schema/dictionary set in the package's read-only
# prebuilt_data_dir. This is generated from the same locked rime-ice tree and
# contains no user dictionaries; it keeps first use offline and immediate.
if [ -d "$root/build/data/user-ice/build" ]; then
	mkdir -p "$stage/data/rime-data/build"
	cp -a "$root/build/data/user-ice/build/." "$stage/data/rime-data/build/"
	rm -rf "$stage/data/rime-data/build"/*.userdb
	rm -f "$stage/data/rime-data/build"/*.log
fi

cat > "$stage/.PackageInfo" <<INFO
name			$package_name
version			$version
architecture		x86_64
summary			"Rime input method for Haiku (basic usable)"
description		"HaikuRime native input method add-on, serialized engine and rime-ice data. Early release; basic usable, not a full U01-U18 production validation."
packager		"HaikuRime project"
vendor			"HaikuRime project"
licenses {
	"MIT"
	"GNU GPL v3"
}
copyrights {
	"2026 HaikuRime contributors"
}
provides {
	$package_name = 0.0.2
	addon:$package_name = 0.0.2
}
requires {
	haiku
	leveldb
	marisa
	opencc
	lua
}
INFO

# Never ship build-tree RPATH entries. They are harmless when absent but
# make the package non-reproducible and can load a developer's local libs on
# a machine that happens to have the same path.
if command -v chrpath >/dev/null 2>&1; then
	for binary in "$stage/add-ons/input_server/methods/RimeMethod.so" \
			"$stage/servers/rime_engine" "$stage"/lib/*.so*; do
		[ -e "$binary" ] || continue
		chrpath -d "$binary" >/dev/null 2>&1 || true
	done
else
	echo "warning: chrpath not found; package binaries may retain build RPATH" >&2
fi
# Strip local debug info so the shipped binaries do not embed build-tree
# source paths or make the package needlessly large.
if command -v strip >/dev/null 2>&1; then
	for binary in "$stage/add-ons/input_server/methods/RimeMethod.so" \
			"$stage/servers/rime_engine" "$stage"/lib/*.so*; do
		[ -e "$binary" ] || continue
		strip --strip-unneeded "$binary" >/dev/null 2>&1 || true
	done
fi

# Remove the package if it already exists; package create refuses to append.
rm -f "$package"
package create -C "$stage" -9 "$package"
echo "package: $package"
package info "$package"
