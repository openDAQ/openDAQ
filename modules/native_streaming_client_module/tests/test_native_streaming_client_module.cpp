#include <testutils/testutils.h>
#include <testutils/transport_options.h>
#include <native_streaming_client_module/module_dll.h>
#include <native_streaming_client_module/version.h>
#include <native_streaming_client_module/native_device_utils.h>
#include <gmock/gmock.h>

#include <opendaq/module_ptr.h>
#include <opendaq/login_parameters_factory.h>
#include <opendaq/authentication_method_factory.h>
#include <opendaq/connection_params_factory.h>
#include <coretypes/common.h>

#include <opendaq/context_factory.h>
#include <coreobjects/property_factory.h>
#include <coreobjects/property_object_factory.h>
#include <opendaq/device_info_factory.h>
#include <opendaq/device_info_internal_ptr.h>
#include <opendaq/address_info_factory.h>
#include <opendaq/instance_factory.h>
#include <opendaq/module_manager_utils_ptr.h>
#include <opendaq/streaming_type_ptr.h>
#include <opendaq/address_info_factory.h>
#include <native_streaming_protocol/native_streaming_constants.h>

#include <tuple>
#include <vector>

using NativeStreamingClientModuleTest = testing::Test;
using namespace daq;

static ModulePtr CreateModule()
{
    ModulePtr module;
    createModule(&module, NullContext());
    return module;
}

TEST_F(NativeStreamingClientModuleTest, CreateModule)
{
    IModule* module = nullptr;
    ErrCode errCode = createModule(&module, NullContext());
    ASSERT_TRUE(OPENDAQ_SUCCEEDED(errCode));

    ASSERT_NE(module, nullptr);
    module->releaseRef();
}

TEST_F(NativeStreamingClientModuleTest, ModuleName)
{
    auto module = CreateModule();
    ASSERT_EQ(module.getModuleInfo().getName(), "OpenDAQNativeStreamingClientModule");
}

TEST_F(NativeStreamingClientModuleTest, VersionAvailable)
{
    auto module = CreateModule();
    ASSERT_TRUE(module.getModuleInfo().getVersionInfo().assigned());
}

TEST_F(NativeStreamingClientModuleTest, VersionCorrect)
{
    auto module = CreateModule();
    auto version = module.getModuleInfo().getVersionInfo();

    ASSERT_EQ(version.getMajor(), NATIVE_STREAM_CL_MODULE_MAJOR_VERSION);
    ASSERT_EQ(version.getMinor(), NATIVE_STREAM_CL_MODULE_MINOR_VERSION);
    ASSERT_EQ(version.getPatch(), NATIVE_STREAM_CL_MODULE_PATCH_VERSION);
}

TEST_F(NativeStreamingClientModuleTest, EnumerateDevices)
{
    auto module = CreateModule();

    ListPtr<IDeviceInfo> deviceInfo;
    ASSERT_NO_THROW(deviceInfo = module.getAvailableDevices());
}

static ConnectionParamsBuilderPtr anonymousParamsBuilder(const ComponentTypePtr& type, const StringPtr& connectionString)
{
    const auto loginParameters = LoginParametersBuilder().setAuthenticationMethod(StandardAnonymousAuthenticationMethod()).build();
    return ConnectionParamsBuilder().setComponentType(type).setConnectionString(connectionString).setLoginParameters(loginParameters);
}

static ConnectionParamsPtr anonymousParams(const ComponentTypePtr& type, const StringPtr& connectionString)
{
    return anonymousParamsBuilder(type, connectionString).setTransportOption(TestTransportOption("ws", 7420)).build();
}

TEST_F(NativeStreamingClientModuleTest, CreateDeviceConnectionStringNull)
{
    auto module = CreateModule();

    DevicePtr device;
    ASSERT_THROW(device = module.createDevice(nullptr, nullptr), ArgumentNullException);
}

TEST_F(NativeStreamingClientModuleTest, CreateDeviceConnectionFailed)
{
    auto module = CreateModule();

    const auto deviceTypes = module.getAvailableDeviceTypes();
    ASSERT_THROW(module.createDevice2(nullptr, anonymousParams(deviceTypes.get("OpenDAQNativeStreaming"), "daq.ns://127.0.0.1")),
                 NotFoundException);
    ASSERT_THROW(module.createDevice2(nullptr, anonymousParams(deviceTypes.get("OpenDAQNativeConfiguration"), "daq.nd://127.0.0.1")),
                 NotFoundException);
}

