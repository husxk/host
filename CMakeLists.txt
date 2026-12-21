cmake_minimum_required(VERSION 3.20)

project(host
    VERSION 0.1.0
    DESCRIPTION "NAS server"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(GNUInstallDirs)

file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/version "${PROJECT_VERSION}")

set(HOSTFS_CONFIG_DIR "${CMAKE_INSTALL_FULL_SYSCONFDIR}/hostfs")
set(HOSTFS_USER "_hostfs")

# Fixed by systemd: StateDirectory= is always under /var/lib, RuntimeDirectory= under /run.
set(HOSTFS_STATE_DIR   "/var/lib/hostfs")
set(HOSTFS_RUNTIME_DIR "/run/hostfs")
set(HOSTFS_SOCKET_PATH "${HOSTFS_RUNTIME_DIR}/hostfsd.sock")

set(HOSTFS_TCP_ADDRESS "127.0.0.1")
set(HOSTFS_TCP_PORT    7070)

find_path(RAPIDJSON_INCLUDE_DIR rapidjson/document.h REQUIRED)

option(HOST_BUILD_TESTS "Build tests" ON)
option(HOST_COVERAGE "Build with coverage instrumentation" OFF)

if(HOST_COVERAGE)
    add_compile_options(--coverage -O0 -g)
    add_link_options(--coverage)
endif()

if(HOST_BUILD_TESTS)
    enable_testing()
endif()

add_subdirectory(common)
add_subdirectory(protocol)
add_subdirectory(server)
add_subdirectory(cli)

configure_file(dist/hostfsd.json.in dist/hostfsd.json @ONLY)
configure_file(dist/hostfs-cli.json.in dist/hostfs-cli.json @ONLY)

install(FILES
    ${CMAKE_CURRENT_BINARY_DIR}/dist/hostfsd.json
    ${CMAKE_CURRENT_BINARY_DIR}/dist/hostfs-cli.json
    DESTINATION ${HOSTFS_CONFIG_DIR}
)

configure_file(dist/hostfsd.service.in dist/hostfsd.service @ONLY)
configure_file(dist/uninstall.sh.in dist/uninstall.sh @ONLY)

install(FILES
    ${CMAKE_CURRENT_BINARY_DIR}/dist/hostfsd.service
    DESTINATION ${CMAKE_INSTALL_PREFIX}/lib/systemd/system
)

configure_file(dist/hostfs.sysusers.conf.in dist/hostfs.sysusers.conf @ONLY)

install(FILES ${CMAKE_CURRENT_BINARY_DIR}/dist/hostfs.sysusers.conf
    DESTINATION ${CMAKE_INSTALL_PREFIX}/lib/sysusers.d
    RENAME hostfs.conf
)
