cmake_minimum_required(VERSION 3.25)

project(Valtor VERSION 0.1.0 LANGUAGES C CXX)

option(VALTOR_BUILD_APP "Build the app and plugins, which need JUCE" ON)
option(VALTOR_BUILD_TESTS "Build the automated tests" ON)
option(VALTOR_SANITIZE "Build with address and undefined behaviour checks (GCC and Clang)" OFF)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)
set(CMAKE_VISIBILITY_INLINES_HIDDEN ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
# Includes the Microsoft runtime, so that users don't have to install it.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(ValtorTargets)

if(VALTOR_SANITIZE)
    add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
    add_link_options(-fsanitize=address,undefined)
endif()

add_subdirectory(external)
add_subdirectory(engine)
add_subdirectory(model)
if(VALTOR_BUILD_APP)
    add_subdirectory(ui)
    add_subdirectory(plugin)
    add_subdirectory(standalone)
endif()

if(VALTOR_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