TEST_F(NativeStreamingClientModuleTest, PlainCreateNotImplemented)
{
    auto module = CreateModule();

    ASSERT_THROW(module.createDevice("daq.nd://127.0.0.1", nullptr), NotImplementedException);
    ASSERT_THROW(module.createStreaming("daq.ns://127.0.0.1", nullptr), NotImplementedException);
}

TEST_F(NativeStreamingClientModuleTest, CreateStreamingWithNullArguments)
{
    auto module = CreateModule();

    DevicePtr device;
    ASSERT_THROW(device = module.createStreaming(nullptr, nullptr), ArgumentNullException);
}

//
//TEST_F(NativeStreamingClientModuleTest, CreateConnectionStringIgnored)
//{
//    auto context = NullContext();
//    ModulePtr module;
//    createModule(&module, context);
//
//    StringPtr connectionString;
//    ServerCapabilityConfigPtr serverCapability = ServerCapability("test", "test", ProtocolType::Unknown);
//    ASSERT_NO_THROW(connectionString = module.createConnectionString(serverCapability));
//    ASSERT_FALSE(connectionString.assigned());
//}
//
//TEST_F(NativeStreamingClientModuleTest, CreateStreamingConnectionString)
//{
//    auto context = NullContext();
//    ModulePtr module;
//    createModule(&module, context);
//
//    StringPtr connectionString;
//    ServerCapabilityConfigPtr serverCapability = ServerCapability("OpenDAQNativeStreaming", "OpenDAQNativeStreaming", ProtocolType::Streaming);
//    ASSERT_THROW(module.createConnectionString(serverCapability), InvalidParameterException);
//
//    serverCapability.addAddress("123.123.123.123");
//    ASSERT_EQ(module.createConnectionString(serverCapability), "daq.ns://123.123.123.123:7420");
//
//    serverCapability.setPort(1234);
//    ASSERT_NO_THROW(connectionString = module.createConnectionString(serverCapability));
//    ASSERT_EQ(connectionString, "daq.ns://123.123.123.123:1234");
//
//    serverCapability.addProperty(StringProperty("Path", "/path"));
//    ASSERT_NO_THROW(connectionString = module.createConnectionString(serverCapability));
//    ASSERT_EQ(connectionString, "daq.ns://123.123.123.123:1234/path");
//}
//
//TEST_F(NativeStreamingClientModuleTest, CreateDeviceConnectionString)
//{
//    auto context = NullContext();
//    ModulePtr module;
//    createModule(&module, context);
//
//    StringPtr connectionString;
//    ServerCapabilityConfigPtr serverCapability = ServerCapability("OpenDAQNativeConfiguration", "OpenDAQNativeConfiguration", ProtocolType::ConfigurationAndStreaming);
//    ASSERT_THROW(module.createConnectionString(serverCapability), InvalidParameterException);
//
//    serverCapability.addAddress("123.123.123.123");
//    ASSERT_EQ(module.createConnectionString(serverCapability), "daq.nd://123.123.123.123:7420");
//
//    serverCapability.setPort(1234);
//    ASSERT_NO_THROW(connectionString = module.createConnectionString(serverCapability));
//    ASSERT_EQ(connectionString, "daq.nd://123.123.123.123:1234");
//
//    serverCapability.addProperty(StringProperty("Path", "/path"));
//    ASSERT_NO_THROW(connectionString = module.createConnectionString(serverCapability));
//    ASSERT_EQ(connectionString, "daq.nd://123.123.123.123:1234/path");
//}

