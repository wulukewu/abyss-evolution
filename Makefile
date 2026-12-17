# Shortcuts over the CMake presets for macOS and Linux (Windows: use the cmake commands in README).
#   make          build the desktop game (desktop-release)
#   make run      build, then play
#   make demo     build, then play in demo mode with the backdoor keys
#   make test     build, then run CTest
# Extra game flags go in ARGS, e.g. `make demo ARGS=--no-audio`; another preset in PRESET,
# e.g. `make test PRESET=headless-release` on a machine without a desktop.

PRESET ?= desktop-release
BUILD := build/$(PRESET)
GAME := $(BUILD)/abyss
JOBS ?= $(shell getconf _NPROCESSORS_ONLN 2>/dev/null || echo 4)
ARGS ?=

.DEFAULT_GOAL := build
.PHONY: build run demo test clean help

# Configure once; later builds let CMake re-run itself when CMakeLists.txt changes.
$(BUILD)/CMakeCache.txt:
	cmake --preset $(PRESET)

build: $(BUILD)/CMakeCache.txt
	cmake --build --preset $(PRESET) --parallel $(JOBS)

run: build
	./$(GAME) $(ARGS)

demo: build
	./$(GAME) --demo-mode $(ARGS)

test: build
	ctest --preset $(PRESET) --no-tests=error --output-on-failure

clean:
	cmake --build --preset $(PRESET) --target clean

help:
	@sed -n '2,8s/^# \{0,1\}//p' $(firstword $(MAKEFILE_LIST))
