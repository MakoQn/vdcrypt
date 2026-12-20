cmake_minimum_required(VERSION 4.3)

project(vdcrypt
    VERSION 0.1.0
    DESCRIPTION "User-space LUKS2 virtual disk encryption module over libcryptsetup"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 26)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(VDCRYPT_BUILD_TYPE "${CMAKE_BUILD_TYPE}")
if(NOT VDCRYPT_BUILD_TYPE)
    set(VDCRYPT_BUILD_TYPE "Unspecified")
endif()

set(VDCRYPT_PLATFORM_TAG "${CMAKE_SYSTEM_NAME}-${CMAKE_SYSTEM_PROCESSOR}-${VDCRYPT_BUILD_TYPE}")
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/bin/${VDCRYPT_PLATFORM_TAG}")

file(CREATE_LINK
    "${CMAKE_BINARY_DIR}/compile_commands.json"
    "${CMAKE_SOURCE_DIR}/compile_commands.json"
    SYMBOLIC
)

find_package(PkgConfig REQUIRED)
pkg_check_modules(CRYPTSETUP REQUIRED IMPORTED_TARGET libcryptsetup)

include(GNUInstallDirs)
include(FetchContent)

FetchContent_Declare(
    CLI11
    GIT_REPOSITORY https://github.com/CLIUtils/CLI11.git
    GIT_TAG        v2.7.2
    GIT_SHALLOW    TRUE
    EXCLUDE_FROM_ALL
)

FetchContent_Declare(
    Catch2
    GIT_REPOSITORY https://github.com/catchorg/Catch2.git
    GIT_TAG        v3.16.1
    GIT_SHALLOW    TRUE
    EXCLUDE_FROM_ALL
)

FetchContent_MakeAvailable(CLI11 Catch2)

add_library(vdcrypt_domain STATIC
    src/vdcrypt/domain/value_objects.cpp
)
target_include_directories(vdcrypt_domain
    PUBLIC  ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src
)
target_compile_features(vdcrypt_domain PUBLIC cxx_std_26)
target_compile_options(vdcrypt_domain PRIVATE
    -Wall -Wextra -Wpedantic -Werror
)

add_library(vdcrypt_application STATIC
    src/vdcrypt/application/use_case_requests.cpp
    src/vdcrypt/application/create_container_use_case.cpp
    src/vdcrypt/application/open_container_use_case.cpp
    src/vdcrypt/application/close_container_use_case.cpp
    src/vdcrypt/application/manage_key_slots_use_case.cpp
    src/vdcrypt/application/header_backup_use_case.cpp
    src/vdcrypt/application/inspect_volume_use_case.cpp
)
target_include_directories(vdcrypt_application
    PUBLIC  ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src
)
target_link_libraries(vdcrypt_application
    PUBLIC vdcrypt_domain
)
target_compile_options(vdcrypt_application PRIVATE
    -Wall -Wextra -Wpedantic -Werror
)

add_library(vdcrypt_infrastructure STATIC
    src/vdcrypt/infrastructure/file_descriptor_guard.cpp
    src/vdcrypt/infrastructure/secure_buffer.cpp
    src/vdcrypt/infrastructure/signal_handler.cpp
    src/vdcrypt/infrastructure/terminal_secret_provider.cpp
    src/vdcrypt/infrastructure/linux_loop_device_adapter.cpp
    src/vdcrypt/infrastructure/linux_filesystem_adapter.cpp
    src/vdcrypt/infrastructure/syslog_audit_logger.cpp
    src/vdcrypt/infrastructure/crypt_device_handle.cpp
    src/vdcrypt/infrastructure/libcryptsetup_volume_adapter.cpp
    src/vdcrypt/infrastructure/libcryptsetup_diagnostics_adapter.cpp
    src/vdcrypt/infrastructure/libcryptsetup_key_slot_adapter.cpp
    src/vdcrypt/infrastructure/libcryptsetup_header_adapter.cpp
)
target_include_directories(vdcrypt_infrastructure PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)
target_link_libraries(vdcrypt_infrastructure
    PUBLIC  vdcrypt_domain
    PRIVATE PkgConfig::CRYPTSETUP
)
target_compile_options(vdcrypt_infrastructure PRIVATE
    -Wall -Wextra -Wpedantic -Werror
)

add_executable(vdcrypt
    src/vdcrypt/main.cpp
    src/vdcrypt/presentation/container_command.cpp
    src/vdcrypt/presentation/create_cli_module.cpp
    src/vdcrypt/presentation/open_cli_module.cpp
    src/vdcrypt/presentation/close_cli_module.cpp
    src/vdcrypt/presentation/key_cli_module.cpp
    src/vdcrypt/presentation/header_cli_module.cpp
    src/vdcrypt/presentation/diagnostics_cli_module.cpp
    src/vdcrypt/presentation/cli_router.cpp
)
target_include_directories(vdcrypt PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)
target_link_libraries(vdcrypt PRIVATE
    vdcrypt_application
    vdcrypt_infrastructure
    CLI11::CLI11
)
target_compile_options(vdcrypt PRIVATE
    -Wall -Wextra -Wpedantic -Werror
)

include(CTest)
if(BUILD_TESTING)
    list(APPEND CMAKE_MODULE_PATH ${catch2_SOURCE_DIR}/extras)
    include(Catch)

    add_executable(vdcrypt_unit_tests
        tests/unit/domain_tests.cpp
        tests/unit/fake_ports.cpp
        tests/unit/application_tests.cpp
    )
    target_link_libraries(vdcrypt_unit_tests PRIVATE
        vdcrypt_application
        Catch2::Catch2WithMain
    )
    target_compile_options(vdcrypt_unit_tests PRIVATE
        -Wall -Wextra -Wpedantic -Werror
    )
    catch_discover_tests(vdcrypt_unit_tests)
endif()

install(TARGETS vdcrypt
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

install(FILES
    packaging/vdcrypt-loop@.service
    packaging/crypttab.example
    README.md
    DESTINATION ${CMAKE_INSTALL_DOCDIR}
)

set(CPACK_GENERATOR "RPM")
set(CPACK_PACKAGE_NAME "vdcrypt")
set(CPACK_PACKAGE_VERSION ${PROJECT_VERSION})
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "LUKS2 virtual disk encryption utility")
set(CPACK_PACKAGING_INSTALL_PREFIX "/usr")

set(CPACK_RPM_PACKAGE_RELEASE "1")
set(CPACK_RPM_PACKAGE_LICENSE "MIT")
set(CPACK_RPM_PACKAGE_REQUIRES "cryptsetup-libs, e2fsprogs, util-linux")
set(CPACK_RPM_FILE_NAME
    "${PROJECT_NAME}-${PROJECT_VERSION}-${CPACK_RPM_PACKAGE_RELEASE}.${CMAKE_SYSTEM_PROCESSOR}.rpm"
)

include(CPack)