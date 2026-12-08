cmake_minimum_required(VERSION 3.20)
project(kird LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

file(GLOB_RECURSE KIRD_SOURCES CONFIGURE_DEPENDS
    src/*.cpp
)

add_executable(kird
    ${KIRD_SOURCES}
    ../kvm/src/decoder.cpp
)

target_include_directories(kird PRIVATE
    include
    ../kvm/include
)
