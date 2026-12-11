set(CMAKE_POLICY_VERSION_MINIMUM 3.5)
cmake_minimum_required(VERSION 3.24)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_FOLDER "${CMAKE_FOLDER}/openDAQ")

add_subdirectory(cmake)

set(SDK_NAME "${OPENDAQ_SDK_NAME}")
set(SDK_TARGET_NAME "${OPENDAQ_SDK_TARGET_NAME}")
set(SDK_TARGET_NAMESPACE "${OPENDAQ_SDK_TARGET_NAMESPACE}")

set(SDK_OPTION_PREFIX OPENDAQ)

list(APPEND CMAKE_MESSAGE_CONTEXT ${SDK_NAME})

opendaq_read_file_contents("${CMAKE_CURRENT_LIST_DIR}/opendaq_version" package_version)
opendaq_get_version_major_minor_patch("${package_version}" package_version_major_minor_patch)

set(OPENDAQ_IS_RELEASE_VERSION OFF)
if (package_version MATCHES "^[0-9]+\\.[0-9]+\\.[0-9]+$")
    set(OPENDAQ_IS_RELEASE_VERSION ON)
endif()

# defined as cache variable to be visible by any project
set(OPENDAQ_PACKAGE_VERSION "${package_version_major_minor_patch}" CACHE INTERNAL "openDAQ SDK version")

# 32-bit Linux cross-compilation setup (must be before any project())
if (NOT DEFINED PROJECT_NAME AND OPENDAQ_FORCE_COMPILE_32BIT AND CMAKE_HOST_SYSTEM_NAME STREQUAL "Linux")
    opendaq_32bit_build_linux_early_setup()
endif()

project(${SDK_NAME}
    LANGUAGES CXX
    VERSION ${OPENDAQ_PACKAGE_VERSION}
)

opendaq_common_early_setup()

if (PROJECT_IS_TOP_LEVEL)
    set_property(GLOBAL PROPERTY PREDEFINED_TARGETS_FOLDER ".CMakePredefinedTargets")
endif()

if (PROJECT_IS_TOP_LEVEL)
    set(${SDK_OPTION_PREFIX}_BUILDING_AS_SUBMODULE OFF CACHE INTERNAL "Building ${SDK_NAME} standalone")
    message(STATUS "Building ${OPENDAQ_SDK_NAME} version ${OPENDAQ_PACKAGE_VERSION} standalone")
else()
    set(${SDK_OPTION_PREFIX}_BUILDING_AS_SUBMODULE ON CACHE INTERNAL "Building ${SDK_NAME} as submodule")
    message(STATUS "Building ${OPENDAQ_SDK_NAME} version ${OPENDAQ_PACKAGE_VERSION} as submodule")
endif()

if (NOT OPENDAQ_CI_RUNNER)
    set(OPENDAQ_CI_RUNNER OFF)
endif()

list(APPEND CMAKE_MODULE_PATH ${PROJECT_SOURCE_DIR}/cmake
)
include(DeprecatedCommands)
include(openDAQTestResources)

get_filename_component(PROJ_DIR ${PROJECT_SOURCE_DIR} REALPATH)

find_package(GitInfo)
if (COMMAND GIT_WC_INFO)
    GIT_WC_INFO("${CMAKE_CURRENT_SOURCE_DIR}" "OPENDAQ")
    if (DEFINED CI_GIT_BRANCH AND NOT ${CI_GIT_BRANCH} STREQUAL "")
        STRING(REPLACE "refs/heads/" "" OPENDAQ_WC_BRANCH_NAME ${CI_GIT_BRANCH})
    endif()

    message(STATUS "Git branch: ${OPENDAQ_WC_BRANCH_NAME} | ${OPENDAQ_WC_REVISION_HASH}")
else()
    set(OPENDAQ_WC_REVISION "NA")
endif()