TEST_F(NativeStreamingClientModuleTest, GetAvailableComponentTypes)
{
    const auto module = CreateModule();

    DictPtr<IString, IFunctionBlockType> functionBlockTypes;
    ASSERT_NO_THROW(functionBlockTypes = module.getAvailableFunctionBlockTypes());
    ASSERT_EQ(functionBlockTypes.getCount(), 0u);

    DictPtr<IString, IDeviceType> deviceTypes;
    ASSERT_NO_THROW(deviceTypes = module.getAvailableDeviceTypes());
    ASSERT_EQ(deviceTypes.getCount(), 2u);
    ASSERT_TRUE(deviceTypes.hasKey("OpenDAQNativeStreaming"));
    ASSERT_EQ(deviceTypes.get("OpenDAQNativeStreaming").getId(), "OpenDAQNativeStreaming");
    ASSERT_EQ(deviceTypes.get("OpenDAQNativeStreaming").getDeviceKind(), DeviceKind::Adapter);
    ASSERT_TRUE(deviceTypes.hasKey("OpenDAQNativeConfiguration"));
    ASSERT_EQ(deviceTypes.get("OpenDAQNativeConfiguration").getId(), "OpenDAQNativeConfiguration");
    ASSERT_EQ(deviceTypes.get("OpenDAQNativeConfiguration").getDeviceKind(), DeviceKind::Mirrored);

    DictPtr<IString, IStreamingType> streamingTypes;
    ASSERT_NO_THROW(streamingTypes = module.getAvailableStreamingTypes());
    ASSERT_EQ(streamingTypes.getCount(), 1u);
    ASSERT_EQ(streamingTypes.get("OpenDAQNativeStreaming").getLinkedDeviceType().getId(), "OpenDAQNativeConfiguration");

    DictPtr<IString, IServerType> serverTypes;
    ASSERT_NO_THROW(serverTypes = module.getAvailableServerTypes());
    ASSERT_EQ(serverTypes.getCount(), 0u);

    // Check module info for module
    ModuleInfoPtr moduleInfo;
    ASSERT_NO_THROW(moduleInfo = module.getModuleInfo());
    ASSERT_NE(moduleInfo, nullptr);
    ASSERT_EQ(moduleInfo.getName(), "OpenDAQNativeStreamingClientModule");
    ASSERT_EQ(moduleInfo.getId(), "OpenDAQNativeStreamingClientModule");

    // Check version info for module
    VersionInfoPtr versionInfoModule;
    ASSERT_NO_THROW(versionInfoModule = moduleInfo.getVersionInfo());
    ASSERT_NE(versionInfoModule, nullptr);
    ASSERT_EQ(versionInfoModule.getMajor(), NATIVE_STREAM_CL_MODULE_MAJOR_VERSION);
    ASSERT_EQ(versionInfoModule.getMinor(), NATIVE_STREAM_CL_MODULE_MINOR_VERSION);
    ASSERT_EQ(versionInfoModule.getPatch(), NATIVE_STREAM_CL_MODULE_PATCH_VERSION);

    // Check module and version info for device types
    for (const auto& deviceType : deviceTypes)
    {
        ModuleInfoPtr moduleInfoDeviceType;
        ASSERT_NO_THROW(moduleInfoDeviceType = deviceType.second.getModuleInfo());
        ASSERT_NE(moduleInfoDeviceType, nullptr);
        ASSERT_EQ(moduleInfoDeviceType.getName(), "OpenDAQNativeStreamingClientModule");
        ASSERT_EQ(moduleInfoDeviceType.getId(), "OpenDAQNativeStreamingClientModule");

        VersionInfoPtr versionInfoDeviceType;
        ASSERT_NO_THROW(versionInfoDeviceType = moduleInfoDeviceType.getVersionInfo());
        ASSERT_NE(versionInfoDeviceType, nullptr);
        ASSERT_EQ(versionInfoDeviceType.getMajor(), NATIVE_STREAM_CL_MODULE_MAJOR_VERSION);
        ASSERT_EQ(versionInfoDeviceType.getMinor(), NATIVE_STREAM_CL_MODULE_MINOR_VERSION);
        ASSERT_EQ(versionInfoDeviceType.getPatch(), NATIVE_STREAM_CL_MODULE_PATCH_VERSION);
    }
}

