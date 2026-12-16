# HaikuRime native build.
#
# Canonical build system. The current target machine does not have cmake
# installed, so the checked-in Makefile is used for local verification until
# the G0 dependency set is available; both build the same targets.

cmake_minimum_required(VERSION 3.16)

project(HaikuRime
	VERSION 0.0.2
	DESCRIPTION "Rime input method for Haiku"
	LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(HAIKURIME_WITH_RIME "Build against the locked librime release" OFF)
option(HAIKURIME_WERROR "Treat project warnings as errors" ON)
option(HAIKURIME_BUILD_TESTS "Build unit/differential tests" ON)
option(HAIKURIME_TEST_METHOD "Label the add-on as Rime-test for side-by-side UAT" OFF)

if(HAIKURIME_WERROR)
	add_compile_options(-Wall -Wextra -Werror)
else()
	add_compile_options(-Wall -Wextra)
endif()

set(HAIKURIME_COMMON_SOURCES
	src/common/Types.cpp
	src/common/Utf8.cpp
	src/common/Wire.cpp
	src/platform/haiku/KeyMapper.cpp
	src/platform/haiku/Composition.cpp
	src/ipc/EngineClient.cpp
	src/engine/EngineCore.cpp
	src/engine/FakeEngine.cpp)

add_library(haikurime_common STATIC ${HAIKURIME_COMMON_SOURCES})
target_include_directories(haikurime_common PUBLIC
	${CMAKE_CURRENT_SOURCE_DIR}/src
	${CMAKE_CURRENT_SOURCE_DIR}/vendor/librime/include)

if(HAIKURIME_WITH_RIME)
	# Keep librime out of haikurime_common: the input_server add-on must
	# never link the engine (process isolation, AGENTS.md 3.2).
	add_library(haikurime_rime STATIC src/engine/RimeAdapter.cpp)
	target_link_libraries(haikurime_rime PUBLIC haikurime_common)
	target_compile_definitions(haikurime_rime PUBLIC
		HAIKURIME_HAVE_RIME=1)

	# librime 1.18 installs a CMake config but no rime.pc; prefer pkg-config
	# when a distribution provides it, otherwise use the installed headers
	# and shared library directly.
	find_package(PkgConfig QUIET)
	if(PkgConfig_FOUND)
		pkg_check_modules(RIME QUIET IMPORTED_TARGET rime)
	endif()
	if(RIME_FOUND)
		target_link_libraries(haikurime_rime PUBLIC PkgConfig::RIME)
	else()
		find_path(RIME_INCLUDE_DIR rime_api.h REQUIRED)
		find_library(RIME_LIBRARY NAMES rime REQUIRED)
		target_include_directories(haikurime_rime PUBLIC
			${RIME_INCLUDE_DIR})
		target_link_libraries(haikurime_rime PUBLIC ${RIME_LIBRARY})
	endif()
endif()

if(CMAKE_SYSTEM_NAME STREQUAL "Haiku")
	add_library(haikurime_platform STATIC
		src/platform/haiku/Protocol.cpp
		src/platform/haiku/LocalTransport.cpp)
	target_link_libraries(haikurime_platform PUBLIC haikurime_common be)

	add_library(rime_method MODULE
		src/platform/haiku/MethodAddOn.cpp)
	target_link_libraries(rime_method PRIVATE haikurime_common
		haikurime_platform be)
	# input_server does not export the RTTI for its private BInputServerMethod
	# implementation to add-ons on this Haiku revision. The add-on uses no
	# dynamic_cast/typeid, so omit RTTI and avoid an unresolved _ZTI symbol.
	target_compile_options(rime_method PRIVATE -fno-rtti)
	if(HAIKURIME_TEST_METHOD)
		target_compile_definitions(rime_method PRIVATE
			HAIKURIME_METHOD_NAME="Rime-test"
			# Test-only fallback for the add-on's opt-in key trace. The
			# release add-on has no build-tree path; production logging is
			# disabled unless HAIKURIME_KEY_LOG is set explicitly.
			HAIKURIME_KEY_LOG="${CMAKE_SOURCE_DIR}/build/rime-keys.log")
	endif()
	set_target_properties(rime_method PROPERTIES
		PREFIX ""
		OUTPUT_NAME "RimeMethod")
	# BInputServerMethod itself is provided by input_server at load time;
	# undefined symbols there are resolved by the host process.

	add_executable(rime_engine src/engine/EngineService.cpp
		src/ui/CandidateWindow.cpp
		src/ui/PreferencesWindow.cpp
		src/ui/ToolbarWindow.cpp)
	if(HAIKURIME_WITH_RIME)
		target_link_libraries(rime_engine PRIVATE haikurime_rime
			haikurime_platform be)
	else()
		target_link_libraries(rime_engine PRIVATE haikurime_common
			haikurime_platform be)
	endif()
	target_compile_definitions(rime_engine PRIVATE
		HAIKURIME_VERSION="${PROJECT_VERSION}")

	add_executable(engine_ping tools/engine_ping.cpp)
	target_link_libraries(engine_ping PRIVATE haikurime_platform be)

	add_executable(engine_type tools/engine_type.cpp)
	target_link_libraries(engine_type PRIVATE haikurime_platform be)

	add_executable(ime_harness tools/ime_harness.cpp)
	target_link_libraries(ime_harness PRIVATE be)

	add_executable(keyinject tools/keyinject.cpp)
	target_link_libraries(keyinject PRIVATE be)

	add_library(testkeyboard MODULE tools/testkeyboard.cpp)
	target_link_libraries(testkeyboard PRIVATE be)
	set_target_properties(testkeyboard PROPERTIES PREFIX "")
endif()

if(HAIKURIME_WITH_RIME)
	add_executable(rime_smoke tools/rime_smoke.cpp)
	target_link_libraries(rime_smoke PRIVATE haikurime_rime)
endif()

if(HAIKURIME_BUILD_TESTS)
	enable_testing()

	add_executable(portable_tests
		tests/test_main.cpp
		tests/test_common.cpp
		tests/test_keymapper.cpp
		tests/test_composition.cpp
		tests/test_ipc.cpp)
	target_link_libraries(portable_tests PRIVATE haikurime_common)
	add_test(NAME portable COMMAND portable_tests)

	if(CMAKE_SYSTEM_NAME STREQUAL "Haiku")
		add_executable(haiku_tests
			tests/test_main.cpp
			tests/haiku/test_protocol.cpp)
		target_include_directories(haiku_tests PRIVATE tests)
		target_link_libraries(haiku_tests PRIVATE haikurime_platform be)
		add_test(NAME haiku_protocol COMMAND haiku_tests)
	endif()
endif()

include(GNUInstallDirs)

if(CMAKE_SYSTEM_NAME STREQUAL "Haiku")
	add_custom_command(TARGET rime_engine POST_BUILD
		COMMAND rc -o ${CMAKE_BINARY_DIR}/rime_engine.rsrc
			${CMAKE_SOURCE_DIR}/resources/rime_engine.rdef
		COMMAND xres -o $<TARGET_FILE:rime_engine>
			${CMAKE_BINARY_DIR}/rime_engine.rsrc
		COMMENT "Adding background-app flag to rime_engine")

	install(TARGETS rime_method
		DESTINATION add-ons/input_server/methods)
	install(TARGETS rime_engine
		DESTINATION servers)
endif()
