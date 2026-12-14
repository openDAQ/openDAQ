set(BASE_NAME device)

function(rtgen_component_${BASE_NAME})
    rtgen(SRC_Device device.h)
    rtgen(SRC_DevicePrivate device_private.h)
    rtgen(SRC_DeviceDomain device_domain.h)
    rtgen(SRC_DeviceInfo device_info.h)
    rtgen(SRC_DeviceInfoInternal device_info_internal.h)
    rtgen(SRC_DeviceInfoConfig device_info_config.h)
    rtgen(SRC_ServerCapability server_capability.h)
    rtgen(SRC_ServerCapabilityConfig server_capability_config.h)
    rtgen(SRC_IoFolderConfig io_folder_config.h)
    rtgen(SRC_DeviceType device_type.h)
    rtgen(SRC_AddressInfo address_info.h)
    rtgen(SRC_AddressInfoBuilder address_info_builder.h)
    rtgen(SRC_AddressInfoPrivate address_info_private.h)
    rtgen(SRC_LogFileInfo log_file_info.h)
    rtgen(SRC_LogFileInfoBuilder log_file_info_builder.h)
    rtgen(SRC_UserLock user_lock.h)
    rtgen(SRC_ConnectionStatusContainerPrivate connection_status_container_private.h)
    rtgen(SRC_NetworkInterface network_interface.h)
    rtgen(SRC_DeviceNetworkConfig device_network_config.h)
    rtgen(SRC_ConnectedClientInfo connected_client_info.h)
    rtgen(SRC_AddDeviceConfig add_device_config.h)
    rtgen(SRC_AddDeviceConfigPrivate add_device_config_private.h)
    rtgen(SRC_AddStreamingOptions add_streaming_options.h)
    rtgen(SRC_AddStreamingConfig add_streaming_config.h)
    rtgen(SRC_AddStreamingConfigPrivate add_streaming_config_private.h)
    rtgen(SRC_AddTransportConfig add_transport_config.h)
    rtgen(SRC_AddTransportConfigPrivate add_transport_config_private.h INTERNAL)
    
    set(SRC_PublicHeaders_Component_Generated
        ${SRC_Device_PublicHeaders}
        ${SRC_DevicePrivate_PublicHeaders}
        ${SRC_DeviceNetworkConfig_PublicHeaders}
        ${SRC_DeviceDomain_PublicHeaders}
        ${SRC_DeviceInfo_PublicHeaders}
        ${SRC_DeviceInfoConfig_PublicHeaders}
        ${SRC_DeviceInfoInternal_PublicHeaders}
        ${SRC_ServerCapability_PublicHeaders}
        ${SRC_ServerCapabilityConfig_PublicHeaders}
        ${SRC_IoFolderConfig_PublicHeaders}
        ${SRC_DeviceType_PublicHeaders}
        ${SRC_AddressInfo_PublicHeaders}
        ${SRC_AddressInfoBuilder_PublicHeaders}
        ${SRC_AddressInfoPrivate_PublicHeaders}
        ${SRC_LogFileInfo_PublicHeaders}
        ${SRC_LogFileInfoBuilder_PublicHeaders}
        ${SRC_UserLock_PublicHeaders}
        ${SRC_ConnectionStatusContainerPrivate_PublicHeaders}
        ${SRC_NetworkInterface_PublicHeaders}
        ${SRC_ConnectedClientInfo_PublicHeaders}
        ${SRC_AddDeviceConfig_PublicHeaders}
        ${SRC_AddDeviceConfigPrivate_PublicHeaders}
        ${SRC_AddStreamingConfigPrivate_PublicHeaders}
        ${SRC_AddStreamingOptions_PublicHeaders}
        ${SRC_AddStreamingConfig_PublicHeaders}
        ${SRC_AddTransportConfig_PublicHeaders}
        ${SRC_AddTransportConfigPrivate_PublicHeaders}
        PARENT_SCOPE
    )
    
    set(SRC_PrivateHeaders_Component_Generated
        ${SRC_Device_PrivateHeaders}
        ${SRC_DevicePrivate_PrivateHeaders}
        ${SRC_DeviceNetworkConfig_PrivateHeaders}
        ${SRC_DeviceDomain_PrivateHeaders}
        ${SRC_DeviceInfo_PrivateHeaders}
        ${SRC_DeviceInfoConfig_PrivateHeaders}
        ${SRC_DeviceInfoInternal_PrivateHeaders}
        ${SRC_ServerCapability_PrivateHeaders}
        ${SRC_ServerCapabilityConfig_PrivateHeaders}
        ${SRC_IoFolderConfig_PrivateHeaders}
        ${SRC_DeviceType_PrivateHeaders}
        ${SRC_AddressInfo_PrivateHeaders}
        ${SRC_AddressInfoBuilder_PrivateHeaders}
        ${SRC_LogFileInfo_PrivateHeaders}
        ${SRC_LogFileInfoBuilder_PrivateHeaders}
        ${SRC_UserLock_PrivateHeaders}
        ${SRC_ConnectionStatusContainerPrivate_PrivateHeaders}
        ${SRC_NetworkInterface_PrivateHeaders}
        ${SRC_ConnectedClientInfo_PrivateHeaders}
        ${SRC_AddDeviceConfig_PrivateHeaders}
        ${SRC_AddDeviceConfigPrivate_PrivateHeaders}
        ${SRC_AddStreamingConfigPrivate_PrivateHeaders}
        ${SRC_AddStreamingOptions_PrivateHeaders}
        ${SRC_AddStreamingConfig_PrivateHeaders}
        ${SRC_AddTransportConfig_PrivateHeaders}
        ${SRC_AddTransportConfigPrivate_PrivateHeaders}
        PARENT_SCOPE
    )
    
    set(SRC_Cpp_Component_Generated
        ${SRC_Device_Cpp}
        ${SRC_DevicePrivate_Cpp}
        ${SRC_DeviceNetworkConfig_Cpp}
        ${SRC_DeviceDomain_Cpp}
        ${SRC_DeviceInfo_Cpp}
        ${SRC_DeviceInfoConfig_Cpp}
        ${SRC_DeviceInfoInternal_Cpp}
        ${SRC_ServerCapability_Cpp}
        ${SRC_ServerCapabilityConfig_Cpp}
        ${SRC_IoFolderConfig_Cpp}
        ${SRC_DeviceType_Cpp}
        ${SRC_AddressInfo_Cpp}
        ${SRC_AddressInfoBuilder_Cpp}
        ${SRC_LogFileInfo_Cpp}
        ${SRC_LogFileInfoBuilder_Cpp}
        ${SRC_UserLock_Cpp}
        ${SRC_ConnectionStatusContainerPrivate_Cpp}
        ${SRC_NetworkInterface_Cpp}
        ${SRC_ConnectedClientInfo_Cpp}
        ${SRC_AddDeviceConfig_Cpp}
        ${SRC_AddDeviceConfigPrivate_Cpp}
        ${SRC_AddStreamingConfigPrivate_Cpp}
        ${SRC_AddStreamingOptions_Cpp}
        ${SRC_AddStreamingConfig_Cpp}
        ${SRC_AddTransportConfig_Cpp}
        ${SRC_AddTransportConfigPrivate_Cpp}
        PARENT_SCOPE
    )
