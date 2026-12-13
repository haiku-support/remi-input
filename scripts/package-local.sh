#!/bin/sh
# Build the current development snapshot into a local HPKG for UAT.
#
# This is not a HaikuPorts release package: it is a reproducible staging
# package used to install the same files that were tested, instead of copying
# them into non-packaged directories by hand.
set -eu

root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$root"

version=0.0.1-1
out=${1:-build/packages}
stage=$out/stage-haikurime
package=$out/haikurime-$version-x86_64.hpkg

[ -f build/cmake/RimeMethod.so ] || { echo "missing add-on; build first" >&2; exit 1; }
[ -f build/cmake/rime_engine ] || { echo "missing engine; build first" >&2; exit 1; }
[ -d build/data/rime-ice ] || { echo "missing rime-ice data" >&2; exit 1; }

rm -rf "$stage"
mkdir -p "$stage/add-ons/input_server/methods" \
	"$stage/servers" "$stage/lib" "$stage/data/rime-data"

cp build/cmake/RimeMethod.so "$stage/add-ons/input_server/methods/"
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
name			haikurime
version			$version
architecture		x86_64
summary			"Rime input method for Haiku (UAT snapshot)"
description		"HaikuRime native input method add-on, serialized engine and rime-ice data. Local UAT package, not a HaikuPorts release."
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
	haikurime = 0.0.1
	addon:haikurime = 0.0.1
}
requires {
	haiku
}
INFO

# Remove the package if it already exists; package create refuses to append.
rm -f "$package"
package create -C "$stage" -9 "$package"
echo "package: $package"
package info "$package"
