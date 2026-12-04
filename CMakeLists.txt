cmake_minimum_required(VERSION 3.20)

project(KIR LANGUAGES CXX)

include(CTest)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_subdirectory(kirc)
add_subdirectory(kvm)
add_subdirectory(kird)

if(BUILD_TESTING)
    add_test(
        NAME async_threads
        COMMAND
            ${CMAKE_COMMAND}
            "-DKIRC=$<TARGET_FILE:kirc>"
            "-DKVM=$<TARGET_FILE:kvm>"
            "-DSOURCE_ROOT=${CMAKE_SOURCE_DIR}"
            "-DBINARY_ROOT=${CMAKE_BINARY_DIR}"
            "-DASYNC_SOURCE=${CMAKE_SOURCE_DIR}/tests/async_threads.kir"
            "-DINVALID_AWAIT_SOURCE=${CMAKE_SOURCE_DIR}/tests/invalid_await.kir"
            "-DASYNC_ERROR_SOURCE=${CMAKE_SOURCE_DIR}/tests/async_error.kir"
            -P "${CMAKE_SOURCE_DIR}/tests/async_threads.cmake"
    )
endif()