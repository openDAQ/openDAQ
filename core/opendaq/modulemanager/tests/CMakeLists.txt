opendaq_set_cmake_folder_context(TARGET_FOLDER_NAME)
set(MODULE_NAME module_manager)

set(TEST_MOCKS mock/mock_module.h
               mock/mock_module.cpp
)

##############################
# DLL Test

set(TEST_SOURCES test_app.cpp
                 test_module_manager_internals.cpp
                 test_check_dependencies.cpp
                 module_manager_test.cpp
                 test_transport_selection.cpp
                 test_legacy_add_device.cpp
                 test_connection_params.cpp
)

opendaq_prepare_test_runner(TEST_APP FOR ${MODULE_NAME}
                       SOURCES
                           ${TEST_MOCKS}
                           ${TEST_SOURCES}
)

target_compile_definitions(${TEST_APP} PRIVATE MODULE_TEST_DIR="mock"
                                               BOOST_DLL_USE_STD_FS
                                               BOOST_ALL_NO_LIB
                                               EMPTY_MODULE_FILE_NAME="$<TARGET_FILE_NAME:empty_dll>"
                                               CRASHING_MODULE_FILE_NAME="$<TARGET_FILE_NAME:crashing_module>"
                                               DEPENDENCIES_FAILED_MODULE_NAME="$<TARGET_FILE_NAME:dependencies_failed>"
                                               DEPENDENCIES_SUCCEEDED_MODULE_NAME="$<TARGET_FILE_NAME:dependencies_succeeded>"
                                               COPY_DEPENDENCIES_SUCCEEDED_MODULE_NAME="copy_$<TARGET_FILE_NAME:dependencies_succeeded>"
                                               NULL_STRING_ID_MODULE_NAME="$<TARGET_FILE_NAME:null_string_id_module>"
                                               EMPTY_STRING_ID_MODULE_NAME="$<TARGET_FILE_NAME:empty_string_id_module>"
)

target_link_libraries(${TEST_APP}
	PRIVATE
		$<BUILD_INTERFACE:Boost::dll>
		$<BUILD_INTERFACE:Boost::asio>
		$<BUILD_INTERFACE:std::filesystem>
)

if (UNIX)
    target_link_libraries(${TEST_APP} 
        PRIVATE 
            ${CMAKE_DL_LIBS}
    )
elseif (WIN32)
    target_link_libraries(${TEST_APP} PRIVATE iphlpapi)
endif()

set_target_properties(${TEST_APP}
    PROPERTIES
        VS_DEBUGGER_WORKING_DIRECTORY $<TARGET_FILE_DIR:${TEST_APP}>
)

add_subdirectory(mock)

# Do not link to these targets only make sure they are built
add_dependencies(${TEST_APP} empty_dll
                             crashing_module
                             dependencies_failed
                             dependencies_succeeded
                             null_string_id_module
                             empty_string_id_module
)

##############################
# CTest setup

opendaq_target_pch(${TEST_APP} <opendaq/opendaq.h> <gtest/gtest.h>)

add_test(NAME ${TEST_APP}
         COMMAND $<TARGET_FILE_NAME:${TEST_APP}>
         WORKING_DIRECTORY $<TARGET_FILE_DIR:${TEST_APP}>
)

if (OPENDAQ_ENABLE_COVERAGE)
    setup_target_for_coverage(${TEST_APP}coverage ${TEST_APP} ${TEST_APP}coverage)
endif()
