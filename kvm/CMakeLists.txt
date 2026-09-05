file(GLOB_RECURSE KVM_SOURCES CONFIGURE_DEPENDS
    src/*.cpp
)

add_executable(kvm
    ${KVM_SOURCES}
)

target_include_directories(kvm PRIVATE
    include
)