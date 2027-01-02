# Shortcuts over CMake. Works with both FreeBSD make and GNU make.
BUILD_DIR = out
BUILD_TYPE = RelWithDebInfo

all: configure
	cmake --build $(BUILD_DIR)

configure:
	cmake -S . -B $(BUILD_DIR) -DCMAKE_BUILD_TYPE=$(BUILD_TYPE)

core: configure
	cmake --build $(BUILD_DIR) --target protonbsd_core

cli: configure
	cmake --build $(BUILD_DIR) --target protonbsd

test: all
	ctest --test-dir $(BUILD_DIR) --output-on-failure

install: all
	cmake --install $(BUILD_DIR)

clean:
	cmake -E rm -rf $(BUILD_DIR)

winebsd: configure
	cmake --build $(BUILD_DIR) --target protonbsd_winebsd

graphics backend-hybrid package:
	@echo "'$@' is planned for a later phase: see Documentation/roadmap.md"
	@false

.PHONY: all configure core cli test install clean winebsd graphics backend-hybrid package
