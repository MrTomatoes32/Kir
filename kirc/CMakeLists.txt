cmake_minimum_required(VERSION 3.20)
project(kirc LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

file(GLOB_RECURSE KIRC_SOURCES CONFIGURE_DEPENDS
    src/*.cpp
)

find_package(LibArchive REQUIRED)

add_executable(kirc ${KIRC_SOURCES})

target_include_directories(kirc PRIVATE include)
target_link_libraries(kirc PRIVATE LibArchive::LibArchive)
