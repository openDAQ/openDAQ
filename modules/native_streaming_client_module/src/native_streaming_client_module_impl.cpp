#include <native_streaming_client_module/native_streaming_client_module_impl.h>
#include <native_streaming_protocol/native_streaming_constants.h>
#include <native_streaming_client_module/version.h>
#include <coretypes/version_info_factory.h>
#include <opendaq/device_type_factory.h>
#include <opendaq/mirrored_device_config_ptr.h>
#include <opendaq/streaming_type_factory.h>
#include <opendaq/authentication_method_factory.h>
#include <native_streaming_client_module/native_streaming_device_impl.h>
#include <native_streaming_client_module/native_streaming_impl.h>
#include <native_streaming_client_module/native_device_impl.h>
#include <string>
#include <boost/uuid/uuid.hpp>
#include <boost/uuid/uuid_generators.hpp>
#include <boost/uuid/uuid_io.hpp>
#include <config_protocol/config_protocol_client.h>
#include <opendaq/address_info_factory.h>
#include <opendaq/client_type.h>
#include <opendaq/thread_name.h>
#include <native_streaming_protocol/native_streaming_transport_options.h>
#include <native_streaming_protocol/async_exception_guard.h>

BEGIN_NAMESPACE_OPENDAQ_NATIVE_STREAMING_CLIENT_MODULE
using namespace discovery;
using namespace opendaq_native_streaming_protocol;
using namespace config_protocol;

namespace
{

TransportOptionPtr SelectedTransportOption(const PropertyObjectPtr& config)
{
    const auto options = DefaultNativeTransportOptions();
    const StringPtr id = config.getPropertyValue(TransportOptionConfigProperty);
    if (!options.hasKey(id))
        DAQ_THROW_EXCEPTION(NotFoundException, "The native client has no transport option \"{}\"", id);

    return options.get(id);
}

// True for the options that connect over TLS
bool IsTlsTransport(const StringPtr& id)
{
    return id == CONST_NATIVE_TRANSPORT_WSS || id == CONST_NATIVE_TRANSPORT_WSS_MTLS;
}

// The option at the port the connection is made to, for the connection info
TransportOptionPtr ConnectedTransportOption(const TransportOptionPtr& option, Int port)
{
    return TransportOptionBuilderCopy(option).setPort(port).build();
}

// The announced options this build of the client can connect over, in the order of the server
DictPtr<IString, ITransportOption> SupportedTransportOptions(const DictPtr<IString, ITransportOption>& announced)
{
    const auto known = DefaultNativeTransportOptions();
    auto supported = Dict<IString, ITransportOption>();
    for (const auto& [id, option] : announced)
    {
        if (known.hasKey(id))
            supported.set(id, option);
    }

    return supported;
}

}

NativeStreamingClientModule::NativeStreamingClientModule(ContextPtr context)
    : Module("OpenDAQNativeStreamingClientModule",
            VersionInfo(NATIVE_STREAM_CL_MODULE_MAJOR_VERSION,
                        NATIVE_STREAM_CL_MODULE_MINOR_VERSION,
                        NATIVE_STREAM_CL_MODULE_PATCH_VERSION),
            std::move(context),
            "OpenDAQNativeStreamingClientModule")
    , pseudoDeviceIndex(0)
    , transportClientIndex(0)
    , discoveryClient(
        {CONST_NATIVE_SERVICE_CAPABILITY}
    )
{
    loggerComponent = this->context.getLogger().getOrAddComponent("NativeClient");

    boost::uuids::random_generator gen;
    const auto uuidBoost = gen();
    transportClientUuidBase = boost::uuids::to_string(uuidBoost);

    discoveryClient.initMdnsClient(List<IString>(CONST_NATIVE_SERVICE_NAME));
}

NativeStreamingClientModule::~NativeStreamingClientModule()
{
    for (auto& [description, processingThread, processingIOContextPtr] : processingContextPool)
    {
        if (!processingIOContextPtr->stopped())
            processingIOContextPtr->stop();
        if (processingThread.get_id() != std::this_thread::get_id())
        {
            if (processingThread.joinable())
            {
                processingThread.join();
                LOG_I("{} thread joined", description);
            }
            else
            {
                LOG_W("{} thread is not joinable", description);
            }
        }
        else
        {
            LOG_C("{} thread cannot join itself", description);
        }
    }
}

void NativeStreamingClientModule::SetupProtocolAddresses(const MdnsDiscoveredDevice& discoveredDevice, ServerCapabilityConfigPtr& cap, std::string protocolPrefix)
{
    for (const auto& ipAddress : discoveredDevice.ipv4Addresses)
    {
        auto connectionStringIpv4 = CreateUrlConnectionString(
            protocolPrefix,
            ipAddress,
            discoveredDevice.servicePort,
            discoveredDevice.getPropertyOrDefault("path", "/")
            );
        cap.addConnectionString(connectionStringIpv4);
        cap.addAddress(ipAddress);

        const auto addressInfo = AddressInfoBuilder().setAddress(ipAddress)
                                                     .setReachabilityStatus(AddressReachabilityStatus::Unknown)
                                                     .setType("IPv4")
                                                     .setConnectionString(connectionStringIpv4)
                                                     .build();
        cap.addAddressInfo(addressInfo);
    }
    
    for (const auto& ipAddress : discoveredDevice.ipv6Addresses)
    {
        auto connectionStringIpv6 = CreateUrlConnectionString(
            protocolPrefix,
            ipAddress,
            discoveredDevice.servicePort,
            discoveredDevice.getPropertyOrDefault("path", "/")
            );
        cap.addConnectionString(connectionStringIpv6);
        cap.addAddress(ipAddress);

        const auto addressInfo = AddressInfoBuilder().setAddress(ipAddress)
                                                     .setReachabilityStatus(AddressReachabilityStatus::Unknown)
                                                     .setType("IPv6")
                                                     .setConnectionString(connectionStringIpv6)
                                                     .build();
        cap.addAddressInfo(addressInfo);
    }

    cap.setConnectionType("TCP/IP");
    cap.setPrefix(protocolPrefix);
}