endfunction()

function(create_component_source_groups_${BASE_NAME})
    set(SDK_HEADERS_DIR "device/include/opendaq")
    set(SDK_SRC_DIR "device/src")
    
    source_group("device//device" FILES 
        ${SDK_HEADERS_DIR}/device.h
        ${SDK_HEADERS_DIR}/device_impl.h
        ${SDK_HEADERS_DIR}/device_domain.h
        ${SDK_HEADERS_DIR}/device_info.h
        ${SDK_HEADERS_DIR}/device_info_config.h
        ${SDK_HEADERS_DIR}/device_info_internal.h
        ${SDK_HEADERS_DIR}/device_info_impl.h
        ${SDK_HEADERS_DIR}/device_info_factory.h
        ${SDK_HEADERS_DIR}/device_private.h
        ${SDK_SRC_DIR}/device_info_impl.cpp
        ${SDK_HEADERS_DIR}/connection_status_container_private.h
        ${SDK_HEADERS_DIR}/connection_status_container_impl.h
        ${SDK_HEADERS_DIR}/network_interface.h
        ${SDK_HEADERS_DIR}/network_interface_impl.h
        ${SDK_HEADERS_DIR}/network_interface_factory.h
        ${SDK_SRC_DIR}/network_interface_impl.cpp
        ${SDK_HEADERS_DIR}/device_network_config.h
    )
    
    source_group("device//device_domain" FILES 
        ${SDK_HEADERS_DIR}/device_domain.h
        ${SDK_HEADERS_DIR}/device_domain_impl.h
        ${SDK_HEADERS_DIR}/device_domain_factory.h
        ${SDK_SRC_DIR}/device_domain_impl.cpp
    )
    
    source_group("device//device_type" FILES 
        ${SDK_HEADERS_DIR}/device_type.h
        ${SDK_HEADERS_DIR}/device_type_impl.h
        ${SDK_HEADERS_DIR}/device_type_factory.h
        ${SDK_SRC_DIR}/device_type_impl.cpp
    )
    
    source_group("device//io_folder" FILES 
        ${SDK_HEADERS_DIR}/io_folder_config.h
        ${SDK_HEADERS_DIR}/io_folder_impl.h
        ${SDK_HEADERS_DIR}/io_folder_factory.h
        ${SDK_SRC_DIR}/io_folder_impl.cpp
    )
    
    source_group("device//core_events" FILES 
        ${SDK_HEADERS_DIR}/core_opendaq_event_args.h
        ${SDK_HEADERS_DIR}/core_opendaq_event_args_factory.h
        ${SDK_HEADERS_DIR}/core_opendaq_event_args_impl.h
        ${SDK_SRC_DIR}/core_opendaq_event_args_impl.cpp
    )
    
    source_group("device//server_capability" FILES 
        ${SDK_HEADERS_DIR}/server_capability.h
        ${SDK_HEADERS_DIR}/server_capability_config.h
        ${SDK_HEADERS_DIR}/server_capability_impl.h
        ${SDK_HEADERS_DIR}/address_info.h
        ${SDK_HEADERS_DIR}/address_info_private.h
        ${SDK_HEADERS_DIR}/address_info_builder.h
        ${SDK_HEADERS_DIR}/address_info_impl.h
        ${SDK_HEADERS_DIR}/address_info_builder_impl.h
        ${SDK_HEADERS_DIR}/address_info_utils.h
        ${SDK_SRC_DIR}/address_info_impl.cpp
        ${SDK_SRC_DIR}/address_info_builder_impl.cpp
        ${SDK_SRC_DIR}/server_capability_impl.cpp
        ${SDK_HEADERS_DIR}/connected_client_info.h
        ${SDK_HEADERS_DIR}/connected_client_info_impl.h
        ${SDK_SRC_DIR}/connected_client_info_impl.cpp
    )

    source_group("device//add_device_config" FILES 
        ${SDK_HEADERS_DIR}/add_device_config.h
        ${SDK_HEADERS_DIR}/add_device_config_private.h
        ${SDK_HEADERS_DIR}/add_streaming_options.h
        ${SDK_HEADERS_DIR}/add_streaming_config.h
        ${SDK_HEADERS_DIR}/add_streaming_config_private.h
        ${SDK_HEADERS_DIR}/add_transport_config.h
        ${SDK_HEADERS_DIR}/add_transport_config_private.h
        ${SDK_HEADERS_DIR}/add_component_config_factory.h
        ${SDK_HEADERS_DIR}/add_device_config_legacy.h
        ${SDK_HEADERS_DIR}/add_device_config_impl.h
        ${SDK_HEADERS_DIR}/add_streaming_options_impl.h
        ${SDK_HEADERS_DIR}/add_streaming_config_impl.h
        ${SDK_HEADERS_DIR}/add_transport_config_impl.h
        ${SDK_HEADERS_DIR}/connection_string_config.h
        ${SDK_SRC_DIR}/add_device_config_impl.cpp
        ${SDK_SRC_DIR}/add_device_config_legacy.cpp
        ${SDK_SRC_DIR}/add_streaming_options_impl.cpp
        ${SDK_SRC_DIR}/add_streaming_config_impl.cpp
        ${SDK_SRC_DIR}/add_transport_config_impl.cpp
        ${SDK_SRC_DIR}/connection_string_config.cpp
    )

    source_group("device//log_file_info" FILES 
        ${SDK_HEADERS_DIR}/log_file_info.h
        ${SDK_HEADERS_DIR}/log_file_info_impl.h
        ${SDK_HEADERS_DIR}/log_file_info_builder.h
        ${SDK_HEADERS_DIR}/log_file_info_builder_impl.h
        ${SDK_HEADERS_DIR}/log_file_info_factory.h
        ${SDK_SRC_DIR}/log_file_info_builder_impl.cpp
        ${SDK_SRC_DIR}/log_file_info_impl.cpp
    )

    source_group("device//user_lock" FILES 
        ${SDK_HEADERS_DIR}/user_lock.h
        ${SDK_HEADERS_DIR}/user_lock_factory.h
        ${SDK_HEADERS_DIR}/user_lock_impl.h
        ${SDK_SRC_DIR}/user_lock_impl.cpp
    )
    
    source_group("device" FILES 
        ${SDK_HEADERS_DIR}/device_errors.h
        ${SDK_HEADERS_DIR}/device_exceptions.h
        ${SDK_SRC_DIR}/device.natvis
    )
