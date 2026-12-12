# Run from here after python3 fetch.py. All outputs are outside the source tree.
BUILD := ../tmp/tcg2005
CORE := $(BUILD)/core
LUA := $(CORE)/lua/src
HOST := $(BUILD)/host
ANDROID := $(BUILD)/android
PYTHON ?= python3
NDK_CXX = "$(ANDROID_NDK_HOME)"/toolchains/llvm/prebuilt/*/bin/aarch64-linux-android24-clang++
ANDROID_CXX = $(NDK_CXX) $(FLAGS) -static-libstdc++ -Wl,-z,max-page-size=16384 -Wall -Wextra -Werror
ANDROID_LIBS = -L$(ANDROID) -locgcore
FLAGS := -std=c++17 -I$(CORE) -I$(LUA)
# Mirror the C++ Lua subset in ocgcore/lua/meson.build.
LUA_LIBS := lapi lauxlib lbaselib lcode lctype ldebug ldo ldump lfunc lgc liolib \
            llex lmathlib lmem lobject lopcodes lparser lstate lstring lstrlib \
            ltable ltablib ltm lundump lvm lzio
OBJS := $(patsubst $(CORE)/%.cpp,$(HOST)/%.o,$(wildcard $(CORE)/*.cpp)) \
        $(LUA_LIBS:%=$(HOST)/%.o)
DUEL_SOURCES := duel.cpp controller.cpp controller_protocol.cpp starter_decks.cpp cpu.cpp test_duel.cpp
DUEL_HEADERS := duel.h controller.h controller_protocol.h starter_decks.h cpu.h
.PHONY: test cards android

test: cards $(HOST)/duel-test $(HOST)/import-test
	$(PYTHON) -m unittest -v test_catalog
	$(HOST)/duel-test $(BUILD)/duel.tsv $(BUILD)/scripts

cards:
	$(PYTHON) catalog.py

$(HOST):
	mkdir -p $@

# Keep RTTI consistent with the host test so std::exception catches work on macOS.
$(HOST)/%.o: $(CORE)/%.cpp Makefile $(CORE)/.source $(LUA)/.source | $(HOST)
	$(CXX) $(FLAGS) -DNDEBUG -c $< -o $@

$(HOST)/%.o: $(LUA)/%.c $(CORE)/.source $(LUA)/.source | $(HOST)
	$(CXX) $(FLAGS) -x c++ -include $(CORE)/lua/luaconf-customize.h -c $< -o $@

$(HOST)/duel-test: $(DUEL_SOURCES) $(DUEL_HEADERS) $(OBJS)
	$(CXX) $(FLAGS) -Wall -Wextra -Werror $(DUEL_SOURCES) $(OBJS) -o $@

# Use upstream's own Android build and link the same smoke test against its C API.
android: cards
	test -x "$(ANDROID_NDK_HOME)/ndk-build"
	"$(ANDROID_NDK_HOME)/ndk-build" -C $(CORE) APP_ABI=arm64-v8a APP_PLATFORM=android-24
	mkdir -p $(ANDROID)
	cp $(CORE)/libs/arm64-v8a/libocgcore.so $(ANDROID)/
	$(ANDROID_CXX) $(DUEL_SOURCES) $(ANDROID_LIBS) -o $(ANDROID)/duel-test
	$(ANDROID_CXX) duel.cpp test_rules.cpp $(ANDROID_LIBS) -o $(ANDROID)/rules-test
	$(ANDROID_CXX) duel.cpp profile.cpp test_profile.cpp $(ANDROID_LIBS) -o $(ANDROID)/profile-test

$(HOST)/import-test: test_import.c ../src/pc/mods/import.c ../src/pc/mods/json.c ../src/pc/platform/paths.c | $(HOST)
	$(CC) -D_DARWIN_C_SOURCE -I../src -Wall -Wextra -Werror $^ -lz -o $@