ListPtr<IDeviceInfo> NativeStreamingClientModule::onGetAvailableDevices()
{
    auto availableDevices = List<IDeviceInfo>();
    for (const auto& device : discoveryClient.discoverMdnsDevices())
    {
        availableDevices.pushBack(populateDiscoveredConfigurationDevice(device));
        availableDevices.pushBack(populateDiscoveredStreamingDevice(device));
    }
    return availableDevices;
}

DictPtr<IString, IDeviceType> NativeStreamingClientModule::onGetAvailableDeviceTypes()
{
    auto result = Dict<IString, IDeviceType>();

    auto pseudoDeviceType = createPseudoDeviceType();
    result.set(pseudoDeviceType.getId(), pseudoDeviceType);

    auto deviceType = createDeviceType();
    result.set(deviceType.getId(), deviceType);

    return result;
}

DictPtr<IString, IStreamingType> NativeStreamingClientModule::onGetAvailableStreamingTypes()
{
    auto result = Dict<IString, IStreamingType>();

    auto streamingType = createStreamingType();
    result.set(streamingType.getId(), streamingType);

    return result;
}

DevicePtr NativeStreamingClientModule::createNativeDevice(const ContextPtr& context,
                                                          const ComponentPtr& parent,
                                                          const StringPtr& connectionString,
                                                          const PropertyObjectPtr& deviceConfig,
                                                          const StringPtr& host,
                                                          Int port,
                                                          const StringPtr& path,
                                                          uint16_t& protocolVersion,
                                                          const LoginParametersPtr& loginParameters,
                                                          const TransportOptionPtr& transportOption)
{
    auto transportClient =
        createAndConnectTransportClient(host, port, path, deviceConfig, loginParameters, IsTlsTransport(transportOption.getId()));

    auto processingIOContextPtr = std::make_shared<boost::asio::io_context>();
    auto processingThread = std::thread(
        [this, processingIOContextPtr]()
        {
            daqNameThread("NatCliDevCfgProc");
            using namespace boost::asio;
            auto workGuard = make_work_guard(*processingIOContextPtr);
            runGuardedEventLoop(*processingIOContextPtr, loggerComponent, "Native device config processing thread");
            LOG_I("Native device config processing thread finished");
        }
    );

    auto reconnectionProcessingIOContextPtr = std::make_shared<boost::asio::io_context>();
    auto reconnectionProcessingThread = std::thread(
        [this, reconnectionProcessingIOContextPtr]()
        {
            daqNameThread("NatCliDevReconnProc");
            using namespace boost::asio;
            auto workGuard = make_work_guard(*reconnectionProcessingIOContextPtr);
            runGuardedEventLoop(*reconnectionProcessingIOContextPtr, loggerComponent, "Native device reconnection processing thread");
            LOG_I("Native device reconnection processing thread finished");
        }
    );

    try
    {
        PropertyObjectPtr transportLayerConfig = deviceConfig.getPropertyValue("TransportLayerConfig");
        Int reconnectionPeriod = transportLayerConfig.getPropertyValue("ReconnectionPeriod");

        auto deviceHelper = std::make_shared<NativeDeviceHelper>(context,
                                                                 transportClient,
                                                                 deviceConfig.getPropertyValue("ConfigProtocolRequestTimeout"),
                                                                 deviceConfig.getPropertyValue("RestoreClientConfigOnReconnect"),
                                                                 processingIOContextPtr,
                                                                 reconnectionProcessingIOContextPtr,
                                                                 reconnectionProcessingThread.get_id(),
                                                                 reconnectionPeriod,
                                                                 ConnectedTransportOption(transportOption, port));
        deviceHelper->setupProtocolClients(context);
        auto device = deviceHelper->connectAndGetDevice(parent, protocolVersion);
        device.asPtr<INativeDevicePrivate>(true)->completeInitialization(std::move(deviceHelper), connectionString);

        processingContextPool.emplace_back("Device " + device.getGlobalId() + " config protocol processing",
                                                        std::move(processingThread),
                                                        processingIOContextPtr);
        processingContextPool.emplace_back("Device " + device.getGlobalId() + " reconnection processing",
                                                        std::move(reconnectionProcessingThread),
                                                        reconnectionProcessingIOContextPtr);

        return device;
    }
    catch (...)
    {
        processingIOContextPtr->stop();
        processingThread.join();

        reconnectionProcessingIOContextPtr->stop();
        reconnectionProcessingThread.join();

        throw;
    }
}

void NativeStreamingClientModule::populateDeviceConfigFromContext(PropertyObjectPtr deviceConfig)
{
    auto options = context.getModuleOptions(moduleInfo.getId());
    if (options.getCount() == 0)
        return;

    {
        auto value = options.getOrDefault("ProtocolVersion");
        if (value.assigned() && value.getCoreType() == CoreType::ctInt)
            deviceConfig.setPropertyValue("ProtocolVersion", value);
    }

    {
        auto value = options.getOrDefault("ConfigProtocolRequestTimeout");
        if (value.assigned() && value.getCoreType() == CoreType::ctInt)
            deviceConfig.setPropertyValue("ConfigProtocolRequestTimeout", value);
    }

    {
        auto value = options.getOrDefault("RestoreClientConfigOnReconnect");
        if (value.assigned() && value.getCoreType() == CoreType::ctBool)
            deviceConfig.setPropertyValue("RestoreClientConfigOnReconnect", value);
    }
}

