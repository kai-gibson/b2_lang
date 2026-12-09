#!/bin/sh
set -e

# Run tests and output raw profile directly to build folder
LLVM_PROFILE_FILE="debug/code-%p.profraw" ./debug/tests/run_tests

# Merge coverage data
llvm-profdata merge -sparse debug/*.profraw -o debug/coverage.profdata

# Generate HTML report (filtered to src/ and include/)
llvm-cov show ./debug/tests/run_tests -instr-profile=debug/coverage.profdata -format=html -output-dir=debug/coverage_report src/ include/

# Show summary in terminal (filtered to src/ and include/)
llvm-cov report ./debug/tests/run_tests -instr-profile=debug/coverage.profdata src/ include/
