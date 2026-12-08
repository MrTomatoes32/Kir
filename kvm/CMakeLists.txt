cmake_minimum_required(VERSION 3.20)
project(kvm LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT WIN32)
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
        pkg_check_modules(LIBFFI QUIET libffi)
        pkg_check_modules(LIBCURL_PC QUIET IMPORTED_TARGET libcurl)
    endif()

    # pkg-config is not present on every toolchain. Fall back to the
    # standard header/library search paths when the development package
    # exposes libffi directly.
    if(NOT LIBFFI_FOUND)
        find_path(LIBFFI_INCLUDE_DIRS NAMES ffi.h REQUIRED)
        find_library(LIBFFI_LIBRARIES NAMES ffi libffi REQUIRED)
    endif()
else()
    find_path(LIBFFI_INCLUDE_DIRS ffi.h REQUIRED)
    find_library(LIBFFI_LIBRARIES NAMES ffi libffi REQUIRED)
endif()

find_package(Threads REQUIRED)
find_package(LibArchive REQUIRED)

if(TARGET PkgConfig::LIBCURL_PC)
    set(KVM_CURL_TARGET PkgConfig::LIBCURL_PC)
else()
    find_package(CURL REQUIRED)
    set(KVM_CURL_TARGET CURL::libcurl)
endif()

if(NOT WIN32)
    # Some distributions expose libarchive's compression dependencies only
    # through the runtime linker cache, not through its CMake imported target.
    find_library(KVM_ZSTD_LIBRARY NAMES zstd)
endif()

file(GLOB_RECURSE KVM_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
)

if(WIN32)
    list(FILTER KVM_SOURCES EXCLUDE REGEX ".*/kffi_linux\\.cpp$")
else()
    list(FILTER KVM_SOURCES EXCLUDE REGEX ".*/kffi_windows\\.cpp$")
endif()

add_executable(kvm ${KVM_SOURCES})

target_include_directories(kvm PRIVATE
    include
    ${LIBFFI_INCLUDE_DIRS}
)

if(NOT WIN32)
    target_link_directories(kvm PRIVATE
        ${LIBFFI_LIBRARY_DIRS}
    )
endif()

target_link_libraries(kvm PRIVATE
    ${LIBFFI_LIBRARIES}
    Threads::Threads
    LibArchive::LibArchive
    ${KVM_CURL_TARGET}
)

if(NOT WIN32 AND KVM_ZSTD_LIBRARY)
    target_link_libraries(kvm PRIVATE ${KVM_ZSTD_LIBRARY})
endif()

if(WIN32)
    target_compile_definitions(kvm PRIVATE NOMINMAX)
    target_link_libraries(kvm PRIVATE
        kernel32
        ws2_32
    )
else()
    target_link_libraries(kvm PRIVATE dl)
endif()