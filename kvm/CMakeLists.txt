if(NOT WIN32)
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(LIBFFI REQUIRED libffi)
else()
    find_path(LIBFFI_INCLUDE_DIRS ffi.h REQUIRED)
    find_library(LIBFFI_LIBRARIES NAMES ffi libffi REQUIRED)
endif()

find_package(Threads REQUIRED)
find_package(LibArchive REQUIRED)
find_package(CURL REQUIRED)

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
    CURL::libcurl
)

if(WIN32)
    target_compile_definitions(kvm PRIVATE NOMINMAX)
    target_link_libraries(kvm PRIVATE
        kernel32
        ws2_32
    )
else()
    target_link_libraries(kvm PRIVATE dl)
endif()