#if NATIVE_STREAMING_ENABLE_TLS

daq::native_streaming::ClientTlsConfig NativeStreamingClientModule::parseTlsConfig(const PropertyObjectPtr& config)
{
    daq::native_streaming::ClientTlsConfig tlsConfig;

#ifdef NATIVE_STREAMING_TLS_WITHOUT_SIGN
    tlsConfig.verifyServer = false;
#else
    const auto readPath = [&config](const char* name) -> std::string
    {
        if (!config.hasProperty(name))
            return {};
        return StringPtr(config.getPropertyValue(name)).toStdString();
    };

    tlsConfig.verifyServer = config.hasProperty(PROPERTY_VERIFY_SERVER_CERT_CLIENT)
                                 ? static_cast<bool>(config.getPropertyValue(PROPERTY_VERIFY_SERVER_CERT_CLIENT))
                                 : DEFAULT_VERIFY_SERVER_CERT;

    const bool mutualTls = config.hasProperty(PROPERTY_ENABLE_MTLS_CLIENT)
                               ? static_cast<bool>(config.getPropertyValue(PROPERTY_ENABLE_MTLS_CLIENT))
                               : DEFAULT_ENABLE_MTLS_CLIENT;

    if (tlsConfig.verifyServer)
    {
        tlsConfig.caFile = readPath(PROPERTY_CA_CERT_FILE_PATH_CLIENT);
        if (tlsConfig.caFile.empty())
            DAQ_THROW_EXCEPTION(InvalidParameterException,
                                "\"{}\" is required to verify the server. Set it, or turn \"{}\" off to accept "
                                "whatever certificate the server presents.",
                                PROPERTY_CA_CERT_FILE_PATH_CLIENT,
                                PROPERTY_VERIFY_SERVER_CERT_CLIENT);
    }

    if (mutualTls)
    {
        tlsConfig.certFile = readPath(PROPERTY_CERT_FILE_PATH_CLIENT);
        tlsConfig.keyFile = readPath(PROPERTY_KEY_FILE_PATH_CLIENT);

        if (tlsConfig.certFile.empty() || tlsConfig.keyFile.empty())
            DAQ_THROW_EXCEPTION(InvalidParameterException,
                                "\"{}\" and \"{}\" are both required when \"{}\" is on.",
                                PROPERTY_CERT_FILE_PATH_CLIENT,
                                PROPERTY_KEY_FILE_PATH_CLIENT,
                                PROPERTY_ENABLE_MTLS_CLIENT);

        // an unverified server is not trusted to be the intended one, so there is no one to present
        // a certificate to; the library drops it rather than hand it to an unknown peer
        if (!tlsConfig.verifyServer)
            LOG_W("\"{}\" is off, so the client certificate is not sent: presenting it to a server which "
                  "has not been authenticated would disclose it to whoever answered.",
                  PROPERTY_VERIFY_SERVER_CERT_CLIENT);
    }
#endif

    return tlsConfig;
}

#endif

void NativeStreamingClientModule::populateTransportLayerConfigFromContext(PropertyObjectPtr transportLayerConfig)
{
    auto options = context.getModuleOptions(moduleInfo.getId());
    if (options.getCount() == 0)
        return;

    {
        auto value = options.getOrDefault("MonitoringEnabled");
        if (value.assigned() && value.getCoreType() == CoreType::ctBool)
            transportLayerConfig.setPropertyValue("MonitoringEnabled", value);
    }

    {
        auto value = options.getOrDefault("HeartbeatPeriod");
        if (value.assigned() && value.getCoreType() == CoreType::ctInt)
            transportLayerConfig.setPropertyValue("HeartbeatPeriod", value);
    }

    {
        auto value = options.getOrDefault("InactivityTimeout");
        if (value.assigned() && value.getCoreType() == CoreType::ctInt)
            transportLayerConfig.setPropertyValue("InactivityTimeout", value);
    }

    {
        auto value = options.getOrDefault("ConnectionTimeout");
        if (value.assigned() && value.getCoreType() == CoreType::ctInt)
            transportLayerConfig.setPropertyValue("ConnectionTimeout", value);
    }

    {
        auto value = options.getOrDefault("StreamingInitTimeout");
        if (value.assigned() && value.getCoreType() == CoreType::ctInt)
            transportLayerConfig.setPropertyValue("StreamingInitTimeout", value);
    }

    {
        auto value = options.getOrDefault("ReconnectionPeriod");
        if (value.assigned() && value.getCoreType() == CoreType::ctInt)
            transportLayerConfig.setPropertyValue("ReconnectionPeriod", value);
    }
}

PropertyObjectPtr NativeStreamingClientModule::populateDefaultConfig(const PropertyObjectPtr& config, NativeType nativeType)
{
    auto defConfig = createConnectionDefaultConfig(nativeType);
    for (const auto& prop : defConfig.getAllProperties())
    {
        const auto name = prop.getName();
        if (config.hasProperty(name))
        {
            if (name == "TransportLayerConfig")
            {
                const PropertyObjectPtr transportLayerConfig = config.getPropertyValue(name);
                PropertyObjectPtr defTransportLayerConfig = defConfig.getPropertyValue(name);
                populateDefaultTransportLayerConfig(defTransportLayerConfig, transportLayerConfig);
            }
            else
            {
                defConfig.setPropertyValue(name, config.getPropertyValue(name));
            }
        }
    }

    return defConfig;
}

