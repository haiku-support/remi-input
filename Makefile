# HaikuRime build without CMake.
#
# The project's canonical build system is CMake (see CMakeLists.txt), but
# the current target machine has no cmake package installed and installing
# packages is out of scope for development inside this tree. This Makefile
# builds exactly the same targets with the system compiler so the portable
# core and the native add-on can be compiled and tested locally.
#
# Everything is created below $(BUILD) inside this project directory.

CXX ?= g++
CXXFLAGS ?= -std=c++17 -O2 -g
WARNINGS = -Wall -Wextra -Werror
CPPFLAGS += -Isrc -Ivendor/librime/include -Itests -Isrc/platform
LDFLAGS ?=

BUILD := build
OBJDIR := $(BUILD)/obj

COMMON_SRC := \
	src/common/Types.cpp \
	src/common/Utf8.cpp \
	src/common/Wire.cpp \
	src/platform/haiku/KeyMapper.cpp \
	src/platform/haiku/Composition.cpp \
	src/ipc/EngineClient.cpp \
	src/engine/EngineCore.cpp \
	src/engine/FakeEngine.cpp

HAIKU_SRC := \
	src/platform/haiku/Protocol.cpp \
	src/platform/haiku/LocalTransport.cpp

TEST_SRC := \
	tests/test_main.cpp \
	tests/test_common.cpp \
	tests/test_keymapper.cpp \
	tests/test_composition.cpp \
	tests/test_ipc.cpp

COMMON_OBJ := $(patsubst src/%.cpp,$(OBJDIR)/src/%.o,$(COMMON_SRC))
HAIKU_OBJ := $(patsubst src/%.cpp,$(OBJDIR)/src/%.o,$(HAIKU_SRC))
TEST_OBJ := $(patsubst tests/%.cpp,$(OBJDIR)/tests/%.o,$(TEST_SRC))
HAIKU_TEST_OBJ := $(OBJDIR)/tests/test_main.o \
	$(OBJDIR)/tests/haiku/test_protocol.o

PORTABLE_TESTS := $(BUILD)/tests/portable_tests
HAIKU_TESTS := $(BUILD)/tests/haiku_tests
ADDON := $(BUILD)/RimeMethod.so
ENGINE := $(BUILD)/rime_engine

UNAME_S := $(shell uname -s)
ifeq ($(UNAME_S),Haiku)
HAIKU := 1
endif

.PHONY: all portable haiku check test addon engine live-test clean install-dev

all: test

portable: $(PORTABLE_TESTS)

haiku: addon engine haiku-tests

$(PORTABLE_TESTS): $(TEST_OBJ) $(COMMON_OBJ)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -o $@ $^ $(LDFLAGS)

haiku-tests: $(HAIKU_TESTS)

$(HAIKU_TESTS): $(HAIKU_TEST_OBJ) $(HAIKU_OBJ) $(COMMON_OBJ)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -o $@ $^ -lbe -pthread $(LDFLAGS)

addon: $(ADDON)

$(ADDON): $(OBJDIR)/src/platform/haiku/MethodAddOn.o $(HAIKU_OBJ) \
		$(COMMON_OBJ)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -shared -fPIC -Wl,-soname,RimeMethod.so \
		-o $@ $^ -lbe -pthread $(LDFLAGS)

engine: $(ENGINE)

$(BUILD)/tests/live_ipc: $(OBJDIR)/tests/haiku/test_live_ipc.o $(HAIKU_OBJ) \
		$(COMMON_OBJ)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -o $@ $^ -lbe -pthread $(LDFLAGS)

live-test: $(BUILD)/tests/live_ipc $(ENGINE)
	timeout 60 ./$(BUILD)/tests/live_ipc ./$(ENGINE)

$(ENGINE): $(OBJDIR)/src/engine/EngineService.o $(COMMON_OBJ) $(HAIKU_OBJ)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -o $@ $^ -lbe -pthread $(LDFLAGS)

$(OBJDIR)/%.o: %.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(WARNINGS) -MMD -MP -c $< -o $@

ifeq ($(HAIKU),1)
test: $(PORTABLE_TESTS) $(HAIKU_TESTS) $(ADDON) $(ENGINE)
	$(PORTABLE_TESTS)
	$(HAIKU_TESTS)
	@nm -D $(ADDON) | grep -q ' T instantiate_input_method'
	@echo "native targets built: $(ADDON) $(ENGINE)"
else
test: $(PORTABLE_TESTS)
	$(PORTABLE_TESTS)
endif

check: test

clean:
	rm -rf $(BUILD)

-include $(shell find $(OBJDIR) -name '*.d' 2>/dev/null)
