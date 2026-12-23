.PHONY: all rebuild rebuild-release run run-release run-tests run-tests-release clean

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

run-release: rebuild-release
	./build-release/lab1

run-tests:
	./build/tests

run-tests-release:
	./build-release/tests

benchmarks: rebuild-release
	python3 bench/plot.py

clean:
	rm -rf build
	rm -rf build-release
