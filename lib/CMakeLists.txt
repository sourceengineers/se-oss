# Copyright (c) 2025 Source Engineers GmbH, Switzerland
# Licensed under the MIT License, see LICENSE.MIT in the se-oss project root for full terms.
# SPDX-License-Identifier: MIT

include(FetchContent)

if (${SE_OSS_SUPPORT_CBOR})
    message(STATUS "[se-log] Support for CBOR enabled")
    set(WITH_FLOATING_POINT ON CACHE BOOL "" FORCE)
    set(WITH_CBOR2JSON OFF CACHE BOOL "" FORCE)
    set(BUILD_TOOLS OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(
            tinycbor
            GIT_REPOSITORY https://github.com/intel/tinycbor.git
            GIT_TAG v7.0 # need to use main, because cmake version is no release yet
    )
    FetchContent_MakeAvailable(tinycbor)

    # disable warnings from third-party code
    target_compile_options(tinycbor PRIVATE -w)
endif ()

if (${SE_OSS_TESTS})
    include(FetchContent)
    FetchContent_Declare(
            googletest
            GIT_REPOSITORY https://github.com/google/googletest.git
            GIT_TAG        v1.17.0
    )
    FetchContent_MakeAvailable(googletest)

    # disable warnings from third-party code
    foreach (TARGET gtest gtest_main gmock gmock_main)
        target_compile_options(${TARGET} PRIVATE -w)
    endforeach ()
endif ()

if (${SE_OSS_LOG_BENCHMARKS})
    set(BENCHMARK_ENABLE_TESTING OFF CACHE BOOL "" FORCE)
    set(BENCHMARK_ENABLE_INSTALL OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(
            benchmark
            GIT_REPOSITORY https://github.com/google/benchmark.git
            GIT_TAG v1.9.4
    )
    FetchContent_MakeAvailable(benchmark)

    # disable warnings from third-party code
    foreach (TARGET benchmark benchmark_main)
        target_compile_options(${TARGET} PRIVATE -w)
    endforeach ()
endif ()
