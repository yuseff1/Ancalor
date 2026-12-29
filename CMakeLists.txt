cmake_minimum_required(VERSION 3.22)
project(ancalor VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(ANCALOR_ENABLE_SANITIZERS "Enable ASan + UBSan for desktop test builds" OFF)
option(ANCALOR_BUILD_TESTS "Build Catch2 unit tests" ON)

add_library(ancalor_core STATIC
  core/src/version.cpp
)

target_include_directories(ancalor_core
  PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/core/include
)

target_compile_options(ancalor_core
  PRIVATE
    -Wall
    -Wextra
    -Wpedantic
    -Werror
)

if(ANCALOR_ENABLE_SANITIZERS)
  target_compile_options(ancalor_core PUBLIC -fsanitize=address,undefined -fno-omit-frame-pointer)
  target_link_options(ancalor_core PUBLIC -fsanitize=address,undefined)
endif()

if(ANCALOR_BUILD_TESTS)
  enable_testing()
  find_package(Catch2 3 REQUIRED)

  add_executable(ancalor_tests
    core/tests/version_test.cpp
  )

  target_link_libraries(ancalor_tests
    PRIVATE
      ancalor_core
      Catch2::Catch2WithMain
  )

  target_compile_options(ancalor_tests
    PRIVATE
      -Wall
      -Wextra
      -Wpedantic
      -Werror
  )

  add_test(NAME ancalor_unit_tests COMMAND ancalor_tests)
endif()
