cmake_minimum_required(VERSION 3.16)

if(POLICY CMP0135)
    cmake_policy(SET CMP0135 NEW)
endif()

set(CMAKE_OSX_DEPLOYMENT_TARGET "26.0.0" CACHE STRING "Minimum OS X version" FORCE)

project(LearningLLVM VERSION 1.0.0 LANGUAGES CXX C)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(ENABLE_COVERAGE "Enable LLVM coverage" OFF)

set(LLVM_DIR "${CMAKE_CURRENT_SOURCE_DIR}/external/llvm-project/build/lib/cmake/llvm")
find_package(LLVM REQUIRED CONFIG)
message(STATUS "Found LLVM ${LLVM_PACKAGE_VERSION}")

separate_arguments(LLVM_DEFINITIONS_LIST UNIX_COMMAND "${LLVM_DEFINITIONS}")

llvm_map_components_to_libnames(llvm_libs
  Core executionengine mcjit native x86codegen
)

add_library(project_settings INTERFACE)

target_include_directories(project_settings INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_include_directories(project_settings SYSTEM BEFORE INTERFACE
    ${LLVM_INCLUDE_DIRS}
)

target_include_directories(project_settings SYSTEM INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/external/CLI11/include
    ${CMAKE_CURRENT_SOURCE_DIR}/external/multiprecision/include
    ${CMAKE_CURRENT_SOURCE_DIR}/external/magic_enum/include
)

target_compile_definitions(project_settings INTERFACE
    B2_DEPLOYMENT_TARGET="${CMAKE_OSX_DEPLOYMENT_TARGET}"
    ${LLVM_DEFINITIONS_LIST}
    _LIBCPP_ENABLE_CXX17_REMOVED_FEATURES
)

target_compile_options(project_settings INTERFACE
  -Wall -Wextra -Wpedantic -Werror=switch -Wimplicit-fallthrough
    -Wno-deprecated-declarations -Wno-unused-parameter
)

target_link_options(project_settings INTERFACE -fuse-ld=lld)

if(ENABLE_COVERAGE)
    target_compile_options(project_settings INTERFACE
        -fprofile-instr-generate -fcoverage-mapping
    )
    target_link_options(project_settings INTERFACE
        -fprofile-instr-generate -fcoverage-mapping

    )
endif()

add_library(b2_lib OBJECT
    src/frontend.cxx
    src/lexer.cxx
    src/file_io.cxx
    src/parser.cxx
    src/type_check_visitor.cxx
    src/codegen/code_generation_visitor.cxx
    src/codegen/operation_map.cxx
    src/types.cxx
    src/operation.cxx
    src/print_visitor.cxx
)


target_link_libraries(b2_lib
    PUBLIC ${llvm_libs}
    PRIVATE project_settings
)

add_executable(b2 src/main.cxx)

target_link_libraries(b2 PRIVATE
    b2_lib
    project_settings
)

enable_testing()
add_subdirectory(tests)