TEST_F(NativeStreamingClientModuleTest, DefaultDeviceConfig)
{
    const auto module = CreateModule();

    DictPtr<IString, IDeviceType> deviceTypes;
    ASSERT_NO_THROW(deviceTypes = module.getAvailableDeviceTypes());
    ASSERT_EQ(deviceTypes.getCount(), 2u);

    ASSERT_TRUE(deviceTypes.hasKey("OpenDAQNativeConfiguration"));
    auto deviceConfig = deviceTypes.get("OpenDAQNativeConfiguration").createDefaultConfig();
    ASSERT_TRUE(deviceConfig.assigned());

    ASSERT_TRUE(deviceTypes.hasKey("OpenDAQNativeStreaming"));
    auto pseudoDeviceConfig = deviceTypes.get("OpenDAQNativeStreaming").createDefaultConfig();
    ASSERT_TRUE(pseudoDeviceConfig.assigned());
}

TEST_F(NativeStreamingClientModuleTest, ModuleLoadsFromPathWithLinkedTypes)
{
    const auto instance = Instance("[[none]]");
    ModulePtr module;
    ASSERT_NO_THROW(module = instance.getModuleManager().loadModule(NATIVE_STREAM_CL_MODULE_PATH));
    ASSERT_EQ(module.getModuleInfo().getId(), "OpenDAQNativeStreamingClientModule");
    ASSERT_EQ(instance.getModuleManager().asPtr<IModuleManagerUtils>().getAvailableStreamingTypes().getCount(), 1u);
}

// The plain types list "ws" first, then the TLS options this build supports
TEST_F(NativeStreamingClientModuleTest, TypesListTransportOptions)
{
    const auto module = CreateModule();
    const auto deviceTypes = module.getAvailableDeviceTypes();
    const auto streamingTypes = module.getAvailableStreamingTypes();

    auto expectedIds = List<IString>("ws");
#if NATIVE_STREAMING_ENABLE_TLS
    expectedIds.pushBack("wss");
#endif

    const std::vector<ComponentTypePtr> types{deviceTypes.get("OpenDAQNativeConfiguration").asPtr<IComponentType>(),
                                              deviceTypes.get("OpenDAQNativeStreaming").asPtr<IComponentType>(),
                                              streamingTypes.get("OpenDAQNativeStreaming").asPtr<IComponentType>()};
    for (const auto& type : types)
    {
        const DictPtr<IString, ITransportOption> options = type.getAvailableTransportOptions();
        ASSERT_EQ(options.getKeyList(), expectedIds) << type.getId();

        const TransportOptionPtr ws = options.get("ws");
        ASSERT_EQ(ws.getPort(), 7420) << type.getId();
        ASSERT_EQ(ws.getSecurityMode(), SecurityMode::None) << type.getId();
        ASSERT_FALSE(ws.getCertificateRequired()) << type.getId();
        ASSERT_EQ(ws.getDescription(), "WebSocket") << type.getId();

#if NATIVE_STREAMING_ENABLE_TLS
        const TransportOptionPtr wss = options.get("wss");
        ASSERT_EQ(wss.getPort(), 7422) << type.getId();
        ASSERT_EQ(wss.getSecurityMode(), SecurityMode::Encrypted) << type.getId();
        ASSERT_FALSE(wss.getCertificateRequired()) << type.getId();
        ASSERT_EQ(wss.getDescription(), "WebSocket over TLS") << type.getId();
#endif
    }

    // The type config has no TransportOption, and its Port is deprecated
    for (const auto& type : types)
    {
        const auto config = type.createDefaultConfig();
        ASSERT_FALSE(config.hasProperty("TransportOption")) << type.getId();
        ASSERT_EQ(config.getPropertyValue("Port"), 7420) << type.getId();

        const auto port = config.getProperty("Port");
        ASSERT_NE(port.getDescription().toStdString().find("Deprecated"), std::string::npos) << type.getId();
        ASSERT_EQ(port.getMinValue(), 1) << type.getId();
        ASSERT_EQ(port.getMaxValue(), 65535) << type.getId();
    }
}

// The module manager always passes the transport option, so parameters without one are refused before connecting
TEST_F(NativeStreamingClientModuleTest, ConnectionParamsWithoutTransportOptionAreRejected)
{
    auto module = CreateModule();
    const auto deviceType = module.getAvailableDeviceTypes().get("OpenDAQNativeConfiguration");
    const auto streamingType = module.getAvailableStreamingTypes().get("OpenDAQNativeStreaming");

    const auto deviceParams = anonymousParamsBuilder(deviceType, "daq.nd://127.0.0.1").build();
    const auto streamingParams = anonymousParamsBuilder(streamingType, "daq.ns://127.0.0.1").build();
    ASSERT_THROW(module.createDevice2(nullptr, deviceParams), InvalidParameterException);
    ASSERT_THROW(module.createStreaming2(streamingParams), InvalidParameterException);
}