set(OPENDAQ_ENABLE_UNITY_LIBS ON CACHE BOOL "Unity builds for libraries")
opendaq_setup_common_build_options()
opendaq_setup_project_specific_build_options(${SDK_OPTION_PREFIX})

# Feature options
option(OPENDAQ_ENABLE_PARAMETER_VALIDATION "Enable parameter validation in functions" ON)
option(OPENDAQ_ENABLE_WEBSOCKET_STREAMING "Enable ${SDK_NAME} websocket streaming" OFF)
cmake_dependent_option(DAQMODULES_LT_LEGACY_MODULES "Use legacy LT streaming modules" ${OPENDAQ_CI_RUNNER} "OPENDAQ_ENABLE_WEBSOCKET_STREAMING" OFF)
option(OPENDAQ_ENABLE_WEBSOCKET_STREAMING_WITH_TLS "Enable the TLS (daq.lts://) channel of the LT streaming modules" OFF)
option(OPENDAQ_THREAD_SAFE "Enable thread-safe implementations where available" ON)
option(OPENDAQ_MIMALLOC_SUPPORT "Enable MiMalloc-based packet allocator" OFF)
option(OPENDAQ_ENABLE_NATIVE_STREAMING "Enable ${SDK_NAME} native streaming" OFF)
option(OPENDAQ_ENABLE_NATIVE_STREAMING_WITH_TLS "Enable the TLS channel (the wss transport option) of the native streaming modules" OFF)
option(OPENDAQ_ENABLE_ACCESS_CONTROL "Enable object-level access control" ON)
option(OPENDAQ_ENABLE_SFTP_FILE_TRANSFER_LIBSSH2 "Enable the libssh2-based SFTP file transfer library (pulls in libssh2 and OpenSSL)" ON)
option(OPENDAQ_ENABLE_SFTP_FILE_TRANSFER_LIBSSH "Enable the libssh-based SFTP file transfer library (pulls in libssh, LGPL-2.1, as a shared library, and OpenSSL)" ON)
option(OPENDAQ_RTGEN_ON_CMAKE_CONFIG "Run RT gen as part of the CMake configuration process to make sure the files exist during development" OFF)
option(OPENDAQ_ENABLE_OBJECT_POOLS "Enable object pools for integer and float base objects" OFF)

option(OPENDAQ_ENABLE_OPCUA "Enable OpcUa" OFF)

# Bindings
option(OPENDAQ_GENERATE_DELPHI_BINDINGS "Generate Delphi bindings" OFF)
option(OPENDAQ_GENERATE_PYTHON_BINDINGS "Generate Python bindings" OFF)
option(OPENDAQ_GENERATE_CSHARP_BINDINGS "Generate CSharp bindings" OFF)
option(OPENDAQ_GENERATE_C_BINDINGS "Generate C bindings" OFF)

# Testing and coverage options
option(OPENDAQ_ENABLE_TESTS "Enable testing" ON)
option(OPENDAQ_ENABLE_OPTIONAL_TESTS "Enable optional (debugging) tests" OFF)
option(OPENDAQ_ENABLE_COVERAGE "Enable code coverage in testing" OFF)
option(OPENDAQ_ENABLE_REGRESSION_TESTS "Enable regression testing" OFF)
option(OPENDAQ_ENABLE_UNSTABLE_TEST_LABELS "Enable labeling unstable tests" OFF)

# Additional build options
option(OPENDAQ_ENABLE_ERROR_GUARD "Enable error guard" OFF)

if (NOT OPENDAQ_ENABLE_ERROR_GUARD AND CMAKE_BUILD_TYPE STREQUAL "Debug")
    set(OPENDAQ_ENABLE_ERROR_GUARD ON CACHE BOOL "Enable error guard" FORCE)
endif()

if (OPENDAQ_ENABLE_ERROR_GUARD)
    add_compile_definitions(OPENDAQ_ENABLE_ERROR_GUARD)
endif()

