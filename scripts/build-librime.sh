#!/bin/sh
# Build the pinned librime on Haiku with the dependency set installed by
# pkgman plus a project-local yaml-cpp and bundled spdlog.
#
# All sources and build output stay below build/ (ignored by git).
# No system installation is performed. ldconfig is not touched.
#
# Prerequisites (already installed on the reference machine):
#   cmake boost1.83_devel leveldb_devel marisa_devel opencc_devel
#   gtest_devel xorgproto
#
# Sources (pinned, hashes in docs/dependencies.lock):
#   librime 1.18.0, yaml-cpp 0.8.0, spdlog 1.15.3
set -eu

root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$root"

librime_version=1.18.0
librime_sha=5768b3ac14b9b033891771d48d78fdb399860672cb864a937c5a1050068ab72c
librime_lua_commit=2b8cc62539541207137926234fabf78e82dfffda
yaml_version=0.8.0
yaml_sha=fbe74bbdcee21d656715688706da3c8becfd946d92cd44705cc6098bb23b3a16
spdlog_version=1.15.3
spdlog_sha=15a04e69c222eb6c01094b5c7ff8a249b36bb22788d72519646fb85feb267e67

vendor=build/vendor
prefix=$PWD/build/deps/prefix
mkdir -p "$vendor" "$prefix"

check_sha() {
	file=$1
	expected=$2
	actual=$(sha256sum "$file" | cut -d' ' -f1)
	if [ "$actual" != "$expected" ]; then
		echo "checksum mismatch: $file" >&2
		echo "  expected $expected" >&2
		echo "  actual   $actual" >&2
		exit 1
	fi
}

if [ ! -f "$vendor/librime-$librime_version.tar.gz" ]; then
	curl -fL "https://codeload.github.com/rime/librime/tar.gz/refs/tags/$librime_version" \
		-o "$vendor/librime-$librime_version.tar.gz"
fi
check_sha "$vendor/librime-$librime_version.tar.gz" "$librime_sha"
if [ ! -d "$vendor/librime-$librime_version" ]; then
	tar xzf "$vendor/librime-$librime_version.tar.gz" -C "$vendor"
fi

if [ ! -f "$vendor/yaml-cpp-$yaml_version.tar.gz" ]; then
	curl -fL "https://codeload.github.com/jbeder/yaml-cpp/tar.gz/refs/tags/$yaml_version" \
		-o "$vendor/yaml-cpp-$yaml_version.tar.gz"
fi
check_sha "$vendor/yaml-cpp-$yaml_version.tar.gz" "$yaml_sha"
if [ ! -d "$vendor/yaml-cpp-$yaml_version" ]; then
	tar xzf "$vendor/yaml-cpp-$yaml_version.tar.gz" -C "$vendor"
fi

if [ ! -f "$vendor/spdlog-$spdlog_version.tar.gz" ]; then
	curl -fL "https://codeload.github.com/gabime/spdlog/tar.gz/refs/tags/v$spdlog_version" \
		-o "$vendor/spdlog-$spdlog_version.tar.gz"
fi
check_sha "$vendor/spdlog-$spdlog_version.tar.gz" "$spdlog_sha"

if [ ! -d "$vendor/spdlog-$spdlog_version" ]; then
	tar xzf "$vendor/spdlog-$spdlog_version.tar.gz" -C "$vendor"
fi

# yaml-cpp is not packaged in the HaikuPorts snapshot; build it locally.
if [ ! -f "$prefix/lib/libyaml-cpp.so" ]; then
	cmake -S "$vendor/yaml-cpp-$yaml_version" -B build/deps/yaml-cpp \
		-DCMAKE_BUILD_TYPE=Release \
		-DCMAKE_INSTALL_PREFIX="$prefix" \
		-DYAML_BUILD_SHARED_LIBS=ON \
		-DYAML_CPP_BUILD_TESTS=OFF \
		-DYAML_CPP_BUILD_TOOLS=OFF \
		-DYAML_CPP_BUILD_CONTRIB=OFF \
		-DCMAKE_POSITION_INDEPENDENT_CODE=ON \
		-DCMAKE_POLICY_VERSION_MINIMUM=3.5
	cmake --build build/deps/yaml-cpp --parallel 2
	cmake --install build/deps/yaml-cpp
fi

# librime-lua is a merged plugin; pin the exact commit.
if [ ! -d "$vendor/librime-lua/.git" ]; then
	git clone --depth 1 https://github.com/hchunhui/librime-lua.git \
		"$vendor/librime-lua"
fi
if ! git -C "$vendor/librime-lua" rev-parse --verify \
		"$librime_lua_commit^{commit}" >/dev/null 2>&1; then
	git -C "$vendor/librime-lua" fetch --depth 1 origin "$librime_lua_commit"
fi
git -C "$vendor/librime-lua" checkout --detach "$librime_lua_commit"
ln -sfn "$PWD/$vendor/librime-lua" \
	"$vendor/librime-$librime_version/plugins/lua"

# librime requires its bundled spdlog.
if [ ! -f "$vendor/librime-$librime_version/deps/spdlog/CMakeLists.txt" ]; then
	mkdir -p "$vendor/librime-$librime_version/deps/spdlog"
	cp -a "$vendor/spdlog-$spdlog_version/." \
		"$vendor/librime-$librime_version/deps/spdlog/"
fi

opencc_dict=/boot/system/data/opencc
[ -f "$opencc_dict/t2s.json" ] || {
	echo "OpenCC dictionary directory not found: $opencc_dict" >&2
	exit 1
}

cmake -S "$vendor/librime-$librime_version" -B build/librime \
	-DCMAKE_BUILD_TYPE=Release \
	-DCMAKE_INSTALL_PREFIX="$prefix" \
	-DCMAKE_INSTALL_RPATH="$prefix/lib" \
	-DCMAKE_BUILD_WITH_INSTALL_RPATH=ON \
	-DBUILD_SHARED_LIBS=ON \
	-DBUILD_TEST=ON \
	-DCMAKE_POLICY_VERSION_MINIMUM=3.5 \
	-DCMAKE_PREFIX_PATH="$prefix" \
	-DYamlCpp_INCLUDE_PATH="$prefix/include" \
	-DYamlCpp_LIBRARY="$prefix/lib/libyaml-cpp.so" \
	-DBoost_INCLUDE_DIR=/boot/system/develop/headers \
	-DBoost_LIBRARY_DIRS=/boot/system/develop/lib \
	-DBoost_LIBRARIES=/boot/system/develop/lib/libboost_regex.so \
	-DOpencc_DICT_DIR="$opencc_dict"

cmake --build build/librime --parallel 2
cmake --install build/librime

echo
echo "librime + librime-lua built and installed into $prefix."
echo "Upstream tests (the death test may hang on Haiku):"
echo "  ctest --test-dir build/librime --output-on-failure"
echo "  build/librime/test/rime_test"
echo "    --gtest_filter=-LoggingTest.FatalFlushesAndAborts"
