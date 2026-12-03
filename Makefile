.PHONY: all configure build test asan tsan demo bench format clean

BUILD_DIR ?= build
JOBS ?= $(shell nproc)

all: build test

configure:
	cmake -S . -B $(BUILD_DIR) -DCMAKE_BUILD_TYPE=Release -DSIFT_BUILD_TESTS=ON -DSIFT_BUILD_BENCH=ON -DCMAKE_CXX_COMPILER=g++ -DCMAKE_C_COMPILER=gcc

build: configure
	cmake --build $(BUILD_DIR) -j$(JOBS)

test: build
	ctest --test-dir $(BUILD_DIR) --output-on-failure

asan:
	cmake -S . -B build-asan -DCMAKE_BUILD_TYPE=RelWithDebInfo -DSIFT_ENABLE_ASAN=ON -DSIFT_BUILD_BENCH=OFF -DCMAKE_CXX_COMPILER=g++ -DCMAKE_C_COMPILER=gcc
	cmake --build build-asan -j$(JOBS)
	ctest --test-dir build-asan --output-on-failure

tsan:
	cmake -S . -B build-tsan -DCMAKE_BUILD_TYPE=RelWithDebInfo -DSIFT_ENABLE_TSAN=ON -DSIFT_BUILD_BENCH=OFF -DCMAKE_CXX_COMPILER=g++ -DCMAKE_C_COMPILER=gcc
	cmake --build build-tsan -j$(JOBS)
	ctest --test-dir build-tsan --output-on-failure

bench: build
	./scripts/run_bench.sh

demo: build
	./scripts/run_demo.sh

format:
	find include src tests bench \( -name '*.hpp' -o -name '*.cpp' \) -print0 | xargs -0 clang-format -i

clean:
	rm -rf build build-asan build-tsan