# Dependent options
cmake_dependent_option(OPENDAQ_ENABLE_TEST_UTILS "Enable testing utils library" ON "NOT OPENDAQ_ENABLE_TESTS" ON)
cmake_dependent_option(OPENDAQ_ENABLE_DELPHI_BINDINGS_TESTS "Enable delphi bindings tests" ON "OPENDAQ_GENERATE_DELPHI_BINDINGS;OPENDAQ_ENABLE_TESTS" OFF)
cmake_dependent_option(OPENDAQ_ENABLE_PYTHON_BINDINGS_TESTS "Enable python bindings tests" ON "OPENDAQ_GENERATE_PYTHON_BINDINGS;OPENDAQ_ENABLE_TESTS" OFF)
cmake_dependent_option(OPENDAQ_ENABLE_CSHARP_BINDINGS_TESTS "Enable csharp bindings tests" ON "OPENDAQ_GENERATE_CSHARP_BINDINGS;OPENDAQ_ENABLE_TESTS" OFF)
cmake_dependent_option(OPENDAQ_ENABLE_C_BINDINGS_TESTS "Enable C bindings tests" ON "OPENDAQ_GENERATE_C_BINDINGS;OPENDAQ_ENABLE_TESTS" OFF)
cmake_dependent_option(OPENDAQ_GENERATE_PYTHON_BINDINGS_STUBS "Generate python bindings stubs for auto-completion" OFF "OPENDAQ_GENERATE_PYTHON_BINDINGS" OFF)
cmake_dependent_option(OPENDAQ_SKIP_UNSTABLE_TESTS "Skip tests marked as unstable" ON "OPENDAQ_ENABLE_UNSTABLE_TEST_LABELS" ON)

# Optional Modules
option(DAQMODULES_OPENDAQ_CLIENT_MODULE "Building of ${SDK_NAME} client modules" OFF)
option(DAQMODULES_OPENDAQ_SERVER_MODULE "Building of ${SDK_NAME} server modules" OFF)
option(DAQMODULES_EMPTY_MODULE "Building of demo module" OFF)
option(DAQMODULES_AUDIO_DEVICE_MODULE "Building of audio device module" OFF)
option(DAQMODULES_REF_DEVICE_MODULE "Building of reference device module" OFF)
option(DAQMODULES_SIMULATOR_DEVICE_MODULE "Building of simulator device module" OFF)
option(DAQMODULES_REF_FB_MODULE "Building of reference function block module" OFF)
option(DAQMODULES_BASIC_CSV_RECORDER_MODULE "Building of basic CSV recorder module" OFF)
option(DAQMODULES_PARQUET_RECORDER_MODULE "Building of Parquet recorder module" OFF)
option(DAQMODULES_LICENSING_MODULE "Enable licensing" OFF)
option(DAQMODULES_CREDENTIAL_DEMO_MODULE "Building of credential demo module" OFF)

if (APPLE)
    enable_language(OBJC OBJCXX)
endif()

# logging start
include(openDAQLogging)

set(OPENDAQ_DOTNET_TARGET_FRAMEWORKS "net8.0" CACHE STRING
    "Semicolon-separated .NET target frameworks (e.g. net8.0;net9.0;net10.0)")

set(OPENDAQ_LOG_LEVEL_DEBUG "Debug" CACHE STRING "Compile time logging level for debug builds")
set_property(CACHE OPENDAQ_LOG_LEVEL_DEBUG PROPERTY STRINGS ${OPENDAQ_LOG_LEVELS})
opendaq_log_level_str_to_int(${OPENDAQ_LOG_LEVEL_DEBUG} OPENDAQ_LOG_LEVEL_DEBUG_INT)

set(OPENDAQ_LOG_LEVEL_RELEASE "Info" CACHE STRING "Compile time logging level for release builds")
set_property(CACHE OPENDAQ_LOG_LEVEL_RELEASE PROPERTY STRINGS ${OPENDAQ_LOG_LEVELS})
opendaq_log_level_str_to_int(${OPENDAQ_LOG_LEVEL_RELEASE} OPENDAQ_LOG_LEVEL_RELEASE_INT)

