cmake_minimum_required(VERSION 3.16)
project(FuzzerVuln VERSION 1.0.0 LANGUAGES C CXX)

if(NOT WIN32)
    message(FATAL_ERROR "FuzzerVuln only supports Windows")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_compile_definitions(NOMINMAX _CRT_SECURE_NO_WARNINGS)

enable_testing()
add_subdirectory(src)
add_subdirectory(tests)

install(TARGETS fuzzer_engine gui_app example_target DESTINATION bin)
