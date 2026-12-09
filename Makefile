.PHONY: build debug_build test

build:
	cmake --build build

debug_build:
	cmake --build debug

TESTS ?= "*"
test: debug_build
	./debug/tests/run_tests --gtest_filter=$(TESTS)