add_compile_definitions(OPENDAQ_LOG_LEVEL=$<IF:$<CONFIG:Debug>,${OPENDAQ_LOG_LEVEL_DEBUG_INT},${OPENDAQ_LOG_LEVEL_RELEASE_INT}>)
# logging end

set(OPENDAQ_REPO_PREFIX "https://github.com/openDAQ" CACHE STRING "Set this if using a repository mirror")
message(STATUS "${SDK_NAME} repository prefix: ${OPENDAQ_REPO_PREFIX}")

set(OPENDAQ_SOURCE_DIR ${PROJECT_SOURCE_DIR})

if (OPENDAQ_CI_RUNNER)
    message("Configured as CI runner")
    add_compile_definitions(DS_CI_RUNNER=1)
    set(OPENDAQ_DEBUG_WARNINGS_AS_ERRORS ON)
endif()

if (OPENDAQ_ENABLE_COVERAGE)
    if(NOT OPENDAQ_ENABLE_TESTS)
        message(FATAL_ERROR "Coverage enabled, but testing disabled. Enable testing")
    endif()
    if(CMAKE_COMPILER_IS_GNUCXX OR MSVC)
        message(STATUS "Coverage enabled")
    else()
        message(FATAL_ERROR "Coverage supported only for GCC, G++ and MSVC")
    endif()

    include(CodeCoverage)
endif()

if (OPENDAQ_ENABLE_TESTS)
    if (NOT gtest IN_LIST TESTING_LIBS)
        set(TESTING_LIBS gtest gmock ${TESTING_LIBS})
    endif()
    set(gtest_force_shared_crt On CACHE BOOL "Force shared CRT")

    if (OPENDAQ_ENABLE_DELPHI_BINDINGS_TESTS)
        if (WIN32)
            if ("${DELPHI_BIN_DIR}" STREQUAL "" AND NOT "$ENV{DELPHI_BIN_DIR}" STREQUAL "")
                set(DELPHI_BIN_DIR $ENV{DELPHI_BIN_DIR})
            endif()

            find_program(DELPHI_RSVARS rsvars.bat PATHS ${DELPHI_BIN_DIR})
            if (NOT DELPHI_RSVARS)
                message(FATAL_ERROR "Delphi not found, set DELPHI_BIN_DIR variable. Delphi bindings will not be tested!")
            else()
                message(STATUS "Delphi found: ${DELPHI_RSVARS}")
            endif()
        else()
            message(FATAL_ERROR "Delphi bindings only available in Windows")
        endif()
    endif()
endif()

opendaq_common_compile_targets_settings()

if (OPENDAQ_ENABLE_TESTS)
    message(STATUS "Unit tests are ENABLED")
    enable_testing()
else()
    message(STATUS "Unit tests are DISABLED")
endif()

if (CMAKE_COMPILER_IS_GNUCXX)
    if (OPENDAQ_ENABLE_COVERAGE)
        set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} --coverage -fprofile-arcs -ftest-coverage -fno-elide-constructors")
        set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} --coverage -fprofile-arcs -ftest-coverage")
    endif()
endif()

if (OPENDAQ_ENABLE_COVERAGE AND MSVC AND NOT CMAKE_COMPILER_IS_CLANGXX)
    # /PROFILE add profiler info to PDB
    # /OPT:NOREF do not omit unreferenced files/functions/classes in the PDB (would hide completely untested code)

    #set(CMAKE_EXE_LINKER_FLAGS_DEBUG    "${CMAKE_EXE_LINKER_FLAGS}    /PROFILE /OPT:NOREF")
    set(CMAKE_MODULE_LINKER_FLAGS_DEBUG "${CMAKE_MODULE_LINKER_FLAGS} /PROFILE /OPT:NOREF")
    set(CMAKE_SHARED_LINKER_FLAGS_DEBUG "${CMAKE_SHARED_LINKER_FLAGS} /PROFILE /OPT:NOREF")
    set(CMAKE_STATIC_LINKER_FLAGS_DEBUG "${CMAKE_STATIC_LINKER_FLAGS} /PROFILE /OPT:NOREF")