endfunction()

set(SRC_PublicHeaders_Component 
    device_info_factory.h
    device_errors.h
    device_exceptions.h
    device_impl.h
    io_folder_factory.h
    io_folder_impl.h
    device_type_factory.h
    device_private.h
    core_opendaq_event_args_factory.h
    core_opendaq_event_args.h
    server_capability.h
    server_capability_config.h
    server_capability_impl.h
    device_domain_factory.h
    address_info_factory.h
    address_info_utils.h
    log_file_info.h
    log_file_info_builder.h
    log_file_info_factory.h
    user_lock.h
    user_lock_factory.h
    connection_status_container_private.h
    connection_status_container_impl.h
    network_interface.h
    network_interface_factory.h
    device_network_config.h
    connected_client_info.h
    add_component_config_factory.h
    PARENT_SCOPE
)

set(SRC_PrivateHeaders_Component
    device_info_impl.h
    device_type_impl.h
    device_domain_impl.h
    address_info_impl.h
    address_info_builder_impl.h
    log_file_info_impl.h
    log_file_info_builder_impl.h
    user_lock_impl.h
    network_interface_impl.h
    connected_client_info_impl.h
    add_device_config_impl.h
    add_streaming_options_impl.h
    add_streaming_config_impl.h
    add_transport_config_impl.h
    add_device_config_legacy.h
    connection_string_config.h
    PARENT_SCOPE
)

set(SRC_Cpp_Component 
    device_info_impl.cpp
    device_impl.cpp
    io_folder_impl.cpp
    device_type_impl.cpp
    core_opendaq_event_args_impl.cpp
    server_capability_impl.cpp
    device_domain_impl.cpp
    address_info_impl.cpp
    address_info_builder_impl.cpp
    log_file_info_impl.cpp
    log_file_info_builder_impl.cpp
    user_lock_impl.cpp
    network_interface_impl.cpp
    connected_client_info_impl.cpp
    add_device_config_impl.cpp
    add_device_config_legacy.cpp
    add_streaming_options_impl.cpp
    add_streaming_config_impl.cpp
    add_transport_config_impl.cpp
    connection_string_config.cpp
    device.natvis
    PARENT_SCOPE
)

set(SRC_PublicLinkLibraries_Component
    $<BUILD_INTERFACE:daq::opendaq_utils>
    PARENT_SCOPE
)
