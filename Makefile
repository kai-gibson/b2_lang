.PHONY: build debug_build test run

build:
	cmake --build build

TESTS ?= "*"
test: debug_build
	./debug/tests/run_tests --gtest_filter=$(TESTS)

debug_build:
	cmake --build debug

run: debug_build
	./debug/b2 examples/test.b --output-llvm --output-ast
