cmake_minimum_required(VERSION 3.15)
project(eventchains_cpp VERSION 3.1.0 LANGUAGES CXX)

# Require C++17
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Compiler warnings (relaxed for MSVC on Windows)
if(MSVC)
    add_compile_options(/W4)
    # Disable specific warnings that are too noisy
    add_compile_options(/wd4100)  # Unreferenced formal parameter
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# Header-only library interface
add_library(eventchains INTERFACE)
target_include_directories(eventchains INTERFACE
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
        $<INSTALL_INTERFACE:include>
)

# Threading support
find_package(Threads REQUIRED)

# Examples executable
add_executable(examples examples.cpp)
target_link_libraries(examples PRIVATE eventchains Threads::Threads)

# Tests executable
add_executable(tests tests.cpp)
target_link_libraries(tests PRIVATE eventchains Threads::Threads)

# Set examples as the default target for CLion
set_property(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} PROPERTY VS_STARTUP_PROJECT examples)

# Installation
install(FILES eventchains.hpp
        DESTINATION include
)

# Enable testing
enable_testing()
add_test(NAME run_tests COMMAND tests)
add_test(NAME run_examples COMMAND examples)