void NativeStreamingClientModule::populateDefaultTransportLayerConfig(PropertyObjectPtr& defaultConfig,
                                                                      const PropertyObjectPtr& config)
{
    for (const auto& prop : defaultConfig.getAllProperties())
    {
        const auto propName = prop.getName();
        if (config.hasProperty(propName))
            defaultConfig.setPropertyValue(propName, config.getPropertyValue(propName));
    }
}

DevicePtr NativeStreamingClientModule::onCreateDevice(const StringPtr& /*connectionString*/,
                                                      const ComponentPtr& /*parent*/,
                                                      const PropertyObjectPtr& /*config*/)
{
    DAQ_THROW_EXCEPTION(NotImplementedException, "Native devices are created through createAuthenticatedDevice");
}

DevicePtr NativeStreamingClientModule::onCreateAuthenticatedDevice(const StringPtr& connectionString,
                                                                   const ComponentPtr& parent,
                                                                   const PropertyObjectPtr& config,
                                                                   const LoginParametersPtr& loginParameters)
{
    if (!connectionString.assigned())
        DAQ_THROW_EXCEPTION(ArgumentNullException, "Connection string is null");

    const auto nativeType = ParseNativeType(connectionString);
    if (!nativeType.has_value())
        DAQ_THROW_EXCEPTION(InvalidParameterException, "Invalid connection string prefix");

    const PropertyObjectPtr deviceConfig =
        config.assigned() ? populateDefaultConfig(config, nativeType.value()) : createConnectionDefaultConfig(nativeType.value());

    validateConnectionParameters(connectionString, deviceConfig);

    if (!context.assigned())
        DAQ_THROW_EXCEPTION(InvalidParameterException, "Context is not available.");

    const TransportOptionPtr transportOption = SelectedTransportOption(deviceConfig);
    const Int port = deviceConfig.getPropertyValue(PortConfigProperty);

    const auto host = ConnectionStringUtils::GetHost(connectionString);
    const auto path = ConnectionStringUtils::GetPath(connectionString);

    DevicePtr device;
    if (nativeType == NativeType::streaming)
    {
        std::string localId;
        {
            std::scoped_lock lock(sync);
            localId = fmt::format("streaming_pseudo_device{}", pseudoDeviceIndex++);
        }

        const auto transportClient =
            createAndConnectTransportClient(host, port, path, deviceConfig, loginParameters, IsTlsTransport(transportOption.getId()));

        const PropertyObjectPtr transportLayerConfig = deviceConfig.getPropertyValue("TransportLayerConfig");
        const Int initTimeout = transportLayerConfig.getPropertyValue("StreamingInitTimeout");

        auto deviceType = createPseudoDeviceType();
        checkErrorInfo(deviceType.asPtr<IComponentTypePrivate>()->setModuleInfo(moduleInfo));
        device = createWithImplementation<IDevice, NativeStreamingDeviceImpl>(
            context,
            parent,
            localId,
            connectionString,
            transportClient,
            addStreamingProcessingContext(connectionString),
            initTimeout,
            deviceType
            );

        // Set the connection info for the device
        ServerCapabilityConfigPtr connectionInfo = device.getInfo().getConfigurationConnectionInfo();

        const auto addressInfo = AddressInfoBuilder().setAddress(host)
                                     .setReachabilityStatus(AddressReachabilityStatus::Reachable)
                                     .setType(ConnectionStringUtils::GetHostType(connectionString))
                                     .setConnectionString(connectionString)
                                     .build();

        connectionInfo.setProtocolId(CONST_NATIVE_STREAMING_ID)
            .setProtocolName(CONST_NATIVE_STREAMING_ID)
            .setProtocolType(ProtocolType::Streaming)
            .setConnectionType("TCP/IP")
            .addAddress(host)
            .setPrefix(CONST_NATIVE_STREAMING_PREFIX)
            .setConnectionString(connectionString)
            .addAddressInfo(addressInfo);

        // The connection info lists only the option the connection uses, at the port it is connected to
        const auto connectedOption = ConnectedTransportOption(transportOption, port);
        auto connectedOptions = Dict<IString, ITransportOption>();
        connectedOptions.set(connectedOption.getId(), connectedOption);
        connectionInfo.setAvailableTransportOptions(connectedOptions).freeze();
    }
    else if (nativeType == NativeType::config)
    {
        uint16_t protocolVersion = deviceConfig.getPropertyValue("ProtocolVersion");
        device = createNativeDevice(
            context, parent, connectionString, deviceConfig, host, port, path, protocolVersion, loginParameters, transportOption);

        auto deviceType = createDeviceType();
        checkErrorInfo(deviceType.asPtr<IComponentTypePrivate>()->setModuleInfo(moduleInfo));
        device.asPtr<IMirroredDeviceConfig>().setMirroredDeviceType(deviceType);
    }

    device.asPtr<IDevicePrivate>(true).setAsRoot();

    return device;
}

PropertyObjectPtr NativeStreamingClientModule::createTransportLayerDefaultConfig()
{
    auto transportLayerConfig = daq::PropertyObject();

    transportLayerConfig.addProperty(daq::BoolProperty("MonitoringEnabled", daq::True));
    transportLayerConfig.addProperty(daq::IntProperty("HeartbeatPeriod", 1000));
    // Three heartbeat periods without traffic, so one late heartbeat does not drop the connection
    transportLayerConfig.addProperty(daq::IntProperty("InactivityTimeout", 3000));
    transportLayerConfig.addProperty(daq::IntProperty("ConnectionTimeout", 1000));
    transportLayerConfig.addProperty(daq::IntProperty("StreamingInitTimeout", 1000));
    transportLayerConfig.addProperty(daq::IntProperty("ReconnectionPeriod", 1000));

    daq::ClientTypeTools::DefineConfigProperties(transportLayerConfig);

    populateTransportLayerConfigFromContext(transportLayerConfig);

    return transportLayerConfig;
}

