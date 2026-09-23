find_package(PkgConfig REQUIRED)
pkg_check_modules(LIBFFI REQUIRED libffi)

file(GLOB_RECURSE KVM_SOURCES CONFIGURE_DEPENDS
    src/*.cpp
)

add_executable(kvm
    ${KVM_SOURCES}
)

target_include_directories(kvm PRIVATE
    include
    ${LIBFFI_INCLUDE_DIRS}
)

target_link_directories(kvm PRIVATE
    ${LIBFFI_LIBRARY_DIRS}
)

target_link_libraries(kvm PRIVATE
    ${LIBFFI_LIBRARIES}
    dl
)