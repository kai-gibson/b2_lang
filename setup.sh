#!/bin/sh
cmake -Bbuild -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_CXX_COMPILER=clang++ \
  -DENABLE_COVERAGE=ON \
  -DCMAKE_LINKER_TYPE=LLD \
  -DCMAKE_OSX_SYSROOT=$(xcrun --show-sdk-path)

cmake -Bdebug -G Ninja -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_CXX_COMPILER=clang++ \
  -DENABLE_COVERAGE=ON \
  -DCMAKE_LINKER_TYPE=LLD \
  -DCMAKE_OSX_SYSROOT=$(xcrun --show-sdk-path)