endif()

# Sanitizers
if (CMAKE_COMPILER_IS_GNUCXX)
    set(OPENDAQ_SANITIZER "" CACHE STRING "Add sanitizers. Options are: thread, address, ...")
    if (NOT "${OPENDAQ_SANITIZER}" STREQUAL "")
        set(SANITIZE_SWITCH "-fsanitize=${OPENDAQ_SANITIZER}")
        set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} ${SANITIZE_SWITCH}")
        set(CMAKE_SHARED_LINKER_FLAGS "${CMAKE_SHARED_LINKER_FLAGS} ${SANITIZE_SWITCH}")
        #set(CMAKE_STATIC_LINKER_FLAGS "${CMAKE_STATIC_LINKER_FLAGS} ${SANITIZE_SWITCH}")
        set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} ${SANITIZE_SWITCH}")
        set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} ${SANITIZE_SWITCH}")
    endif()
endif()

if (OPENDAQ_GENERATE_PYTHON_BINDINGS OR OPENDAQ_ENABLE_COVERAGE) #gcc coverage
    set(OPENDAQ_PYTHON_VERSION_INTERNAL 3.8)
    set(OPENDAQ_PYTHON_COMPONENTS Interpreter)
    if(OPENDAQ_GENERATE_PYTHON_BINDINGS)
        list(APPEND OPENDAQ_PYTHON_COMPONENTS Development.Module)
    endif()
    set(OPENDAQ_PYTHON_VERSION "" CACHE STRING "Exact Python version to use for bindings generation")
    if(OPENDAQ_PYTHON_VERSION)
        set(OPENDAQ_PYTHON_VERSION_INTERNAL ${OPENDAQ_PYTHON_VERSION})
        set(OPENDAQ_PYTHON_EXACT EXACT)
        set(OPENDAQ_PYTHON_REQUIRED REQUIRED)
    endif()

    find_package(Python ${OPENDAQ_PYTHON_VERSION_INTERNAL} ${OPENDAQ_PYTHON_EXACT} ${OPENDAQ_PYTHON_REQUIRED} COMPONENTS ${OPENDAQ_PYTHON_COMPONENTS})
    #help pybind11 find the correct python version
    set(PYTHON_EXECUTABLE ${Python_EXECUTABLE})
endif()

find_package(Filesystem REQUIRED COMPONENTS Final Experimental)

if (OPENDAQ_GENERATE_DELPHI_BINDINGS OR OPENDAQ_GENERATE_PYTHON_BINDINGS OR OPENDAQ_GENERATE_CSHARP_BINDINGS OR OPENDAQ_GENERATE_C_BINDINGS)
    set(OPENDAQ_GENERATE_BINDINGS On)
endif()

if(OPENDAQ_ENABLE_DELPHI_BINDINGS_TESTS OR OPENDAQ_ENABLE_PYTHON_BINDINGS_TESTS OR OPENDAQ_ENABLE_CSHARP_BINDINGS_TESTS)
    set(TEST_BINDINGS On)
endif()

set(OPENDAQ_GENERATE_BINDINGS_LANG "")
if(OPENDAQ_GENERATE_DELPHI_BINDINGS)
    message(STATUS "Generating Delphi bindings")
    set(OPENDAQ_GENERATE_BINDINGS_LANG ${OPENDAQ_GENERATE_BINDINGS_LANG} Delphi)
endif()

if(OPENDAQ_GENERATE_PYTHON_BINDINGS)
    message(STATUS "Generating Python bindings")
    set(OPENDAQ_GENERATE_BINDINGS_LANG ${OPENDAQ_GENERATE_BINDINGS_LANG} Python)
