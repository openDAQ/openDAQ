set(CMAKE_FOLDER "external_modules")
list(APPEND CMAKE_MESSAGE_CONTEXT external_modules)
set(CURR_MESSAGE_CONTEXT ${CMAKE_MESSAGE_CONTEXT})


if(NOT OPENDAQ_CI_RUNNER AND OPENDAQ_ENABLE_WEBSOCKET_STREAMING)
    message(DEPRECATION "Building LT streaming modules indirectly as subprojects of openDAQ is deprecated. Add modules project directly into your super-build by fetching https://github.com/openDAQ/LTStreamingModulesModern")
endif()

if(NOT OPENDAQ_CI_RUNNER AND OPENDAQ_ENABLE_OPCUA)
    message(DEPRECATION "Building OpcUa modules indirectly as subprojects of openDAQ is deprecated. Add modules project directly into your super-build by fetching https://github.com/openDAQ/OpcUaModules")
endif()

if (OPENDAQ_ENABLE_WEBSOCKET_STREAMING AND (DAQMODULES_OPENDAQ_CLIENT_MODULE OR DAQMODULES_OPENDAQ_SERVER_MODULE))
    set(DAQMODULES_LT_STREAMING_ENABLE_TESTS ${OPENDAQ_ENABLE_TESTS} CACHE BOOL "")
    set(DAQMODULES_LT_STREAMING_ENABLE_CLIENT ${DAQMODULES_OPENDAQ_CLIENT_MODULE} CACHE BOOL "")
    set(DAQMODULES_LT_STREAMING_ENABLE_SERVER ${DAQMODULES_OPENDAQ_SERVER_MODULE} CACHE BOOL "")
    
    if (DAQMODULES_LT_LEGACY_MODULES)
        opendaq_get_custom_fetch_content_params(LtStreamingModulesLegacy FC_PARAMS)
        FetchContent_Declare(
            LtStreamingModulesLegacy
            GIT_REPOSITORY https://github.com/openDAQ/LTStreamingModulesLegacy.git
            GIT_TAG        b82a912ffd1efc4f0c6decb49afffd86047d2f4e
            GIT_PROGRESS   ON
            GIT_SHALLOW    OFF
            SOURCE_SUBDIR  "INVALID"
            GIT_REMOTE_UPDATE_STRATEGY CHECKOUT
            ${FC_PARAMS}
        )

        FetchContent_MakeAvailable(LtStreamingModulesLegacy)
        
        include("${ltstreamingmoduleslegacy_SOURCE_DIR}/external/boost/Boost.cmake" OPTIONAL)
        set(LT_MODULES_SOURCE_DIR ${ltstreamingmoduleslegacy_SOURCE_DIR} PARENT_SCOPE)
        set(LT_MODULES_BINARY_DIR ${ltstreamingmoduleslegacy_BINARY_DIR} PARENT_SCOPE)
		
    else()
        set(DAQMODULES_LT_STREAMING_ENABLE_TLS ${OPENDAQ_ENABLE_WEBSOCKET_STREAMING_WITH_TLS} CACHE BOOL "" FORCE)

        opendaq_get_custom_fetch_content_params(LtStreamingModulesModern FC_PARAMS)
        
        # The head of the feature/preparing-to-3.50 branch of https://github.com/openDAQ/LTStreamingModulesModern until it is merged
        FetchContent_Declare(
            LtStreamingModulesModern
            GIT_REPOSITORY https://github.com/openDAQ/LTStreamingModulesModern.git
            GIT_TAG        07298fae498b3b3a3c864d88337f2f47f8152854
            GIT_PROGRESS   ON
            GIT_SHALLOW    OFF
            SOURCE_SUBDIR  "INVALID"
            GIT_REMOTE_UPDATE_STRATEGY CHECKOUT
            ${FC_PARAMS}
        )

        FetchContent_MakeAvailable(LtStreamingModulesModern)
        
        include("${ltstreamingmodulesmodern_SOURCE_DIR}/external/boost/Boost.cmake" OPTIONAL)
        set(LT_MODULES_SOURCE_DIR ${ltstreamingmodulesmodern_SOURCE_DIR} PARENT_SCOPE)
        set(LT_MODULES_BINARY_DIR ${ltstreamingmodulesmodern_BINARY_DIR} PARENT_SCOPE)
    endif()
        
endif()

if (OPENDAQ_ENABLE_OPCUA AND (DAQMODULES_OPENDAQ_CLIENT_MODULE OR DAQMODULES_OPENDAQ_SERVER_MODULE))
    set(DAQMODULES_OPCUA_ENABLE_TESTS ${OPENDAQ_ENABLE_TESTS} CACHE BOOL "")
    set(DAQMODULES_OPCUA_ENABLE_CLIENT ${DAQMODULES_OPENDAQ_CLIENT_MODULE} CACHE BOOL "")
    set(DAQMODULES_OPCUA_ENABLE_SERVER ${DAQMODULES_OPENDAQ_SERVER_MODULE} CACHE BOOL "")

    opendaq_get_custom_fetch_content_params(OpcUaModules FC_PARAMS)
        
    FetchContent_Declare(
        OpcUaModules
        GIT_REPOSITORY https://github.com/openDAQ/OpcUaModules.git
        GIT_TAG        4cf5a9e1e0d3decd1e56c7f8bea6ba6b60421cf8
        GIT_PROGRESS   ON
        GIT_SHALLOW    OFF
        SOURCE_SUBDIR  "INVALID"
        GIT_REMOTE_UPDATE_STRATEGY CHECKOUT
        ${FC_PARAMS}
    )
    
    FetchContent_MakeAvailable(OpcUaModules)
    
    include("${opcuamodules_SOURCE_DIR}/external/boost/Boost.cmake" OPTIONAL)
    set(OPCUA_MODULES_SOURCE_DIR ${opcuamodules_SOURCE_DIR} PARENT_SCOPE)
    set(OPCUA_MODULES_BINARY_DIR ${opcuamodules_BINARY_DIR} PARENT_SCOPE)
endif()
