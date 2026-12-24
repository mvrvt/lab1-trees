.PHONY: all rebuild rebuild-release run run-release run-tests run-tests-release clean
.PHONY: build-benchmarks benchmarks benchmark-comparisons

BENCHMARK_PYTHON ?= .venv/bin/python
BENCHMARK_RESULTS ?= results
BENCHMARK_ARGS ?=

all: run

rebuild:
	rm -rf build
	cmake -S . -B build
	cmake --build build

rebuild-release:
	rm -rf build-release 
	cmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
	cmake --build build-release --parallel 4

run: rebuild
	./build/lab1

rebuild_run_release: rebuild-release
	./build-release/lab1

run-release:
	./build-release/lab1

run-tests:
	./build/tests

run-tests-release:
	./build-release/tests

build-benchmarks:
	cmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release -DENABLE_SANITIZERS=OFF
	cmake --build build-release --target benchmarks

benchmarks: build-benchmarks
	./build-release/benchmarks $(BENCHMARK_ARGS) --out "$(BENCHMARK_RESULTS)"
	"$(BENCHMARK_PYTHON)" bench/plot.py "$(BENCHMARK_RESULTS)"

benchmark-comparisons: build-benchmarks
	./build-release/benchmarks --comparisons --max 1000000 $(BENCHMARK_ARGS) --out "$(BENCHMARK_RESULTS)"
	"$(BENCHMARK_PYTHON)" bench/plot.py "$(BENCHMARK_RESULTS)" --comparisons-only

clean:
	rm -rf build
	rm -rf build-release
