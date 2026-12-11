set(TEST_APP test_discovery)

set(TEST_SOURCES test_mdns_client_records.cpp
                 recorded_mdns_client.h
                 test_group_mdns_services.cpp
)

# Rounds of real mDNS take seconds; on CI the recorded client and the grouping tests cover discovery
if (NOT OPENDAQ_CI_RUNNER)
    list(APPEND TEST_SOURCES test_discover_service_groups.cpp)
endif()

add_executable(${TEST_APP} test_app.cpp
                           ${TEST_SOURCES}
)

set_target_properties(${TEST_APP} PROPERTIES DEBUG_POSTFIX _debug)

target_link_libraries(${TEST_APP} PRIVATE ${SDK_TARGET_NAMESPACE}::discovery
                                          daq::discovery_server
                                          gtest
                                          gmock
)

add_test(NAME ${TEST_APP}
         COMMAND $<TARGET_FILE_NAME:${TEST_APP}>
         WORKING_DIRECTORY $<TARGET_FILE_DIR:${TEST_APP}>
)

if (NOT OPENDAQ_CI_RUNNER)
    opendaq_test_resource_lock(${TEST_APP} mdns)
endif()
