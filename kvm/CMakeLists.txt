if(NOT WIN32)
    find_package(PkgConfig REQUIRED)
    find_package(Threads REQUIRED)
    pkg_check_modules(LIBFFI REQUIRED libffi)
endif()

file(GLOB_RECURSE KVM_SOURCES CONFIGURE_DEPENDS
    src/*.cpp
)

add_executable(kvm
    ${KVM_SOURCES}
)

target_include_directories(kvm PRIVATE
    include
)

if(WIN32)
    target_link_libraries(kvm PRIVATE
        kernel32
    )
else()
    target_include_directories(kvm PRIVATE
        ${LIBFFI_INCLUDE_DIRS}
    )

    target_link_directories(kvm PRIVATE
        ${LIBFFI_LIBRARY_DIRS}
    )

    target_link_libraries(kvm PRIVATE
        ${LIBFFI_LIBRARIES}
        Threads::Threads
        dl
    )
endif()