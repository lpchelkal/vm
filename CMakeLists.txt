cmake_minimum_required(VERSION 3.16)
project(vm LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_compile_options(-Wall -Wextra -Wpedantic)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_library(vm_core
    src/core/vm.cpp
    src/heap/heap.cpp
    src/gc/gc.cpp
)
target_include_directories(vm_core PUBLIC src)

add_library(vm_loader src/loader/loader.cpp)
target_link_libraries(vm_loader PUBLIC vm_core)

add_library(vm_verifier src/verifier/verifier.cpp)
target_link_libraries(vm_verifier PUBLIC vm_core)

add_library(vm_compiler
    src/compiler/lexer.cpp
    src/compiler/parser.cpp
    src/compiler/generator.cpp
)
target_link_libraries(vm_compiler PUBLIC vm_core)

add_executable(vm src/main.cpp)
target_link_libraries(vm PRIVATE vm_compiler vm_loader vm_verifier vm_core)

include(FetchContent)
FetchContent_Declare(
  googletest
  GIT_REPOSITORY https://github.com/google/googletest.git
  GIT_TAG        v1.15.2
)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

enable_testing()

add_executable(vm_tests
    tests/vm_tests.cpp
    tests/test_loader.cpp
    tests/test_vm_core.cpp
    tests/test_verifier.cpp
    tests/test_compiler.cpp
)

target_link_libraries(vm_tests PRIVATE
    GTest::gtest_main
    vm_compiler
    vm_loader
    vm_verifier
    vm_core
)

include(GoogleTest)
gtest_discover_tests(vm_tests)

foreach(target vm vm_core vm_loader vm_verifier vm_compiler vm_tests)
    target_compile_options(${target} PRIVATE --coverage -O0 -g)
    target_link_options(${target} PRIVATE --coverage)
endforeach()