set(APP_NAME hostfsd)
set(CORE_NAME host_core)

file(GLOB_RECURSE HOST_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp
)

add_library(${CORE_NAME} STATIC
    ${HOST_SOURCES}
)

target_include_directories(${CORE_NAME}
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(${CORE_NAME}
    PUBLIC
        host_common
        host_protocol
)

target_compile_options(${CORE_NAME}
    PUBLIC
        -Wall
        -Wextra
        -Wpedantic
)

add_executable(${APP_NAME}
    main.cpp
)

target_link_libraries(${APP_NAME}
    PRIVATE
        ${CORE_NAME}
)

target_compile_definitions(${APP_NAME}
    PRIVATE
        HOSTFS_CONFIG_DIR="${HOSTFS_CONFIG_DIR}"
)

install(TARGETS ${APP_NAME}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

if(HOST_BUILD_TESTS)
    add_subdirectory(tests)
endif()
