#!/bin/sh
set -e

# Run tests and output raw profile directly to build folder
LLVM_PROFILE_FILE="debug/code-%p.profraw" ./debug/tests/run_tests

LLVM_BIN=/usr/local/Cellar/llvm@20/20.1.8/bin
# Merge coverage data
${LLVM_BIN}/llvm-profdata merge -sparse debug/*.profraw -o debug/coverage.profdata

# Generate HTML report (filtered to src/ and include/)
${LLVM_BIN}/llvm-cov show ./debug/tests/run_tests -instr-profile=debug/coverage.profdata -format=html -output-dir=debug/coverage_report src/ include/

# Show summary in terminal (filtered to src/ and include/)
${LLVM_BIN}/llvm-cov report ./debug/tests/run_tests -instr-profile=debug/coverage.profdata src/ include/

