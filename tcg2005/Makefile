# Run from here after python3 fetch.py. All outputs are outside the source tree.
BUILD := ../tmp/tcg2005
CORE := $(BUILD)/core
LUA := $(CORE)/lua/src
HOST := $(BUILD)/host
ANDROID := $(BUILD)/android
PYTHON ?= python3
FLAGS := -std=c++17 -I$(CORE) -I$(LUA)
# Mirror the C++ Lua subset in ocgcore/lua/meson.build.
LUA_LIBS := lapi lauxlib lbaselib lcode lctype ldebug ldo ldump lfunc lgc liolib \
            llex lmathlib lmem lobject lopcodes lparser lstate lstring lstrlib \
            ltable ltablib ltm lundump lvm lzio
OBJS := $(patsubst $(CORE)/%.cpp,$(HOST)/%.o,$(wildcard $(CORE)/*.cpp)) \
        $(LUA_LIBS:%=$(HOST)/%.o)
.PHONY: test cards android

test: cards $(HOST)/duel-test $(HOST)/import-test
	$(PYTHON) -m unittest -v test_catalog
	$(HOST)/duel-test $(BUILD)/duel.tsv $(BUILD)/scripts

cards:
	$(PYTHON) catalog.py

$(HOST):
	mkdir -p $@

$(HOST)/%.o: $(CORE)/%.cpp $(CORE)/.source $(LUA)/.source | $(HOST)
	$(CXX) $(FLAGS) -DNDEBUG -fno-rtti -c $< -o $@

$(HOST)/%.o: $(LUA)/%.c $(CORE)/.source $(LUA)/.source | $(HOST)
	$(CXX) $(FLAGS) -x c++ -include $(CORE)/lua/luaconf-customize.h -c $< -o $@

$(HOST)/duel-test: duel.cpp duel.h test_duel.cpp $(OBJS)
	$(CXX) $(FLAGS) -Wall -Wextra -Werror duel.cpp test_duel.cpp $(OBJS) -o $@

# Use upstream's own Android build and link the same smoke test against its C API.
android: cards
	test -x "$(ANDROID_NDK_HOME)/ndk-build"
	"$(ANDROID_NDK_HOME)/ndk-build" -C $(CORE) APP_ABI=arm64-v8a APP_PLATFORM=android-24
	mkdir -p $(ANDROID)
	cp $(CORE)/libs/arm64-v8a/libocgcore.so $(ANDROID)/
	$(ANDROID_NDK_HOME)/toolchains/llvm/prebuilt/*/bin/aarch64-linux-android24-clang++ \
	    $(FLAGS) -static-libstdc++ -Wl,-z,max-page-size=16384 -Wall -Wextra -Werror \
	    duel.cpp test_duel.cpp -L$(ANDROID) -locgcore -o $(ANDROID)/duel-test

$(HOST)/import-test: test_import.c ../src/pc/mods/import.c ../src/pc/mods/json.c ../src/pc/platform/paths.c | $(HOST)
	$(CC) -D_DARWIN_C_SOURCE -I../src -Wall -Wextra -Werror $^ -lz -o $@
