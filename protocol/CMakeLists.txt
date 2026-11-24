set(PROTOCOL_NAME host_protocol)

file(GLOB_RECURSE PROTOCOL_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp
)

add_library(${PROTOCOL_NAME} STATIC
    ${PROTOCOL_SOURCES}
)

target_include_directories(${PROTOCOL_NAME}
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(${PROTOCOL_NAME}
    PUBLIC
        host_common
)

target_compile_options(${PROTOCOL_NAME}
    PUBLIC
        -Wall
        -Wextra
        -Wpedantic
)

if(HOST_BUILD_TESTS)
    add_subdirectory(tests)
endif()