endif()

if (OPENDAQ_GENERATE_CSHARP_BINDINGS)
    message(STATUS "Generating C# bindings")
    set(OPENDAQ_GENERATE_BINDINGS_LANG ${OPENDAQ_GENERATE_BINDINGS_LANG} CSharp)
endif()

set(RTGEN_NAMESPACE ${SDK_TARGET_NAMESPACE})
include(RTGen)

if(NOT CMAKE_HOST_WIN32)
    # Make sure mono is found properly and exists
    find_program(MONO_C
        NAMES "mono"
        REQUIRED
    )
endif()

# Make sure rtgen is found properly and exists
find_program(RTGEN
    NAMES "rtgen" "rtgen.exe"
    HINTS "${CMAKE_CURRENT_SOURCE_DIR}/shared/tools/RTGen/bin"
    DOC "RTGen program for generating smart pointer files"
    REQUIRED
)

execute_process(COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_CURRENT_SOURCE_DIR}/.editorconfig ${CMAKE_BINARY_DIR})
execute_process(COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_CURRENT_SOURCE_DIR}/.clang-format ${CMAKE_BINARY_DIR})

if (OPENDAQ_ENABLE_OPTIONAL_TESTS)
    set(OPENDAQ_ENABLE_OPTIONAL_TESTS ON CACHE BOOL "Enable optional (debugging) tests")

    message(STATUS "Optional tests enabled")
    add_compile_definitions(OPENDAQ_ENABLE_OPTIONAL_TESTS)
    set(OPENDAQ_TEST_COMPILE_DEFINES "OPENDAQ_ENABLE_OPTIONAL_TESTS=1")
endif()

if (OPENDAQ_ENABLE_UNSTABLE_TEST_LABELS)
    message(STATUS "Labeling unstable tests enabled")
    add_compile_definitions(OPENDAQ_ENABLE_UNSTABLE_TEST_LABELS)
endif()

if (OPENDAQ_SKIP_UNSTABLE_TESTS)
    message(STATUS "Skipping unstable tests enabled")
    add_compile_definitions(OPENDAQ_SKIP_UNSTABLE_TESTS)
endif()

if (OPENDAQ_ENABLE_PARAMETER_VALIDATION)
    message(STATUS "Parameter validation enabled")
else()
    message(STATUS "Parameter validation disabled")
endif()

if (OPENDAQ_THREAD_SAFE)
    message(STATUS "Thread-safe implementations enabled")
else()
    message(STATUS "Thread-safe implementations disabled")
endif()

if (OPENDAQ_MIMALLOC_SUPPORT)
    message(STATUS "MiMalloc allocator enabled")
    add_compile_definitions(OPENDAQ_MIMALLOC_SUPPORT)
else()
    message(STATUS "MiMalloc allocator disabled")
endif()

if (OPENDAQ_ENABLE_WEBSOCKET_STREAMING)
    message(STATUS "Websocket streaming enabled")
    add_compile_definitions(OPENDAQ_ENABLE_WEBSOCKET_STREAMING)
else()
    message(STATUS "Websocket streaming disabled")
endif()

if (OPENDAQ_ENABLE_SFTP_FILE_TRANSFER_LIBSSH2)
    message(STATUS "SFTP file transfer (libssh2) enabled")
else()
    message(STATUS "SFTP file transfer (libssh2) disabled")
endif()

if (OPENDAQ_ENABLE_SFTP_FILE_TRANSFER_LIBSSH)
    message(STATUS "SFTP file transfer (libssh) enabled")
else()
    message(STATUS "SFTP file transfer (libssh) disabled")
endif()

if (OPENDAQ_ENABLE_NATIVE_STREAMING)
    message(STATUS "Native streaming enabled")
    add_compile_definitions(OPENDAQ_ENABLE_NATIVE_STREAMING)
