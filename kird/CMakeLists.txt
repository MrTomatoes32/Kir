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