PropertyObjectPtr NativeStreamingClientModule::createConnectionDefaultConfig(NativeType nativeConfigType)
{
    auto defaultConfig = PropertyObject();

    defaultConfig.addProperty(ObjectProperty("TransportLayerConfig", createTransportLayerDefaultConfig()));
    defaultConfig.addProperty(StringPropertyBuilder(TransportOptionConfigProperty, CONST_NATIVE_TRANSPORT_WS)
                                  .setSelectionValues(DefaultNativeTransportOptions().getKeyList())
                                  .build());
    defaultConfig.addProperty(IntPropertyBuilder(PortConfigProperty, DEFAULT_PORT).setMinValue(1).setMaxValue(65535).build());
    defaultConfig.addProperty(StringPropertyBuilder("Username", "")
                                  .setDescription("Deprecated: supply the credential through the authentication config instead")
                                  .build());
    defaultConfig.addProperty(StringPropertyBuilder("Password", "")
                                  .setDescription("Deprecated: supply the credential through the authentication config instead")
                                  .build());

    daq::ClientTypeTools::DefineConfigProperties(defaultConfig);

#if NATIVE_STREAMING_ENABLE_TLS && !defined(NATIVE_STREAMING_TLS_WITHOUT_SIGN)
    // Used only when the selected option is a TLS one
    {
        const std::string verifyingServer = std::string("$") + PROPERTY_VERIFY_SERVER_CERT_CLIENT + " == 1";
        const std::string mutualTls = std::string("$") + PROPERTY_ENABLE_MTLS_CLIENT + " == 1";

        const auto verifyProp =
            BoolPropertyBuilder(PROPERTY_VERIFY_SERVER_CERT_CLIENT, DEFAULT_VERIFY_SERVER_CERT)
                .setDescription("Verifies the server certificate against the configured certificate authority. "
                                "Turning it off leaves the connection encrypted but unauthenticated, which is no "
                                "protection against an active man-in-the-middle.")
                .build();
        defaultConfig.addProperty(verifyProp);

        const auto caProp = StringPropertyBuilder(PROPERTY_CA_CERT_FILE_PATH_CLIENT, DEFAULT_CA_CERT_FILE_PATH)
                                .setDescription("Path to the trusted CA certificates in PEM format, used to verify the server.")
                                .setVisible(EvalValue(verifyingServer))
                                .build();
        defaultConfig.addProperty(caProp);

        const auto mutualTlsProp = BoolPropertyBuilder(PROPERTY_ENABLE_MTLS_CLIENT, DEFAULT_ENABLE_MTLS_CLIENT)
                                       .setDescription("Presents a client certificate to servers which ask for one.")
                                       .build();
        defaultConfig.addProperty(mutualTlsProp);

        const auto certProp = StringPropertyBuilder(PROPERTY_CERT_FILE_PATH_CLIENT, DEFAULT_CERT_FILE_PATH)
                                  .setDescription("Path to the client certificate chain in PEM format.")
                                  .setVisible(EvalValue(mutualTls))
                                  .build();
        defaultConfig.addProperty(certProp);

        const auto keyProp = StringPropertyBuilder(PROPERTY_KEY_FILE_PATH_CLIENT, DEFAULT_KEY_FILE_PATH)
                                 .setDescription("Path to the client private key in PEM format.")
                                 .setVisible(EvalValue(mutualTls))
                                 .build();
        defaultConfig.addProperty(keyProp);
    }
#endif

    if (nativeConfigType == NativeType::config)
    {
        defaultConfig.addProperty(IntProperty("ProtocolVersion", GetLatestConfigProtocolVersion()));
        defaultConfig.addProperty(IntProperty("ConfigProtocolRequestTimeout", 10000));
        defaultConfig.addProperty(BoolProperty("RestoreClientConfigOnReconnect", False));

        populateDeviceConfigFromContext(defaultConfig);
    }

    return defaultConfig;
}

void NativeStreamingClientModule::validateConnectionParameters(const StringPtr& connectionString,
                                                               const PropertyObjectPtr& config)
{
    if (!connectionString.assigned())
    {
        DAQ_THROW_EXCEPTION(ArgumentNullException, "Connection string is null");
    }

    const auto nativeType = ParseNativeType(connectionString);
    if (!nativeType.has_value())
    {
        DAQ_THROW_EXCEPTION(InvalidParameterException, "Invalid connection string prefix");
    }

    if (!ValidateConnectionString(connectionString))
    {
        DAQ_THROW_EXCEPTION(InvalidParameterException, "Connection string \"{}\" is invalid", connectionString);
    }

    const bool pseudoDevicePrefixFound = nativeType == NativeType::streaming;
    const bool devicePrefixFound = nativeType == NativeType::config;

    if (config.assigned() &&
        ((pseudoDevicePrefixFound && !validateConnectionConfig(config)) || (devicePrefixFound && !validateDeviceConfig(config))))
    {
        DAQ_THROW_EXCEPTION(InvalidParameterException, "Connection string \"{}\" is accepted but config is incomplete", connectionString);
    }
}

void NativeStreamingClientModule::validateStreamingConnectionParameters(const StringPtr& connectionString,
                                                                        const PropertyObjectPtr& /*config*/)
{
    if (!connectionString.assigned())
    {
        DAQ_THROW_EXCEPTION(ArgumentNullException, "Connection string is null");
    }

    if (ParseNativeType(connectionString) != NativeType::streaming)
    {
        DAQ_THROW_EXCEPTION(InvalidParameterException, "Invalid connection string prefix");
    }

    if (!ValidateConnectionString(connectionString))
    {
        DAQ_THROW_EXCEPTION(InvalidParameterException, "Connection string \"{}\" is invalid", connectionString);
    }
}