else()
    message(STATUS "Native streaming disabled")
endif()


if (OPENDAQ_ENABLE_WEBSOCKET_STREAMING AND (DAQMODULES_OPENDAQ_CLIENT_MODULE OR DAQMODULES_OPENDAQ_SERVER_MODULE) AND DAQMODULES_LT_LEGACY_MODULES)
    message(STATUS "Legacy LT streaming modules enabled")
	add_compile_definitions(DAQMODULES_LT_LEGACY_MODULES)
endif()

# The secure channel lives in the modern LT streaming modules only, and turning it on there is what
# pulls in their OpenSSL dependency. The option is a plain one, so the rest of the conditions are
# checked here rather than in the option declaration: with the legacy modules it has no meaning and
# is ignored.
if (OPENDAQ_ENABLE_WEBSOCKET_STREAMING AND (DAQMODULES_OPENDAQ_CLIENT_MODULE OR DAQMODULES_OPENDAQ_SERVER_MODULE)
        AND NOT DAQMODULES_LT_LEGACY_MODULES)
    if (OPENDAQ_ENABLE_WEBSOCKET_STREAMING_WITH_TLS)
        message(STATUS "LT streaming TLS channel enabled")
        add_compile_definitions(OPENDAQ_ENABLE_WEBSOCKET_STREAMING_WITH_TLS)
    else()
        message(STATUS "LT streaming TLS channel disabled (no OpenSSL dependency)")
    endif()
endif()

if (OPENDAQ_ENABLE_NATIVE_STREAMING)
    set(NATIVE_STREAMING_ENABLE_TLS ${OPENDAQ_ENABLE_NATIVE_STREAMING_WITH_TLS} CACHE BOOL "" FORCE)

    # No compile definition of openDAQ's own: the code keys off NATIVE_STREAMING_ENABLE_TLS, which the
    # library exports to whatever links it
    if (OPENDAQ_ENABLE_NATIVE_STREAMING_WITH_TLS)
        message(STATUS "Native streaming TLS channel enabled")
    else()
        message(STATUS "Native streaming TLS channel disabled (no OpenSSL dependency)")
    endif()
endif()

opendaq_setup_compiler_flags(${SDK_OPTION_PREFIX})

if (CMAKE_CXX_COMPILER_ID MATCHES "Clang|AppleClang" AND CMAKE_CXX_COMPILER_VERSION VERSION_LESS 10)
    add_compile_options(-Wno-unknown-warning-option)
endif()

add_subdirectory(external_modules)

include("${PROJ_DIR}/external/boost/Boost.cmake")
add_compile_definitions(BOOST_ALL_NO_LIB=1)
add_subdirectory(external/boost)

add_subdirectory(external)
# external dependencies required for core are completed at this point

add_subdirectory(core)
add_subdirectory(modules)

# External modules still use deprecated API: OPC UA serves ISyncComponent, LT creates server types without a server kind
get_directory_property(_opendaq_saved_compile_options COMPILE_OPTIONS)
add_compile_options(
    $<$<OR:$<CXX_COMPILER_ID:GNU>,$<CXX_COMPILER_ID:Clang>,$<CXX_COMPILER_ID:AppleClang>>:-Wno-deprecated-declarations>
    $<$<CXX_COMPILER_ID:MSVC>:/wd4996>
)

if (DEFINED LT_MODULES_SOURCE_DIR)
    add_subdirectory("${LT_MODULES_SOURCE_DIR}" "${LT_MODULES_BINARY_DIR}")
endif()

if (DEFINED OPCUA_MODULES_SOURCE_DIR)
    add_subdirectory("${OPCUA_MODULES_SOURCE_DIR}" "${OPCUA_MODULES_BINARY_DIR}")
endif()
opendaq_lock_external_module_tests()

set_directory_properties(PROPERTIES COMPILE_OPTIONS "${_opendaq_saved_compile_options}")

