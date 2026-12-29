cmake_minimum_required(VERSION 3.22)
project(ancalor VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(ANCALOR_ENABLE_SANITIZERS "Enable ASan + UBSan for desktop test builds" OFF)
option(ANCALOR_BUILD_TESTS "Build Catch2 unit tests" ON)
option(ANCALOR_ENABLE_NATIVE_ENGINES "Build native ARM64 voice loop linking whisper, llama, and piper" OFF)
set(ANCALOR_DEPS_ROOT "$ENV{HOME}/ancalor" CACHE PATH "Root directory containing built llama.cpp, whisper.cpp, and piper1-gpl")

add_library(ancalor_core STATIC
  core/src/config.cpp
  core/src/emotion_parser.cpp
  core/src/sentence_chunker.cpp
  core/src/state_machine.cpp
  core/src/version.cpp
  core/src/vision_trigger.cpp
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
    core/tests/config_test.cpp
    core/tests/emotion_parser_test.cpp
    core/tests/sentence_chunker_test.cpp
    core/tests/spsc_ring_buffer_test.cpp
    core/tests/state_machine_test.cpp
    core/tests/version_test.cpp
    core/tests/vision_trigger_test.cpp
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

if(ANCALOR_ENABLE_NATIVE_ENGINES)
  add_executable(ancalor_voice_loop
    core/src/native/voice_loop_main.cpp
  )

  target_include_directories(ancalor_voice_loop
    PRIVATE
      ${ANCALOR_DEPS_ROOT}/llama.cpp/include
      ${ANCALOR_DEPS_ROOT}/llama.cpp/ggml/include
      ${ANCALOR_DEPS_ROOT}/whisper.cpp/include
      ${ANCALOR_DEPS_ROOT}/piper1-gpl/libpiper/install/include
  )

  target_link_directories(ancalor_voice_loop
    PRIVATE
      ${ANCALOR_DEPS_ROOT}/llama.cpp/build/bin
      ${ANCALOR_DEPS_ROOT}/whisper.cpp/build/bin
      ${ANCALOR_DEPS_ROOT}/piper1-gpl/libpiper/install/lib
  )

  target_link_libraries(ancalor_voice_loop
    PRIVATE
      ancalor_core
      llama
      whisper
      piper
      ggml
      ggml-base
      ggml-cpu
      onnxruntime
  )

  target_compile_options(ancalor_voice_loop
    PRIVATE
      -Wall
      -Wextra
      -Wpedantic
      -Werror
  )

  option(ANCALOR_BUILD_JNI "Build libancalor_jni.so for the Android APK" OFF)
  if(ANCALOR_BUILD_JNI)
    add_library(ancalor_jni SHARED
      core/src/jni/ancalor_jni.cpp
    )
    target_include_directories(ancalor_jni
      PRIVATE
        ${ANCALOR_DEPS_ROOT}/llama.cpp/include
        ${ANCALOR_DEPS_ROOT}/llama.cpp/ggml/include
        ${ANCALOR_DEPS_ROOT}/whisper.cpp/include
        ${ANCALOR_DEPS_ROOT}/piper1-gpl/libpiper/install/include
    )
    target_link_directories(ancalor_jni
      PRIVATE
        ${ANCALOR_DEPS_ROOT}/llama.cpp/build/bin
        ${ANCALOR_DEPS_ROOT}/whisper.cpp/build/bin
        ${ANCALOR_DEPS_ROOT}/piper1-gpl/libpiper/install/lib
    )
    target_link_libraries(ancalor_jni
      PRIVATE
        ancalor_core
        llama
        whisper
        piper
        ggml
        ggml-base
        ggml-cpu
        onnxruntime
    )
    target_compile_options(ancalor_jni
      PRIVATE
        -Wall
        -Wextra
        -Wpedantic
        -Werror
    )
  endif()
endif()