std::shared_ptr<boost::asio::io_context> NativeStreamingClientModule::addStreamingProcessingContext(const StringPtr& connectionString)
{
    auto processingIOContextPtr = std::make_shared<boost::asio::io_context>();
    auto processingThread = std::thread(
        [this, processingIOContextPtr, connectionString]()
        {
            daqNameThread("NatCliStreamProc");
            using namespace boost::asio;
            auto workGuard = make_work_guard(*processingIOContextPtr);
            runGuardedEventLoop(*processingIOContextPtr, loggerComponent, "Streaming " + connectionString.toStdString() + " processing thread");
            LOG_I("Streaming {}: processing thread finished", connectionString);
        }
    );
    processingContextPool.emplace_back("Streaming " + connectionString + " processing",
                                       std::move(processingThread),
                                       processingIOContextPtr);

    return processingIOContextPtr;
}

NativeStreamingClientHandlerPtr NativeStreamingClientModule::createAndConnectTransportClient(
    const StringPtr& host,
    Int port,
    const StringPtr& path,
    const PropertyObjectPtr& config,
    const LoginParametersPtr& loginParameters,
    bool secure)
{
    PropertyObjectPtr transportLayerConfig = config.getPropertyValue("TransportLayerConfig");
    const auto credentials = GetLoginCredentials(loginParameters);

    copyConfigPropertyValue("ClientType", config, transportLayerConfig);
    copyConfigPropertyValue("ExclusiveControlDropOthers", config, transportLayerConfig);

    StringPtr modifiedHost = host;
    if (modifiedHost.assigned() && modifiedHost.getLength() > 1 && modifiedHost.getCharPtr()[0] == '[' && modifiedHost.getCharPtr()[modifiedHost.getLength() - 1] == ']')
    {
        modifiedHost = modifiedHost.toStdString().substr(1, modifiedHost.getLength() - 2);
    }

    {
        std::scoped_lock lock(sync);
        transportLayerConfig.addProperty(StringProperty("ClientId", fmt::format("{}/{}", transportClientUuidBase, transportClientIndex++)));
    }

#if NATIVE_STREAMING_ENABLE_TLS
    auto transportClientHandler =
        secure ? std::make_shared<NativeStreamingClientHandler>(context, transportLayerConfig, credentials, parseTlsConfig(config))
               : std::make_shared<NativeStreamingClientHandler>(context, transportLayerConfig, credentials);
#else
    auto transportClientHandler = std::make_shared<NativeStreamingClientHandler>(context, transportLayerConfig, credentials);
#endif
    // throws AuthenticationFailedException when the server rejects the credentials, SecureConnectionFailedException
    // when the TLS handshake fails or the port serves the other transport, NotFoundException on other failures
    transportClientHandler->connect(modifiedHost.toStdString(), std::to_string(port), path.toStdString());

    return transportClientHandler;
}

DictPtr<IString, IString> NativeStreamingClientModule::GetLoginCredentials(const LoginParametersPtr& loginParameters)
{
    const StringPtr methodId = loginParameters.getAuthenticationMethod().getId();
    // "Anonymous" method - no credentials, connect anonymously
    if (methodId == StandardAnonymousId)
        return Dict<IString, IString>();

    if (methodId == StandardUserNamePasswordId)
        return loginParameters.getCredentials();

    DAQ_THROW_EXCEPTION(NotSupportedException, "Authentication method \"{}\" is not supported by the native client", methodId);
}

void NativeStreamingClientModule::copyConfigPropertyValue(const StringPtr& propName,
                                                          const PropertyObjectPtr& srcObject,
                                                          PropertyObjectPtr& targetObject)
{
    if (srcObject.hasProperty(propName))
    {
        const auto prop = srcObject.getProperty(propName);
        const auto value = srcObject.getPropertyValue(propName);
        const auto defaultValue = prop.getDefaultValue();

        if (targetObject.hasProperty(propName) && targetObject.getPropertyValue(propName) == defaultValue)
            targetObject.setPropertyValue(propName, value);
    }
}

StreamingPtr NativeStreamingClientModule::createNativeStreaming(const StringPtr& connectionString,
                                                                NativeStreamingClientHandlerPtr transportClientHandler,
                                                                Int streamingInitTimeout)
{
    StreamingPtr nativeStreaming;
    if (transportClientHandler->supportsToDeviceStreaming())
        nativeStreaming = createWithImplementation<IStreaming, NativeStreamingToDeviceImpl>(
            connectionString,
            context,
            transportClientHandler,
            addStreamingProcessingContext(connectionString),
            streamingInitTimeout
        );
    else
        nativeStreaming = createWithImplementation<IStreaming, NativeStreamingBasicImpl>(
            connectionString,
            context,
            transportClientHandler,
            addStreamingProcessingContext(connectionString),
            streamingInitTimeout,
            nullptr,
            nullptr,
            nullptr,
            false
        );
    nativeStreaming.asPtr<INativeStreamingPrivate>()->upgradeToSafeProcessingCallbacks();
    return nativeStreaming;
}

StreamingPtr NativeStreamingClientModule::onCreateStreaming(const StringPtr& /*connectionString*/, const PropertyObjectPtr& /*config*/)
{
    DAQ_THROW_EXCEPTION(NotImplementedException, "Native streaming is created through createAuthenticatedStreaming");
}