add_subdirectory(shared)
add_subdirectory(examples)
add_subdirectory(bindings)
add_subdirectory(docs)
add_subdirectory(simulator)

if (OPENDAQ_ENABLE_TESTS)
    add_subdirectory(tests)
endif()

if (NOT WIN32)
    set(INSTALLED_MODULES_DIR ${CMAKE_INSTALL_LIBDIR})
else()
    set(INSTALLED_MODULES_DIR ${CMAKE_INSTALL_BINDIR})
endif()

set(INSTALLED_CMAKE_CONFIG_DIR ${CMAKE_INSTALL_LIBDIR}/cmake)

include(CMakePackageConfigHelpers)
configure_package_config_file(
    cmake/${SDK_NAME}Config.cmake.in ${SDK_NAME}Config.cmake
    INSTALL_DESTINATION ${INSTALLED_CMAKE_CONFIG_DIR}/${SDK_TARGET_NAME}
    PATH_VARS
        CMAKE_INSTALL_DATAROOTDIR
        INSTALLED_MODULES_DIR
        INSTALLED_CMAKE_CONFIG_DIR
    NO_SET_AND_CHECK_MACRO
    NO_CHECK_REQUIRED_COMPONENTS_MACRO
)

write_basic_package_version_file(${SDK_NAME}ConfigVersion.cmake
  VERSION ${OPENDAQ_PACKAGE_VERSION}
  COMPATIBILITY ExactVersion )

install(FILES ${CMAKE_CURRENT_BINARY_DIR}/${SDK_NAME}Config.cmake
        DESTINATION ${INSTALLED_CMAKE_CONFIG_DIR}/${SDK_TARGET_NAME}
        COMPONENT ${SDK_NAME}_Development
)

install(FILES ${CMAKE_CURRENT_BINARY_DIR}/${SDK_NAME}ConfigVersion.cmake
        DESTINATION ${INSTALLED_CMAKE_CONFIG_DIR}/${SDK_TARGET_NAME}
        COMPONENT ${SDK_NAME}_Development
)

install(FILES cmake/DeprecatedCommands.cmake
        DESTINATION share/cmake
        COMPONENT ${SDK_NAME}_Development
)
FetchContent_GetProperties(
    opendaq-cmake-utils
    SOURCE_DIR OPENDAQ_CMAKE_UTILS_SOURCE_DIR
)
install(FILES ${OPENDAQ_CMAKE_UTILS_SOURCE_DIR}/cmake/openDAQBaseUtils.cmake
        DESTINATION share/cmake
        COMPONENT ${SDK_NAME}_Development
)
install(FILES ${OPENDAQ_CMAKE_UTILS_SOURCE_DIR}/cmake/version/version.h.in ${OPENDAQ_CMAKE_UTILS_SOURCE_DIR}/cmake/version/version.rc.in
        DESTINATION share/cmake/version
        COMPONENT ${SDK_NAME}_Development
)

install(EXPORT ${SDK_NAME}
        NAMESPACE ${SDK_TARGET_NAMESPACE}::
        FILE ${SDK_NAME}.cmake
        DESTINATION ${INSTALLED_CMAKE_CONFIG_DIR}/${SDK_TARGET_NAME}
        COMPONENT ${SDK_NAME}_Development
)

# FIXME move to external/mdns subdir
if (DEFINED mdns_SOURCE_DIR)
    message(STATUS "mdns dependency found - mdns.h will be installed from: ${mdns_SOURCE_DIR}")
    install(
        FILES "${mdns_SOURCE_DIR}/mdns.h"
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
        COMPONENT ${SDK_NAME}_discovery_Development
    )
else()
    message(ERROR "missing mdns dependency")
endif()

set(OPENDAQ_CONFIGURED_ONCE TRUE CACHE INTERNAL "A flag showing that CMake has configured at least once.")

include(cmake/Packing.cmake)