TEST_F(NativeStreamingClientModuleTest, ChangedPortDifferentFromExplicitPortIsRejected)
{
    auto module = CreateModule();
    const auto deviceType = module.getAvailableDeviceTypes().get("OpenDAQNativeConfiguration");
    const auto streamingType = module.getAvailableStreamingTypes().get("OpenDAQNativeStreaming");

    const auto params = [](const ComponentTypePtr& type, const StringPtr& connectionString, Int configPort, Bool portExplicit)
    {
        const PropertyObjectPtr config = type.createDefaultConfig();
        config.setPropertyValue("Port", configPort);
        return anonymousParamsBuilder(type, connectionString)
            .setConfig(config)
            .setTransportOption(TestTransportOption("ws", 7500))
            .setPortExplicit(portExplicit)
            .build();
    };

    ASSERT_THROW(module.createDevice2(nullptr, params(deviceType, "daq.nd://127.0.0.1:7500", 7421, True)), InvalidParameterException);
    ASSERT_THROW(module.createStreaming2(params(streamingType, "daq.ns://127.0.0.1:7500", 7421, True)), InvalidParameterException);

    // Nothing listens, so a port that passes the check fails at the connection
    ASSERT_THROW(module.createDevice2(nullptr, params(deviceType, "daq.nd://127.0.0.1:7500", 7421, False)), NotFoundException);
    ASSERT_THROW(module.createDevice2(nullptr, params(deviceType, "daq.nd://127.0.0.1:7500", 7500, True)), NotFoundException);
    ASSERT_THROW(module.createStreaming2(params(streamingType, "daq.ns://127.0.0.1:7500", 7421, False)), NotFoundException);
}

// the capability of another protocol of the same server, which gives the native capabilities their address
static ServerCapabilityConfigPtr OpcUaSourceCapability()
{
    const auto addressInfo = AddressInfoBuilder()
                                 .setAddress("127.0.0.1")
                                 .setType("IPv4")
                                 .setReachabilityStatus(AddressReachabilityStatus::Unknown)
                                 .setConnectionString("daq.opcua://127.0.0.1")
                                 .build();

    return ServerCapability("OpenDAQOPCUAConfiguration", "OpenDAQOPCUAConfiguration", ProtocolType::Configuration)
        .setConnectionType("TCP/IP")
        .setPrefix("daq.opcua")
        .addAddress("127.0.0.1")
        .addAddressInfo(addressInfo);
}

// A capability which arrives without a port is completed with the default port
TEST_F(NativeStreamingClientModuleTest, CompleteCapabilityPortDefaults)
{
    const auto module = CreateModule();
    const auto source = OpcUaSourceCapability();

    const std::vector<std::tuple<std::string, std::string, Int>> expected{
        {"OpenDAQNativeStreaming", "daq.ns", 7420},
        {"OpenDAQNativeConfiguration", "daq.nd", 7420},
    };

    for (const auto& [protocolId, prefix, port] : expected)
    {
        auto target = ServerCapability(protocolId, protocolId, ProtocolType::Streaming).setPrefix(prefix);
        ASSERT_EQ(target.getPort(), -1) << protocolId;

        ASSERT_TRUE(module.completeServerCapability(source, target)) << protocolId;

        ASSERT_EQ(target.getPort(), port) << protocolId;
        ASSERT_EQ(target.getConnectionString(), prefix + "://127.0.0.1:" + std::to_string(port)) << protocolId;
    }
}

// a port the capability already carries is left alone
TEST_F(NativeStreamingClientModuleTest, CompleteCapabilityKeepsGivenPort)
{
    const auto module = CreateModule();

    auto target = ServerCapability("OpenDAQNativeConfiguration", "OpenDAQNativeConfiguration", ProtocolType::ConfigurationAndStreaming)
                      .setPrefix("daq.nd")
                      .setPort(1234);

    ASSERT_TRUE(module.completeServerCapability(OpcUaSourceCapability(), target));
    ASSERT_EQ(target.getPort(), 1234);
    ASSERT_EQ(target.getConnectionString(), "daq.nd://127.0.0.1:1234");
}

