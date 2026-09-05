file(GLOB_RECURSE KIRC_SOURCES CONFIGURE_DEPENDS
    src/*.cpp
)

add_executable(kirc
    ${KIRC_SOURCES}
)

target_include_directories(kirc PRIVATE
    include
)