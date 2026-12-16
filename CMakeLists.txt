cmake_minimum_required(VERSION 3.15)
project(UltraLowLatencyHFT VERSION 1.0.0 LANGUAGES CXX)

# ====
# C++ Standard and Compiler Requirements
# ====
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# ====
# Build Type (default to Release with optimizations)
# ====
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

message(STATUS "Build type: ${CMAKE_BUILD_TYPE}")

# ====
# Compiler Flags (Deterministic IEEE-754 by default)
# ====
option(ENABLE_FAST_MATH "Enable -ffast-math (non-IEEE-754; breaks bit-identical determinism)" OFF)
option(ENABLE_NATIVE_ARCH "Enable -march=native -mtune=native for host-specific tuning" OFF)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    # Default Release flags preserve IEEE-754 determinism (no -ffast-math / -march=native)
    set(CMAKE_CXX_FLAGS_RELEASE
        "-O3 -DNDEBUG -flto -funroll-loops -finline-functions -fomit-frame-pointer -pthread"
    )

    if(ENABLE_FAST_MATH)
        string(APPEND CMAKE_CXX_FLAGS_RELEASE " -ffast-math")
        message(WARNING "ENABLE_FAST_MATH=ON: strict IEEE-754 determinism is disabled.")
    endif()

    if(ENABLE_NATIVE_ARCH)
        string(APPEND CMAKE_CXX_FLAGS_RELEASE " -march=native -mtune=native")
    endif()

    # Additional flags for warnings and allocator hygiene
    add_compile_options(
        -Wall -Wextra -Wpedantic
        -Wno-unused-parameter
        -fno-builtin-malloc -fno-builtin-calloc
        -fno-builtin-realloc -fno-builtin-free
    )

    # Link-time optimization (Release only; avoids slow Debug links)
    if(CMAKE_BUILD_TYPE STREQUAL "Release")
        set(CMAKE_INTERPROCEDURAL_OPTIMIZATION TRUE)
    endif()

    # Debug flags (portable, no -march=native by default)
    set(CMAKE_CXX_FLAGS_DEBUG "-g -O1 -pthread")

elseif(CMAKE_CXX_COMPILER_ID MATCHES "MSVC")
    # MSVC optimization flags
    set(CMAKE_CXX_FLAGS_RELEASE "/O2 /Oi /Ot /GL /DNDEBUG /arch:AVX2")
    set(CMAKE_CXX_FLAGS_DEBUG "/Od /Zi")
endif()

# Enable sanitizers for debug builds
option(ENABLE_ASAN "Enable Address Sanitizer" OFF)
option(ENABLE_TSAN "Enable Thread Sanitizer" OFF)

if(ENABLE_ASAN)
    add_compile_options(-fsanitize=address -fno-omit-frame-pointer)
    add_link_options(-fsanitize=address)
endif()

if(ENABLE_TSAN)
    add_compile_options(-fsanitize=thread)
    add_link_options(-fsanitize=thread)
endif()

# ====
# Platform-specific optimizations
# ====
if(APPLE)
    # Enable non-optimal build on Mac (ARM64) for development
    add_compile_definitions(ALLOW_NON_OPTIMAL_BUILD)
    message(WARNING "Building on macOS (Apple Silicon). Production optimizations disabled.")
endif()

if(UNIX AND NOT APPLE)
    # Linux-specific: prepare for kernel bypass and DPDK
    add_compile_definitions(
        _GNU_SOURCE
        __STDC_LIMIT_MACROS
        __STDC_CONSTANT_MACROS
    )
endif()

# Link with pthread for atomic operations and threading (all Unix systems)
set(THREADS_PREFER_PTHREAD_FLAG ON)
find_package(Threads REQUIRED)

# ====
# Find Dependencies
# ====
if(APPLE)
    set(Boost_NO_SYSTEM_PATHS ON)
    set(Boost_ROOT /opt/homebrew)
endif()

find_package(Boost CONFIG QUIET)
if(NOT Boost_FOUND)
    find_package(Boost REQUIRED)
endif()
find_package(OpenSSL REQUIRED)
if(APPLE)
    include_directories(/opt/homebrew/include)
    link_directories(/opt/homebrew/lib)
endif()

# ====
# Include Directories
# ====
include_directories(${PROJECT_SOURCE_DIR}/include)
include_directories(${Boost_INCLUDE_DIRS})
include_directories(${OPENSSL_INCLUDE_DIR})

# ====
# Source Files
# ====
set(SOURCES
    src/main.cpp
)

# ====
# Executable Targets
# ====
add_executable(hft_system ${SOURCES})
add_executable(backtest_demo src/backtest_demo.cpp)

# ====
# Linking
# ====
if(UNIX)
    target_link_libraries(hft_system PRIVATE Threads::Threads OpenSSL::SSL OpenSSL::Crypto)
    target_link_libraries(backtest_demo PRIVATE Threads::Threads OpenSSL::SSL OpenSSL::Crypto)
    
    if(Boost_FOUND)
        target_include_directories(hft_system PRIVATE ${Boost_INCLUDE_DIRS})
        target_include_directories(backtest_demo PRIVATE ${Boost_INCLUDE_DIRS})
    endif()
    
    # Link with real-time extensions for high-resolution timers (Linux only)
    if(NOT APPLE)
        target_link_libraries(hft_system PRIVATE rt)
        target_link_libraries(backtest_demo PRIVATE rt)
    endif()
    
    # Link with Rust library if available
    if(EXISTS "${PROJECT_SOURCE_DIR}/target/release/libhft_rust_core.a")
        target_link_libraries(hft_system PRIVATE 
            "${PROJECT_SOURCE_DIR}/target/release/libhft_rust_core.a")
        message(STATUS "Rust library found and linked")
    endif()
endif()

# ====
# CPU Affinity and NUMA (optional)
# ====
option(ENABLE_NUMA "Enable NUMA optimizations" OFF)
if(ENABLE_NUMA)
    find_library(NUMA_LIB numa)
    if(NUMA_LIB)
        target_link_libraries(hft_system PRIVATE ${NUMA_LIB})
        target_compile_definitions(hft_system PRIVATE ENABLE_NUMA)
        message(STATUS "NUMA support enabled: ${NUMA_LIB}")
    endif()
endif()

# ====
# Installation
# ====
install(TARGETS hft_system DESTINATION bin)

# ====
# Testing (optional)
# ====
option(BUILD_TESTS "Build unit tests" OFF)
if(BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

# ====
# Print Configuration Summary
# ====
message(STATUS "")
message(STATUS "=== Ultra-Low-Latency HFT System Configuration ===")
message(STATUS "Compiler: ${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION}")
message(STATUS "Build Type: ${CMAKE_BUILD_TYPE}")
message(STATUS "C++ Standard: C++${CMAKE_CXX_STANDARD}")
message(STATUS "LTO Enabled: ${CMAKE_INTERPROCEDURAL_OPTIMIZATION}")
message(STATUS "NUMA Enabled: ${ENABLE_NUMA}")
message(STATUS "Install Prefix: ${CMAKE_INSTALL_PREFIX}")
message(STATUS "==================================================")
message(STATUS "")