StreamingPtr NativeStreamingClientModule::onCreateAuthenticatedStreaming(const StringPtr& connectionString,
                                                                         const PropertyObjectPtr& config,
                                                                         const LoginParametersPtr& loginParameters)
{
    validateStreamingConnectionParameters(connectionString, config);

    PropertyObjectPtr parsedConfig = config.assigned() ? populateDefaultConfig(config, NativeType::streaming) : createConnectionDefaultConfig(NativeType::streaming);

    const TransportOptionPtr transportOption = SelectedTransportOption(parsedConfig);
    const Int port = parsedConfig.getPropertyValue(PortConfigProperty);

    StringPtr host = ConnectionStringUtils::GetHost(connectionString);
    StringPtr path = ConnectionStringUtils::GetPath(connectionString);

    PropertyObjectPtr transportLayerConfig = parsedConfig.getPropertyValue("TransportLayerConfig");
    Int initTimeout = transportLayerConfig.getPropertyValue("StreamingInitTimeout");

    auto transportClient =
        createAndConnectTransportClient(host, port, path, parsedConfig, loginParameters, IsTlsTransport(transportOption.getId()));
    return createNativeStreaming(connectionString, transportClient, initTimeout);
}

Bool NativeStreamingClientModule::onCompleteServerCapability(const ServerCapabilityPtr& source, const ServerCapabilityConfigPtr& target)
{
    const auto targetProtocolId = target.getProtocolId();
    if (targetProtocolId != CONST_NATIVE_STREAMING_ID && targetProtocolId != CONST_NATIVE_CONFIG_ID)
        return false;

    if (source.getConnectionType() != "TCP/IP")
        return false;

    if (!source.getAddresses().assigned() || !source.getAddresses().getCount())
    {
        LOG_W("Source server capability address is not available when filling in missing Native capability information.")
        return false;
    }

    const auto addrInfos = source.getAddressInfo();
    if (!addrInfos.assigned() || !addrInfos.getCount())
    {
        LOG_W("Source server capability addressInfo is not available when filling in missing Native capability information.")
        return false;
    }

    const DictPtr<IString, ITransportOption> announced = target.getAvailableTransportOptions();
    if (announced.assigned() && announced.getCount() > 0)
    {
        const auto supported = SupportedTransportOptions(announced);
        if (supported.getCount() == 0)
        {
            LOG_W("Native server capability {} lists no transport option this client supports, so it is left without addresses.",
                  targetProtocolId)
            return true;
        }

        if (supported.getCount() != announced.getCount())
            target.setAvailableTransportOptions(supported);
    }

    Int port = target.getPort();
    if (port == -1)
    {
        port = DEFAULT_PORT;
        target.setPort(port);
        LOG_W("Native server capability is missing port. Defaulting to {}.", port)
    }
    
    const auto path = target.hasProperty("Path") ? target.getPropertyValue("Path") : "";
    const auto targetAddress = target.getAddresses();
    for (const auto& addrInfo : addrInfos)
    {
        const auto address = addrInfo.getAddress();
        if (auto it = std::find(targetAddress.begin(), targetAddress.end(), address); it != targetAddress.end())
            continue;

        // The connection string of the capability names the port of its default option. The string of the
        // connection is taken over only if it names that port too: the connection may use another option.
        const auto prefix = target.getPrefix();
        const auto sourceConnectionString = addrInfo.getConnectionString();
        StringPtr connectionString;
        if (source.getPrefix() == prefix && ConnectionStringUtils::GetPort(sourceConnectionString) == std::to_string(port))
            connectionString = sourceConnectionString;
        else
            connectionString = CreateUrlConnectionString(prefix, address, port, path);

        const auto targetAddrInfo = AddressInfoBuilder()
                                        .setAddress(address)
                                        .setReachabilityStatus(addrInfo.getReachabilityStatus())
                                        .setType(addrInfo.getType())
                                        .setConnectionString(connectionString)
                                        .build();

        target.addAddressInfo(targetAddrInfo)
              .setConnectionString(connectionString)
              .addAddress(address);
    }

    return true;
}

bool NativeStreamingClientModule::ConnectionStringHasPrefix(const StringPtr& connectionString,
                                                            const char* prefix)
{
    std::string connStr = connectionString;
    auto found = connStr.find(std::string(prefix) + "://");
    return (found == 0);
}

StringPtr NativeStreamingClientModule::CreateUrlConnectionString(std::string prefix,
                                                                 const StringPtr& host,
                                                                 const IntegerPtr& port,
                                                                 const StringPtr& path)
{
    return String(fmt::format("{}://{}:{}{}", prefix, host, port, path));
}

DeviceTypePtr NativeStreamingClientModule::createPseudoDeviceType()
{
    return DeviceTypeBuilder()
        .setId(CONST_NATIVE_STREAMING_ID)
        .setName("PseudoDevice")
        .setDescription("Pseudo device, provides only signals of the remote device as flat list")
        .setConnectionStringPrefix(CONST_NATIVE_STREAMING_PREFIX)
        .setDefaultConfig(NativeStreamingClientModule::createConnectionDefaultConfig(NativeType::streaming))
        .setDeviceKind(DeviceKind::Adapter)
        .addAuthenticationMethod(StandardAnonymousAuthenticationMethod())
        .addAuthenticationMethod(StandardUserNamePasswordAuthenticationMethod())
        .setAvailableTransportOptions(DefaultNativeTransportOptions())
        .build();
}

