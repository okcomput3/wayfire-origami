# Copyright (C) 2026 Andrew Pliatsikas <futurebytestore@gmail.com>
# Swan 3D and Wayfire port contributions, 2026-12-12
# Native /way/wayfire ABI 20260801. Avoid falling back to the system Wayfire.
PREFIX := /way/wayfire
PKG_CONFIG_PATH := $(PREFIX)/lib/x86_64-linux-gnu/pkgconfig:/way/deps/lib/x86_64-linux-gnu/pkgconfig:/way/deps/lib/pkgconfig
export PKG_CONFIG_PATH
WFPC = PKG_CONFIG_PATH="$(PKG_CONFIG_PATH)" pkg-config
CXXFLAGS ?= -O2 -g0
FLAGS = -std=c++20 -Wall -Wextra -Wno-unused-parameter -Wno-deprecated -DWLR_USE_UNSTABLE -Isrc -Ibuild
all: build/libairplane3d.so
build:
	mkdir -p build
build/%.h: src/airplane.% | build
	glslangValidator -V --vn airplane_$* -o $@ $<
build/libairplane3d.so: src/plugin.cpp src/fold.hpp src/swan.hpp src/gles.hpp src/software.hpp build/vert.h build/frag.h | build
	test "$$($(WFPC) --variable=prefix wayfire)" = "$(PREFIX)"
	test "$$($(WFPC) --variable=pluginabi wayfire)" = 20260801
	$(CXX) $(FLAGS) $(CXXFLAGS) -fPIC -shared -Wl,-z,nodelete $$($(WFPC) --cflags wayfire) $< -o $@.new $$($(WFPC) --libs wayfire)
	mv $@.new $@
build/test: tests/test.cpp src/fold.hpp src/swan.hpp src/software.hpp | build
	$(CXX) $(FLAGS) $(CXXFLAGS) $< -o $@
test: all build/test
	python3 tests/menus.py
	./build/test
	for stage in frag vert; do glslangValidator -V src/airplane.$$stage -o build/$$stage.spv && spirv-val build/$$stage.spv || exit 1; done
clean:
	rm -rf build
.PHONY: all clean test