// The connection string takes the port of the first option the capability announces, here of a TLS-only server
TEST_F(NativeStreamingClientModuleTest, CompleteCapabilityTakesPortOfFirstOption)
{
    const auto module = CreateModule();

    auto target = ServerCapability("OpenDAQNativeConfiguration", "OpenDAQNativeConfiguration", ProtocolType::ConfigurationAndStreaming)
                      .setPrefix("daq.nd");
    target.setAvailableTransportOptions(TransportOptionsById({TestTransportOption("wss", 7502, SecurityMode::Encrypted)}));

    ASSERT_TRUE(module.completeServerCapability(OpcUaSourceCapability(), target));
    ASSERT_EQ(target.getConnectionString(), "daq.nd://127.0.0.1:7502");
}

#if NATIVE_STREAMING_ENABLE_TLS
TEST_F(NativeStreamingClientModuleTest, CompleteCapabilityListsOptionsInTypeOrder)
{
    const auto module = CreateModule();

    auto target = ServerCapability("OpenDAQNativeConfiguration", "OpenDAQNativeConfiguration", ProtocolType::ConfigurationAndStreaming)
                      .setPrefix("daq.nd");
    target.setAvailableTransportOptions(
        TransportOptionsById({TestTransportOption("wss", 7502, SecurityMode::Encrypted), TestTransportOption("ws", 7501)}));

    ASSERT_TRUE(module.completeServerCapability(OpcUaSourceCapability(), target));
    ASSERT_EQ(target.getAvailableTransportOptions().getKeyList(), List<IString>("ws", "wss"));
    ASSERT_EQ(target.getConnectionString(), "daq.nd://127.0.0.1:7501");
}
#endif

TEST_F(NativeStreamingClientModuleTest, CollectAlternativeAddresses)
{
    using Status = AddressReachabilityStatus;

    auto capability = ServerCapability("cap", "cap", ProtocolType::Streaming);
    for (const auto& [address, type, status] : {std::make_tuple("a", "IPv6", Status::Unknown),
                                                std::make_tuple("b", "IPv4", Status::Unreachable),
                                                std::make_tuple("c", "IPv4", Status::Unknown),
                                                std::make_tuple("d", "IPv6", Status::Reachable)})
        capability.addAddressInfo(
            AddressInfoBuilder().setAddress(address).setConnectionString(address).setType(type).setReachabilityStatus(status).build());

    const auto info = DeviceInfo("x://s");
    info.asPtr<IDeviceInfoInternal>().addServerCapability(capability);

    ListPtr<IString> addresses;
    ASSERT_EQ(modules::native_streaming_client_module::collectAlternativeAddresses(nullptr, info, "cap", addresses), OPENDAQ_SUCCESS);
    ASSERT_EQ(addresses, List<IString>("d", "c", "a"));
}

class ConnectionStringTest : public NativeStreamingClientModuleTest,
                             public testing::WithParamInterface<StringPtr>
{
};

TEST_P(ConnectionStringTest, CreateDeviceWrongConnectionString)
{
    auto module = CreateModule();

    StringPtr connectionString = GetParam();

    const ComponentTypePtr type = module.getAvailableDeviceTypes().get("OpenDAQNativeStreaming");
    ASSERT_THROW(module.createDevice2(nullptr, anonymousParams(type, connectionString)), InvalidParameterException);
}

TEST_P(ConnectionStringTest, CreateStreamingWrongConnectionString)
{
    auto module = CreateModule();

    StringPtr connectionString = GetParam();

    const ComponentTypePtr type = module.getAvailableStreamingTypes().get("OpenDAQNativeStreaming");
    ASSERT_THROW(module.createStreaming2(anonymousParams(type, connectionString)), InvalidParameterException);
}

INSTANTIATE_TEST_SUITE_P(
    ConnectionString,
    ConnectionStringTest,
    testing::Values(
        "",
        "drfrfgt",
        "daq.opcua://device8",
        "daqref://devicett3axxr1",
        "daq.opcua://devicett3axxr1",
        "daq.ns://",
        "daq.ns:///",
        "daq.opcua://[::1]"
    )
);
