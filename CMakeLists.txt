# TraceOrbit — Intelligent Interplanetary Logistics & Investigation System
# C++17 / CMake 3.16+
#
# This configuration intentionally has NO mandatory third-party dependency:
# the core DSA logic must build and be testable independently of Raylib.
#
# Raylib (visualization layer, owned by Ayan) and GoogleTest (recommended test
# framework) are optional and auto-detected. Module libraries and test targets
# are added as each member's implementation lands on main.

cmake_minimum_required(VERSION 3.16)
project(TraceOrbit VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

option(TRACEORBIT_BUILD_TESTS "Enable test discovery (GoogleTest; optional)" OFF)
option(TRACEORBIT_BUILD_UI "Enable Raylib visualization target (optional)" OFF)

# Header-only core interface: shared contracts and configuration.
# Module libraries are registered below (Eshal); other members add theirs the same way.
add_library(traceorbit_core INTERFACE)
target_include_directories(traceorbit_core INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
)
target_compile_features(traceorbit_core INTERFACE cxx_std_17)

if(TRACEORBIT_BUILD_UI)
    find_package(raylib QUIET)
    if(raylib_FOUND)
        add_library(traceorbit_ui INTERFACE)
        target_link_libraries(traceorbit_ui INTERFACE raylib traceorbit_core)
        message(STATUS "TraceOrbit: raylib found — visualization target enabled")
    else()
        message(STATUS "TraceOrbit: raylib NOT found — visualization target disabled; core is unaffected")
    endif()
endif()

if(TRACEORBIT_BUILD_TESTS)
    enable_testing()
    find_package(GTest QUIET)
    if(GTest_FOUND)
        message(STATUS "TraceOrbit: GoogleTest found — register test executables as module tests land")
        # Example for future module PRs:
        #   add_executable(GraphTests tests/GraphTests.cpp src/routing/...)
        #   target_link_libraries(GraphTests PRIVATE traceorbit_core GTest::gtest_main)
        #   add_test(NAME GraphTests COMMAND GraphTests)
    else()
        message(STATUS "TraceOrbit: GoogleTest NOT found — install it or add a vendored copy before tests are enabled")
    endif()
endif()

# ---------------------------------------------------------------------------
# Eshal Ayub: shipment, cargo & economic management (feature/eshal-module).
# Core logic depends only on traceorbit_core; nothing here links Raylib.
# ---------------------------------------------------------------------------
add_library(traceorbit_logistics STATIC
    include/logistics/Economics.cpp
    include/logistics/InputValidation.cpp
    include/logistics/Inventory.cpp
    include/logistics/VehicleManager.cpp
    include/logistics/Marketplace.cpp
    include/logistics/TransactionManager.cpp
    include/logistics/ShipmentManager.cpp
    include/logistics/TradeOptimizer.cpp
    include/logistics/LogisticsService.cpp
)
target_link_libraries(traceorbit_logistics PUBLIC traceorbit_core)

add_library(traceorbit_storage STATIC include/storage/FileManager.cpp)
target_link_libraries(traceorbit_storage PUBLIC traceorbit_logistics)

add_library(traceorbit_app STATIC src/Application.cpp)
target_link_libraries(traceorbit_app PUBLIC traceorbit_storage)

add_executable(TraceOrbit src/main.cpp)
target_link_libraries(TraceOrbit PRIVATE traceorbit_app)

if(TRACEORBIT_BUILD_TESTS)
    enable_testing()
    # Self-contained test executable (no GoogleTest dependency) so the module's
    # tests run on a clean checkout.
    add_executable(ShipmentTests tests/ShipmentTests.cpp)
    target_link_libraries(ShipmentTests PRIVATE traceorbit_app)
    add_test(NAME ShipmentTests COMMAND ShipmentTests)
endif()

message(STATUS "TraceOrbit configured (C++${CMAKE_CXX_STANDARD}, core-only baseline)")
