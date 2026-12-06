SDK_PATH := $(shell xcrun --show-sdk-path 2>/dev/null)
CXX_FLAGS := -std=c++17 -Wall -Wextra -Werror -Isrc
ifneq ($(SDK_PATH),)
  CXX_FLAGS += -isysroot $(SDK_PATH) -isystem $(SDK_PATH)/usr/include/c++/v1
endif

.PHONY: test build-pico clean

test:
	@mkdir -p build-host
	clang++ $(CXX_FLAGS) tests/test_suite.cpp -o build-host/test_suite
	./build-host/test_suite

build-pico:
	cmake -B build-pico -DPICO_BOARD=pico
	cmake --build build-pico

clean:
	rm -rf build-host build-pico