DeviceTypePtr NativeStreamingClientModule::createDeviceType()
{
    return DeviceTypeBuilder()
        .setId(CONST_NATIVE_CONFIG_ID)
        .setName("Device")
        .setDescription("Network device connected over Native configuration protocol")
        .setConnectionStringPrefix(CONST_NATIVE_CONFIG_PREFIX)
        .setDefaultConfig(NativeStreamingClientModule::createConnectionDefaultConfig(NativeType::config))
        .setDeviceKind(DeviceKind::Mirrored)
        .addAuthenticationMethod(StandardAnonymousAuthenticationMethod())
        .addAuthenticationMethod(StandardUserNamePasswordAuthenticationMethod())
        .setAvailableTransportOptions(DefaultNativeTransportOptions())
        .build();
}

StreamingTypePtr NativeStreamingClientModule::createStreamingType()
{
    return StreamingTypeBuilder()
        .setId(CONST_NATIVE_STREAMING_ID)
        .setName("NativeStreaming")
        .setDescription("openDAQ native streaming protocol client")
        .setConnectionStringPrefix(CONST_NATIVE_STREAMING_PREFIX)
        .setLinkedDeviceType(createDeviceType())
        .setAvailableTransportOptions(DefaultNativeTransportOptions())
        .build();
}

std::optional<NativeType> NativeStreamingClientModule::ParseNativeType(const StringPtr& connectionString)
{
    if (ConnectionStringHasPrefix(connectionString, CONST_NATIVE_STREAMING_PREFIX))
        return NativeType::streaming;
    if (ConnectionStringHasPrefix(connectionString, CONST_NATIVE_CONFIG_PREFIX))
        return NativeType::config;

    return std::nullopt;
}

bool NativeStreamingClientModule::validateTransportLayerConfig(const PropertyObjectPtr& config)
{
    return config.hasProperty("MonitoringEnabled") &&
           config.hasProperty("HeartbeatPeriod") &&
           config.hasProperty("InactivityTimeout") &&
           config.hasProperty("ConnectionTimeout") &&
           config.hasProperty("StreamingInitTimeout") &&
           config.hasProperty("ReconnectionPeriod") &&
           config.getProperty("MonitoringEnabled").getValueType() == ctBool &&
           config.getProperty("HeartbeatPeriod").getValueType() == ctInt &&
           config.getProperty("InactivityTimeout").getValueType() == ctInt &&
           config.getProperty("ConnectionTimeout").getValueType() == ctInt &&
           config.getProperty("StreamingInitTimeout").getValueType() == ctInt &&
           config.getProperty("ReconnectionPeriod").getValueType() == ctInt;
}

bool NativeStreamingClientModule::validateDeviceConfig(const PropertyObjectPtr& config)
{
    return config.hasProperty("ConfigProtocolRequestTimeout") &&
           config.getProperty("ConfigProtocolRequestTimeout").getValueType() == ctInt &&
           config.hasProperty("RestoreClientConfigOnReconnect") &&
           config.getProperty("RestoreClientConfigOnReconnect").getValueType() == ctBool &&
           validateConnectionConfig(config);
}

bool NativeStreamingClientModule::validateConnectionConfig(const PropertyObjectPtr& config)
{
    return config.hasProperty("TransportLayerConfig") &&
           config.getPropertyValue("TransportLayerConfig").supportsInterface<IPropertyObject>() &&
           validateTransportLayerConfig(config.getPropertyValue("TransportLayerConfig"));
}

bool NativeStreamingClientModule::ValidateConnectionString(const StringPtr& connectionString)
{
    try
    {
        auto host = ConnectionStringUtils::GetHost(connectionString);
        auto port = ConnectionStringUtils::GetPort(connectionString);
        auto path = ConnectionStringUtils::GetPath(connectionString);
        return true;
    }
    catch(...)
    {
        return false;
    }
}

DeviceInfoPtr NativeStreamingClientModule::populateDiscoveredConfigurationDevice(const MdnsDiscoveredDevice& discoveredDevice)
{
    auto cap = ServerCapability(CONST_NATIVE_CONFIG_ID, CONST_NATIVE_CONFIG_ID, ProtocolType::ConfigurationAndStreaming);

    SetupProtocolAddresses(discoveredDevice, cap, CONST_NATIVE_CONFIG_PREFIX);
    if (discoveredDevice.servicePort > 0)
        cap.setPort(discoveredDevice.servicePort);
    cap.setCoreEventsEnabled(true);
    cap.setProtocolVersion(discoveredDevice.getPropertyOrDefault("protocolVersion", ""));
    for (const auto& id : discovery_common::DiscoveryUtils::populateAuthenticationMethods(discoveredDevice.getPropertyOrDefault("authMethods", "")))
        cap.addAuthenticationMethod(id);

    return populateDiscoveredDeviceInfo(
        DiscoveryClient::populateDiscoveredInfoProperties, discoveredDevice, cap, createDeviceType());
}

DeviceInfoPtr NativeStreamingClientModule::populateDiscoveredStreamingDevice(const MdnsDiscoveredDevice& discoveredDevice)
{
    auto cap = ServerCapability(CONST_NATIVE_STREAMING_ID, CONST_NATIVE_STREAMING_ID, ProtocolType::Streaming);

    SetupProtocolAddresses(discoveredDevice, cap, CONST_NATIVE_STREAMING_PREFIX);
    if (discoveredDevice.servicePort > 0)
        cap.setPort(discoveredDevice.servicePort);
    for (const auto& id : discovery_common::DiscoveryUtils::populateAuthenticationMethods(discoveredDevice.getPropertyOrDefault("authMethods", "")))
        cap.addAuthenticationMethod(id);

    return populateDiscoveredDeviceInfo(
        DiscoveryClient::populateDiscoveredInfoProperties, discoveredDevice, cap, createPseudoDeviceType());
}

END_NAMESPACE_OPENDAQ_NATIVE_STREAMING_CLIENT_MODULE
