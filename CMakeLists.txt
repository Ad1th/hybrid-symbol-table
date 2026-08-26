cmake_minimum_required(VERSION 3.20)
project(HybridSymbolTable VERSION 1.0.0 LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

# Strict warnings
if(MSVC)
    add_compile_options(/W4 /WX)
else()
    add_compile_options(-Wall -Wextra -Wpedantic -Wno-unused-parameter)
endif()

include_directories(include)

# -----------------------------------------------------------------------------
# Core Library Target
# -----------------------------------------------------------------------------
add_library(hst_core STATIC
    src/arena.c
    src/interner.c
    src/hash.c
    src/cache.c
    src/ordered_index.c
    src/scope.c
    src/metrics.c
    src/hst.c
)
target_include_directories(hst_core PUBLIC include src)

# -----------------------------------------------------------------------------
# Baselines Library Target
# -----------------------------------------------------------------------------
add_library(hst_baselines STATIC
    baselines/linear/linear_table.c
    baselines/avl/avl_table.c
    baselines/chained_hash/chained_hash_table.c
)
target_include_directories(hst_baselines PUBLIC baselines baselines/linear baselines/avl baselines/chained_hash)

# -----------------------------------------------------------------------------
# C-Subset Compiler Frontend Library Target
# -----------------------------------------------------------------------------
add_library(hst_compiler STATIC
    compiler/lexer.c
    compiler/parser.c
    compiler/semantic.c
    compiler/ir.c
)
target_include_directories(hst_compiler PUBLIC compiler include)
target_link_libraries(hst_compiler PUBLIC hst_core)

# -----------------------------------------------------------------------------
# Executable Targets
# -----------------------------------------------------------------------------
# 1. Compiler Main Demo CLI
add_executable(hst-demo compiler/compiler_main.c)
target_link_libraries(hst-demo PRIVATE hst_compiler hst_core)

# 2. Benchmark Suite Executable
add_executable(hst-benchmark benchmarks/benchmark.c)
target_link_libraries(hst-benchmark PRIVATE hst_core hst_baselines)

# -----------------------------------------------------------------------------
# Testing Infrastructure
# -----------------------------------------------------------------------------
enable_testing()

add_library(unity STATIC tests/unity/unity.c)
target_include_directories(unity PUBLIC tests/unity)

macro(add_hst_test TEST_NAME SOURCE_FILE)
    add_executable(${TEST_NAME} ${SOURCE_FILE})
    target_link_libraries(${TEST_NAME} PRIVATE hst_compiler hst_core hst_baselines unity)
    target_include_directories(${TEST_NAME} PRIVATE src baselines compiler)
    add_test(NAME ${TEST_NAME} COMMAND ${TEST_NAME})
endmacro()

add_hst_test(test_arena tests/unit/test_arena.c)
add_hst_test(test_interner tests/unit/test_interner.c)
add_hst_test(test_scope tests/unit/test_scope.c)
add_hst_test(test_hash tests/unit/test_hash.c)
add_hst_test(test_cache tests/unit/test_cache.c)
add_hst_test(test_ordered_index tests/unit/test_ordered_index.c)
add_hst_test(test_compiler tests/unit/test_compiler.c)
add_hst_test(test_integration tests/integration/test_integration.c)
add_hst_test(test_correctness tests/correctness/test_correctness.c)
add_hst_test(test_namespaces tests/correctness/test_namespaces.c)
add_hst_test(test_differential tests/regression/test_differential.c)
