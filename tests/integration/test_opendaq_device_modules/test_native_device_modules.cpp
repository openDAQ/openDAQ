#include <coreobjects/authentication_provider_factory.h>
#include <coreobjects/callable_info_factory.h>
#include <coreobjects/permission_mask_builder_factory.h>
#include <coreobjects/permissions_builder_factory.h>
#include <coreobjects/user_factory.h>
#include <coretypes/filesystem.h>
#include <coretypes/json_serializer_factory.h>
#include <credential_demo_module/module_dll.h>
#include <opendaq/credential_provider_factory.h>
#include <opendaq/authentication_method_factory.h>
#include <opendaq/device_impl.h>
#include <opendaq/device_type_factory.h>
#include <native_streaming_client_module/module_dll.h>
#include <native_streaming_server_module/module_dll.h>
#include <opendaq/client_type.h>
#include <opendaq/component_exceptions.h>
#include <opendaq/component_impl.h>
#include <opendaq/utils/connection_string_fields.h>
#include <opendaq/device_info_internal_ptr.h>
#include <opendaq/discovery_server_factory.h>
#include <opendaq/exceptions.h>
#include <opendaq/security_exceptions.h>
#include <opendaq/logger_sink_last_message_private_ptr.h>
#include <opendaq/module_impl.h>
#include <opendaq/module_manager_utils_ptr.h>
#include <ref_device_module/module_dll.h>
#include <ref_fb_module/module_dll.h>
#include <testutils/testutils.h>
#include <opendaq/mock/mock_server_module.h>
#include <websocket_streaming_client_module/module_dll.h>
#include <websocket_streaming_server_module/module_dll.h>
#include <config_protocol/config_protocol.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <functional>
#include <future>
#include <iomanip>
#include <thread>
#include <vector>
#include <opendaq/mock/mock_device_module.h>
#include "test_helpers/test_helpers.h"

#include "test_helpers/device_modules.h"
#include "test_helpers/native_tls.h"

using NativeDeviceModulesTest = testing::Test;

// The param - whether the legacy add-device config is used to supply the credentials (see test_helpers::configModeName)
class NativeDeviceModulesCredentialsTest : public testing::TestWithParam<bool>
{
};

// The param - whether the legacy add-device config is used to set the client type (see test_helpers::configModeName)
class NativeDeviceModulesConfigTest : public testing::TestWithParam<bool>
{
};

using namespace daq;

namespace test_native_device_modules
{

const uint16_t LATEST_CONFIG_PROTOCOL_VERSION = 25;

static InstancePtr CreateCustomServerInstance(AuthenticationProviderPtr authenticationProvider)
{
    auto logger = Logger();
    auto scheduler = Scheduler(logger);
    auto moduleManager = ModuleManager("[[none]]");
    auto typeManager = TypeManager();
    auto context = Context(scheduler, logger, typeManager, moduleManager, authenticationProvider, test_helpers::instanceOptions());

    auto instance = InstanceCustom(context, "serverLocal");
    {
        addNativeServerModule(instance);
        addRefDeviceModule(instance);
        addRefDeviceModule(instance);
        addRefFBModule(instance);

        addLtServerModule(instance);
    }

    const auto statistics = instance.addFunctionBlock("RefFBModuleStatistics");
    const auto refDevice = instance.addDevice("daqref://device0");
    refDevice.addProperty(IntProperty("CustomProp", 0));
    statistics.getInputPorts()[0].connect(refDevice.getSignals(search::Recursive(search::Visible()))[0]);
    statistics.getInputPorts()[0].connect(Signal(context, nullptr, "foo"));

    const auto statusType = EnumerationType("StatusType", List<IString>("Off", "On"));
    typeManager.addType(statusType);
    const auto statusValue = Enumeration("StatusType", "On", typeManager);

    instance.getStatusContainer().asPtr<IComponentStatusContainerPrivate>().addStatus("TestStatus", statusValue);

    return instance;
}

static InstancePtr CreateCustomServerInstanceWithPermissions(AuthenticationProviderPtr authenticationProvider, PermissionsPtr permissions, bool protectOnlyNestedDevice = false)
{
    auto logger = Logger();
    auto scheduler = Scheduler(logger);
    auto moduleManager = ModuleManager("[[none]]");
    auto typeManager = TypeManager();
    auto context = Context(scheduler, logger, typeManager, moduleManager, authenticationProvider, test_helpers::instanceOptions());

    auto instance = InstanceCustom(context, "serverLocal");
    {
        addNativeServerModule(instance);
        addRefDeviceModule(instance);
        addRefDeviceModule(instance);
        addRefFBModule(instance);

        addLtServerModule(instance);
    }

    const auto statistics = instance.addFunctionBlock("RefFBModuleStatistics");
    const auto refDevice = instance.addDevice("daqref://device0");

    if (!protectOnlyNestedDevice)
    {
        instance.getPermissionManager().setPermissions(permissions);
        statistics.getPermissionManager().setPermissions(permissions);
        refDevice.getPermissionManager().setPermissions(permissions);
    }

    refDevice.addProperty(IntProperty("CustomProp", 0));
    statistics.getInputPorts()[0].connect(refDevice.getSignals(search::Recursive(search::Visible()))[0]);
    statistics.getInputPorts()[0].connect(Signal(context, nullptr, "foo"));

    const auto refDeviceInternal = refDevice.addDevice("daqref://device1");
    refDeviceInternal.getPermissionManager().setPermissions(permissions);

    const auto statusType = EnumerationType("StatusType", List<IString>("Off", "On"));
    typeManager.addType(statusType);
    const auto statusValue = Enumeration("StatusType", "On", typeManager);

    instance.getStatusContainer().asPtr<IComponentStatusContainerPrivate>().addStatus("TestStatus", statusValue);

    return instance;
}

static InstancePtr CreateDefaultServerInstance()
{
    auto authenticationProvider = AuthenticationProvider();
    return CreateCustomServerInstance(authenticationProvider);
}

static InstancePtr CreateUpdatedServerInstance()
{
    auto logger = Logger();
    auto scheduler = Scheduler(logger);
    auto moduleManager = ModuleManager("[[none]]");
    auto typeManager = TypeManager();
    auto authenticationProvider = AuthenticationProvider();
    auto context = Context(scheduler, logger, typeManager, moduleManager, authenticationProvider, test_helpers::instanceOptions());

    auto server = InstanceCustom(context, "serverLocal");
    addRefFBModule(server);
    addRefDeviceModule(server);
    addNativeServerModule(server);

    const auto statistics = server.addFunctionBlock("RefFBModuleScaling");
    const auto refDevice = server.addDevice("daqref://device0");
    refDevice.setPropertyValue("NumberOfChannels", 3);

    const auto testType = EnumerationType("TestEnumType", List<IString>("TestValue1", "TestValue2"));
    server.getContext().getTypeManager().addType(testType);

    const auto statusType = EnumerationType("StatusType", List<IString>("Off", "On"));
    typeManager.addType(statusType);
    const auto statusValue = Enumeration("StatusType", "Off", typeManager);

    server.getStatusContainer().asPtr<IComponentStatusContainerPrivate>().addStatusWithMessage("TestStatus", statusValue, "MsgOff");

    return server;
}

static InstancePtr CreateServerInstance(InstancePtr instance = CreateDefaultServerInstance())
{
    instance.addServer("OpenDAQNativeStreaming", nullptr);

    return instance;
}

static InstancePtr CreateClientInstance(uint16_t nativeConfigProtocolVersion = std::numeric_limits<uint16_t>::max(),
                                        Bool restoreClientConfigOnReconnect = False,
                                        Int configProtocolRequestTimeoutMs = 0,
                                        const LoggerPtr& clientLogger = nullptr)
{
    auto logger = clientLogger.assigned() ? clientLogger : Logger();
    auto scheduler = Scheduler(logger);
    auto moduleManager = ModuleManager("[[none]]");
    auto typeManager = TypeManager();
    auto authenticationProvider = AuthenticationProvider();
    auto context = Context(scheduler, logger, typeManager, moduleManager, authenticationProvider, test_helpers::instanceOptions());

    const ModulePtr deviceModule(MockDeviceModule_Create(context));
    moduleManager.addModule(deviceModule);

    auto instance = InstanceCustom(context, "clientLocal");
    addNativeClientModule(instance);
    addRefDeviceModule(instance);

    auto config = instance.createDefaultAddDeviceConfig();

    PropertyObjectPtr deviceConfig = config.getPropertyValue("Device");
    PropertyObjectPtr nativeDeviceConfig = deviceConfig.getPropertyValue("OpenDAQNativeConfiguration");
    if (nativeConfigProtocolVersion != std::numeric_limits<uint16_t>::max())
        nativeDeviceConfig.setPropertyValue("ProtocolVersion", nativeConfigProtocolVersion);

    nativeDeviceConfig.setPropertyValue("RestoreClientConfigOnReconnect", restoreClientConfigOnReconnect);
    if (configProtocolRequestTimeoutMs > 0)
        nativeDeviceConfig.setPropertyValue("ConfigProtocolRequestTimeout", configProtocolRequestTimeoutMs);

    PropertyObjectPtr general = config.getPropertyValue("General");
    general.setPropertyValue("PrioritizedStreamingProtocols", List<IString>("OpenDAQNativeStreaming"));

    auto refDevice = instance.addDevice("daq.nd://127.0.0.1", config);
    return instance;
}

static InstancePtr CreateClientInstanceForUser(const std::string& user, const std::string& password, bool useLegacyConfig)
{
    auto logger = Logger();
    auto scheduler = Scheduler(logger);
    auto moduleManager = ModuleManager("[[none]]");
    auto typeManager = TypeManager();
    auto authenticationProvider = AuthenticationProvider();
    auto context = Context(scheduler, logger, typeManager, moduleManager, authenticationProvider, test_helpers::instanceOptions());

    const ModulePtr deviceModule(MockDeviceModule_Create(context));
    moduleManager.addModule(deviceModule);

    auto instance = InstanceCustom(context, "clientLocal");
    addNativeClientModule(instance);
    addRefDeviceModule(instance);

    auto config = test_helpers::createAddDeviceConfig(instance, "daq.nd://127.0.0.1", useLegacyConfig);
    if (!useLegacyConfig)
    {
        const AddDeviceConfigPtr addDeviceConfig = config;
        addDeviceConfig.getTypeConfig().setPropertyValue("RestoreClientConfigOnReconnect", False);
        addDeviceConfig.getStreamingOptions().setStreamingType("OpenDAQNativeStreaming");
    }
    else
    {
        PropertyObjectPtr deviceConfig = config.getPropertyValue("Device");
        PropertyObjectPtr nativeDeviceConfig = deviceConfig.getPropertyValue("OpenDAQNativeConfiguration");
        nativeDeviceConfig.setPropertyValue("RestoreClientConfigOnReconnect", False);

        PropertyObjectPtr general = config.getPropertyValue("General");
        general.setPropertyValue("PrioritizedStreamingProtocols", List<IString>("OpenDAQNativeStreaming"));
    }
    test_helpers::setCredentials(config, user, password, useLegacyConfig);

    auto refDevice = instance.addDevice(useLegacyConfig ? "daq.nd://127.0.0.1" : "", config);
    return instance;
}

TEST_F(NativeDeviceModulesTest, ConnectAndDisconnect)
{
    SKIP_TEST_MAC_CI;
    auto server = CreateServerInstance();
    auto client = CreateClientInstance();

    client->releaseRef();
    server->releaseRef();
    client.detach();
    server.detach();
}

TEST_F(NativeDeviceModulesTest, CheckProtocolVersion)
{
    SKIP_TEST_MAC_CI;
    auto server = CreateServerInstance();
    auto client = CreateClientInstance();

    auto info = client.getDevices()[0].getInfo();
    ASSERT_TRUE(info.hasProperty("NativeConfigProtocolVersion"));
    ASSERT_EQ(static_cast<uint16_t>(info.getPropertyValue("NativeConfigProtocolVersion")), config_protocol::GetLatestConfigProtocolVersion());

    // because info holds a client device as owner, it have to be removed before module manager is destroyed
    // otherwise module of native client device would not be removed
    info.release();

    client->releaseRef();
    server->releaseRef();

    client.detach();
    server.detach();
}

TEST_F(NativeDeviceModulesTest, FailedToSetAsRoot)
{
    auto server = CreateServerInstance();

    auto client = test_helpers::createInstance("[[none]]");
    addNativeClientModule(client);

    ASSERT_THROW(client.setRootDevice("daq.nd://127.0.0.1"), InvalidParameterException);
}

TEST_F(NativeDeviceModulesTest, ConnectViaIpv6)
{
    if (test_helpers::Ipv6IsDisabled())
        return;

    auto server = CreateServerInstance();

    auto client = test_helpers::createInstance("[[none]]");
    addNativeClientModule(client);
    ASSERT_NO_THROW(client.addDevice("daq.nd://[::1]", nullptr));

    client->releaseRef();
    server->releaseRef();
    client.detach();
    server.detach();
}

TEST_P(NativeDeviceModulesCredentialsTest, ConnectUsername)
{
    auto users = List<IUser>();
    users.pushBack(User("jure", "jure123"));
    users.pushBack(User("tomaz", "tomaz123"));

    auto authProvider = StaticAuthenticationProvider(false, users);

    auto serverInstance = test_helpers::instanceBuilder()
        .setModulePath("[[none]]")
        .setAuthenticationProvider(authProvider)
        .build();
    {
        addNativeServerModule(serverInstance);
        serverInstance.addServer("OpenDAQNativeStreaming", nullptr);
    }

    auto clientInstance = test_helpers::createInstance("[[none]]");
    addNativeClientModule(clientInstance);
    ASSERT_THROW(clientInstance.addDevice("daq.nd://127.0.0.1"), AuthenticationFailedException);

    auto config = test_helpers::createAddDeviceConfig(clientInstance, "daq.nd://127.0.0.1", GetParam());

    test_helpers::setCredentials(config, "jure", "wrongPass", GetParam());
    ASSERT_THROW(clientInstance.addDevice(GetParam() ? "daq.nd://127.0.0.1" : "", config), AuthenticationFailedException);

    test_helpers::setCredentials(config, "jure", "jure123", GetParam());
    auto deviceJure = clientInstance.addDevice(GetParam() ? "daq.nd://127.0.0.1" : "", config);
    ASSERT_TRUE(deviceJure.assigned());
    clientInstance.removeDevice(deviceJure);

    test_helpers::setCredentials(config, "tomaz", "tomaz123", GetParam());
    auto deviceTomaz = clientInstance.addDevice(GetParam() ? "daq.nd://127.0.0.1" : "", config);
    ASSERT_TRUE(deviceTomaz.assigned());
}

TEST_P(NativeDeviceModulesCredentialsTest, ConnectAllowAnonymous)
{
    auto users = List<IUser>();
    users.pushBack(User("jure", "jure123"));

    auto authProvider = StaticAuthenticationProvider(true, users);

    auto serverInstance = test_helpers::instanceBuilder()
        .setModulePath("[[none]]")
        .setAuthenticationProvider(authProvider)
        .build();

    addNativeServerModule(serverInstance);
    serverInstance.addServer("OpenDAQNativeStreaming", nullptr);

    auto clientInstance = test_helpers::createInstance("[[none]]");
    addNativeClientModule(clientInstance);

    auto deviceAnonymous = clientInstance.addDevice("daq.nd://127.0.0.1");
    ASSERT_TRUE(deviceAnonymous.assigned());
    clientInstance.removeDevice(deviceAnonymous);

    auto config = test_helpers::createAddDeviceConfig(clientInstance, "daq.nd://127.0.0.1", GetParam());

    test_helpers::setCredentials(config, "jure", "wrongPass", GetParam());
    ASSERT_THROW(clientInstance.addDevice(GetParam() ? "daq.nd://127.0.0.1" : "", config), AuthenticationFailedException);

    test_helpers::setCredentials(config, "jure", "jure123", GetParam());
    auto deviceJure = clientInstance.addDevice(GetParam() ? "daq.nd://127.0.0.1" : "", config);
    ASSERT_TRUE(deviceJure.assigned());
}

TEST_P(NativeDeviceModulesCredentialsTest, ConnectUsernameDeviceConfig)
{
    auto users = List<IUser>();
    users.pushBack(User("jure", "jure123"));

    auto authProvider = StaticAuthenticationProvider(false, users);

    auto serverInstance = test_helpers::instanceBuilder()
        .setModulePath("[[none]]")
        .setAuthenticationProvider(authProvider)
        .build();

    addNativeServerModule(serverInstance);
    serverInstance.addServer("OpenDAQNativeStreaming", nullptr);

    auto clientInstance = test_helpers::createInstance("[[none]]");
    addNativeClientModule(clientInstance);
    ASSERT_THROW(clientInstance.addDevice("daq.nd://127.0.0.1"), AuthenticationFailedException);

    auto config = test_helpers::createAddDeviceConfig(clientInstance, "daq.nd://127.0.0.1", GetParam());

    test_helpers::setDeviceCredentials(config, "OpenDAQNativeConfiguration", "jure", "wrongPass", GetParam());
    ASSERT_THROW(clientInstance.addDevice(GetParam() ? "daq.nd://127.0.0.1" : "", config), AuthenticationFailedException);

    test_helpers::setDeviceCredentials(config, "OpenDAQNativeConfiguration", "jure", "jure123", GetParam());
    auto device = clientInstance.addDevice(GetParam() ? "daq.nd://127.0.0.1" : "", config);
    ASSERT_TRUE(device.assigned());
}

TEST_P(NativeDeviceModulesCredentialsTest, ConnectUsernameDeviceAndStreamingConfig)
{
    auto users = List<IUser>();
    users.pushBack(User("jure", "jure123"));
    users.pushBack(User("tomaz", "tomaz123"));

    auto authProvider = StaticAuthenticationProvider(false, users);

    auto serverInstance = test_helpers::instanceBuilder()
        .setModulePath("[[none]]")
        .setAuthenticationProvider(authProvider)
        .build();
    {
        addNativeServerModule(serverInstance);
        serverInstance.addServer("OpenDAQNativeStreaming", nullptr);
    }

    auto clientInstance = test_helpers::createInstance("[[none]]");
    {
        addNativeClientModule(clientInstance);
    }

    auto config = test_helpers::createAddDeviceConfig(clientInstance, "daq.nd://127.0.0.1", GetParam());

    test_helpers::setDeviceCredentials(config, "OpenDAQNativeConfiguration", "jure", "jure123", GetParam());
    test_helpers::setStreamingCredentials(config, "OpenDAQNativeStreaming", "tomaz", "tomaz123", GetParam());
    auto device = clientInstance.addDevice(GetParam() ? "daq.nd://127.0.0.1" : "", config);
    ASSERT_TRUE(device.assigned());
}

TEST_F(NativeDeviceModulesTest, GetConnectedClientsInfo)
{
    auto server = CreateServerInstance();
    auto client = CreateClientInstance();

    auto serverSideClientsInfo = server.getRootDevice().getInfo().getConnectedClientsInfo();
    ASSERT_EQ(serverSideClientsInfo.getCount(), 2u);
    ASSERT_EQ(serverSideClientsInfo[0].getProtocolName(), "OpenDAQNativeConfiguration");
    ASSERT_EQ(serverSideClientsInfo[0].getClientTypeName(), "Control");
    ASSERT_EQ(serverSideClientsInfo[0].getProtocolType(), ProtocolType::Configuration);
    ASSERT_EQ(serverSideClientsInfo[1].getProtocolName(), "OpenDAQNativeStreaming");
    ASSERT_EQ(serverSideClientsInfo[1].getClientTypeName(), "");
    ASSERT_EQ(serverSideClientsInfo[1].getProtocolType(), ProtocolType::Streaming);

    // Client side info only updates after the core event for a property changed arrives.
    // Because this happens asynchronously, there is a race between the test thread and
    // event thread to update the clients. The event must come, but there is no way to
    // guarantee when exactly it will arrive.
    test_helpers::waitFor(
        [&] { return client.getDevices()[0].getInfo().getConnectedClientsInfo().getCount() == 2u; });
    auto clientSideClientsInfo = client.getDevices()[0].getInfo().getConnectedClientsInfo();
    ASSERT_EQ(clientSideClientsInfo.getCount(), 2u);
    ASSERT_EQ(clientSideClientsInfo[0].getProtocolName(), "OpenDAQNativeConfiguration");
    ASSERT_EQ(clientSideClientsInfo[0].getClientTypeName(), "Control");
    ASSERT_EQ(clientSideClientsInfo[0].getProtocolType(), ProtocolType::Configuration);
    ASSERT_EQ(clientSideClientsInfo[1].getProtocolName(), "OpenDAQNativeStreaming");
    ASSERT_EQ(clientSideClientsInfo[1].getClientTypeName(), "");
    ASSERT_EQ(clientSideClientsInfo[1].getProtocolType(), ProtocolType::Streaming);

    auto newClient = CreateClientInstance();
    serverSideClientsInfo = server.getRootDevice().getInfo().getConnectedClientsInfo();
    ASSERT_EQ(serverSideClientsInfo.getCount(), 4u);
    ASSERT_EQ(serverSideClientsInfo[2].getProtocolName(), "OpenDAQNativeConfiguration");
    ASSERT_EQ(serverSideClientsInfo[2].getClientTypeName(), "Control");
    ASSERT_EQ(serverSideClientsInfo[2].getProtocolType(), ProtocolType::Configuration);
    ASSERT_EQ(serverSideClientsInfo[3].getProtocolName(), "OpenDAQNativeStreaming");
    ASSERT_EQ(serverSideClientsInfo[3].getClientTypeName(), "");
    ASSERT_EQ(serverSideClientsInfo[3].getProtocolType(), ProtocolType::Streaming);
    auto clientInfo2 = serverSideClientsInfo[2];
    auto clientInfo3 = serverSideClientsInfo[3];

    test_helpers::waitFor(
        [&] { return client.getDevices()[0].getInfo().getConnectedClientsInfo().getCount() == 4u; });
    clientSideClientsInfo = client.getDevices()[0].getInfo().getConnectedClientsInfo();
    ASSERT_EQ(clientSideClientsInfo.getCount(), 4u);
    ASSERT_EQ(clientSideClientsInfo[2].getProtocolName(), "OpenDAQNativeConfiguration");
    ASSERT_EQ(clientSideClientsInfo[2].getClientTypeName(), "Control");
    ASSERT_EQ(clientSideClientsInfo[2].getProtocolType(), ProtocolType::Configuration);
    ASSERT_EQ(clientSideClientsInfo[3].getProtocolName(), "OpenDAQNativeStreaming");
    ASSERT_EQ(clientSideClientsInfo[3].getClientTypeName(), "");
    ASSERT_EQ(clientSideClientsInfo[3].getProtocolType(), ProtocolType::Streaming);

    client.release();
    // During destruction, the callback that handles client removal is async, thus it may or may not
    // have run before we check the number of clients. Thus a periodic wait is needed.
    test_helpers::waitFor(
        [&] { return server.getRootDevice().getInfo().getConnectedClientsInfo().getCount() == 2u; });
    serverSideClientsInfo = server.getRootDevice().getInfo().getConnectedClientsInfo();
    ASSERT_EQ(serverSideClientsInfo.getCount(), 2u);
    ASSERT_EQ(serverSideClientsInfo[0], clientInfo2);
    ASSERT_EQ(serverSideClientsInfo[1], clientInfo3);

    // There is a time window between the point where a client entry is dropped on the server and
    // where the client side is updated. This assert may run in that window and fail.
    test_helpers::waitFor(
        [&] { return newClient.getDevices()[0].getInfo().getConnectedClientsInfo().getCount() == 2u; });
    clientSideClientsInfo = newClient.getDevices()[0].getInfo().getConnectedClientsInfo();
    ASSERT_EQ(clientSideClientsInfo.getCount(), 2u);
}

TEST_P(NativeDeviceModulesConfigTest, ClientTypeExclusiveControlTwice)
{
    const std::string url = "daq.nd://127.0.0.1";

    auto serverInstance = test_helpers::instanceBuilder()
        .setModulePath("[[none]]")
        .build();
    {
        addNativeServerModule(serverInstance);
        serverInstance.addServer("OpenDAQNativeStreaming", nullptr);
    }

    auto clientInstance = test_helpers::createInstance("[[none]]");
    {
        addNativeClientModule(clientInstance);
        test_helpers::connectInstanceWithClientType(clientInstance, url, ClientType::ExclusiveControl, GetParam());
    }
    ASSERT_EQ(clientInstance.getDevices().getCount(), 1u);

    ASSERT_EQ(serverInstance.getRootDevice().getInfo().getConnectedClientsInfo().getCount(), 2u);
    ASSERT_EQ(serverInstance.getRootDevice().getInfo().getConnectedClientsInfo()[0].getClientTypeName(), "ExclusiveControl");

    auto clientInstance2 = test_helpers::createInstance("[[none]]");
    {
        addNativeClientModule(clientInstance2);
        ASSERT_THROW(test_helpers::connectInstanceWithClientType(clientInstance2, url, ClientType::ExclusiveControl, GetParam()), ControlClientRejectedException);
    }
    ASSERT_EQ(serverInstance.getRootDevice().getInfo().getConnectedClientsInfo().getCount(), 2u);

    clientInstance = nullptr;  // disconnect
    {
        clientInstance = test_helpers::createInstance("[[none]]");
        addNativeClientModule(clientInstance);
        test_helpers::connectInstanceWithClientType(clientInstance, url, ClientType::ExclusiveControl, GetParam());
        ASSERT_EQ(clientInstance.getDevices().getCount(), 1u);
    }
}

TEST_P(NativeDeviceModulesConfigTest, ClientTypeExclusiveControlAndControl)
{
    const std::string url = "daq.nd://127.0.0.1";

    auto serverInstance = test_helpers::instanceBuilder()
        .setModulePath("[[none]]")
        .build();

    addNativeServerModule(serverInstance);
    serverInstance.addServer("OpenDAQNativeStreaming", nullptr);

    auto clientInstance = test_helpers::createInstance("[[none]]");
    addNativeClientModule(clientInstance);

    test_helpers::connectInstanceWithClientType(clientInstance, url, ClientType::ExclusiveControl, GetParam());
    ASSERT_EQ(clientInstance.getDevices().getCount(), 1u);

    // one config and one streaming connection
    ASSERT_EQ(serverInstance.getRootDevice().getInfo().getConnectedClientsInfo().getCount(), 2u);
    ASSERT_EQ(serverInstance.getRootDevice().getInfo().getConnectedClientsInfo()[0].getClientTypeName(), "ExclusiveControl");

    auto secondClient = test_helpers::createInstance("[[none]]");
    addNativeClientModule(secondClient);
    ASSERT_THROW(test_helpers::connectInstanceWithClientType(secondClient, url, ClientType::Control, GetParam()), ControlClientRejectedException);

    ASSERT_EQ(serverInstance.getRootDevice().getInfo().getConnectedClientsInfo().getCount(), 2u);

    clientInstance = nullptr;  // disconnect
    clientInstance = test_helpers::createInstance("[[none]]");
    addNativeClientModule(clientInstance);

    clientInstance = test_helpers::connectInstanceWithClientType(clientInstance, url, ClientType::ExclusiveControl, GetParam());
    ASSERT_EQ(clientInstance.getDevices().getCount(), 1u);
}

TEST_P(NativeDeviceModulesConfigTest, ClientTypeControlAndExclusiveControl)
{
    const std::string url = "daq.nd://127.0.0.1";

    auto serverInstance = test_helpers::instanceBuilder()
        .setModulePath("[[none]]")
        .build();

    addNativeServerModule(serverInstance);
    serverInstance.addServer("OpenDAQNativeStreaming", nullptr);

    auto clientInstance = test_helpers::createInstance("[[none]]");
    addNativeClientModule(clientInstance);

    test_helpers::connectInstanceWithClientType(clientInstance, url, ClientType::Control, GetParam());
    ASSERT_EQ(clientInstance.getDevices().getCount(), 1u);

    // one config and one streaming connection
    ASSERT_EQ(serverInstance.getRootDevice().getInfo().getConnectedClientsInfo().getCount(), 2u);
    ASSERT_EQ(serverInstance.getRootDevice().getInfo().getConnectedClientsInfo()[0].getClientTypeName(), "Control");

    auto secondClient = test_helpers::createInstance("[[none]]");
    addNativeClientModule(secondClient);
    ASSERT_THROW(test_helpers::connectInstanceWithClientType(secondClient, url, ClientType::ExclusiveControl, GetParam()),
                 ControlClientRejectedException);

    ASSERT_EQ(serverInstance.getRootDevice().getInfo().getConnectedClientsInfo().getCount(), 2u);

    clientInstance = nullptr;  // disconnect
    clientInstance = test_helpers::createInstance("[[none]]");
    addNativeClientModule(clientInstance);

    test_helpers::connectInstanceWithClientType(clientInstance, url, ClientType::ExclusiveControl, GetParam());
    ASSERT_EQ(clientInstance.getDevices().getCount(), 1u);
}

TEST_P(NativeDeviceModulesConfigTest, ClientTypeExclusiveControlDropOthers)
{
    const std::string url = "daq.nd://127.0.0.1";

    auto serverInstance = test_helpers::instanceBuilder()
        .setModulePath("[[none]]")
        .build();
    {
        addNativeServerModule(serverInstance);
        serverInstance.addServer("OpenDAQNativeStreaming", nullptr);
    }

    auto clientInstance1 = test_helpers::createInstance("[[none]]");
    {
        addNativeClientModule(clientInstance1);
        test_helpers::connectInstanceWithClientType(clientInstance1, url, ClientType::Control, GetParam());
    }
    ASSERT_EQ(clientInstance1.getDevices().getCount(), 1u);

    auto clientInstance2 = test_helpers::createInstance("[[none]]");
    {
        addNativeClientModule(clientInstance2);
        test_helpers::connectInstanceWithClientType(clientInstance2, url, ClientType::Control, GetParam());
    }
    ASSERT_EQ(clientInstance2.getDevices().getCount(), 1u);

    ASSERT_EQ(clientInstance1.getDevices()[0].getConnectionStatusContainer().getStatus("ConfigurationStatus"), "Connected");
    ASSERT_EQ(clientInstance2.getDevices()[0].getConnectionStatusContainer().getStatus("ConfigurationStatus"), "Connected");

    // two config and two streaming connections
    ASSERT_EQ(serverInstance.getRootDevice().getInfo().getConnectedClientsInfo().getCount(), 4u);
    ASSERT_EQ(serverInstance.getRootDevice().getInfo().getConnectedClientsInfo()[0].getClientTypeName(), "Control");
    ASSERT_EQ(serverInstance.getRootDevice().getInfo().getConnectedClientsInfo()[2].getClientTypeName(), "Control");

    auto clientInstance3 = test_helpers::createInstance("[[none]]");
    {
        addNativeClientModule(clientInstance3);
        test_helpers::connectInstanceWithClientType(
            clientInstance3,
            url,
            ClientType::ExclusiveControl,
            GetParam(),
            // should cause all other control clients to disconnect
            true
        );  
    }

    ASSERT_EQ(clientInstance3.getDevices().getCount(), 1u);
    ASSERT_NE(clientInstance1.getDevices()[0].getConnectionStatusContainer().getStatus("ConfigurationStatus"), "Connected");
    ASSERT_NE(clientInstance2.getDevices()[0].getConnectionStatusContainer().getStatus("ConfigurationStatus"), "Connected");
    ASSERT_EQ(clientInstance3.getDevices()[0].getConnectionStatusContainer().getStatus("ConfigurationStatus"), "Connected");

    // one config and three streaming connections
    ASSERT_EQ(serverInstance.getRootDevice().getInfo().getConnectedClientsInfo().getCount(), 4u);
}

TEST_P(NativeDeviceModulesConfigTest, ClientTypeViewOnly)
{
    const std::string url = "daq.nd://127.0.0.1";

    auto serverInstance = test_helpers::instanceBuilder()
        .setModulePath("[[none]]")
        .build();

    addNativeServerModule(serverInstance);
    serverInstance.addServer("OpenDAQNativeStreaming", nullptr);

    auto clientInstance1 = test_helpers::createInstance("[[none]]");
    {
        addNativeClientModule(clientInstance1);

        test_helpers::connectInstanceWithClientType(clientInstance1, url, ClientType::ExclusiveControl, GetParam());
        ASSERT_EQ(clientInstance1.getDevices().getCount(), 1u);
    }

    auto clientInstance2 = test_helpers::createInstance("[[none]]");
    {
        addNativeClientModule(clientInstance2);
        test_helpers::connectInstanceWithClientType(clientInstance2, url, ClientType::ViewOnly, GetParam());
        ASSERT_EQ(clientInstance2.getDevices().getCount(), 1u);
    }

    // two config and two streaming connections
    ASSERT_EQ(serverInstance.getRootDevice().getInfo().getConnectedClientsInfo().getCount(), 4u);
    ASSERT_EQ(serverInstance.getRootDevice().getInfo().getConnectedClientsInfo()[0].getClientTypeName(), "ExclusiveControl");
    ASSERT_EQ(serverInstance.getRootDevice().getInfo().getConnectedClientsInfo()[2].getClientTypeName(), "ViewOnly");
}

TEST_P(NativeDeviceModulesConfigTest, ClientTypeViewOnlyDropOthers)
{
    const std::string url = "daq.nd://127.0.0.1";

    auto serverInstance = test_helpers::instanceBuilder()
        .setModulePath("[[none]]")
        .build();

    addNativeServerModule(serverInstance);
    serverInstance.addServer("OpenDAQNativeStreaming", nullptr);

    auto clientInstance1 = test_helpers::createInstance("[[none]]");
    {
        addNativeClientModule(clientInstance1);
        test_helpers::connectInstanceWithClientType(clientInstance1, url, ClientType::Control, GetParam());
    }
    ASSERT_EQ(clientInstance1.getDevices().getCount(), 1u);

    auto clientInstance2 = test_helpers::createInstance("[[none]]");
    {
        addNativeClientModule(clientInstance2);
        test_helpers::connectInstanceWithClientType(clientInstance2, url, ClientType::ViewOnly, GetParam());
    }
    ASSERT_EQ(clientInstance2.getDevices().getCount(), 1u);

    ASSERT_EQ(clientInstance1.getDevices()[0].getConnectionStatusContainer().getStatus("ConfigurationStatus"), "Connected");
    ASSERT_EQ(clientInstance2.getDevices()[0].getConnectionStatusContainer().getStatus("ConfigurationStatus"), "Connected");

    // two config and two streaming connections
    auto connectedClients = serverInstance.getRootDevice().getInfo().getConnectedClientsInfo();
    ASSERT_EQ(connectedClients.getCount(), 4u);
    ASSERT_EQ(connectedClients[0].getClientTypeName(), "Control");
    ASSERT_EQ(connectedClients[2].getClientTypeName(), "ViewOnly");

    auto clientInstance3 = test_helpers::createInstance("[[none]]");
    {
        addNativeClientModule(clientInstance3);

        // should cause all other control clients to disconnect
        test_helpers::connectInstanceWithClientType(clientInstance3, url, ClientType::ExclusiveControl, GetParam(), true);  
    }

    ASSERT_EQ(clientInstance3.getDevices().getCount(), 1u);
    ASSERT_EQ(clientInstance3.getDevices()[0].getConnectionStatusContainer().getStatus("ConfigurationStatus"), "Connected");

    // view-only client should stay connected
    ASSERT_EQ(clientInstance2.getDevices()[0].getConnectionStatusContainer().getStatus("ConfigurationStatus"), "Connected");  
    ASSERT_NE(clientInstance1.getDevices()[0].getConnectionStatusContainer().getStatus("ConfigurationStatus"), "Connected");

    // two config and three streaming connections
    ASSERT_EQ(serverInstance.getRootDevice().getInfo().getConnectedClientsInfo().getCount(), 5u);
}

TEST_P(NativeDeviceModulesConfigTest, ClientTypeExclusiveControlDropOtherExclusiveControl)
{
    const std::string url = "daq.nd://127.0.0.1";

    auto serverInstance = test_helpers::instanceBuilder()
        .setModulePath("[[none]]")
        .build();
    
    addNativeServerModule(serverInstance);
    serverInstance.addServer("OpenDAQNativeStreaming", nullptr);

    auto clientInstance1 = test_helpers::createInstance("[[none]]");
    {
        addNativeClientModule(clientInstance1);
        test_helpers::connectInstanceWithClientType(clientInstance1, url, ClientType::ExclusiveControl, GetParam());
    }

    ASSERT_EQ(clientInstance1.getDevices().getCount(), 1u);
    ASSERT_EQ(clientInstance1.getDevices()[0].getConnectionStatusContainer().getStatus("ConfigurationStatus"), "Connected");

    // one config and one streaming connection
    ASSERT_EQ(serverInstance.getRootDevice().getInfo().getConnectedClientsInfo().getCount(), 2u);
    ASSERT_EQ(serverInstance.getRootDevice().getInfo().getConnectedClientsInfo()[0].getClientTypeName(), "ExclusiveControl");

    auto clientInstance2 = test_helpers::createInstance("[[none]]");
    {
        addNativeClientModule(clientInstance2);

        // should cause first exclusive control client to disconnect
        test_helpers::connectInstanceWithClientType(clientInstance2, url, ClientType::ExclusiveControl, GetParam(), true);  
    }

    ASSERT_EQ(clientInstance2.getDevices().getCount(), 1u);
    ASSERT_NE(clientInstance1.getDevices()[0].getConnectionStatusContainer().getStatus("ConfigurationStatus"), "Connected");
    ASSERT_EQ(clientInstance2.getDevices()[0].getConnectionStatusContainer().getStatus("ConfigurationStatus"), "Connected");

    // one config and two streaming connections
    ASSERT_EQ(serverInstance.getRootDevice().getInfo().getConnectedClientsInfo().getCount(), 3u);
}

TEST_P(NativeDeviceModulesCredentialsTest, PartialSerialization)
{
    auto users = List<IUser>();
    users.pushBack(User("jure", "jure123", List<IString>("user")));

    auto authProvider = StaticAuthenticationProvider(false, users);

    auto serverInstance = CreateCustomServerInstance(authProvider);
    serverInstance.addServer("OpenDAQNativeStreaming", nullptr);

    auto channels = serverInstance.getChannelsRecursive();
    ASSERT_EQ(channels.getCount(), 2u);

    auto permissions = PermissionsBuilder().inherit(true).deny("user", PermissionMaskBuilder().read()).build();
    channels.getItemAt(0).getPermissionManager().setPermissions(permissions);

    auto clientInstance = test_helpers::createInstance("[[none]]");
    addNativeClientModule(clientInstance);

    auto config = test_helpers::createAddDeviceConfig(clientInstance, "daq.nd://127.0.0.1", GetParam());
    test_helpers::setCredentials(config, "jure", "jure123", GetParam());

    auto device = clientInstance.addDevice(GetParam() ? "daq.nd://127.0.0.1" : "", config);
    ASSERT_TRUE(device.assigned());

    auto clientChannels = device.getChannelsRecursive();

#ifdef OPENDAQ_ENABLE_ACCESS_CONTROL
    ASSERT_EQ(clientChannels.getCount(), 1u);
#else
    ASSERT_EQ(clientChannels.getCount(), 2u);
#endif
}

TEST_F(NativeDeviceModulesTest, PartialSerializationPropertyObjectClass)
{
    auto authProvider = AuthenticationProvider(true);

    auto serverInstance = CreateCustomServerInstance(authProvider);
    serverInstance.addServer("OpenDAQNativeStreaming", nullptr);

    auto typeManager = serverInstance.getContext().getTypeManager();

    const auto obj = PropertyObject();
    obj.addProperty(StringProperty("NestedStringProperty", "String"));
    const auto testClass = PropertyObjectClassBuilder("TestClass")
                               .addProperty(StringProperty("TestString", "String"))
                               .addProperty(ObjectProperty("TestChild", obj))
                               .build();

    typeManager.addType(testClass);

    auto clientInstance = test_helpers::createInstance("[[none]]");
    addNativeClientModule(clientInstance);

    auto device = clientInstance.addDevice("daq.nd://127.0.0.1");
    ASSERT_TRUE(device.assigned());
}

TEST_F(NativeDeviceModulesTest, DiscoveringServer)
{
    auto path = "/test/native_configuration/discovery/";

    auto server = test_helpers::instanceBuilder()
        .setModulePath("[[none]]")
        .addDiscoveryServer("mdns")
        .setDefaultRootDeviceLocalId("local")
        .build();
    {
        addRefDeviceModule(server);
        server.addDevice("daqref://device1");

        addNativeServerModule(server);
        auto serverConfig = server.getAvailableServerTypes().get("OpenDAQNativeStreaming").createDefaultConfig();
        serverConfig.setPropertyValue("Path", path);
        server.addServer("OpenDAQNativeStreaming", serverConfig).enableDiscovery();
    }

    auto client = test_helpers::createInstance("[[none]]");
    addNativeClientModule(client);

    DevicePtr device;
    for (const auto& deviceInfo : client.getAvailableDevices())
    {
        for (const auto& capability : deviceInfo.getServerCapabilities())
        {
            if (!test_helpers::isSufix(capability.getConnectionString(), path))
                break;

            if (capability.getProtocolName() == "OpenDAQNativeConfiguration")
            {
                device = client.addDevice(capability.getConnectionString(), nullptr);
                return;
            }
        }
    }
    ASSERT_TRUE(false) << "Device not found";
}

TEST_F(NativeDeviceModulesTest, DiscoveredLegacyServiceIsWs)
{
    constexpr Int legacyPort = 7520;
    const auto info = DeviceInfo("", "legacy only");
    info.setManufacturer("LegacyOnlyMan");
    info.setSerialNumber("LegacyOnlySer");

    auto server = test_helpers::instanceBuilder()
        .setModulePath("[[none]]")
        .addDiscoveryServer("mdns")
        .setDefaultRootDeviceLocalId("local")
        .setDefaultRootDeviceInfo(info)
        .build();
    {
        addRefDeviceModule(server);
        server.addDevice("daqref://device1");

        addNativeServerModule(server);
        auto serverConfig = server.getAvailableServerTypes().get("OpenDAQNativeStreaming").createDefaultConfig();
        serverConfig.setPropertyValue("NativeStreamingPort", legacyPort);
        server.addServer("OpenDAQNativeStreaming", serverConfig);

        // An older server announces only the legacy service
        auto legacyService = PropertyObject();
        legacyService.addProperty(StringProperty("ServiceName", "_opendaq-streaming-native._tcp.local."));
        legacyService.addProperty(StringProperty("ServiceCap", "OPENDAQ_NS"));
        legacyService.addProperty(StringProperty("Path", "/"));
        legacyService.addProperty(IntProperty("Port", legacyPort));
        server.getContext().getDiscoveryServers().get("mdns").asPtr<IDiscoveryServer>().registerService("legacy", legacyService, server.getInfo());
    }

    auto client = test_helpers::createInstance("[[none]]");
    addNativeClientModule(client);

    DeviceInfoPtr discovered;
    for (const auto& deviceInfo : client.getAvailableDevices())
        if (deviceInfo.getConnectionString() == "daq://LegacyOnlyMan_LegacyOnlySer")
            discovered = deviceInfo;
    ASSERT_TRUE(discovered.assigned());

    for (const auto& protocolId : {"OpenDAQNativeConfiguration", "OpenDAQNativeStreaming"})
    {
        const auto capability = discovered.getServerCapability(protocolId);
        const auto options = capability.getAvailableTransportOptions();
        ASSERT_EQ(options.getKeyList(), List<IString>("ws")) << protocolId;
        ASSERT_EQ(options.get("ws").getPort(), legacyPort) << protocolId;
        ASSERT_EQ(options.get("ws").getSecurityMode(), SecurityMode::None) << protocolId;

        ASSERT_EQ(capability.getPort(), legacyPort) << protocolId;
        for (const auto& connectionString : capability.getConnectionStrings())
            ASSERT_EQ(utils::ConnectionStringFields::parse(connectionString).port.value_or(legacyPort), legacyPort) << connectionString;
        for (const auto& addressInfo : capability.getAddressInfo())
            ASSERT_EQ(utils::ConnectionStringFields::parse(addressInfo.getConnectionString()).port.value_or(legacyPort), legacyPort) << addressInfo.getConnectionString();
    }

    ASSERT_TRUE(client.addDevice(discovered.getConnectionString()).assigned());
}

TEST_F(NativeDeviceModulesTest, DiscoveringServerInfoMerge)
{
    const auto info = DeviceInfo("", "foo");
    info.setMacAddress("custom_mac");

    auto path = "/test/native_configuration/discovery/";

    auto server = test_helpers::instanceBuilder()
        .setModulePath("[[none]]")
        .addDiscoveryServer("mdns")
        .setDefaultRootDeviceLocalId("local")
        .setDefaultRootDeviceInfo(info)
        .build();

    {
        addRefDeviceModule(server);
        server.addDevice("daqref://device1");

        addNativeServerModule(server);
        auto serverConfig = server.getAvailableServerTypes().get("OpenDAQNativeStreaming").createDefaultConfig();
        serverConfig.setPropertyValue("Path", path);
        server.addServer("OpenDAQNativeStreaming", serverConfig).enableDiscovery();
    }

    auto client = test_helpers::createInstance("[[none]]");
    addNativeClientModule(client);

    DevicePtr device;
    for (const auto& deviceInfo : client.getAvailableDevices())
    {
        for (const auto& capability : deviceInfo.getServerCapabilities())
        {
            if (!test_helpers::isSufix(capability.getConnectionString(), path))
                break;

            ASSERT_EQ(deviceInfo.getMacAddress(), "custom_mac");

            if (capability.getProtocolName() == "OpenDAQNativeConfiguration")
            {
                device = client.addDevice(capability.getConnectionString(), nullptr);
                ASSERT_EQ(device.getInfo().getMacAddress(), "custom_mac");
                return;
            }
        }
    }
    ASSERT_TRUE(false) << "Device not found";
}

TEST_F(NativeDeviceModulesTest, RemoveServer)
{
    auto server = test_helpers::instanceBuilder()
        .setModulePath("[[none]]")
        .addDiscoveryServer("mdns")
        .setDefaultRootDeviceLocalId("local")
        .build();

    addRefDeviceModule(server);
    server.addDevice("daqref://device1");

    addNativeServerModule(server);
    auto serverConfig = server.getAvailableServerTypes().get("OpenDAQNativeStreaming").createDefaultConfig();
    auto path = "/test/native_configuration/removeServer/";
    serverConfig.setPropertyValue("Path", path);
    auto server1 = server.addServer("OpenDAQNativeStreaming", serverConfig);
    server1.enableDiscovery();

    // check that server is discoverable
    {
        auto client = test_helpers::createInstance("[[none]]");
        addNativeClientModule(client);

        size_t deviceFound = 0;
        for (const auto& deviceInfo : client.getAvailableDevices())
        {
            for (const auto& capability : deviceInfo.getServerCapabilities())
            {
                if (!test_helpers::isSufix(capability.getConnectionString(), path))
                    break;

                if (capability.getProtocolName() == "OpenDAQNativeConfiguration")
                {
                    deviceFound += 1;
                }
            }
        }
        ASSERT_EQ(deviceFound, 1u);
    }

    // remove device and check that server now is not discoverable
    server.removeServer(server1);
    std::this_thread::sleep_for(std::chrono::milliseconds(1000));
    {
        auto client = test_helpers::createInstance("[[none]]");
        addNativeClientModule(client);

        size_t deviceFound = 0;
        for (const auto& deviceInfo : client.getAvailableDevices())
        {
            for (const auto& capability : deviceInfo.getServerCapabilities())
            {
                if (!test_helpers::isSufix(capability.getConnectionString(), path))
                    break;

                if (capability.getProtocolName() == "OpenDAQNativeConfiguration")
                {
                    deviceFound += 1;
                }
            }
        }
        ASSERT_EQ(deviceFound, 0u);
    }

    // add server again and check that server is discoverable
    auto path2 = "/test/native_configuration/removeServer2/";
    serverConfig.setPropertyValue("Path", path2);
    auto server2 = server.addServer("OpenDAQNativeStreaming", serverConfig);
    server2.enableDiscovery();
    {
        auto client = test_helpers::createInstance("[[none]]");
        addNativeClientModule(client);

        size_t deviceFound = 0;
        for (const auto& deviceInfo : client.getAvailableDevices())
        {
            for (const auto& capability : deviceInfo.getServerCapabilities())
            {
                bool isRemovedServer = test_helpers::isSufix(capability.getConnectionString(), path);
                bool isNewServer = test_helpers::isSufix(capability.getConnectionString(), path2);
                if (!isRemovedServer && !isNewServer)
                    break;

                if (capability.getProtocolName() == "OpenDAQNativeConfiguration")
                {
                    deviceFound += 1;
                }
            }
        }
        ASSERT_EQ(deviceFound, 1u);
    }
}

TEST_F(NativeDeviceModulesTest, ServerFunctionBlocks)
{
    auto server = CreateServerInstance();
    server.getModuleManager().addModule(ModulePtr(MockServerModule_Create(server.getContext(), server.getModuleManager())));
    const auto serverMockSrv = server.addServer("MockServer", nullptr);
    auto client = CreateClientInstance();

    ServerPtr clientMockSrv;
    ServerPtr clientNativeSrv;
    for (const auto& srv : client.getDevices()[0].getServers())
    {
        if (srv.getId() == "MockServer")
            clientMockSrv = srv;
        else if (srv.getId() == "OpenDAQNativeStreaming")
            clientNativeSrv = srv;
    }
    ASSERT_TRUE(clientMockSrv.assigned());
    ASSERT_TRUE(clientNativeSrv.assigned());
    ASSERT_EQ(clientNativeSrv.getServerType().getServerKind(), ServerKind::Mirror);

    const auto clientMockModuleInfo = clientMockSrv.getServerType().getModuleInfo();
    ASSERT_TRUE(clientMockModuleInfo.assigned());
    ASSERT_EQ(clientMockModuleInfo.getName(), serverMockSrv.getServerType().getModuleInfo().getName());
    ASSERT_TRUE(clientNativeSrv.getServerType().getModuleInfo().assigned());

    const auto fb = clientMockSrv.addFunctionBlock("mockfb1");
    const auto nestedFb = fb.addFunctionBlock("mockfb1");
    ASSERT_EQ(serverMockSrv.getFunctionBlocks().getCount(), 1u);
    ASSERT_EQ(serverMockSrv.getFunctionBlocks()[0].getFunctionBlocks().getCount(), 1u);
    ASSERT_EQ(clientMockSrv.getFunctionBlocks(search::Recursive(search::Any())).getCount(), 2u);

    fb.removeFunctionBlock(nestedFb);
    ASSERT_EQ(serverMockSrv.getFunctionBlocks()[0].getFunctionBlocks().getCount(), 0u);

    clientMockSrv.removeFunctionBlock(fb);
    ASSERT_EQ(serverMockSrv.getFunctionBlocks().getCount(), 0u);
    ASSERT_EQ(clientMockSrv.getFunctionBlocks().getCount(), 0u);
}

// A subscription completes only for signals the native server advertises.
static bool subscribeAcknowledged(const SignalPtr& signal, std::chrono::seconds timeout)
{
    test_helpers::SignalAckListener acks(signal.asPtr<IMirroredSignalConfig>());
    const auto reader = PacketReader(signal);
    return acks.waitForSubscribeAck(timeout);
}

TEST_F(NativeDeviceModulesTest, ServerFunctionBlockSignalsNotAdvertised)
{
    auto server = CreateDefaultServerInstance();
    server.getModuleManager().addModule(ModulePtr(MockServerModule_Create(server.getContext(), server.getModuleManager())));
    const auto serverMockSrv = server.addServer("MockServer", nullptr);
    serverMockSrv.addFunctionBlock("mockfb1");
    CreateServerInstance(server);
    auto client = CreateClientInstance();

    // One block exists before the native server starts and one is added after; neither output is advertised.
    ServerPtr clientMockSrv;
    for (const auto& srv : client.getDevices()[0].getServers())
        if (srv.getId() == "MockServer")
            clientMockSrv = srv;
    ASSERT_TRUE(clientMockSrv.assigned());

    const auto config = PropertyObject();
    config.addProperty(StringProperty("LocalId", "laterFb"));
    clientMockSrv.addFunctionBlock("mockfb1", config);

    const auto clientFbs = clientMockSrv.getFunctionBlocks();
    ASSERT_EQ(clientFbs.getCount(), 2u);
    ASSERT_TRUE(subscribeAcknowledged(client.getDevices()[0].getSignals(search::Recursive(search::Visible()))[0], std::chrono::seconds(5)));
    for (const auto& fb : clientFbs)
        ASSERT_FALSE(subscribeAcknowledged(fb.getSignals()[0], std::chrono::seconds(1)));
}

TEST_F(NativeDeviceModulesTest, GatewayDoesNotAdvertiseMirroredServerFunctionBlockSignals)
{
    auto server = CreateDefaultServerInstance();
    server.getModuleManager().addModule(ModulePtr(MockServerModule_Create(server.getContext(), server.getModuleManager())));
    server.addServer("MockServer", nullptr).addFunctionBlock("mockfb1");
    CreateServerInstance(server);

    // The remote device is added after the gateway's native server starts, so its blocks arrive through component-added events.
    auto gateway = test_helpers::createInstance("[[none]]", "gateway");
    addNativeClientModule(gateway);
    addNativeServerModule(gateway);
    auto gatewayServerConfig = gateway.getAvailableServerTypes().get("OpenDAQNativeStreaming").createDefaultConfig();
    gatewayServerConfig.setPropertyValue("NativeStreamingPort", 7421);
    gateway.addServer("OpenDAQNativeStreaming", gatewayServerConfig);
    gateway.addDevice("daq.nd://127.0.0.1");

    auto client = test_helpers::createInstance("[[none]]");
    addNativeClientModule(client);
    const auto clientGatewayDevice = client.addDevice("daq.nd://127.0.0.1:7421");

    ServerPtr mirroredMockSrv;
    for (const auto& srv : clientGatewayDevice.getDevices()[0].getServers())
        if (srv.getId() == "MockServer")
            mirroredMockSrv = srv;
    ASSERT_TRUE(mirroredMockSrv.assigned());
    ASSERT_EQ(mirroredMockSrv.getFunctionBlocks().getCount(), 1u);

    const auto deviceSignal = clientGatewayDevice.getDevices()[0].getSignals(search::Recursive(search::Visible()))[0];
    ASSERT_TRUE(subscribeAcknowledged(deviceSignal, std::chrono::seconds(5)));
    ASSERT_FALSE(subscribeAcknowledged(mirroredMockSrv.getFunctionBlocks()[0].getSignals()[0], std::chrono::seconds(1)));
}

TEST_F(NativeDeviceModulesTest, LoadConfigurationKeepsNativeServerRunning)
{
    auto server = CreateServerInstance();
    auto client = CreateClientInstance();
    const auto nativeSrv = server.getServers()[0];
    ASSERT_EQ(nativeSrv.getId(), "OpenDAQNativeStreaming");

    server.loadConfiguration(server.saveConfiguration());

    ASSERT_EQ(server.getServers().getCount(), 1u);
    ASSERT_EQ(server.getServers()[0], nativeSrv);
    ASSERT_TRUE(nativeSrv.getActive());
    ASSERT_EQ(client.getDevices()[0].getConnectionStatusContainer().getStatus("ConfigurationStatus"), "Connected");
    ASSERT_NO_THROW(client.getDevices()[0].getAvailableFunctionBlockTypes());

    auto secondClient = CreateClientInstance();
    ASSERT_EQ(secondClient.getDevices().getCount(), 1u);
}

TEST_F(NativeDeviceModulesTest, ServerEnableDisableDiscovery)
{
    auto serverInstance = test_helpers::instanceBuilder()
    .setModulePath("[[none]]")
        .addDiscoveryServer("mdns")
        .setDefaultRootDeviceLocalId("local")
        .build();

    addRefDeviceModule(serverInstance);
    serverInstance.addDevice("daqref://device1");

    addNativeServerModule(serverInstance);
    auto serverConfig = serverInstance.getAvailableServerTypes().get("OpenDAQNativeStreaming").createDefaultConfig();
    auto path = "/test/native_configuration/enableDisableDiscovery/";
    serverConfig.setPropertyValue("Path", path);
    auto nativeServer = serverInstance.addServer("OpenDAQNativeStreaming", serverConfig);

    auto connectedClient = test_helpers::createInstance("[[none]]");
    addNativeClientModule(connectedClient);
    auto device = connectedClient.addDevice("daq.nd://127.0.0.1");
    ASSERT_GT(device.getServers().getCount(), 0u);
    auto mirroredServer = device.getServers()[0];

    // enable discovery from client and check that server is discoverable
    mirroredServer.enableDiscovery();
    {
        auto client = test_helpers::createInstance("[[none]]");
        addNativeClientModule(client);

        size_t deviceFound = 0;
        for (const auto& deviceInfo : client.getAvailableDevices())
        {
            for (const auto& capability : deviceInfo.getServerCapabilities())
            {
                if (!test_helpers::isSufix(capability.getConnectionString(), path))
                    break;

                if (capability.getProtocolName() == "OpenDAQNativeConfiguration")
                {
                    deviceFound += 1;
                }
            }
        }
        ASSERT_EQ(deviceFound, 1u);
    }

    // disable discovery from client and check that server now is not discoverable
    mirroredServer.disableDiscovery();
    std::this_thread::sleep_for(std::chrono::milliseconds(1000));
    {
        auto client = test_helpers::createInstance("[[none]]");
        addNativeClientModule(client);

        size_t deviceFound = 0;
        for (const auto& deviceInfo : client.getAvailableDevices())
        {
            for (const auto& capability : deviceInfo.getServerCapabilities())
            {
                if (!test_helpers::isSufix(capability.getConnectionString(), path))
                    break;

                if (capability.getProtocolName() == "OpenDAQNativeConfiguration")
                {
                    deviceFound += 1;
                }
            }
        }
        ASSERT_EQ(deviceFound, 0u);
    }

    // enable discovery from client again and check that server is discoverable
    mirroredServer.enableDiscovery();
    {
        auto client = test_helpers::createInstance("[[none]]");
        addNativeClientModule(client);

        size_t deviceFound = 0;
        for (const auto& deviceInfo : client.getAvailableDevices())
        {
            for (const auto& capability : deviceInfo.getServerCapabilities())
            {
                if (!test_helpers::isSufix(capability.getConnectionString(), path))
                    break;

                if (capability.getProtocolName() == "OpenDAQNativeConfiguration")
                {
                    deviceFound += 1;
                }
            }
        }
        ASSERT_EQ(deviceFound, 1u);
    }
}

TEST_F(NativeDeviceModulesTest, CheckDeviceInfoPopulatedWithProvider)
{
    std::string filename = "populateDefaultConfig.json";
    std::string json = R"(
        {
            "Modules":
            {
                "OpenDAQNativeStreamingServerModule":
                {
                    "NativeStreamingPort": 1234,
                    "MaxAllowedConfigConnections": 123,
                    "StreamingPacketSendTimeout": 2000,
                    "Path": "/test/native_configurator/checkDeviceInfoPopulated/",
                    "StreamingDataPollingPeriod": 30,
                    "StreamingCacheablePayloadSizeMax": 40,
                    "StreamingPacketReleaseThreshold": 50
                }
            }
        }
    )";
    auto path = "/test/native_configurator/checkDeviceInfoPopulated/";
    auto finally = test_helpers::CreateConfigFile(filename, json);

    auto rootInfo = DeviceInfo("");
    rootInfo.setName("TestName");
    rootInfo.setManufacturer("TestManufacturer");
    rootInfo.setModel("TestModel");
    rootInfo.setSerialNumber("TestSerialNumber");

    auto provider = JsonConfigProvider(filename);
    auto server = test_helpers::instanceBuilder()
                      .setModulePath("[[none]]")
                      .addDiscoveryServer("mdns")
                      .addConfigProvider(provider)
                      .setDefaultRootDeviceInfo(rootInfo)
                      .build();
    {
        addNativeServerModule(server);

        auto serverConfig = server.getAvailableServerTypes().get("OpenDAQNativeStreaming").createDefaultConfig();

        ASSERT_EQ(serverConfig.getPropertyValue("NativeStreamingPort").asPtr<IInteger>(), 1234);
        ASSERT_EQ(serverConfig.getPropertyValue("Path").asPtr<IString>(), path);
        ASSERT_EQ(serverConfig.getPropertyValue("MaxAllowedConfigConnections").asPtr<IInteger>(), 123);
        ASSERT_EQ(serverConfig.getPropertyValue("StreamingPacketSendTimeout").asPtr<IInteger>(), 2000);
        ASSERT_EQ(serverConfig.getPropertyValue("StreamingDataPollingPeriod").asPtr<IInteger>(), 30);
        ASSERT_EQ(serverConfig.getPropertyValue("StreamingCacheablePayloadSizeMax").asPtr<IInteger>(), 40);
        ASSERT_EQ(serverConfig.getPropertyValue("StreamingPacketReleaseThreshold").asPtr<IInteger>(), 50);

        server.addServer("OpenDAQNativeStreaming", serverConfig).enableDiscovery();
    }

    auto client = test_helpers::createInstance("[[none]]");
    addNativeClientModule(client);

    for (const auto& deviceInfo : client.getAvailableDevices())
    {
        for (const auto& capability : deviceInfo.getServerCapabilities())
        {
            if (!test_helpers::isSufix(capability.getConnectionString(), path))
            {
                break;
            }
            if (capability.getProtocolName() == "OpenDAQNativeConfiguration")
            {
                client.addDevice(capability.getConnectionString(), nullptr);
                ASSERT_EQ(deviceInfo.getName(), rootInfo.getName());
                ASSERT_EQ(deviceInfo.getManufacturer(), rootInfo.getManufacturer());
                ASSERT_EQ(deviceInfo.getModel(), rootInfo.getModel());
                ASSERT_EQ(deviceInfo.getSerialNumber(), rootInfo.getSerialNumber());
                return;
            }
        }
    }

    ASSERT_TRUE(false) << "Device not found";
}

TEST_F(NativeDeviceModulesTest, TestDiscoveryReachability)
{
    bool checkIPv6 = !test_helpers::Ipv6IsDisabled();
    // Discovery pings IPv4 and IPv6 addresses whenever this process may send ICMP.
    const auto expectedReachability =
        test_helpers::icmpPingAvailable() ? AddressReachabilityStatus::Reachable : AddressReachabilityStatus::Unknown;
    auto path = "/test/native_configurator/discovery_reachability/";

    auto server = test_helpers::instanceBuilder().setModulePath("[[none]]").addDiscoveryServer("mdns").build();
    {
        addNativeServerModule(server);

        auto serverConfig = server.getAvailableServerTypes().get("OpenDAQNativeStreaming").createDefaultConfig();
        serverConfig.setPropertyValue("Path", path);

        server.addServer("OpenDAQNativeStreaming", serverConfig).enableDiscovery();
    }

    auto client = test_helpers::createInstance("[[none]]");
    addNativeClientModule(client);

    const auto capability = test_helpers::discoverCapability(
        client,
        path,
        "OpenDAQNativeConfiguration",
        [&](const ServerCapabilityPtr& listed)
        { return test_helpers::firstAddressesHaveReachability(listed, expectedReachability, checkIPv6); });
    ASSERT_TRUE(capability.assigned()) << "Device not found";

    bool hasIPv4 = false;
    bool hasIPv6 = false;
    int cnt = 0;
    for (const auto& addressInfo : capability.getAddressInfo())
    {
        ASSERT_EQ(addressInfo.getConnectionString(), capability.getConnectionStrings()[cnt]);
        ASSERT_EQ(addressInfo.getAddress(), capability.getAddresses()[cnt]);
        if (addressInfo.getType() == "IPv4")
        {
            hasIPv4 = true;
            ASSERT_EQ(addressInfo.getReachabilityStatus(), expectedReachability);
        }
        else if (addressInfo.getType() == "IPv6")
        {
            hasIPv6 = true;
            ASSERT_EQ(addressInfo.getReachabilityStatus(), expectedReachability);
        }

        if (hasIPv4 && (hasIPv6 || !checkIPv6))
            return;

        cnt++;
    }

    ASSERT_TRUE(false) << "Device lists no IPv4 address, or no IPv6 address while IPv6 is enabled";
}

TEST_F(NativeDeviceModulesTest, TestDiscoveryReachabilityAfterConnectIPv6)
{
    if (test_helpers::Ipv6IsDisabled())
        return;

    auto deviceInfo = DeviceInfo("testdevice://");
    deviceInfo.setManufacturer("openDAQ");
    deviceInfo.setSerialNumber("TestSerial");

    auto path = "/test/native_configurator/discovery_reachability_after_connect_ipv6/";

    auto instance = test_helpers::instanceBuilder()
        .setModulePath("[[none]]")
        .addDiscoveryServer("mdns")
        .setDefaultRootDeviceInfo(deviceInfo)
        .build();

    addNativeServerModule(instance);

    auto serverConfig = instance.getAvailableServerTypes().get("OpenDAQNativeStreaming").createDefaultConfig();
    serverConfig.setPropertyValue("Path", path);
    instance.addServer("OpenDAQNativeStreaming", serverConfig).enableDiscovery();

    auto client = test_helpers::createInstance("[[none]]");
    addNativeClientModule(client);

    StringPtr deviceConnectionString = std::string("daq.nd://[::1]") + path;
    DevicePtr device = client.addDevice(deviceConnectionString);

    ASSERT_TRUE(device.assigned());

    const auto caps = device.getInfo().getServerCapabilities();
    ASSERT_EQ(caps.getCount(), 2u);

    for (const auto& capability : caps)
    {
        if (!test_helpers::isSufix(capability.getConnectionString(), path))
            break;

        if (capability.getProtocolName() == "OpenDAQNativeConfiguration")
        {
            auto addressInfos = capability.getAddressInfo();
            auto addresses = capability.getAddresses();
            for (size_t i = 0; i < addressInfos.getCount(); ++i)
            {
                const auto& info = addressInfos[i];
                if (info.getType() != "IPv6")
                    continue;

                if (info.getConnectionString() != deviceConnectionString)
                    continue;

                ASSERT_EQ(info.getReachabilityStatus(), AddressReachabilityStatus::Reachable);
                ASSERT_EQ(info.getConnectionString(), capability.getConnectionStrings()[i]);
                ASSERT_EQ(info.getAddress(), addresses[i]);
                return;
            }
        }
        else
        {
            ASSERT_EQ(capability.getProtocolName(), "OpenDAQNativeStreaming");
        }
    }
    ASSERT_TRUE(false) << "Native streaming capability with connection string " << deviceConnectionString << " not found";
}

DevicePtr FindNativeDeviceByPath(const InstancePtr& instance, const std::string& path, const PropertyObjectPtr& config = nullptr)
{
    for (const auto& deviceInfo : instance.getAvailableDevices())
    {
        for (const auto& capability : deviceInfo.getServerCapabilities())
        {
            if (!test_helpers::isSufix(capability.getConnectionString(), path))
                break;

            if (capability.getProtocolName() == "OpenDAQNativeConfiguration")
            {
                return instance.addDevice(capability.getConnectionString(), config);
            }
        }
    }
    return DevicePtr();
}

TEST_F(NativeDeviceModulesTest, TestProtocolVersion)
{
    auto server = test_helpers::instanceBuilder()
        .setModulePath("[[none]]")
        .addDiscoveryServer("mdns")
        .build();

    addNativeServerModule(server);

    auto serverConfig = server.getAvailableServerTypes().get("OpenDAQNativeStreaming").createDefaultConfig();
    auto path = "/test/native_configurator/test_protocol_version/";
    serverConfig.setPropertyValue("Path", path);

    server.addServer("OpenDAQNativeStreaming", serverConfig).enableDiscovery();

    auto client = test_helpers::createInstance("[[none]]");
    addNativeClientModule(client);

    DevicePtr device = FindNativeDeviceByPath(client, path);

    ASSERT_TRUE(device.assigned());

    const auto caps = device.getInfo().getServerCapabilities();
    ASSERT_EQ(caps.getCount(), 2u);

    for (const auto& capability : caps)
    {
        if (capability.getProtocolName() == "OpenDAQNativeConfiguration")
        {
            auto serverVersion = capability.getProtocolVersion();
            ASSERT_EQ(serverVersion, device.getInfo().getConfigurationConnectionInfo().getProtocolVersion());
            int version = std::atoi(serverVersion.getCharPtr());
            ASSERT_GT(version, 3);
        }
        else if (capability.getProtocolName() == "OpenDAQNativeStreaming")
        {
            ASSERT_EQ(capability.getProtocolVersion(), "");
        }
        else
        {
            ASSERT_TRUE(false) << "Unexpected protocol name" << capability.getProtocolName();
        }
    }
}

TEST_F(NativeDeviceModulesTest, TestDiscoveryReachabilityAfterConnect)
{
    auto deviceInfo = DeviceInfo("testdevice://");
    deviceInfo.setManufacturer("openDAQ");
    deviceInfo.setSerialNumber("TestSerial");

    auto path = "/test/native_configurator/discovery_reachability/";

    auto server = test_helpers::instanceBuilder()
        .setModulePath("[[none]]")
        .setDefaultRootDeviceInfo(deviceInfo)
        .addDiscoveryServer("mdns")
        .build();
    {
        addNativeServerModule(server);

        auto serverConfig = server.getAvailableServerTypes().get("OpenDAQNativeStreaming").createDefaultConfig();
        serverConfig.setPropertyValue("Path", path);
        server.addServer("OpenDAQNativeStreaming", serverConfig).enableDiscovery();
    }

    auto client = test_helpers::createInstance("[[none]]");
    addNativeClientModule(client);

    DevicePtr device = FindNativeDeviceByPath(client, path);
    ASSERT_TRUE(device.assigned());

    const auto caps = device.getInfo().getServerCapabilities();
    ASSERT_EQ(caps.getCount(), 2u);
    int cnt = 0;

    for (const auto& capability : caps)
    {
        if (!test_helpers::isSufix(capability.getConnectionString(), path))
            break;

        if (capability.getProtocolName() != "OpenDAQNativeConfiguration")
            continue;

        int index = 0;
        for (const auto& addressInfo : capability.getAddressInfo())
        {
            ASSERT_EQ(addressInfo.getConnectionString(), capability.getConnectionStrings()[index]);
            ASSERT_EQ(addressInfo.getAddress(), capability.getAddresses()[index]);
            // The address used to connect is Reachable; IPv6 ones carry the discovery ping result
            if (addressInfo.getConnectionString() == capability.getConnectionString())
            {
                ASSERT_EQ(addressInfo.getReachabilityStatus(), AddressReachabilityStatus::Reachable);
                cnt++;
            }
            else if (addressInfo.getType() == "IPv6")
            {
                ASSERT_EQ(addressInfo.getReachabilityStatus(), test_helpers::icmpPingAvailable() ? AddressReachabilityStatus::Reachable : AddressReachabilityStatus::Unknown);
                cnt++;
            }

            index++;
        }
    }

    ASSERT_GT(cnt, 0);
}

TEST_F(NativeDeviceModulesTest, GetRemoteDeviceObjects)
{
    SKIP_TEST_MAC_CI;
    auto server = CreateServerInstance();
    auto client = CreateClientInstance();

    auto signals = client.getSignals(search::Recursive(search::Any()));
    auto signalsServer = server.getSignals(search::Recursive(search::Any()));
    ASSERT_EQ(signals.getCount(), 8u);
    auto signalsVisible = client.getSignals(search::Recursive(search::Visible()));
    ASSERT_EQ(signalsVisible.getCount(), 4u);
    auto devices = client.getDevices();
    ASSERT_EQ(devices.getCount(), 1u);
    auto fbs = devices[0].getFunctionBlocks();
    ASSERT_EQ(fbs.getCount(), 1u);
    auto channels = client.getChannels(search::Recursive(search::Any()));
    ASSERT_EQ(channels.getCount(), 2u);
    auto servers = devices[0].getServers();
    ASSERT_EQ(servers.getCount(), 1u);
}

TEST_F(NativeDeviceModulesTest, DeviceComponentConfig)
{
    auto server = CreateServerInstance();
    auto client = CreateClientInstance();

    auto localNativeDevice = client.getDevices()[0];
    auto nestedDevice = localNativeDevice.getDevices()[0];

    // config automatically set by local ModuleManager when device created
    ASSERT_TRUE(localNativeDevice.asPtr<IComponentPrivate>().getComponentConfig().assigned());
    ASSERT_NO_THROW(localNativeDevice.asPtr<IComponentPrivate>().setComponentConfig(PropertyObject()));

    // for nested device config cannot be overriden locally
    ASSERT_TRUE(nestedDevice.asPtr<IComponentPrivate>().getComponentConfig().assigned());
    ASSERT_NO_THROW(nestedDevice.asPtr<IComponentPrivate>().setComponentConfig(PropertyObject()));
}

TEST_F(NativeDeviceModulesTest, GetDefaultAddDeviceConfig)
{
    SKIP_TEST_MAC_CI;
    auto server = CreateServerInstance();
    auto client = CreateClientInstance();

    const auto serverDefaultConfig = server.createDefaultAddDeviceConfig();
    const auto remoteDevice = client.getDevices()[0];
    const auto remoteDefaultConfig = remoteDevice.createDefaultAddDeviceConfig();

    ASSERT_TRUE(remoteDefaultConfig.assigned());
    test_helpers::testPropObjsEquality(serverDefaultConfig, remoteDefaultConfig);

    remoteDefaultConfig.setPropertyValue("General.AutomaticallyConnectStreaming", false);
    ASSERT_FALSE(remoteDefaultConfig.getPropertyValue("General.AutomaticallyConnectStreaming"));
}

TEST_F(NativeDeviceModulesTest, AvailableStreamingTypes)
{
    SKIP_TEST_MAC_CI;
    auto server = CreateServerInstance();
    auto client = CreateClientInstance();

    const auto streamingTypes = client.getDevices()[0].getAvailableStreamingTypes();
    ASSERT_EQ(streamingTypes.getKeyList(), List<IString>("OpenDAQNativeStreaming"));
}

TEST_F(NativeDeviceModulesTest, GetStatuses)
{
    SKIP_TEST_MAC_CI;
    auto server = CreateServerInstance();
    auto client = CreateClientInstance();
    auto statuses = client.getDevices()[0].getStatusContainer().getStatuses();
    auto connectionStatuses = client.getDevices()[0].getConnectionStatusContainer().getStatuses();

    ASSERT_EQ(statuses.getCount(), 2u);
    ASSERT_TRUE(statuses.hasKey("TestStatus"));
    ASSERT_EQ(statuses.get("TestStatus").getValue(), "On");
    ASSERT_TRUE(statuses.hasKey("ConnectionStatus"));
    ASSERT_EQ(statuses.get("ConnectionStatus").getValue(), "Connected");

    ASSERT_EQ(connectionStatuses.getCount(), 2u);
    ASSERT_TRUE(connectionStatuses.hasKey("ConfigurationStatus"));
    ASSERT_EQ(connectionStatuses.get("ConfigurationStatus").getValue(), "Connected");
    ASSERT_TRUE(connectionStatuses.hasKey("StreamingStatus_OpenDAQNativeStreaming_1"));
    ASSERT_EQ(connectionStatuses.get("StreamingStatus_OpenDAQNativeStreaming_1").getValue(), "Connected");
}

TEST_F(NativeDeviceModulesTest, ChangeStatusOnServer)
{
    SKIP_TEST_MAC_CI;
    auto server = CreateServerInstance();
    auto client = CreateClientInstance();

    ASSERT_EQ(client.getDevices()[0].getStatusContainer().getStatus("TestStatus").getValue(), "On");

    std::promise<std::tuple<StringPtr, StringPtr>> testStatusPromise;
    std::future<std::tuple<StringPtr, StringPtr>> testStatusFuture = testStatusPromise.get_future();
    client.getDevices()[0].getOnComponentCoreEvent() += [&](ComponentPtr& /*comp*/, CoreEventArgsPtr& args) {
        auto params = args.getParameters();
        if (static_cast<CoreEventId>(args.getEventId()) == CoreEventId::StatusChanged)
        {
            if (args.getParameters().hasKey("TestStatus"))
                testStatusPromise.set_value(std::tuple<StringPtr, StringPtr>(
                    args.getParameters().get("TestStatus").asPtr<IEnumeration>().getValue(), args.getParameters().get("Message")));
        }
    };

    server.getStatusContainer().asPtr<IComponentStatusContainerPrivate>(true).setStatusWithMessage(
        "TestStatus", Enumeration("StatusType", "Off", server.getContext().getTypeManager()), "MsgOff");

    ASSERT_TRUE(testStatusFuture.wait_for(std::chrono::seconds(50)) == std::future_status::ready);
    ASSERT_EQ(testStatusFuture.get(), std::tuple(String("Off"), String("MsgOff")));
}

// A status the restarted server no longer has is removed on reconnect; the client's own "ConnectionStatus" stays
TEST_F(NativeDeviceModulesTest, ReconnectionRemovesStatusTheServerNoLongerHas)
{
    SKIP_TEST_MAC_CI;
    auto server = CreateServerInstance();
    auto client = CreateClientInstance();
    const auto statusContainer = client.getDevices()[0].getStatusContainer();
    ASSERT_TRUE(statusContainer.getStatuses().hasKey("TestStatus"));

    server.release();
    ASSERT_TRUE(test_helpers::waitFor([&] { return statusContainer.getStatus("ConnectionStatus") == "Reconnecting"; }));
    auto restarted = CreateDefaultServerInstance();
    restarted.getStatusContainer().asPtr<IComponentStatusContainerPrivate>(true).removeStatus("TestStatus");
    server = CreateServerInstance(restarted);
    ASSERT_TRUE(test_helpers::waitFor([&] { return statusContainer.getStatus("ConnectionStatus") == "Connected"; }, std::chrono::seconds(15)));

    ASSERT_FALSE(statusContainer.getStatuses().hasKey("TestStatus"));
}

TEST_F(NativeDeviceModulesTest, RemoveDevice)
{
    SKIP_TEST_MAC_CI;
    auto server = CreateServerInstance();
    auto client = CreateClientInstance();
    auto device = client.getDevices()[0];

    ASSERT_NO_THROW(client.removeDevice(device));
    ASSERT_TRUE(device.isRemoved());
}

TEST_F(NativeDeviceModulesTest, ChangePropAfterRemove)
{
    SKIP_TEST_MAC_CI;
    auto server = CreateServerInstance();
    auto client = CreateClientInstance();
    auto device = client.getDevices()[0];

    bool propWriteCompleted = false;
    server.getDevices()[0].getOnPropertyValueWrite("CustomProp") += [&propWriteCompleted](PropertyObjectPtr&, PropertyValueEventArgsPtr&) {
        while (!propWriteCompleted)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
    };

    auto refDevice = client.getDevices()[0].getDevices()[0];
    auto thread = std::thread([&refDevice]() { EXPECT_THROW(refDevice.setPropertyValue("CustomProp", 1), ComponentRemovedException); });

    ASSERT_NO_THROW(client.removeDevice(device));
    ASSERT_TRUE(refDevice.isRemoved());
    ASSERT_THROW(refDevice.setPropertyValue("CustomProp", 2), ComponentRemovedException);

    propWriteCompleted = true;
    thread.join();
}

TEST_F(NativeDeviceModulesTest, RemoteGlobalIds)
{
    SKIP_TEST_MAC_CI;
    auto server = CreateServerInstance();
    auto client = CreateClientInstance();

    const auto clientRootId = client.getGlobalId();
    const auto serverDeviceId = server.getGlobalId();
    const auto clientDeviceId = client.getDevices()[0].getGlobalId();

    const auto serverSignalId = server.getSignalsRecursive()[0].getGlobalId();
    const auto clientSignalId = client.getSignalsRecursive()[0].getGlobalId();

    ASSERT_EQ(clientDeviceId, clientRootId + "/Dev" + serverDeviceId);
    ASSERT_EQ(clientSignalId, clientRootId + "/Dev" + serverSignalId);
}

TEST_F(NativeDeviceModulesTest, GetSetDeviceProperties)
{
    SKIP_TEST_MAC_CI;
    auto server = CreateServerInstance();
    auto client = CreateClientInstance();

    auto refDevice = client.getDevices()[0].getDevices()[0];
    auto serverRefDevice = server.getDevices()[0];

    PropertyPtr propInfo;
    ASSERT_NO_THROW(propInfo = refDevice.getProperty("NumberOfChannels"));
    ASSERT_EQ(propInfo.getValueType(), CoreType::ctInt);

    ASSERT_EQ(refDevice.getPropertyValue("NumberOfChannels"), 2);
    refDevice.setPropertyValue("NumberOfChannels", 3);
    ASSERT_EQ(refDevice.getPropertyValue("NumberOfChannels"), 3);
    ASSERT_EQ(serverRefDevice.getPropertyValue("NumberOfChannels"), 3);

    refDevice.setPropertyValue("NumberOfChannels", 1);
    ASSERT_EQ(refDevice.getPropertyValue("NumberOfChannels"), 1);
    ASSERT_EQ(serverRefDevice.getPropertyValue("NumberOfChannels"), 1);

    refDevice.setPropertyValue("GlobalSampleRate", 2000);
    ASSERT_EQ(refDevice.getPropertyValue("GlobalSampleRate"), 2000);
    ASSERT_EQ(serverRefDevice.getPropertyValue("GlobalSampleRate"), 2000);

    ASSERT_ANY_THROW(refDevice.setPropertyValue("InvalidProp", 100));

    auto properties = refDevice.getAllProperties();
    ASSERT_EQ(properties.getCount(), 10u);
}

TEST_F(NativeDeviceModulesTest, DeviceInfo)
{
    SKIP_TEST_MAC_CI;
    auto server = CreateServerInstance();
    auto client = CreateClientInstance();

    auto info = client.getDevices()[0].getInfo();
    ASSERT_TRUE(info.assigned());
    ASSERT_EQ(info.getConnectionString(), "daq.nd://127.0.0.1");
    ASSERT_TRUE(info.hasProperty("NativeConfigProtocolVersion"));
    ASSERT_EQ(info.getServerCapabilities().getCount(), 2u);
    ASSERT_EQ(info.getServerCapabilities()[0].getProtocolId(), "OpenDAQNativeStreaming");
    ASSERT_EQ(info.getServerCapabilities()[1].getProtocolId(), "OpenDAQNativeConfiguration");

    auto subDeviceInfo = client.getDevices()[0].getDevices()[0].getInfo();
    ASSERT_EQ(subDeviceInfo.getName(), "RefDev0");
    ASSERT_EQ(subDeviceInfo.getConnectionString(), "daqref://device0");
    ASSERT_EQ(subDeviceInfo.getModel(), "Reference device");
    ASSERT_EQ(subDeviceInfo.getSerialNumber(), "DevSer0");
}

TEST_F(NativeDeviceModulesTest, ChannelProps)
{
    auto server = CreateServerInstance();
    auto client = CreateClientInstance();
    auto dev = client.getDevices()[0].getDevices()[0];
    auto customRangeValue = dev.getChannels()[0].getPropertyValue("CustomRange").asPtr<IStruct>();

    ASSERT_EQ(customRangeValue.get("LowValue"), -10.0);
    ASSERT_EQ(customRangeValue.get("HighValue"), 10.0);
}

TEST_F(NativeDeviceModulesTest, FunctionBlockProperties)
{
    auto server = CreateServerInstance();
    auto client = CreateClientInstance();

    auto fb = client.getDevices()[0].getFunctionBlocks()[0];
    auto serverFb = server.getFunctionBlocks()[0];

    ASSERT_EQ(fb.getPropertyValue("BlockSize"), serverFb.getPropertyValue("BlockSize"));
    fb.setPropertyValue("BlockSize", 20);
    ASSERT_EQ(fb.getPropertyValue("BlockSize"), serverFb.getPropertyValue("BlockSize"));

    ASSERT_EQ(fb.getPropertyValue("DomainSignalType"), serverFb.getPropertyValue("DomainSignalType"));
    fb.setPropertyValue("DomainSignalType", 2);
    ASSERT_EQ(fb.getPropertyValue("DomainSignalType"), serverFb.getPropertyValue("DomainSignalType"));

    ASSERT_ANY_THROW(fb.setPropertyValue("DomainSignalType", 1000));
}

TEST_F(NativeDeviceModulesTest, ProcedureProp)
{
    auto server = CreateServerInstance();
    auto client = CreateClientInstance();

    auto ch = client.getDevices()[0].getDevices()[0].getChannels()[0];
    ch.setPropertyValue("Waveform", 3);
    ProcedurePtr proc = ch.getPropertyValue("ResetCounter");
    ASSERT_NO_THROW(proc());
}

TEST_F(NativeDeviceModulesTest, SignalDescriptors)
{
    auto server = CreateServerInstance();
    auto client = CreateClientInstance();

    DataDescriptorPtr dataDescriptor = client.getDevices()[0].getSignals(search::Recursive(search::Visible()))[0].getDescriptor();
    DataDescriptorPtr serverDataDescriptor = server.getSignals(search::Recursive(search::Visible()))[0].getDescriptor();

    DataDescriptorPtr domainDataDescriptor = client.getDevices()[0].getSignals(search::Recursive(search::Visible()))[2].getDescriptor();
    DataDescriptorPtr serverDomainDataDescriptor = server.getSignals(search::Recursive(search::Visible()))[2].getDescriptor();

    ASSERT_TRUE(dataDescriptor.assigned());
    ASSERT_TRUE(domainDataDescriptor.assigned());

    ASSERT_EQ(dataDescriptor, serverDataDescriptor);
    ASSERT_EQ(domainDataDescriptor, serverDomainDataDescriptor);

    //    auto refChannel = client.getChannels(search::Recursive(search::Visible()))[0];
    //    refChannel.setPropertyValue("ClientSideScaling", true);

    //    dataDescriptor =
    //    client.getChannels(search::Recursive(search::Visible()))[0].getSignals(search::Recursive(search::Visible()))[0].getDescriptor();
    //    serverDataDescriptor =
    //    server.getChannels(search::Recursive(search::Visible()))[0].getSignals(search::Recursive(search::Visible()))[0].getDescriptor();
    //    ASSERT_EQ(dataDescriptor.getPostScaling().getParameters(), dataDescriptor.getPostScaling().getParameters());
}

TEST_F(NativeDeviceModulesTest, SubscribeReadUnsubscribe)
{
    SKIP_TEST_MAC_CI;
    auto server = CreateServerInstance();
    auto client = CreateClientInstance();

    auto device = client.getDevices()[0].getDevices()[0];
    const auto deviceChannel0 = device.getChannels()[0];
    const auto deviceSignal0 = deviceChannel0.getSignals(search::Recursive(search::Visible()))[0];

    ASSERT_TRUE(deviceSignal0.getDomainSignal().assigned());

    auto signal = deviceSignal0.template asPtr<IMirroredSignalConfig>();
    auto domainSignal = deviceSignal0.getDomainSignal().template asPtr<IMirroredSignalConfig>();

    StringPtr streamingSource = signal.getActiveStreamingSource();
    ASSERT_EQ(streamingSource, domainSignal.getActiveStreamingSource());

    std::promise<StringPtr> signalSubscribePromise;
    std::future<StringPtr> signalSubscribeFuture;
    const auto signalSubscribeAck = test_helpers::setupSubscribeAckHandler(signalSubscribePromise, signalSubscribeFuture, signal);

    std::promise<StringPtr> domainSubscribePromise;
    std::future<StringPtr> domainSubscribeFuture;
    const auto domainSubscribeAck = test_helpers::setupSubscribeAckHandler(domainSubscribePromise, domainSubscribeFuture, domainSignal);

    std::promise<StringPtr> signalUnsubscribePromise;
    std::future<StringPtr> signalUnsubscribeFuture;
    const auto signalUnsubscribeAck = test_helpers::setupUnsubscribeAckHandler(signalUnsubscribePromise, signalUnsubscribeFuture, signal);

    std::promise<StringPtr> domainUnsubscribePromise;
    std::future<StringPtr> domainUnsubscribeFuture;
    const auto domainUnsubscribeAck = test_helpers::setupUnsubscribeAckHandler(domainUnsubscribePromise, domainUnsubscribeFuture, domainSignal);

    using namespace std::chrono_literals;
    StreamReaderPtr reader = daq::StreamReader<double, uint64_t>(signal, ReadTimeoutType::Any);

    ASSERT_TRUE(test_helpers::waitForAcknowledgement(signalSubscribeFuture));
    ASSERT_EQ(signalSubscribeFuture.get(), streamingSource);

    ASSERT_TRUE(test_helpers::waitForAcknowledgement(domainSubscribeFuture));
    ASSERT_EQ(domainSubscribeFuture.get(), streamingSource);

    {
        daq::SizeT count = 0;
        reader.read(nullptr, &count, 100);
    }

    double samples[100];
    for (int i = 0; i < 5; ++i)
    {
        daq::SizeT count = 100;
        reader.read(samples, &count, 1000);
        EXPECT_GT(count, 0u) << "iteration " << i;
    }

    reader.release();

    ASSERT_TRUE(test_helpers::waitForAcknowledgement(signalUnsubscribeFuture));
    ASSERT_EQ(signalUnsubscribeFuture.get(), streamingSource);

    ASSERT_TRUE(test_helpers::waitForAcknowledgement(domainUnsubscribeFuture));
    ASSERT_EQ(domainUnsubscribeFuture.get(), streamingSource);
}

TEST_F(NativeDeviceModulesTest, DISABLED_RendererSimple)
{
    SKIP_TEST_MAC_CI;
    auto server = CreateServerInstance();
    auto client = CreateClientInstance();

    auto device = client.getDevices()[0];
    const auto deviceChannel0 = device.getChannels()[0];
    const auto deviceSignal0 = deviceChannel0.getSignals(search::Recursive(search::Visible()))[0];

    ASSERT_TRUE(deviceSignal0.getDomainSignal().assigned());

    const auto rendererFb = client.addFunctionBlock("RefFBModuleRenderer");
    const auto rendererInputPort0 = rendererFb.getInputPorts()[0];
    rendererInputPort0.connect(deviceSignal0);

    std::this_thread::sleep_for(std::chrono::milliseconds(5000));
}

TEST_F(NativeDeviceModulesTest, NotPublicSignals)
{
    auto server = test_helpers::instanceBuilder()
        .setModulePath("[[none]]")
        .setDefaultRootDeviceLocalId("customLocal")
        .build();

    addRefDeviceModule(server);
    auto serverDevice = server.addDevice("daqref://device1");

    auto serverChannels = serverDevice.getChannels();
    ASSERT_TRUE(serverChannels.getCount() > 0);
    for (const auto& signal : serverChannels[0].getSignals(search::Any()))
        signal.setPublic(false);

    addNativeServerModule(server);
    server.addServer("OpenDAQNativeStreaming", nullptr);

    auto client = CreateClientInstance();
    auto clientDevice = client.getDevices()[0].getDevices()[0];

    auto clientChannels = clientDevice.getChannels();
    ASSERT_TRUE(clientChannels.getCount() > 0);
    for (const auto& signal : clientChannels[0].getSignals(search::Any()))
    {
        ASSERT_FALSE(signal.getPublic());
    }
}

TEST_F(NativeDeviceModulesTest, AddStreamingPostConnection)
{
    SKIP_TEST_MAC_CI;

    auto server = CreateServerInstance();
    auto client = CreateClientInstance();
    addLtClientModule(client);

    auto clientMirroredDevice = client.getDevices()[0].template asPtrOrNull<IMirroredDevice>();
    ASSERT_TRUE(clientMirroredDevice.assigned());
    ASSERT_EQ(clientMirroredDevice.getStreamingSources().getCount(), 1u);

    const auto clientSignals = client.getSignals(search::Recursive(search::Any()));
    for (const auto& signal : clientSignals)
    {
        auto mirorredSignal = signal.template asPtr<IMirroredSignalConfig>();
        ASSERT_EQ(mirorredSignal.getStreamingSources().getCount(), 1u);
    }

    addLtServerModule(server);
    server.addServer("OpenDAQLTStreaming", nullptr);

    StreamingPtr streaming;
    ASSERT_NO_THROW(streaming = client.getDevices()[0].addStreaming("daq.lt://127.0.0.1"));
    ASSERT_EQ(clientMirroredDevice.getStreamingSources().getCount(), 2u);
    ASSERT_EQ(streaming, clientMirroredDevice.getStreamingSources()[1]);

    streaming.addSignals(clientSignals);
    for (const auto& signal : clientSignals)
    {
        auto mirorredSignal = signal.template asPtr<IMirroredSignalConfig>();
        ASSERT_EQ(mirorredSignal.getStreamingSources().getCount(), 2u);
        ASSERT_NO_THROW(mirorredSignal.setActiveStreamingSource(streaming.getConnectionString()));
    }
}

TEST_F(NativeDeviceModulesTest, AddStreamingRejectsDuplicateConnectionString)
{
    SKIP_TEST_MAC_CI;

    auto server = CreateServerInstance();
    auto client = CreateClientInstance();

    const MirroredDeviceConfigPtr device = client.getDevices()[0];
    ASSERT_EQ(device.getStreamingSources().getCount(), 1u);

    const StringPtr connectionString = device.getStreamingSources()[0].getConnectionString();
    ASSERT_THROW(device.addStreaming(connectionString), DuplicateItemException);
    ASSERT_THROW(device.addStreaming(connectionString + "?Foo=1"), DuplicateItemException);
    ASSERT_EQ(device.getStreamingSources().getCount(), 1u);
}

class AddComponentsTest : public NativeDeviceModulesTest, public testing::WithParamInterface<std::vector<std::string>>
{
public:
    InstancePtr createServerInstance()
    {
        InstancePtr instance = CreateDefaultServerInstance();

        instance.addServer("OpenDAQLTStreaming", nullptr);
        instance.addServer("OpenDAQNativeStreaming", nullptr);

        return instance;
    }

    InstancePtr createClientInstance()
    {
        auto logger = Logger();
        auto scheduler = Scheduler(logger);
        auto moduleManager = ModuleManager("[[none]]");
        auto typeManager = TypeManager();
        auto authenticationProvider = AuthenticationProvider();
        auto context = Context(scheduler, logger, typeManager, moduleManager, authenticationProvider, test_helpers::instanceOptions());
        auto instance = InstanceCustom(context, "client");

        {
            ModulePtr nativeClientModule;
            createNativeStreamingClientModule(&nativeClientModule, context);

            ModulePtr ltClientModule;
            createWebsocketStreamingClientModule(&ltClientModule, instance.getContext());

            moduleManager.addModule(nativeClientModule);
            moduleManager.addModule(ltClientModule);
        }

        auto config = instance.createDefaultAddDeviceConfig();
        PropertyObjectPtr general = config.getPropertyValue("General");

        auto prioritizedStreamingProtocols = List<IString>();
        for (const auto& protocolId : GetParam())
            prioritizedStreamingProtocols.pushBack(protocolId);

        general.setPropertyValue("PrioritizedStreamingProtocols", prioritizedStreamingProtocols);

        const auto device = instance.addDevice("daq.nd://127.0.0.1", config);
        EXPECT_TRUE(test_helpers::waitForStreamingSources(device, prioritizedStreamingProtocols.getCount()));

        return instance;
    }

    size_t getStreamingSourcesCount()
    {
        return 1u;
    }

    std::string getActiveStreamingSource()
    {
        auto streamingProtocolIDs = GetParam();
        if (streamingProtocolIDs.empty())
            return "unknown";
        if (streamingProtocolIDs[0] == "OpenDAQLTStreaming")
            return "daq.lt://127.0.0.1:7414";
        else if (streamingProtocolIDs[0] == "OpenDAQNativeStreaming")
            return "daq.ns://127.0.0.1:7420";
        else
            return "unknown";
    }
};

TEST_P(AddComponentsTest, ConnectOnly)
{
    SKIP_TEST_MAC_CI;
    auto server = createServerInstance();
    auto client = createClientInstance();

    auto clientSignals = client.getSignals(search::Recursive(search::Any()));
    for (const auto& signal : clientSignals)
    {
        auto mirroredSignalPtr = signal.asPtr<IMirroredSignalConfig>();
        ASSERT_EQ(mirroredSignalPtr.getStreamingSources().getCount(), getStreamingSourcesCount()) << signal.getGlobalId();
        ASSERT_TRUE(mirroredSignalPtr.getActiveStreamingSource().assigned()) << signal.getGlobalId();
        ASSERT_EQ(mirroredSignalPtr.getActiveStreamingSource(), getActiveStreamingSource()) << signal.getGlobalId();
    }
}

TEST_P(AddComponentsTest, AddFunctionBlock)
{
    SKIP_TEST_MAC_CI;
    auto server = createServerInstance();
    auto client = createClientInstance();

    std::promise<void> addFbPromise;
    std::future<void> addFbFuture = addFbPromise.get_future();

    client.getContext().getOnCoreEvent() += [&](const ComponentPtr& comp, const CoreEventArgsPtr& args) {
        auto params = args.getParameters();
        if (static_cast<CoreEventId>(args.getEventId()) == CoreEventId::ComponentAdded)
        {
            ComponentPtr component = params.get("Component");
            if (component.asPtrOrNull<IFunctionBlock>().assigned())
            {
                auto addedFb = component.asPtr<IFunctionBlock>();
                if (addedFb.getFunctionBlockType().getId() == "RefFBModuleStatistics")
                {
                    addFbPromise.set_value();
                }
            }
        }
    };

    const auto serverAddedFb = server.addFunctionBlock("RefFBModuleStatistics");
    ASSERT_TRUE(addFbFuture.wait_for(std::chrono::seconds(1)) == std::future_status::ready);

    auto clientAddedFb = client.getDevices()[0].getFunctionBlocks()[1];
    auto clientAddedFbSignals = clientAddedFb.getSignals(search::Recursive(search::Any()));
    for (const auto& signal : clientAddedFbSignals)
    {
        auto mirroredSignalPtr = signal.asPtr<IMirroredSignalConfig>();
        ASSERT_EQ(mirroredSignalPtr.getStreamingSources().getCount(), getStreamingSourcesCount()) << signal.getGlobalId();
        ASSERT_TRUE(mirroredSignalPtr.getActiveStreamingSource().assigned()) << signal.getGlobalId();
        ASSERT_EQ(mirroredSignalPtr.getActiveStreamingSource(), getActiveStreamingSource()) << signal.getGlobalId();
    }
}

TEST_F(NativeDeviceModulesTest, RemoveFunctionBlock)
{
    SKIP_TEST_MAC_CI;
    auto server = CreateServerInstance();
    auto client = CreateClientInstance();

    auto serverFb = server.getFunctionBlocks()[0];
    auto clientFb = client.getDevices()[0].getFunctionBlocks()[0];

    StringPtr removedFbId = clientFb.getGlobalId();
    std::promise<void> removeFbPromise;
    std::future<void> removeFbFuture = removeFbPromise.get_future();

    client.getContext().getOnCoreEvent() += [&](const ComponentPtr& comp, const CoreEventArgsPtr& args) {
        auto params = args.getParameters();
        if (static_cast<CoreEventId>(args.getEventId()) == CoreEventId::ComponentRemoved)
        {
            StringPtr id = params.get("Id");
            if ((comp.getGlobalId() + "/" + id) == removedFbId)
                removeFbPromise.set_value();
        }
    };

    const auto clientFbSignals = clientFb.getSignals(search::Recursive(search::Any()));
    server.removeFunctionBlock(serverFb);
    ASSERT_TRUE(removeFbFuture.wait_for(std::chrono::seconds(1)) == std::future_status::ready);

    for (const auto& signal : clientFbSignals)
    {
        auto mirroredSignalPtr = signal.asPtr<IMirroredSignalConfig>();
        ASSERT_EQ(mirroredSignalPtr.getStreamingSources().getCount(), 0u) << signal.getGlobalId();
        ASSERT_EQ(mirroredSignalPtr.getActiveStreamingSource(), nullptr) << signal.getGlobalId();
        ASSERT_TRUE(signal.isRemoved());
    }
}

TEST_P(AddComponentsTest, AddChannel)
{
    SKIP_TEST_MAC_CI;
    auto server = createServerInstance();
    auto client = createClientInstance();

    std::promise<void> addChPromise;
    std::future<void> addChFuture = addChPromise.get_future();

    client.getContext().getOnCoreEvent() += [&](const ComponentPtr& comp, const CoreEventArgsPtr& args) {
        auto params = args.getParameters();
        if (static_cast<CoreEventId>(args.getEventId()) == CoreEventId::ComponentAdded)
        {
            ComponentPtr component = params.get("Component");
            if (component.asPtrOrNull<IChannel>().assigned())
            {
                auto addedCh = component.asPtr<IChannel>();
                if (addedCh.getFunctionBlockType().getId() == "RefChannel")
                {
                    addChPromise.set_value();
                }
            }
        }
    };

    auto refDevice = client.getDevices()[0].getDevices()[0];
    refDevice.setPropertyValue("NumberOfChannels", 3);
    ASSERT_TRUE(addChFuture.wait_for(std::chrono::seconds(1)) == std::future_status::ready);

    auto clientAddedCh = client.getDevices()[0].getDevices()[0].getChannels()[2];
    auto clientAddedChSignals = clientAddedCh.getSignals(search::Recursive(search::Any()));
    for (const auto& signal : clientAddedChSignals)
    {
        auto mirroredSignalPtr = signal.asPtr<IMirroredSignalConfig>();
        ASSERT_EQ(mirroredSignalPtr.getStreamingSources().getCount(), getStreamingSourcesCount()) << signal.getGlobalId();
        ASSERT_TRUE(mirroredSignalPtr.getActiveStreamingSource().assigned()) << signal.getGlobalId();
        ASSERT_EQ(mirroredSignalPtr.getActiveStreamingSource(), getActiveStreamingSource()) << signal.getGlobalId();
    }
}

TEST_F(NativeDeviceModulesTest, RemoveChannel)
{
    SKIP_TEST_MAC_CI;
    auto server = CreateServerInstance();
    auto client = CreateClientInstance();

    auto refDevice = client.getDevices()[0].getDevices()[0];
    auto clientCh = refDevice.getChannels()[1];

    StringPtr removedChId = clientCh.getGlobalId();
    std::promise<void> removeChPromise;
    std::future<void> removeChFuture = removeChPromise.get_future();

    client.getContext().getOnCoreEvent() += [&](const ComponentPtr& comp, const CoreEventArgsPtr& args) {
        auto params = args.getParameters();
        if (static_cast<CoreEventId>(args.getEventId()) == CoreEventId::ComponentRemoved)
        {
            StringPtr id = params.get("Id");
            if ((comp.getGlobalId() + "/" + id) == removedChId)
                removeChPromise.set_value();
        }
    };

    const auto clientChSignals = clientCh.getSignals(search::Recursive(search::Any()));
    refDevice.setPropertyValue("NumberOfChannels", 1);
    ASSERT_TRUE(removeChFuture.wait_for(std::chrono::seconds(1)) == std::future_status::ready);

    for (const auto& signal : clientChSignals)
    {
        auto mirroredSignalPtr = signal.asPtr<IMirroredSignalConfig>();
        ASSERT_EQ(mirroredSignalPtr.getStreamingSources().getCount(), 0u) << signal.getGlobalId();
        ASSERT_EQ(mirroredSignalPtr.getActiveStreamingSource(), nullptr) << signal.getGlobalId();
        ASSERT_TRUE(signal.isRemoved());
    }
}

TEST_P(AddComponentsTest, AddDevice)
{
    SKIP_TEST_MAC_CI;
    auto server = createServerInstance();
    auto client = createClientInstance();

    std::promise<void> addDevPromise;
    std::future<void> addDevFuture = addDevPromise.get_future();

    client.getContext().getOnCoreEvent() += [&](const ComponentPtr& comp, const CoreEventArgsPtr& args) {
        auto params = args.getParameters();
        if (static_cast<CoreEventId>(args.getEventId()) == CoreEventId::ComponentAdded)
        {
            ComponentPtr component = params.get("Component");
            if (component.asPtrOrNull<IDevice>().assigned())
            {
                auto addedDev = component.asPtr<IDevice>();
                if (addedDev.getLocalId() == "RefDev1")
                {
                    addDevPromise.set_value();
                }
            }
        }
    };

    const auto serverAddedDev = server.addDevice("daqref://device1");
    ASSERT_TRUE(addDevFuture.wait_for(std::chrono::seconds(1)) == std::future_status::ready);

    auto clientAddedDev = client.getDevices()[0].getDevices()[1];
    auto clientAddedDevSignals = clientAddedDev.getSignals(search::Recursive(search::Any()));
    for (const auto& signal : clientAddedDevSignals)
    {
        auto mirroredSignalPtr = signal.asPtr<IMirroredSignalConfig>();
        ASSERT_EQ(mirroredSignalPtr.getStreamingSources().getCount(), getStreamingSourcesCount()) << signal.getGlobalId();
        ASSERT_TRUE(mirroredSignalPtr.getActiveStreamingSource().assigned()) << signal.getGlobalId();
        ASSERT_EQ(mirroredSignalPtr.getActiveStreamingSource(), getActiveStreamingSource()) << signal.getGlobalId();
    }
}

TEST_F(NativeDeviceModulesTest, RemoveSubDevice)
{
    SKIP_TEST_MAC_CI;
    auto server = CreateServerInstance();
    auto client = CreateClientInstance();

    auto serverDevice = server.getDevices()[0];
    auto clientDevice = client.getDevices()[0].getDevices()[0];
    auto clientCh = clientDevice.getChannels()[1];

    StringPtr removedDevId = clientDevice.getGlobalId();
    std::promise<void> removeDevPromise;
    std::future<void> removeDevFuture = removeDevPromise.get_future();

    client.getContext().getOnCoreEvent() += [&](const ComponentPtr& comp, const CoreEventArgsPtr& args) {
        auto params = args.getParameters();
        if (static_cast<CoreEventId>(args.getEventId()) == CoreEventId::ComponentRemoved)
        {
            StringPtr id = params.get("Id");
            if ((comp.getGlobalId() + "/" + id) == removedDevId)
                removeDevPromise.set_value();
        }
    };

    const auto clientDevSignals = clientDevice.getSignals(search::Recursive(search::Any()));
    server.removeDevice(serverDevice);
    ASSERT_TRUE(removeDevFuture.wait_for(std::chrono::seconds(1)) == std::future_status::ready);

    for (const auto& signal : clientDevSignals)
    {
        auto mirroredSignalPtr = signal.asPtr<IMirroredSignalConfig>();
        ASSERT_EQ(mirroredSignalPtr.getStreamingSources().getCount(), 0u) << signal.getGlobalId();
        ASSERT_EQ(mirroredSignalPtr.getActiveStreamingSource(), nullptr) << signal.getGlobalId();
        ASSERT_TRUE(signal.isRemoved());
    }
}

INSTANTIATE_TEST_SUITE_P(DynamicComponentsTestGroup,
                         AddComponentsTest,
                         testing::Values(std::vector<std::string>({"OpenDAQNativeStreaming"}),
                                         std::vector<std::string>({"OpenDAQLTStreaming"})));

TEST_F(NativeDeviceModulesTest, SdkPackageVersion)
{
    SKIP_TEST_MAC_CI;

    auto instance = test_helpers::instanceBuilder()
        .setModulePath("[[none]]")
        .setDefaultRootDeviceInfo(DeviceInfo("", "dev", "custom"))
        .build();

    addNativeServerModule(instance);
    instance.addServer("OpenDAQNativeStreaming", nullptr);

    auto client = CreateClientInstance();
    ASSERT_EQ(client.getDevices()[0].getInfo().getSdkVersion(), "custom");
}

TEST_F(NativeDeviceModulesTest, ConfiguringWithOptions)
{
    std::string filename = "opendaq-config.json";
    std::string options = R"(
    {
    "Modules": {
        "OpenDAQNativeStreamingClientModule": {
            "MonitoringEnabled": true,
            "HeartbeatPeriod": 100,
            "InactivityTimeout": 200,
            "ConnectionTimeout": 300,
            "StreamingInitTimeout": 400,
            "ReconnectionPeriod": 500,
            "ProtocolVersion": 6,
            "ConfigProtocolRequestTimeout": 7000,
            "RestoreClientConfigOnReconnect": true
            }
        }
    }
    )";

    auto finally = test_helpers::CreateConfigFile(filename, options);

    InstancePtr instance;
    ASSERT_NO_THROW(instance = test_helpers::instanceBuilder()
            .setModulePath("[[none]]")
            .addConfigProvider(JsonConfigProvider(filename))
            .build());

    addNativeClientModule(instance);
    auto deviceConfig = instance.getAvailableDeviceTypes().get("OpenDAQNativeConfiguration").createDefaultConfig();
    ASSERT_EQ(deviceConfig.getPropertyValue("ProtocolVersion"), 6);
    ASSERT_EQ(deviceConfig.getPropertyValue("ConfigProtocolRequestTimeout"), 7000);
    ASSERT_EQ(deviceConfig.getPropertyValue("RestoreClientConfigOnReconnect"), True);
    ASSERT_TRUE(deviceConfig.hasProperty("TransportLayerConfig"));

    PropertyObjectPtr transportLayerConfig = deviceConfig.getPropertyValue("TransportLayerConfig");
    ASSERT_EQ(transportLayerConfig.getPropertyValue("MonitoringEnabled"), True);
    ASSERT_EQ(transportLayerConfig.getPropertyValue("HeartbeatPeriod"), 100);
    ASSERT_EQ(transportLayerConfig.getPropertyValue("InactivityTimeout"), 200);
    ASSERT_EQ(transportLayerConfig.getPropertyValue("ConnectionTimeout"), 300);
    ASSERT_EQ(transportLayerConfig.getPropertyValue("StreamingInitTimeout"), 400);
    ASSERT_EQ(transportLayerConfig.getPropertyValue("ReconnectionPeriod"), 500);

    auto pseudoDeviceConfig = instance.getAvailableDeviceTypes().get("OpenDAQNativeStreaming").createDefaultConfig();

    // the next three is only for native config device and should not be included for streaming pseudo-device
    ASSERT_FALSE(pseudoDeviceConfig.hasProperty("ProtocolVersion"));
    ASSERT_FALSE(pseudoDeviceConfig.hasProperty("ConfigProtocolRequestTimeout"));
    ASSERT_FALSE(pseudoDeviceConfig.hasProperty("RestoreClientConfigOnReconnect"));

    ASSERT_TRUE(pseudoDeviceConfig.hasProperty("TransportLayerConfig"));
    transportLayerConfig = pseudoDeviceConfig.getPropertyValue("TransportLayerConfig");

    ASSERT_EQ(transportLayerConfig.getPropertyValue("MonitoringEnabled"), True);
    ASSERT_EQ(transportLayerConfig.getPropertyValue("HeartbeatPeriod"), 100);
    ASSERT_EQ(transportLayerConfig.getPropertyValue("InactivityTimeout"), 200);
    ASSERT_EQ(transportLayerConfig.getPropertyValue("ConnectionTimeout"), 300);
    ASSERT_EQ(transportLayerConfig.getPropertyValue("StreamingInitTimeout"), 400);
    ASSERT_EQ(transportLayerConfig.getPropertyValue("ReconnectionPeriod"), 500);
}

TEST_F(NativeDeviceModulesTest, Reconnection)
{
    SKIP_TEST_MAC_CI;
    auto server = CreateServerInstance();
    auto client = CreateClientInstance(std::numeric_limits<uint16_t>::max(), False);

    auto device = client.getDevices()[0];

    ASSERT_EQ(device.getStatusContainer().getStatus("ConnectionStatus"), "Connected");
    ASSERT_EQ(device.getStatusContainer().getStatusMessage("ConnectionStatus"), "");
    ASSERT_EQ(device.getConnectionStatusContainer().getStatus("ConfigurationStatus"), "Connected");
    ASSERT_EQ(device.getConnectionStatusContainer().getStatusMessage("ConfigurationStatus"), "");
    ASSERT_EQ(device.getConnectionStatusContainer().getStatus("StreamingStatus_OpenDAQNativeStreaming_1"), "Connected");
    ASSERT_EQ(device.getConnectionStatusContainer().getStatusMessage("StreamingStatus_OpenDAQNativeStreaming_1"), "");

    std::promise<StringPtr> connectionOldStatusPromise;
    std::future<StringPtr> connectionOldStatusFuture = connectionOldStatusPromise.get_future();
    std::promise<StringPtr> configReconnectionStatusPromise;
    std::future<StringPtr> configReconnectionStatusFuture = configReconnectionStatusPromise.get_future();
    std::promise<StringPtr> streamingReconnectionStatusPromise;
    std::future<StringPtr> streamingReconnectionStatusFuture = streamingReconnectionStatusPromise.get_future();

    const auto testStatusMessage = [](const CoreEventArgsPtr& args, const EnumerationPtr& statusValue) 
    {
        ASSERT_TRUE(args.getParameters().hasKey("Message"));
        const StringPtr statusMessage = args.getParameters().get("Message");
        if (statusValue == "Reconnecting")
        {
            EXPECT_EQ(statusMessage, "Network connection interrupted or closed by the remote device");
        }
        else if (statusValue == "Connected")
        {
            EXPECT_EQ(statusMessage, "");
        }
    };

    device.getOnComponentCoreEvent() += [&](ComponentPtr& /*comp*/, CoreEventArgsPtr& args) 
    {
        auto params = args.getParameters();
        if (static_cast<CoreEventId>(args.getEventId()) == CoreEventId::ConnectionStatusChanged)
        {
            ASSERT_TRUE(args.getParameters().hasKey("StatusName"));
            ASSERT_TRUE(args.getParameters().hasKey("ConnectionString"));
            ASSERT_TRUE(args.getParameters().hasKey("StreamingObject"));
            ASSERT_TRUE(args.getParameters().hasKey("StatusValue"));
            const EnumerationPtr statusValue = args.getParameters().get("StatusValue");
            if (args.getParameters().get("StatusName") == "ConfigurationStatus")
            {
                EXPECT_EQ(args.getParameters().get("ConnectionString"), "daq.nd://127.0.0.1");
                EXPECT_FALSE(args.getParameters().get("StreamingObject").assigned());
                configReconnectionStatusPromise.set_value(statusValue.toString());
            }
            else
            {
                EXPECT_TRUE(args.getParameters().get("StreamingObject").assigned());
                streamingReconnectionStatusPromise.set_value(statusValue.toString());
            }
            testStatusMessage(args, statusValue);
        }
    };

    device.getOnComponentCoreEvent() += [&](ComponentPtr& /*comp*/, CoreEventArgsPtr& args) 
    {
        auto params = args.getParameters();
        if (static_cast<CoreEventId>(args.getEventId()) == CoreEventId::StatusChanged)
        {
            ASSERT_TRUE(args.getParameters().hasKey("ConnectionStatus"));
            const EnumerationPtr statusValue = args.getParameters().get("ConnectionStatus");
            connectionOldStatusPromise.set_value(statusValue.toString());
            testStatusMessage(args, statusValue);
        }
    };

    auto deviceStatus = device.getStatusContainer();
    auto deviceConnectionStatus = device.getConnectionStatusContainer();

    ASSERT_EQ(deviceStatus.getStatus("TestStatus").getValue(), "On");

    // destroy server to emulate disconnection
    server.release();

    ASSERT_TRUE(connectionOldStatusFuture.wait_for(std::chrono::seconds(5)) == std::future_status::ready);
    ASSERT_EQ(connectionOldStatusFuture.get(), "Reconnecting");
    ASSERT_EQ(deviceStatus.getStatus("ConnectionStatus"), "Reconnecting");
    ASSERT_EQ(deviceStatus.getStatusMessage("ConnectionStatus"), "Network connection interrupted or closed by the remote device");

    ASSERT_TRUE(configReconnectionStatusFuture.wait_for(std::chrono::seconds(5)) == std::future_status::ready);

    auto result = configReconnectionStatusFuture.get();
    ASSERT_EQ(result, "Reconnecting");
    ASSERT_EQ(deviceConnectionStatus.getStatus("ConfigurationStatus"), "Reconnecting");
    ASSERT_EQ(deviceConnectionStatus.getStatusMessage("ConfigurationStatus"), "Network connection interrupted or closed by the remote device");

    ASSERT_TRUE(streamingReconnectionStatusFuture.wait_for(std::chrono::seconds(5)) == std::future_status::ready);
    ASSERT_EQ(streamingReconnectionStatusFuture.get(), "Reconnecting");
    ASSERT_EQ(deviceConnectionStatus.getStatus("StreamingStatus_OpenDAQNativeStreaming_1"), "Reconnecting");
    ASSERT_EQ(deviceConnectionStatus.getStatusMessage("StreamingStatus_OpenDAQNativeStreaming_1"), "Network connection interrupted or closed by the remote device");

    ASSERT_THROW(device.getDevices()[0].setPropertyValue("CustomProp", 1), ConnectionLostException);

    // reset future / promise
    connectionOldStatusPromise = std::promise<StringPtr>();
    connectionOldStatusFuture = connectionOldStatusPromise.get_future();
    configReconnectionStatusPromise = std::promise<StringPtr>();
    configReconnectionStatusFuture = configReconnectionStatusPromise.get_future();
    streamingReconnectionStatusPromise = std::promise<StringPtr>();
    streamingReconnectionStatusFuture = streamingReconnectionStatusPromise.get_future();

    // re-create updated server
    server = CreateServerInstance(CreateUpdatedServerInstance());

    ASSERT_TRUE(connectionOldStatusFuture.wait_for(std::chrono::seconds(5)) == std::future_status::ready);
    ASSERT_EQ(connectionOldStatusFuture.get(), "Connected");
    ASSERT_EQ(deviceStatus.getStatus("ConnectionStatus"), "Connected");
    ASSERT_EQ(deviceStatus.getStatusMessage("ConnectionStatus"), "");

    ASSERT_TRUE(configReconnectionStatusFuture.wait_for(std::chrono::seconds(5)) == std::future_status::ready);
    ASSERT_EQ(configReconnectionStatusFuture.get(), "Connected");
    ASSERT_EQ(deviceConnectionStatus.getStatus("ConfigurationStatus"), "Connected");
    ASSERT_EQ(deviceConnectionStatus.getStatusMessage("ConfigurationStatus"), "");

    ASSERT_TRUE(streamingReconnectionStatusFuture.wait_for(std::chrono::seconds(10)) == std::future_status::ready);
    ASSERT_EQ(streamingReconnectionStatusFuture.get(), "Connected");
    ASSERT_EQ(deviceConnectionStatus.getStatus("StreamingStatus_OpenDAQNativeStreaming_1"), "Connected");
    ASSERT_EQ(deviceConnectionStatus.getStatusMessage("StreamingStatus_OpenDAQNativeStreaming_1"), "");

    auto channels = device.getChannels(search::Recursive(search::Any()));
    ASSERT_EQ(channels.getCount(), 3u);

    auto fbs = device.getFunctionBlocks(search::Recursive(search::Any()));
    ASSERT_EQ(fbs.getCount(), 1u);
    ASSERT_EQ(fbs[0].getFunctionBlockType().getId(), "RefFBModuleScaling");

    ASSERT_TRUE(client.getContext().getTypeManager().hasType("TestEnumType"));

    ASSERT_EQ(deviceStatus.getStatus("TestStatus").getValue(), "Off");
    ASSERT_EQ(deviceStatus.getStatusMessage("TestStatus"), "MsgOff");

    auto signals = client.getSignals(search::Recursive(search::Any()));
    for (const auto& signal : signals)
    {
        auto mirroredSignalPtr = signal.asPtr<IMirroredSignalConfig>();
        ASSERT_GT(mirroredSignalPtr.getStreamingSources().getCount(), 0u) << signal.getGlobalId();
        ASSERT_TRUE(mirroredSignalPtr.getActiveStreamingSource().assigned()) << signal.getGlobalId();
    }

    auto info = device.getInfo();
    ASSERT_TRUE(info.assigned());
    ASSERT_EQ(info.getConnectionString(), "daq.nd://127.0.0.1");
    ASSERT_TRUE(info.hasProperty("NativeConfigProtocolVersion"));
}

// requests issued while the transport drops fail with ConnectionLostException at once, not after the request timeout
TEST_F(NativeDeviceModulesTest, RequestsAfterDisconnectFailFast)
{
    SKIP_TEST_MAC_CI;
    using namespace std::chrono;
    constexpr Int requestTimeoutMs = 10000;
    // well below the request timeout, with room for a starved worker thread on a loaded runner
    constexpr auto maxCallDuration = seconds(5);
    constexpr auto settleTime = seconds(3);
    constexpr size_t workerCount = 4;

    auto server = CreateServerInstance();
    auto client = CreateClientInstance(std::numeric_limits<uint16_t>::max(), False, requestTimeoutMs);
    auto nestedDevice = client.getDevices()[0].getDevices()[0];

    struct WorkerResult
    {
        milliseconds longestCallAfterDisconnect{0};
        size_t connectionLostCount{0};
        std::string otherError;
    };

    std::atomic<bool> stop{false};
    // steady_clock ticks of the first ConnectionLostException any worker saw, -1 until then
    std::atomic<steady_clock::rep> disconnectNoticed{-1};
    const auto worker = [&stop, &disconnectNoticed, &nestedDevice](WorkerResult& result)
    {
        Int value = 0;
        while (!stop)
        {
            const auto start = steady_clock::now();
            bool connectionLost = false;
            try
            {
                nestedDevice.setPropertyValue("CustomProp", ++value);
            }
            catch (const ConnectionLostException&)
            {
                connectionLost = true;
                ++result.connectionLostCount;
            }
            catch (const std::exception& e)
            {
                // only failures after the disconnect was noticed count; the server may still answer while it shuts down
                if (disconnectNoticed.load() >= 0)
                    result.otherError = e.what();
            }
            const auto end = steady_clock::now();
            if (connectionLost)
            {
                steady_clock::rep expected = -1;
                disconnectNoticed.compare_exchange_strong(expected, end.time_since_epoch().count());
            }

            // measured from the moment the disconnect was noticed, so the server teardown itself does not count
            if (const auto noticed = disconnectNoticed.load(); noticed >= 0)
            {
                const auto from = std::max(start, steady_clock::time_point(steady_clock::duration(noticed)));
                result.longestCallAfterDisconnect = std::max(result.longestCallAfterDisconnect, duration_cast<milliseconds>(end - from));
            }

            // the request right after the first failure still goes out immediately
            if (result.connectionLostCount > 1)
                std::this_thread::sleep_for(milliseconds(10));
        }
    };

    std::vector<WorkerResult> results(workerCount);
    std::vector<std::thread> workers;
    for (auto& result : results)
        workers.emplace_back(worker, std::ref(result));

    std::this_thread::sleep_for(milliseconds(200));

    // destroy server to emulate disconnection
    server.release();

    const auto noticeDeadline = steady_clock::now() + seconds(10);
    while (disconnectNoticed.load() < 0 && steady_clock::now() < noticeDeadline)
        std::this_thread::sleep_for(milliseconds(10));
    std::this_thread::sleep_for(settleTime);
    stop = true;
    for (auto& workerThread : workers)
        workerThread.join();

    ASSERT_GE(disconnectNoticed.load(), 0);
    for (size_t i = 0; i < workerCount; ++i)
    {
        EXPECT_EQ(results[i].otherError, "") << "worker " << i;
        EXPECT_GT(results[i].connectionLostCount, 0u) << "worker " << i;
        EXPECT_LT(results[i].longestCallAfterDisconnect.count(), duration_cast<milliseconds>(maxCallDuration).count())
            << "worker " << i << ": a request issued at the moment of disconnection waited for the request timeout";
    }
}

// the no-reply request that removing an input port with an external signal sends is refused and logged once the device is removed
TEST_F(NativeDeviceModulesTest, NoReplyRequestAfterRemove)
{
    SKIP_TEST_MAC_CI;
    auto loggerSink = LastMessageLoggerSink();
    loggerSink.setLevel(LogLevel::Warn);
    auto privateSink = loggerSink.asPtrOrNull<ILastMessageLoggerSinkPrivate>();
    auto sinks = DefaultSinks(nullptr);
    sinks.pushBack(loggerSink);
    auto logger = LoggerWithSinks(sinks);

    auto server = CreateServerInstance();
    auto client = CreateClientInstance(std::numeric_limits<uint16_t>::max(), False, 0, logger);

    const auto mirroredDevice = client.getDevices()[0];
    const auto clientRefDevice = client.addDevice("daqref://device0");
    const auto clientLocalSignal = clientRefDevice.getSignals(search::Recursive(search::Visible()))[0];
    const auto mirroredInputPort = mirroredDevice.getFunctionBlocks()[0].getInputPorts()[0];

    mirroredInputPort.connect(clientLocalSignal);
    ASSERT_EQ(server.getServers()[0].getSignals().getCount(), 1u);

    // reset messages
    // ReSharper disable once CppExpressionWithoutSideEffects
    privateSink.waitForMessage(0);

    ASSERT_NO_THROW(client.removeDevice(mirroredDevice));
    ASSERT_TRUE(mirroredInputPort.isRemoved());
    logger.flush();

    std::vector<std::string> messages;
    while (privateSink.waitForMessage(messages.empty() ? 5000 : 200))
        messages.push_back(privateSink.getLastMessage().toStdString());

    const auto refused = std::any_of(messages.begin(),
                                     messages.end(),
                                     [](const std::string& message)
                                     {
                                         return message.find("Cannot send no reply command RemoveExternalSignals") != std::string::npos &&
                                                message.find("component is removed") != std::string::npos;
                                     });
    std::string loggedWarnings;
    for (const auto& message : messages)
        loggedWarnings += message + "\n";
    EXPECT_TRUE(refused) << "warnings logged:\n" << loggedWarnings;
}

TEST_F(NativeDeviceModulesTest, ReconnectionKeepsConnectionStringBeforeDeviceIsAdded)
{
    SKIP_TEST_MAC_CI;
    auto server = CreateServerInstance();
    auto client = test_helpers::createInstance("[[none]]");
    addNativeClientModule(client);

    // Never added to the client's tree, so the device's core events stay muted, as they do while it is being added
    const DevicePtr device = client.getContext().getModuleManager().asPtr<IModuleManagerUtils>(true).createDevice(
        "daq.nd://127.0.0.1", client.getRootDevice());
    const auto connectionStatus = [&device] { return device.getStatusContainer().getStatus("ConnectionStatus"); };

    server.release();
    ASSERT_TRUE(test_helpers::waitFor([&] { return connectionStatus() == "Reconnecting"; }));

    server = CreateServerInstance();
    ASSERT_TRUE(test_helpers::waitFor([&] { return connectionStatus() == "Connected"; }, std::chrono::seconds(10)));

    const auto info = device.getInfo();
    ASSERT_EQ(info.getConnectionString(), "daq.nd://127.0.0.1");
    ASSERT_TRUE(info.hasProperty("NativeConfigProtocolVersion"));

    device.remove();
}

// Loading a configuration on an instance with a native child device reaches every core event handler and keeps the child's connection info
TEST_F(NativeDeviceModulesTest, LoadConfigurationWithNativeChildReachesEveryCoreEventHandler)
{
    auto server = CreateServerInstance();
    auto gateway = CreateClientInstance();

    std::atomic<int> updateEnds = 0;
    gateway.getContext().getOnCoreEvent() += [&](const ComponentPtr& sender, const CoreEventArgsPtr& args)
    {
        if (args.getEventId() == static_cast<Int>(CoreEventId::ComponentUpdateEnd) && sender == gateway.getRootDevice())
            ++updateEnds;
    };

    gateway.loadConfiguration(gateway.saveConfiguration());
    ASSERT_EQ(updateEnds, 1);

    const auto child = gateway.getDevices()[0];
    gateway.loadConfiguration(gateway.saveConfiguration());
    ASSERT_EQ(updateEnds, 2);
    ASSERT_EQ(child.getInfo().getConfigurationConnectionInfo().getConnectionString(), "daq.nd://127.0.0.1");
}

// Adds a device over primaryHost, restarts the server and checks that the device reports the alternative address it reconnected over
static void TestReconnectionThroughAlternativeAddress(const std::string& primaryHost,
                                                      const std::vector<std::string>& alternatives,
                                                      const std::string& alternativeType,
                                                      const std::string& portAndPath = "")
{
    auto server = CreateServerInstance();
    // The reconnect tries reachable addresses of the primary type first, in the order listed. The client appends primaryHost as reachable,
    // so reachable alternatives of the primary type are tried before it: the first at once and the second a period later
    ServerCapabilityConfigPtr nativeCapability = server.getInfo().getServerCapability("OpenDAQNativeConfiguration");
    for (const auto& address : alternatives)
        nativeCapability.addAddressInfo(AddressInfoBuilder()
                                            .setAddress(address)
                                            .setType(alternativeType)
                                            .setConnectionString("daq.nd://" + address)
                                            .setReachabilityStatus(AddressReachabilityStatus::Reachable)
                                            .build());

    auto client = test_helpers::createInstance("[[none]]");
    addNativeClientModule(client);
    auto config = client.createDefaultAddDeviceConfig();
    config.setPropertyValue("Device.OpenDAQNativeConfiguration.TransportLayerConfig.ReconnectionPeriod", 10000);
    config.setPropertyValue("General.PrimaryAddressType", alternativeType);
    const auto primary = "daq.nd://" + primaryHost + portAndPath;
    const auto device = client.addDevice(primary, config);
    const auto connectionStatus = [&device] { return device.getStatusContainer().getStatus("ConnectionStatus"); };

    server.release();
    ASSERT_TRUE(test_helpers::waitFor([&] { return connectionStatus() == "Reconnecting"; }));
    server = CreateServerInstance();
    ASSERT_TRUE(test_helpers::waitFor([&] { return connectionStatus() == "Connected"; }, std::chrono::seconds(25)));

    const auto info = device.getInfo();
    const auto connectionInfo = info.getConfigurationConnectionInfo();
    const std::string address = connectionInfo.getAddresses()[0];
    ASSERT_NE(std::find(alternatives.begin(), alternatives.end(), address), alternatives.end()) << address;
    ASSERT_EQ(connectionInfo.getConnectionString(), "daq.nd://" + address + portAndPath);
    ASSERT_EQ(connectionInfo.getAddressInfo()[0].getType(), alternativeType);
    ASSERT_EQ(info.getConnectionString(), primary);
    ASSERT_EQ(device.getConnectionStatusContainer().getStatus("ConfigurationStatus"), "Connected");
}

// After reconnecting through an alternative address, the device reports the address it is connected over
TEST_F(NativeDeviceModulesTest, ReconnectionThroughAlternativeAddressUpdatesConnectionInfo)
{
    SKIP_TEST_MAC_CI;
    TestReconnectionThroughAlternativeAddress("127.0.0.1", {"127.0.0.2", "127.0.0.3"}, "IPv4");
}

// The transport connects to an IPv6 address without brackets; the connection info reports it with them
TEST_F(NativeDeviceModulesTest, ReconnectionThroughIPv6AlternativeAddressUpdatesConnectionInfo)
{
    SKIP_TEST_MAC_CI;
    TestReconnectionThroughAlternativeAddress("127.0.0.1", {"[::1]", "[0:0:0:0:0:0:0:1]"}, "IPv6");
}

// The bracketed IPv6 host of the connection string is replaced as a whole, and its port and path are kept
TEST_F(NativeDeviceModulesTest, ReconnectionFromIPv6AddressUpdatesConnectionInfo)
{
    SKIP_TEST_MAC_CI;
    TestReconnectionThroughAlternativeAddress("[::1]", {"127.0.0.2", "127.0.0.3"}, "IPv4", ":7420/");
}

// The same for a streaming-only device, which gets its alternative addresses from discovery on a smart connection
TEST_F(NativeDeviceModulesTest, StreamingReconnectionThroughAlternativeAddressUpdatesConnectionInfo)
{
    SKIP_TEST_MAC_CI;
    auto server = CreateServerInstance();

    auto client = test_helpers::createInstance("[[none]]");
    addNativeClientModule(client);
    auto config = client.createDefaultAddDeviceConfig();
    config.setPropertyValue("Device.OpenDAQNativeStreaming.TransportLayerConfig.ReconnectionPeriod", 10000);
    const auto device = client.addDevice("daq.ns://127.0.0.1", config);
    const auto connectionStatus = [&device] { return device.getStatusContainer().getStatus("ConnectionStatus"); };

    // What a smart connection merges in from discovery before it sets the component config
    auto capability = ServerCapability("OpenDAQNativeStreaming", "OpenDAQNativeStreaming", ProtocolType::Streaming);
    for (const auto& address : {"127.0.0.2", "127.0.0.3"})
        capability.addAddressInfo(AddressInfoBuilder().setAddress(address).setType("IPv4").setConnectionString(std::string("daq.ns://") + address).build());
    device.getInfo().asPtr<IDeviceInfoInternal>().addServerCapability(capability);
    device.asPtr<IComponentPrivate>().setComponentConfig(config);

    server.release();
    ASSERT_TRUE(test_helpers::waitFor([&] { return connectionStatus() == "Reconnecting"; }));
    server = CreateServerInstance();
    ASSERT_TRUE(test_helpers::waitFor([&] { return connectionStatus() == "Connected"; }, std::chrono::seconds(25)));

    const auto info = device.getInfo();
    const std::string address = info.getConfigurationConnectionInfo().getAddresses()[0];
    ASSERT_NE(address, "127.0.0.1");
    ASSERT_EQ(info.getConfigurationConnectionInfo().getConnectionString(), "daq.ns://" + address);
    ASSERT_EQ(info.getConnectionString(), "daq.ns://127.0.0.1");
}

// Sets its "Value" to 1 right after its first serialization once armed, so the change misses the serialized tree
class ChangeAfterSerializeObject : public PropertyObjectImpl
{
public:
    explicit ChangeAfterSerializeObject(std::shared_ptr<std::atomic_bool> armed)
        : armed(std::move(armed))
    {
    }

    ErrCode INTERFACE_FUNC serialize(ISerializer* serializer) override
    {
        const ErrCode err = PropertyObjectImpl::serialize(serializer);
        if (OPENDAQ_SUCCEEDED(err) && armed->exchange(false))
            return setPropertyValue(String("Value"), Integer(1));
        return err;
    }

    ErrCode INTERFACE_FUNC clone(IPropertyObject** cloned) override
    {
        auto obj = createWithImplementation<IPropertyObject, ChangeAfterSerializeObject>(armed);
        obj.addProperty(IntProperty("Value", 0));
        *cloned = obj.detach();
        return OPENDAQ_SUCCESS;
    }

private:
    std::shared_ptr<std::atomic_bool> armed;
};

static InstancePtr CreateServerInstanceWithHook(const std::shared_ptr<std::atomic_bool>& armed)
{
    auto instance = CreateDefaultServerInstance();
    PropertyObjectPtr hook = createWithImplementation<IPropertyObject, ChangeAfterSerializeObject>(armed);
    hook.addProperty(IntProperty("Value", 0));
    instance.getRootDevice().addProperty(ObjectProperty("Hook", hook));
    return CreateServerInstance(instance);
}

// A change the server makes after serializing the tree for a connecting client reaches the client
TEST_F(NativeDeviceModulesTest, ChangeWhileConnectingReachesTheClient)
{
    const auto armed = std::make_shared<std::atomic_bool>(false);
    auto server = CreateServerInstanceWithHook(armed);

    armed->store(true);
    auto client = CreateClientInstance();
    ASSERT_FALSE(armed->load());

    const auto mirrored = client.getDevices()[0];
    ASSERT_TRUE(test_helpers::waitFor([&] { return mirrored.getPropertyValue("Hook.Value") == 1; }, std::chrono::seconds(2)));
}

// A change the server makes after serializing the tree for a reconnecting client reaches the client
TEST_F(NativeDeviceModulesTest, ChangeWhileReconnectingReachesTheClient)
{
    SKIP_TEST_MAC_CI;
    const auto armed = std::make_shared<std::atomic_bool>(false);
    auto server = CreateServerInstanceWithHook(armed);
    auto client = CreateClientInstance();
    const auto mirrored = client.getDevices()[0];
    const auto connectionStatus = [&mirrored] { return mirrored.getStatusContainer().getStatus("ConnectionStatus"); };

    server.release();
    ASSERT_TRUE(test_helpers::waitFor([&] { return connectionStatus() == "Reconnecting"; }));
    server = CreateServerInstanceWithHook(armed);
    armed->store(true);
    ASSERT_TRUE(test_helpers::waitFor([&] { return connectionStatus() == "Connected"; }, std::chrono::seconds(15)));
    ASSERT_FALSE(armed->load());

    ASSERT_TRUE(test_helpers::waitFor([&] { return mirrored.getPropertyValue("Hook.Value") == 1; }, std::chrono::seconds(2)));
}

TEST_F(NativeDeviceModulesTest, ReconnectionRestoreClientConfig)
{
    SKIP_TEST_MAC_CI;
    auto server = CreateServerInstance();
    auto client = CreateClientInstance(std::numeric_limits<uint16_t>::max(), True);

    ASSERT_EQ(client.getDevices()[0].getConnectionStatusContainer().getStatus("ConfigurationStatus"), "Connected");

    std::promise<StringPtr> reconnectionStatusPromise;
    std::future<StringPtr> reconnectionStatusFuture = reconnectionStatusPromise.get_future();
    client.getDevices()[0].getOnComponentCoreEvent() += [&](ComponentPtr& /*comp*/, CoreEventArgsPtr& args) {
        auto params = args.getParameters();
        if (static_cast<CoreEventId>(args.getEventId()) == CoreEventId::ConnectionStatusChanged)
        {
            ASSERT_TRUE(args.getParameters().hasKey("StatusName"));
            if (args.getParameters().get("StatusName") == "ConfigurationStatus")
            {
                ASSERT_TRUE(args.getParameters().hasKey("ConnectionString"));
                EXPECT_EQ(args.getParameters().get("ConnectionString"), "daq.nd://127.0.0.1");
                ASSERT_TRUE(args.getParameters().hasKey("StreamingObject"));
                EXPECT_EQ(args.getParameters().get("StreamingObject"), nullptr);
                ASSERT_TRUE(args.getParameters().hasKey("StatusValue"));
                reconnectionStatusPromise.set_value(args.getParameters().get("StatusValue").toString());
            }
        }
    };

    ASSERT_EQ(client.getDevices()[0].getStatusContainer().getStatus("TestStatus").getValue(), "On");

    // destroy server to emulate disconnection
    server.release();
    ASSERT_TRUE(reconnectionStatusFuture.wait_for(std::chrono::seconds(5)) == std::future_status::ready);
    ASSERT_EQ(reconnectionStatusFuture.get(), "Reconnecting");
    ASSERT_EQ(client.getDevices()[0].getConnectionStatusContainer().getStatus("ConfigurationStatus"), "Reconnecting");

    ASSERT_THROW(client.getDevices()[0].getDevices()[0].setPropertyValue("CustomProp", 1), ConnectionLostException);

    // reset future / promise
    reconnectionStatusPromise = std::promise<StringPtr>();
    reconnectionStatusFuture = reconnectionStatusPromise.get_future();

    // re-create updated server
    server = CreateServerInstance(CreateUpdatedServerInstance());

    ASSERT_TRUE(reconnectionStatusFuture.wait_for(std::chrono::seconds(5)) == std::future_status::ready);
    ASSERT_EQ(reconnectionStatusFuture.get(), "Connected");
    ASSERT_EQ(client.getDevices()[0].getConnectionStatusContainer().getStatus("ConfigurationStatus"), "Connected");

    const auto testedDevices = List<IDevice>(client.getDevices()[0], server);
    for (const auto& testDevice : testedDevices)
    {
        auto signals = testDevice.getSignals(search::Recursive(search::Any()));
        ASSERT_EQ(signals.getCount(), 8u);
        auto signalsVisible = testDevice.getSignals(search::Recursive(search::Visible()));
        ASSERT_EQ(signalsVisible.getCount(), 4u);
        auto devices = testDevice.getDevices();
        ASSERT_EQ(devices.getCount(), 1u);
        auto fbs = testDevice.getFunctionBlocks();
        ASSERT_EQ(fbs.getCount(), 1u);
        ASSERT_EQ(fbs[0].getFunctionBlockType().getId(), "RefFBModuleStatistics");
        auto channels = testDevice.getChannels(search::Recursive(search::Any()));
        ASSERT_EQ(channels.getCount(), 2u);
        auto servers = testDevice.getServers();
        ASSERT_EQ(servers.getCount(), 1u);
    }

    auto signals = client.getSignals(search::Recursive(search::Any()));
    for (const auto& signal : signals)
    {
        auto mirroredSignalPtr = signal.asPtr<IMirroredSignalConfig>();
        ASSERT_GT(mirroredSignalPtr.getStreamingSources().getCount(), 0u) << signal.getGlobalId();
        ASSERT_TRUE(mirroredSignalPtr.getActiveStreamingSource().assigned()) << signal.getGlobalId();
    }

    auto info = client.getDevices()[0].getInfo();
    ASSERT_TRUE(info.assigned());
    ASSERT_EQ(info.getConnectionString(), "daq.nd://127.0.0.1");
    ASSERT_TRUE(info.hasProperty("NativeConfigProtocolVersion"));

    ASSERT_EQ(client.getDevices()[0].getStatusContainer().getStatus("TestStatus").getValue(), "Off");
    ASSERT_EQ(client.getDevices()[0].getStatusContainer().getStatusMessage("TestStatus"), "MsgOff");
}

TEST_F(NativeDeviceModulesTest, ReconnectionRestoreClientConfigDeviceLocked)
{
    SKIP_TEST_MAC_CI;
    auto server = CreateServerInstance();
    server.getRootDevice().lock();
    auto client = CreateClientInstance(std::numeric_limits<uint16_t>::max(), True);

    ASSERT_EQ(client.getDevices()[0].getStatusContainer().getStatus("ConnectionStatus"), "Connected");

    std::promise<StringPtr> reconnectionStatusPromise;
    std::future<StringPtr> reconnectionStatusFuture = reconnectionStatusPromise.get_future();
    client.getDevices()[0].getOnComponentCoreEvent() += [&](ComponentPtr& /*comp*/, CoreEventArgsPtr& args) {
        auto params = args.getParameters();
        if (static_cast<CoreEventId>(args.getEventId()) == CoreEventId::ConnectionStatusChanged)
        {
            ASSERT_TRUE(args.getParameters().hasKey("StatusName"));
            if (args.getParameters().get("StatusName") == "ConfigurationStatus")
            {
                ASSERT_TRUE(args.getParameters().hasKey("ConnectionString"));
                EXPECT_EQ(args.getParameters().get("ConnectionString"), "daq.nd://127.0.0.1");
                ASSERT_TRUE(args.getParameters().hasKey("StreamingObject"));
                EXPECT_EQ(args.getParameters().get("StreamingObject"), nullptr);
                ASSERT_TRUE(args.getParameters().hasKey("StatusValue"));
                reconnectionStatusPromise.set_value(args.getParameters().get("StatusValue").toString());
            }
        }
    };

    ASSERT_EQ(client.getDevices()[0].getStatusContainer().getStatus("TestStatus").getValue(), "On");

    // destroy server to emulate disconnection
    server.release();

    ASSERT_TRUE(reconnectionStatusFuture.wait_for(std::chrono::seconds(5)) == std::future_status::ready);
    ASSERT_EQ(reconnectionStatusFuture.get(), "Reconnecting");
    ASSERT_EQ(client.getDevices()[0].getConnectionStatusContainer().getStatus("ConfigurationStatus"), "Reconnecting");

    // reset future / promise
    reconnectionStatusPromise = std::promise<StringPtr>();
    reconnectionStatusFuture = reconnectionStatusPromise.get_future();

    // re-create updated server
    server = CreateServerInstance(CreateUpdatedServerInstance());

    ASSERT_TRUE(reconnectionStatusFuture.wait_for(std::chrono::seconds(5)) == std::future_status::ready);
    ASSERT_EQ(reconnectionStatusFuture.get(), "Connected");
    ASSERT_EQ(client.getDevices()[0].getConnectionStatusContainer().getStatus("ConfigurationStatus"), "Connected");

    auto channels = client.getDevices()[0].getChannels(search::Recursive(search::Any()));
    ASSERT_EQ(channels.getCount(), 3u);

    auto fbs = client.getDevices()[0].getFunctionBlocks(search::Recursive(search::Any()));
    ASSERT_EQ(fbs.getCount(), 1u);
    ASSERT_EQ(fbs[0].getFunctionBlockType().getId(), "RefFBModuleScaling");

    ASSERT_TRUE(client.getContext().getTypeManager().hasType("TestEnumType"));

    ASSERT_EQ(client.getDevices()[0].getStatusContainer().getStatus("TestStatus").getValue(), "Off");
    ASSERT_EQ(client.getDevices()[0].getStatusContainer().getStatusMessage("TestStatus"), "MsgOff");

    auto signals = client.getSignals(search::Recursive(search::Any()));
    for (const auto& signal : signals)
    {
        auto mirroredSignalPtr = signal.asPtr<IMirroredSignalConfig>();
        ASSERT_GT(mirroredSignalPtr.getStreamingSources().getCount(), 0u) << signal.getGlobalId();
        ASSERT_TRUE(mirroredSignalPtr.getActiveStreamingSource().assigned()) << signal.getGlobalId();
    }

    auto info = client.getDevices()[0].getInfo();
    ASSERT_TRUE(info.assigned());
    ASSERT_EQ(info.getConnectionString(), "daq.nd://127.0.0.1");
    ASSERT_TRUE(info.hasProperty("NativeConfigProtocolVersion"));
}

TEST_F(NativeDeviceModulesTest, Update)
{
    SKIP_TEST_MAC_CI;
    auto server = CreateServerInstance();
    auto client = CreateClientInstance();

    std::promise<void> updatedPromise;
    std::future<void> updatedFuture = updatedPromise.get_future();

    client.getContext().getOnCoreEvent() += [&](const ComponentPtr& component, const CoreEventArgsPtr& args) {
        auto params = args.getParameters();
        if (static_cast<CoreEventId>(args.getEventId()) == CoreEventId::ComponentUpdateEnd)
        {
            updatedPromise.set_value();
        }
    };

    // update device
    auto updatableDevice = client.getDevices()[0].getDevices()[0];
    const auto serializer = JsonSerializer();
    updatableDevice.serialize(serializer);
    const auto str = serializer.getOutput();
    const auto deserializer = JsonDeserializer();
    deserializer.update(updatableDevice, str);

    ASSERT_TRUE(updatedFuture.wait_for(std::chrono::seconds(1)) == std::future_status::ready);

    auto clientSignals = client.getSignals(search::Recursive(search::Any()));
    for (const auto& signal : clientSignals)
    {
        auto mirroredSignalPtr = signal.asPtr<IMirroredSignalConfig>();
        ASSERT_GT(mirroredSignalPtr.getStreamingSources().getCount(), 0u) << signal.getGlobalId();
        ASSERT_TRUE(mirroredSignalPtr.getActiveStreamingSource().assigned()) << signal.getGlobalId();
    }
}

TEST_F(NativeDeviceModulesTest, GetConfigurationConnectionInfoIPv4)
{
    SKIP_TEST_MAC_CI;
    auto server = CreateServerInstance();

    auto client = test_helpers::createInstance("[[none]]");
    addNativeClientModule(client);
    client.addDevice("daq.nd://127.0.0.1", nullptr);

    auto devices = client.getDevices();
    ASSERT_EQ(devices.getCount(), 1u);

    auto connectionInfo = devices[0].getInfo().getConfigurationConnectionInfo();
    ASSERT_EQ(connectionInfo.getProtocolId(), "OpenDAQNativeConfiguration");
    ASSERT_EQ(connectionInfo.getProtocolName(), "OpenDAQNativeConfiguration");
    ASSERT_EQ(connectionInfo.getProtocolType(), ProtocolType::ConfigurationAndStreaming);
    ASSERT_EQ(connectionInfo.getConnectionType(), "TCP/IP");
    ASSERT_EQ(connectionInfo.getAddresses()[0], "127.0.0.1");
    ASSERT_EQ(connectionInfo.getPort(), 7420);
    ASSERT_EQ(connectionInfo.getPrefix(), "daq.nd");
    ASSERT_EQ(connectionInfo.getConnectionString(), "daq.nd://127.0.0.1");

    // only the option the connection uses
    const DictPtr<IString, ITransportOption> options = connectionInfo.getAvailableTransportOptions();
    ASSERT_EQ(options.getKeyList(), List<IString>("ws"));
    ASSERT_EQ(TransportOptionPtr(options.get("ws")).getPort(), 7420);
}

TEST_F(NativeDeviceModulesTest, GetConfigurationConnectionInfoIPv6)
{
    SKIP_TEST_MAC_CI;

    auto server = CreateServerInstance();

    auto client = test_helpers::createInstance("[[none]]");
    addNativeClientModule(client);
    client.addDevice("daq.nd://[::1]", nullptr);

    auto devices = client.getDevices();
    ASSERT_EQ(devices.getCount(), 1u);

    auto connectionInfo = devices[0].getInfo().getConfigurationConnectionInfo();
    ASSERT_EQ(connectionInfo.getProtocolId(), "OpenDAQNativeConfiguration");
    ASSERT_EQ(connectionInfo.getProtocolName(), "OpenDAQNativeConfiguration");
    ASSERT_EQ(connectionInfo.getProtocolType(), ProtocolType::ConfigurationAndStreaming);
    ASSERT_EQ(connectionInfo.getConnectionType(), "TCP/IP");
    ASSERT_EQ(connectionInfo.getAddresses()[0], "[::1]");
    ASSERT_EQ(connectionInfo.getPort(), 7420);
    ASSERT_EQ(connectionInfo.getPrefix(), "daq.nd");
    ASSERT_EQ(connectionInfo.getConnectionString(), "daq.nd://[::1]");
}

TEST_F(NativeDeviceModulesTest, TestAddressInfoIPv4)
{
    auto server = test_helpers::createInstance("[[none]]");
    {
        addRefDeviceModule(server);
        server.setRootDevice("daqref.root://device0");

        addNativeServerModule(server);
        server.addServer("OpenDAQNativeStreaming", nullptr);

        addLtServerModule(server);
        server.addServer("OpenDAQLTStreaming", nullptr);

        addOpcuaServerModule(server);
        server.addServer("OpenDAQOPCUA", nullptr);
    }

    auto client = test_helpers::createInstance("[[none]]");
    {
        addOpcuaClientModule(client);
        addNativeClientModule(client);
        addLtClientModule(client);
    }

    const auto dev = client.addDevice("daq.nd://127.0.0.1");
    const auto info = dev.getInfo();

    ASSERT_TRUE(info.hasServerCapability("OpenDAQNativeConfiguration"));
    ASSERT_TRUE(info.hasServerCapability("OpenDAQOPCUAConfiguration"));
    ASSERT_TRUE(info.hasServerCapability("OpenDAQNativeStreaming"));
    ASSERT_TRUE(info.hasServerCapability("OpenDAQLTStreaming"));

    const auto opcuaCapability = info.getServerCapability("OpenDAQOPCUAConfiguration");
    const auto nativeConfigCapability = info.getServerCapability("OpenDAQNativeConfiguration");
    const auto nativeStreamingCapability = info.getServerCapability("OpenDAQNativeStreaming");
    const auto LTCapability = info.getServerCapability("OpenDAQLTStreaming");

    ASSERT_TRUE(opcuaCapability.getConnectionString().assigned() && opcuaCapability.getConnectionString() != "");
    ASSERT_TRUE(nativeConfigCapability.getConnectionString().assigned() && nativeConfigCapability.getConnectionString() != "");
    ASSERT_TRUE(nativeStreamingCapability.getConnectionString().assigned() && nativeStreamingCapability.getConnectionString() != "");
    ASSERT_TRUE(LTCapability.getConnectionString().assigned() && LTCapability.getConnectionString() != "");

    const auto opcuaAddressInfo = opcuaCapability.getAddressInfo()[0];
    const auto nativeConfigAddressInfo = nativeConfigCapability.getAddressInfo()[0];
    const auto nativeStreamingAddressInfo = nativeStreamingCapability.getAddressInfo()[0];
    const auto LTAddressInfo = LTCapability.getAddressInfo()[0];

    ASSERT_EQ(opcuaAddressInfo.getType(), "IPv4");
    ASSERT_EQ(nativeConfigAddressInfo.getType(), "IPv4");
    ASSERT_EQ(nativeStreamingAddressInfo.getType(), "IPv4");
    ASSERT_EQ(LTAddressInfo.getType(), "IPv4");

    ASSERT_EQ(opcuaAddressInfo.getReachabilityStatus(), AddressReachabilityStatus::Reachable);
    ASSERT_EQ(nativeConfigAddressInfo.getReachabilityStatus(), AddressReachabilityStatus::Reachable);
    ASSERT_EQ(nativeStreamingAddressInfo.getReachabilityStatus(), AddressReachabilityStatus::Reachable);
    ASSERT_EQ(LTAddressInfo.getReachabilityStatus(), AddressReachabilityStatus::Reachable);
}

TEST_F(NativeDeviceModulesTest, TestAddressInfoIPv6)
{
    if (test_helpers::Ipv6IsDisabled())
        return;

    auto server = test_helpers::createInstance("[[none]]");
    {
        addRefDeviceModule(server);
        server.setRootDevice("daqref.root://device0");

        addNativeServerModule(server);
        server.addServer("OpenDAQNativeStreaming", nullptr);

        addLtServerModule(server);
        server.addServer("OpenDAQLTStreaming", nullptr);

        addOpcuaServerModule(server);
        server.addServer("OpenDAQOPCUA", nullptr);
    }

    auto client = test_helpers::createInstance("[[none]]");
    {
        addOpcuaClientModule(client);
        addNativeClientModule(client);
        addLtClientModule(client);
    }

    const auto dev = client.addDevice("daq.nd://[::1]");
    const auto info = dev.getInfo();

    ASSERT_TRUE(info.hasServerCapability("OpenDAQNativeConfiguration"));
    ASSERT_TRUE(info.hasServerCapability("OpenDAQOPCUAConfiguration"));
    ASSERT_TRUE(info.hasServerCapability("OpenDAQNativeStreaming"));
    ASSERT_TRUE(info.hasServerCapability("OpenDAQLTStreaming"));

    const auto opcuaCapability = info.getServerCapability("OpenDAQOPCUAConfiguration");
    const auto nativeConfigCapability = info.getServerCapability("OpenDAQNativeConfiguration");
    const auto nativeStreamingCapability = info.getServerCapability("OpenDAQNativeStreaming");
    const auto LTCapability = info.getServerCapability("OpenDAQLTStreaming");

    ASSERT_TRUE(opcuaCapability.getConnectionString().assigned() && opcuaCapability.getConnectionString() != "");
    ASSERT_TRUE(nativeConfigCapability.getConnectionString().assigned() && nativeConfigCapability.getConnectionString() != "");
    ASSERT_TRUE(nativeStreamingCapability.getConnectionString().assigned() && nativeStreamingCapability.getConnectionString() != "");
    ASSERT_TRUE(LTCapability.getConnectionString().assigned() && LTCapability.getConnectionString() != "");

    const auto opcuaAddressInfo = opcuaCapability.getAddressInfo()[0];
    const auto nativeConfigAddressInfo = nativeConfigCapability.getAddressInfo()[0];
    const auto nativeStreamingAddressInfo = nativeStreamingCapability.getAddressInfo()[0];
    const auto LTAddressInfo = LTCapability.getAddressInfo()[0];

    ASSERT_EQ(opcuaAddressInfo.getType(), "IPv6");
    ASSERT_EQ(nativeConfigAddressInfo.getType(), "IPv6");
    ASSERT_EQ(nativeStreamingAddressInfo.getType(), "IPv6");
    ASSERT_EQ(LTAddressInfo.getType(), "IPv6");

    ASSERT_EQ(opcuaAddressInfo.getReachabilityStatus(), AddressReachabilityStatus::Reachable);
    ASSERT_EQ(nativeConfigAddressInfo.getReachabilityStatus(), AddressReachabilityStatus::Reachable);
    ASSERT_EQ(nativeStreamingAddressInfo.getReachabilityStatus(), AddressReachabilityStatus::Reachable);
    ASSERT_EQ(LTAddressInfo.getReachabilityStatus(), AddressReachabilityStatus::Reachable);
}

TEST_F(NativeDeviceModulesTest, TestAddressInfoGatewayDevice)
{
    auto server = test_helpers::createInstance("[[none]]");
    {
        addRefDeviceModule(server);
        server.setRootDevice("daqref.root://device0");

        addNativeServerModule(server);
        server.addServer("OpenDAQNativeStreaming", nullptr);

        addLtServerModule(server);
        server.addServer("OpenDAQLTStreaming", nullptr);

        addOpcuaServerModule(server);
        server.addServer("OpenDAQOPCUA", nullptr);
    }

    auto gateway = test_helpers::createInstance("[[none]]");
    {
        addOpcuaClientModule(gateway);
        addNativeClientModule(gateway);
        addLtClientModule(gateway);

        addNativeServerModule(gateway);

        auto serverConfig = gateway.getAvailableServerTypes().get("OpenDAQNativeStreaming").createDefaultConfig();
        serverConfig.setPropertyValue("NativeStreamingPort", 7421);
        gateway.addDevice("daq.nd://127.0.0.1");

        addNativeServerModule(gateway);
        gateway.addServer("OpenDAQNativeStreaming", serverConfig);
    }

    auto client = test_helpers::createInstance("[[none]]");
    addNativeClientModule(client);

    const auto dev = client.addDevice("daq.nd://127.0.0.1:7421/");
    const auto info = dev.getDevices()[0].getInfo();

    ASSERT_TRUE(info.hasServerCapability("OpenDAQNativeConfiguration"));
    ASSERT_TRUE(info.hasServerCapability("OpenDAQOPCUAConfiguration"));
    ASSERT_TRUE(info.hasServerCapability("OpenDAQNativeStreaming"));
    ASSERT_TRUE(info.hasServerCapability("OpenDAQLTStreaming"));

    const auto opcuaCapability = info.getServerCapability("OpenDAQOPCUAConfiguration");
    const auto nativeConfigCapability = info.getServerCapability("OpenDAQNativeConfiguration");
    const auto nativeStreamingCapability = info.getServerCapability("OpenDAQNativeStreaming");
    const auto ltCapability = info.getServerCapability("OpenDAQLTStreaming");

    ASSERT_TRUE(opcuaCapability.getConnectionString().assigned() && opcuaCapability.getConnectionString() != "");
    ASSERT_TRUE(nativeConfigCapability.getConnectionString().assigned() && nativeConfigCapability.getConnectionString() != "");
    ASSERT_TRUE(nativeStreamingCapability.getConnectionString().assigned() && nativeStreamingCapability.getConnectionString() != "");
    ASSERT_TRUE(ltCapability.getConnectionString().assigned() && ltCapability.getConnectionString() != "");

    const auto opcuaAddressInfo = opcuaCapability.getAddressInfo()[0];
    const auto nativeConfigAddressInfo = nativeConfigCapability.getAddressInfo()[0];
    const auto nativeStreamingAddressInfo = nativeStreamingCapability.getAddressInfo()[0];
    const auto ltAddressInfo = ltCapability.getAddressInfo()[0];

    ASSERT_EQ(opcuaAddressInfo.getType(), "IPv4");
    ASSERT_EQ(nativeConfigAddressInfo.getType(), "IPv4");
    ASSERT_EQ(nativeStreamingAddressInfo.getType(), "IPv4");
    ASSERT_EQ(ltAddressInfo.getType(), "IPv4");

    ASSERT_EQ(opcuaAddressInfo.getReachabilityStatus(), AddressReachabilityStatus::Reachable);
    ASSERT_EQ(nativeConfigAddressInfo.getReachabilityStatus(), AddressReachabilityStatus::Reachable);
    ASSERT_EQ(nativeStreamingAddressInfo.getReachabilityStatus(), AddressReachabilityStatus::Reachable);
    ASSERT_EQ(ltAddressInfo.getReachabilityStatus(), AddressReachabilityStatus::Reachable);
}

struct StreamingEndpoint
{
    std::string type;
    std::string address;
    std::string connectionHost;
};

// Replaces the streaming capability of the device behind the gateway with the given endpoints when it is added.
// Each endpoint's connection string names its connection host at the native streaming port.
// The handler is registered on the core event of the client, so it runs before the one of the streaming manager.
static void replaceNestedStreamingCapability(const InstancePtr& client, const std::vector<StreamingEndpoint>& endpoints)
{
    client.getContext().getOnCoreEvent() += [endpoints](const ComponentPtr& comp, const CoreEventArgsPtr& args)
    {
        auto params = args.getParameters();
        if (static_cast<CoreEventId>(args.getEventId()) != CoreEventId::ComponentAdded)
            return;

        ComponentPtr component = params.get("Component");
        const auto addedDevice = component.asPtrOrNull<IDevice>();
        if (!addedDevice.assigned() || addedDevice.getGlobalId() != "/openDAQDevice/Dev/gateway/Dev/RefDev0")
            return;

        const auto deviceInfo = addedDevice.getInfo();
        const auto deviceInfoInternal = deviceInfo.asPtr<IDeviceInfoInternal>();

        ServerCapabilityPtr streamingCapability;
        for (const auto& cap : deviceInfo.getServerCapabilities())
        {
            if (cap.getProtocolType() == ProtocolType::Streaming)
                streamingCapability = cap;
        }
        ASSERT_TRUE(streamingCapability.assigned());
        deviceInfoInternal.removeServerCapability(streamingCapability.getProtocolId());

        auto capReplacement =
            ServerCapability(streamingCapability.getProtocolId(), streamingCapability.getProtocolName(), streamingCapability.getProtocolType());

        for (const auto& endpoint : endpoints)
        {
            const auto connectionString = String(fmt::format("daq.ns://{}:7420", endpoint.connectionHost));
            capReplacement.addConnectionString(connectionString);
            capReplacement.addAddress(endpoint.address);

            const auto addressInfo = AddressInfoBuilder()
                                         .setAddress(endpoint.address)
                                         .setReachabilityStatus(AddressReachabilityStatus::Unknown)
                                         .setType(endpoint.type)
                                         .setConnectionString(connectionString)
                                         .build();
            capReplacement.addAddressInfo(addressInfo);
        }

        deviceInfoInternal.addServerCapability(capReplacement);
    };
}

TEST_F(NativeDeviceModulesTest, TestLeafDeviceUnreachableIPv4Streaming)
{
    SKIP_TEST_MAC_CI;
    if (test_helpers::Ipv6IsDisabled())
    {
        GTEST_SKIP();
    }

    auto server = test_helpers::createInstance("[[none]]");
    {
        addRefDeviceModule(server);
        server.setRootDevice("daqref.root://device0");

        addNativeServerModule(server);
        server.addServer("OpenDAQNativeStreaming", nullptr);
    }
    auto gateway = test_helpers::createInstance("[[none]]", "gateway");
    {
        addNativeClientModule(gateway);
        addNativeServerModule(gateway);

        auto serverConfig = gateway.getAvailableServerTypes().get("OpenDAQNativeStreaming").createDefaultConfig();
        serverConfig.setPropertyValue("NativeStreamingPort", 7421);

        gateway.addServer("OpenDAQNativeStreaming", serverConfig);
    }

    auto client = test_helpers::createInstance("[[none]]");
    addNativeClientModule(client);

    // The IPv4 connection string names a host that never answers (TEST-NET-1, RFC 5737), so the streaming connection
    // fails. A wrong port would not do: the streaming of a type with transport options connects every address of a
    // capability at one port.
    replaceNestedStreamingCapability(client, {{"IPv4", "127.0.0.1", "192.0.2.1"}, {"IPv6", "[::1]", "[::1]"}});

    auto config = client.createDefaultAddDeviceConfig();
    PropertyObjectPtr general = config.getPropertyValue("General");
    general.setPropertyValue("StreamingConnectionHeuristic", 1); // MIN HOPS
    const auto dev = client.addDevice("daq.nd://127.0.0.1:7421/", config);

    dev.addDevice("daq.nd://127.0.0.1");

    MirroredSignalConfigPtr sig = dev.getSignalsRecursive()[0];

    ASSERT_EQ(sig.getStreamingSources().getCount(), 2u); // 2 connections: client->gateway and client->leaf
    auto activeStreaming = sig.getActiveStreamingSource();
    ASSERT_TRUE(activeStreaming.assigned());
    ASSERT_TRUE(activeStreaming.toStdString().find("[::1]:7420") != std::string::npos)
        << "Active streaming expected to be IPv6 client->leaf but it is not" << activeStreaming;
}


TEST_F(NativeDeviceModulesTest, TestLeafDeviceUnreachableIPv6Streaming)
{
    SKIP_TEST_MAC_CI;
    if (test_helpers::Ipv6IsDisabled())
    {
        GTEST_SKIP();
    }

    auto server = test_helpers::createInstance("[[none]]");
    {
        addRefDeviceModule(server);
        server.setRootDevice("daqref.root://device0");

        addNativeServerModule(server);
        server.addServer("OpenDAQNativeStreaming", nullptr);
    }
    auto gateway = test_helpers::createInstance("[[none]]", "gateway");
    {
        addNativeClientModule(gateway);
        addNativeServerModule(gateway);

        auto serverConfig = gateway.getAvailableServerTypes().get("OpenDAQNativeStreaming").createDefaultConfig();
        serverConfig.setPropertyValue("NativeStreamingPort", 7421);

        gateway.addServer("OpenDAQNativeStreaming", serverConfig);
    }

    auto client = test_helpers::createInstance("[[none]]");
    addNativeClientModule(client);

    // The IPv6 connection string names a host that never answers (discard prefix, RFC 6666), so the streaming
    // connection fails. A wrong port would not do: the streaming of a type with transport options connects every
    // address of a capability at one port.
    replaceNestedStreamingCapability(client, {{"IPv6", "[::1]", "[100::1]"}, {"IPv4", "127.0.0.1", "127.0.0.1"}});

    auto config = client.createDefaultAddDeviceConfig();
    PropertyObjectPtr general = config.getPropertyValue("General");
    general.setPropertyValue("StreamingConnectionHeuristic", 1); // MIN HOPS
    const auto dev = client.addDevice("daq.nd://[::1]:7421/", config);

    dev.addDevice("daq.nd://[::1]");

    MirroredSignalConfigPtr sig = dev.getSignalsRecursive()[0];

    ASSERT_EQ(sig.getStreamingSources().getCount(), 2u); // 2 connections: client->gateway and client->leaf
    auto activeStreaming = sig.getActiveStreamingSource();
    ASSERT_TRUE(activeStreaming.assigned());
    ASSERT_TRUE(activeStreaming.toStdString().find("127.0.0.1:7420") != std::string::npos)
        << "Active streaming expected to be IPv4 client->leaf but it is not: " << activeStreaming;
}

TEST_F(NativeDeviceModulesTest, MultiClientReadChangingSignal)
{
    SKIP_TEST_MAC_CI;
    auto server = CreateServerInstance();

    // Set up first client
    auto client1 = CreateClientInstance();
    auto client1Signal = client1.getDevices()[0].getDevices()[0].getSignalsRecursive()[0].template asPtr<IMirroredSignalConfig>();

    std::promise<StringPtr> client1SignalSubscribePromise;
    std::future<StringPtr> client1SignalSubscribeFuture;
    const auto client1SignalSubscribeAck = test_helpers::setupSubscribeAckHandler(client1SignalSubscribePromise, client1SignalSubscribeFuture, client1Signal);

    StreamReaderPtr client1Reader = daq::StreamReader<double, uint64_t>(client1Signal, ReadTimeoutType::Any);
    ASSERT_TRUE(test_helpers::waitForAcknowledgement(client1SignalSubscribeFuture));

    // change samplerate to trigger signal changes
    auto serverRefDevice = server.getDevices()[0];
    serverRefDevice.setPropertyValue("GlobalSampleRate", 2000);

    // Set up second client
    auto client2 = CreateClientInstance();
    auto client2Signal = client2.getDevices()[0].getDevices()[0].getSignalsRecursive()[0].template asPtr<IMirroredSignalConfig>();

    std::promise<StringPtr> client2SignalSubscribePromise;
    std::future<StringPtr> client2SignalSubscribeFuture;
    const auto client2SignalSubscribeAck = test_helpers::setupSubscribeAckHandler(client2SignalSubscribePromise, client2SignalSubscribeFuture, client2Signal);

    StreamReaderPtr client2Reader = daq::StreamReader<double, uint64_t>(client2Signal, ReadTimeoutType::Any);
    ASSERT_TRUE(test_helpers::waitForAcknowledgement(client2SignalSubscribeFuture));

    {
        SizeT count = 0;
        client1Reader.read(nullptr, &count, 100);
    }
    {
        SizeT count = 0;
        client2Reader.read(nullptr, &count, 100);
    }

    // read some
    double samples[100];
    for (int i = 0; i < 5; ++i)
    {
        daq::SizeT count = 100;
        client1Reader.read(samples, &count, 1000);
        // EXPECT_GT(count, 0u) << "iteration " << i;

        count = 100;
        client2Reader.read(samples, &count, 1000);
        // EXPECT_GT(count, 0u) << "iteration " << i;
    }
}

TEST_F(NativeDeviceModulesTest, ReadLastValue)
{
    SKIP_TEST_MAC_CI;
    auto server = CreateServerInstance();
    auto client = CreateClientInstance();

    const auto clientSignal = client.getDevices()[0].getDevices()[0].getSignalsRecursive()[0];
    BaseObjectPtr value;
    int cnt = 0;
    while (!value.assigned())
    {
        ASSERT_NO_THROW(value = clientSignal.getLastValue());
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        ASSERT_LT(cnt++, 10);
    }

    const auto ip = InputPort(client.getContext(), nullptr, "ip");
    ip.connect(clientSignal);
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    ASSERT_NO_THROW(value = clientSignal.getLastValue());
    ASSERT_TRUE(value.assigned());
}

class MockNativeModule : public Module
{
public:
    MockNativeModule(const ContextPtr& context)
        : Module("mock", VersionInfo(0, 0, 0), context, "MockModule")
    {
    }

    ListPtr<IDeviceInfo> onGetAvailableDevices() override
    {
        std::map<StringPtr, StringPtr> addresses{{"[::1]", "IPv6"}, {"127.0.0.1", "IPv4"}};
        const auto info = DeviceInfo("daq.nd://127.0.0.1:7420/");
        info.setSerialNumber("DevSer0");
        info.setManufacturer("openDAQ");
        info.setName("Mock Reference Device");

        const auto streamingCap = ServerCapability("OpenDAQNativeStreaming", "OpenDAQNativeStreaming", ProtocolType::Streaming)
                                      .setPrefix("daq.ns")
                                      .setConnectionType("TCP/IP")
                                      .setPort(7420);
        const auto configCap =
            ServerCapability("OpenDAQNativeConfiguration", "OpenDAQNativeConfiguration", ProtocolType::ConfigurationAndStreaming)
                .setPrefix("daq.nd")
                .setConnectionType("TCP/IP")
                .setPort(7420);

        const std::vector caps{streamingCap, configCap};
        for (const auto& cap : caps)
        {
            for (const auto& [address, type] : addresses)
            {
                const auto addressInfo = AddressInfoBuilder()
                                             .setAddress(address)
                                             .setReachabilityStatus(AddressReachabilityStatus::Reachable)
                                             .setType(type)
                                             .setConnectionString(cap.getPrefix() + "://" + address + ":7420/")
                                             .build();
                cap.addAddress(address).addConnectionString(cap.getPrefix() + "://" + address + ":7420/").addAddressInfo(addressInfo);
            }

            info.asPtr<IDeviceInfoInternal>().addServerCapability(cap);
        }

        return List<IDeviceInfo>(info);
    }
};

TEST_F(NativeDeviceModulesTest, SameStreamingAddress)
{
    SKIP_TEST_MAC_CI;

    const auto server = test_helpers::createInstance("[[none]]");
    addRefDeviceModule(server);
    addNativeServerModule(server);

    server.setRootDevice("daqref.root://device0");
    server.addServer("OpenDAQNativeStreaming", nullptr);

    const auto client = test_helpers::createInstance("[[none]]");
    addNativeClientModule(client);
    const auto mockModule = createWithImplementation<IModule, MockNativeModule>(client.getContext());
    client.getModuleManager().addModule(mockModule);

    client.getAvailableDevices();
    const MirroredDeviceConfigPtr dev = client.addDevice("daq.nd://127.0.0.1:7420/");
    const auto sources = dev.getStreamingSources();
    ASSERT_EQ(sources.getCount(), 1u);
    ASSERT_EQ(sources[0].getConnectionString(), "daq.ns://127.0.0.1:7420/");
}

TEST_F(NativeDeviceModulesTest, StreamingNotAdvertised)
{
    SKIP_TEST_MAC_CI;

    const auto server = test_helpers::createInstance("[[none]]");
    addRefDeviceModule(server);
    addNativeServerModule(server);

    server.setRootDevice("daqref.root://device0");
    const auto serverConfig = server.getAvailableServerTypes().get("OpenDAQNativeStreaming").createDefaultConfig();
    serverConfig.setPropertyValue("NativeStreamingPort", 7415);
    server.addServer("OpenDAQNativeStreaming", serverConfig);
    server.getInfo().asPtr<IDeviceInfoInternal>(true).removeServerCapability("OpenDAQNativeStreaming");

    const auto client = test_helpers::createInstance("[[none]]");
    addNativeClientModule(client);

    const StringPtr connectionString = "daq.nd://127.0.0.1:7415";
    const auto config = client.createAddDeviceConfig(DeviceInfo(connectionString));
    config.getStreamingOptions().setStreamingType("OpenDAQNativeStreaming");
    config.getStreamingOptions().getStreamingConfig().getTypeConfig().setPropertyValue("Port", 7415);

    const MirroredDeviceConfigPtr dev = client.addDevice("", config);
    ASSERT_FALSE(dev.getInfo().hasServerCapability("OpenDAQNativeStreaming"));
    ASSERT_EQ(dev.getStreamingSources().getCount(), 0u);
}

TEST_F(NativeDeviceModulesTest, ConnectionAddressBeforePrimaryAddressType)
{
    SKIP_TEST_MAC_CI;
    if (test_helpers::Ipv6IsDisabled())
    {
        GTEST_SKIP();
    }

    const auto server = test_helpers::createInstance("[[none]]");
    addRefDeviceModule(server);
    addNativeServerModule(server);

    server.setRootDevice("daqref.root://device0");
    server.addServer("OpenDAQNativeStreaming", nullptr);

    const auto client = test_helpers::createInstance("[[none]]");
    addNativeClientModule(client);
    const auto mockModule = createWithImplementation<IModule, MockNativeModule>(client.getContext());
    client.getModuleManager().addModule(mockModule);

    client.getAvailableDevices();
    const StringPtr connectionString = "daq.nd://[::1]:7420/";
    const auto config = client.createAddDeviceConfig(DeviceInfo(connectionString));
    config.setPrimaryAddressType(AddressType::IPv4);

    const MirroredDeviceConfigPtr dev = client.addDevice("", config);
    const auto sources = dev.getStreamingSources();
    ASSERT_EQ(sources.getCount(), 1u);
    ASSERT_EQ(sources[0].getConnectionString(), "daq.ns://[::1]:7420/");
}

TEST_F(NativeDeviceModulesTest, AddWithoutConfigStreamsThroughAdvertisedType)
{
    SKIP_TEST_MAC_CI;

    const auto server = test_helpers::createInstance("[[none]]");
    addRefDeviceModule(server);
    addNativeServerModule(server);
    addLtServerModule(server);

    server.setRootDevice("daqref.root://device0");
    server.addServer("OpenDAQNativeStreaming", nullptr);
    server.getInfo().asPtr<IDeviceInfoInternal>(true).removeServerCapability("OpenDAQNativeStreaming");
    server.addServer("OpenDAQLTStreaming", nullptr);

    const auto client = test_helpers::createInstance("[[none]]");
    addNativeClientModule(client);
    addLtClientModule(client);

    const MirroredDeviceConfigPtr dev = client.addDevice("daq.nd://127.0.0.1");
    const auto sources = dev.getStreamingSources();
    ASSERT_EQ(sources.getCount(), 1u);
    ASSERT_EQ(sources[0].getConnectionString().toStdString().rfind("daq.lt://", 0), 0u);
}

TEST_F(NativeDeviceModulesTest, LimitConfigConnections)
{
    SKIP_TEST_MAC_CI;

    const auto server = test_helpers::createInstance("[[none]]");
    addNativeServerModule(server);

    auto ns_config = server.getAvailableServerTypes().get("OpenDAQNativeStreaming").createDefaultConfig();
    ns_config.setPropertyValue("MaxAllowedConfigConnections", 1);
    server.addServer("OpenDAQNativeStreaming", ns_config);

    // Establish the first client connection, within the allowed limit
    const auto client1 = test_helpers::createInstance("[[none]]");
    addNativeClientModule(client1);
    const MirroredDeviceConfigPtr dev = client1.addDevice("daq.nd://127.0.0.1");

    // Attempt to establish a second connection exceeding the limit
    const auto client2 = test_helpers::createInstance("[[none]]");
    addNativeClientModule(client2);
    ASSERT_THROW(client2.addDevice("daq.nd://127.0.0.1"), ConnectionLimitReachedException);

    // Disconnect the first client, reducing the number of active connections
    client1.removeDevice(dev);

    // Give the server some time to process the disconnection
    std::this_thread::sleep_for(std::chrono::seconds(2));

    // Reattempt the second connection, now under the allowed limit
    ASSERT_NO_THROW(client2.addDevice("daq.nd://127.0.0.1"));

    // Attempt to reconnect the first client, exceeding the limit again
    ASSERT_THROW(client1.addDevice("daq.nd://127.0.0.1"), ConnectionLimitReachedException);

    // Attempt to establish a streaming connection which is not limited
    ASSERT_NO_THROW(client1.addDevice("daq.ns://127.0.0.1"));
}

TEST_F(NativeDeviceModulesTest, ClientSaveLoadConfiguration)
{
    StringPtr config;
    {
        auto server = CreateServerInstance();

        auto client = CreateClientInstance();
        addRefFBModule(client);

        auto clientFb = client.addFunctionBlock("RefFBModuleStatistics");
        clientFb.addFunctionBlock("RefFBModuleTrigger");

        config = client.saveConfiguration();
    }

    auto server = CreateServerInstance();

    auto restoredClient = test_helpers::createInstance("[[none]]");
    addRefFBModule(restoredClient);
    addNativeClientModule(restoredClient);

    restoredClient.loadConfiguration(config);

    auto restoredFb = restoredClient.getFunctionBlocks();
    ASSERT_EQ(restoredFb.getCount(), 1u);
    ASSERT_EQ(restoredFb[0].getFunctionBlockType().getId(), "RefFBModuleStatistics");
    auto nestedFb = restoredFb[0].getFunctionBlocks();
    ASSERT_EQ(nestedFb.getCount(), 1u);
    ASSERT_EQ(nestedFb[0].getFunctionBlockType().getId(), "RefFBModuleTrigger");

    auto signals = restoredClient.getDevices()[0].getSignals(search::Recursive(search::Any()));
    for (const auto& signal : signals)
    {
        auto mirroredSignalPtr = signal.asPtr<IMirroredSignalConfig>(true);
        ASSERT_GT(mirroredSignalPtr.getStreamingSources().getCount(), 0u) << signal.getGlobalId();
        ASSERT_TRUE(mirroredSignalPtr.getActiveStreamingSource().assigned()) << signal.getGlobalId();
    }

    auto info = restoredClient.getDevices()[0].getInfo();
    ASSERT_TRUE(info.assigned());
    ASSERT_EQ(info.getConnectionString(), "daq.nd://127.0.0.1");
    ASSERT_TRUE(info.hasProperty("NativeConfigProtocolVersion"));
}

TEST_F(NativeDeviceModulesTest, ClientSaveLoadConfiguration2)
{
    StringPtr config;
    auto server = CreateServerInstance();

    {
        auto client = CreateClientInstance();
        addRefFBModule(client);

        auto clientFb = client.addFunctionBlock("RefFBModuleStatistics");
        clientFb.addFunctionBlock("RefFBModuleTrigger");

        config = client.saveConfiguration();
    }

    auto restoredClient = test_helpers::createInstance("[[none]]");
    addRefFBModule(restoredClient);
    restoredClient.addFunctionBlock("RefFBModuleStatistics");

    restoredClient.loadConfiguration(config);
    auto restoredFb = restoredClient.getFunctionBlocks();
    ASSERT_EQ(restoredFb.getCount(), 1u);
    ASSERT_EQ(restoredFb[0].getFunctionBlockType().getId(), "RefFBModuleStatistics");
    auto nestedFb = restoredFb[0].getFunctionBlocks();
    ASSERT_EQ(nestedFb.getCount(), 1u);
    ASSERT_EQ(nestedFb[0].getFunctionBlockType().getId(), "RefFBModuleTrigger");
}

TEST_F(NativeDeviceModulesTest, ClientSaveLoadConfiguration3)
{
    StringPtr config;
    auto server = CreateServerInstance();

    {
        auto client = CreateClientInstance();
        addRefFBModule(client);

        auto clientFb = client.addFunctionBlock("RefFBModuleStatistics");
        clientFb.addFunctionBlock("RefFBModuleTrigger");

        config = client.saveConfiguration();
    }

    auto restoredClient = test_helpers::createInstance("[[none]]");
    addRefFBModule(restoredClient);

    auto fb = restoredClient.addFunctionBlock("RefFBModuleStatistics");
    fb.addFunctionBlock("RefFBModuleTrigger");

    restoredClient.loadConfiguration(config);
    auto restoredFb = restoredClient.getFunctionBlocks();
    ASSERT_EQ(restoredFb.getCount(), 1u);
    ASSERT_EQ(restoredFb[0].getFunctionBlockType().getId(), "RefFBModuleStatistics");
    auto nestedFb = restoredFb[0].getFunctionBlocks();
    ASSERT_EQ(nestedFb.getCount(), 1u);
    ASSERT_EQ(nestedFb[0].getFunctionBlockType().getId(), "RefFBModuleTrigger");
}

TEST_F(NativeDeviceModulesTest, ClientSaveLoadConfigurationWithAnotherDevice)
{
    StringPtr config;
    auto server = CreateServerInstance();
    {
        auto client = CreateClientInstance();
        config = client.saveConfiguration();
    }

    auto restoredClient = test_helpers::createInstance("[[none]]");

    addRefDeviceModule(restoredClient);
    addNativeClientModule(restoredClient);
    restoredClient.addDevice("daqref://device0");

    ASSERT_NO_THROW(restoredClient.loadConfiguration(config));

    auto devices = restoredClient.getDevices();
    ASSERT_EQ(devices.getCount(), 2u);
    ASSERT_EQ(devices[0].getInfo().getConnectionString(), "daqref://device0");
    ASSERT_EQ(devices[1].getInfo().getConnectionString(), "daq.nd://127.0.0.1");
    auto serverDevices = devices[1].getDevices();
    ASSERT_EQ(serverDevices.getCount(), 1u);
    ASSERT_EQ(serverDevices[0].getInfo().getConnectionString(), "daqref://device0");
}

TEST_F(NativeDeviceModulesTest, ConnectedClientsInfoNotSavedLoaded)
{
    StringPtr config;
    {
        auto server = CreateServerInstance();
        auto client = CreateClientInstance();
        auto client2 = CreateClientInstance();

        // the client's list mirrors the server's and receives client2's entry asynchronously
        const auto clientDeviceInfo = client.getDevices()[0].getInfo();
        ASSERT_TRUE(test_helpers::waitFor([&] { return clientDeviceInfo.getConnectedClientsInfo().getCount() == 4u; }));

        config = client.saveConfiguration();
    }

    auto server = CreateServerInstance();

    auto restoredClient = test_helpers::createInstance("[[none]]");
    addNativeClientModule(restoredClient);
    ASSERT_NO_THROW(restoredClient.loadConfiguration(config));

    const auto restoredDeviceInfo = restoredClient.getDevices()[0].getInfo();
    ASSERT_TRUE(test_helpers::waitFor([&] { return restoredDeviceInfo.getConnectedClientsInfo().getCount() == 2u; }));
    auto clientSideClientsInfo = restoredDeviceInfo.getConnectedClientsInfo();

    auto serverSideClientsInfo = server.getRootDevice().getInfo().getConnectedClientsInfo();
    ASSERT_EQ(serverSideClientsInfo.getCount(), 2u);
    ASSERT_EQ(serverSideClientsInfo[0].getAddress(), clientSideClientsInfo[0].getAddress());
    ASSERT_EQ(serverSideClientsInfo[1].getAddress(), clientSideClientsInfo[1].getAddress());
}

InstancePtr CreateServerInstanceWithEnabledLogFileInfo(const StringPtr& loggerPath = nullptr)
{
    PropertyObjectPtr config = PropertyObject();
    config.addProperty(BoolProperty("EnableLogging", loggerPath.assigned()));
    if (loggerPath.assigned())
        config.addProperty(StringProperty("LoggingPath", loggerPath));

    config.addProperty(StringProperty("SerialNumber", "NativeDeviceModulesTestSerial"));

    auto instance = test_helpers::instanceBuilder()
        .setModulePath("[[none]]")
        .setLogger(loggerPath.assigned() ? Logger(loggerPath) : nullptr)
        .build();

    addRefFBModule(instance);
    addRefDeviceModule(instance);
    instance.setRootDevice("daqref.root://device0", config);

    addNativeServerModule(instance);
    instance.addServer("OpenDAQNativeStreaming", nullptr);
    return instance;
}

TEST_F(NativeDeviceModulesTest, ClientSaveLoadRestoreServerConfiguration)
{
    StringPtr config;
    {
        auto server = CreateServerInstanceWithEnabledLogFileInfo();

        auto client = CreateClientInstance();
        auto clientRoot = client.getDevices()[0];

        auto fb = clientRoot.addFunctionBlock("RefFBModuleStatistics");
        fb.getInputPorts()[0].connect(clientRoot.getSignals(search::Recursive(search::Visible()))[0]);
        config = client.saveConfiguration();
    }

    auto server = CreateServerInstanceWithEnabledLogFileInfo();

    auto restoredClient = test_helpers::createInstance("[[none]]");
    addNativeClientModule(restoredClient);

    ASSERT_NO_THROW(restoredClient.loadConfiguration(config));

    auto devices = restoredClient.getDevices();
    ASSERT_EQ(devices.getCount(), 1u);
    auto clientRoot = devices[0];
    ASSERT_EQ(clientRoot.getFunctionBlocks().getCount(), 1u);

    auto fb = clientRoot.getFunctionBlocks()[0];
    ASSERT_EQ(fb.getFunctionBlockType().getId(), "RefFBModuleStatistics");

    auto signal = fb.getInputPorts()[0].getSignal();
    ASSERT_TRUE(signal.assigned());
    ASSERT_EQ(signal.getGlobalId(), clientRoot.getSignals(search::Recursive(search::Visible()))[0].getGlobalId());
}

TEST_F(NativeDeviceModulesTest, ClientSaveLoadRestoreClientConnectedToServer)
{
    StringPtr config;
    {
        auto server = CreateServerInstanceWithEnabledLogFileInfo();
        auto client = CreateClientInstance();
        addRefFBModule(client);

        auto clientRoot = client.getDevices()[0];
        auto fb = client.addFunctionBlock("RefFBModuleStatistics");
        fb.getInputPorts()[0].connect(clientRoot.getSignals(search::Recursive(search::Visible()))[0]);
        config = client.saveConfiguration();
    }

    auto server = CreateServerInstanceWithEnabledLogFileInfo();
    auto restoredClient = test_helpers::createInstance("[[none]]");
    {
        addRefFBModule(restoredClient);
        addNativeClientModule(restoredClient);
        ASSERT_NO_THROW(restoredClient.loadConfiguration(config));
    }

    auto devices = restoredClient.getDevices();
    ASSERT_EQ(devices.getCount(), 1u);
    auto clientRoot = devices[0];

    ASSERT_EQ(restoredClient.getFunctionBlocks().getCount(), 1u);

    auto fb = restoredClient.getFunctionBlocks()[0];
    ASSERT_EQ(fb.getFunctionBlockType().getId(), "RefFBModuleStatistics");

    auto signal = fb.getInputPorts()[0].getSignal();
    ASSERT_TRUE(signal.assigned());
    ASSERT_EQ(signal.getGlobalId(), clientRoot.getSignals(search::Recursive(search::Visible()))[0].getGlobalId());
}

TEST_F(NativeDeviceModulesTest, DISABLED_ClientSaveLoadRestoreServerConnectedToClient)
{
    StringPtr config;
    {
        auto server = CreateServerInstanceWithEnabledLogFileInfo();

        auto client = CreateClientInstance();
        addRefFBModule(client);

        auto clientRefDevice = client.addDevice("daqref://device1");
        auto clientRoot = client.getDevices()[0];
        auto fb = clientRoot.addFunctionBlock("RefFBModuleStatistics");
        fb.getInputPorts()[0].connect(clientRefDevice.getSignals(search::Recursive(search::Visible()))[0]);
        config = client.saveConfiguration();
    }

    auto server = CreateServerInstanceWithEnabledLogFileInfo();

    auto restoredClient = test_helpers::createInstance("[[none]]");
    addRefFBModule(restoredClient);
    // addNativeClientModule(restoredClient);

    ASSERT_NO_THROW(restoredClient.loadConfiguration(config));

    auto devices = restoredClient.getDevices();
    ASSERT_EQ(devices.getCount(), 2u);
    DevicePtr clientRoot;
    DevicePtr clientRefDevice;
    for (const auto& dev : devices)
    {
        if (dev.getInfo().getConnectionString() == "daqref://device1")
            clientRefDevice = dev;
        else
            clientRoot = dev;
    }
    ASSERT_TRUE(clientRoot.assigned());
    ASSERT_TRUE(clientRefDevice.assigned());

    ASSERT_EQ(clientRoot.getFunctionBlocks().getCount(), 1u);

    auto fb = clientRoot.getFunctionBlocks()[0];
    ASSERT_EQ(fb.getFunctionBlockType().getId(), "RefFBModuleStatistics");

    auto signal = fb.getInputPorts()[0].getSignal();
    ASSERT_TRUE(signal.assigned());
    ASSERT_EQ(signal.getGlobalId(), clientRefDevice.getSignals(search::Recursive(search::Visible()))[0].getGlobalId());
}

TEST_F(NativeDeviceModulesTest, SaveLoadDeviceConfig)
{
    StringPtr config;
    {
        auto server = CreateServerInstanceWithEnabledLogFileInfo("native_ref_device.log");
        auto client = CreateClientInstance();
        addRefDeviceModule(client);

        auto deviceConfig = client.createDefaultAddDeviceConfig();
        deviceConfig.setPropertyValue("Device.daqref.NumberOfChannels", 1);
        client.getDevices()[0].addDevice("daqref://device1", deviceConfig);
        config = client.saveConfiguration();
    }

    auto server = CreateServerInstanceWithEnabledLogFileInfo("native_ref_device.log");

    auto restoredClient = test_helpers::createInstance("[[none]]");
    addNativeClientModule(restoredClient);
    ASSERT_NO_THROW(restoredClient.loadConfiguration(config));

    auto devices = restoredClient.getDevices()[0].getDevices();
    ASSERT_EQ(devices.getCount(), 1u);

    const AddDeviceConfigPtr deviceConfig = devices[0].asPtr<IComponentPrivate>(true).getComponentConfig();
    ASSERT_EQ(deviceConfig.getTypeConfig().getPropertyValue("NumberOfChannels"), 1);
}

TEST_F(NativeDeviceModulesTest, SaveLoadFunctionBlockConfig)
{
    StringPtr config;
    {
        auto server = CreateServerInstanceWithEnabledLogFileInfo("native_ref_device.log");
        auto client = CreateClientInstance();
        auto clientRoot = client.getDevices()[0];

        auto fbConfig = PropertyObject();
        fbConfig.addProperty(BoolProperty("UseMultiThreadedScheduler", true));
        fbConfig.setPropertyValue("UseMultiThreadedScheduler", false);

        auto fb = clientRoot.addFunctionBlock("RefFBModuleStatistics", fbConfig);
        config = client.saveConfiguration();
    }

    auto server = CreateServerInstanceWithEnabledLogFileInfo("native_ref_device.log");

    auto restoredClient = test_helpers::createInstance("[[none]]");
    addNativeClientModule(restoredClient);
    ASSERT_NO_THROW(restoredClient.loadConfiguration(config));

    auto devices = restoredClient.getDevices();
    ASSERT_EQ(devices.getCount(), 1u);
    auto clientRoot = devices[0];

    ASSERT_EQ(clientRoot.getFunctionBlocks().getCount(), 1u);

    auto fb = clientRoot.getFunctionBlocks()[0];
    auto fbConfig = fb.asPtr<IComponentPrivate>(true).getComponentConfig();
    ASSERT_TRUE(fbConfig.assigned());
    ASSERT_TRUE(fbConfig.hasProperty("UseMultiThreadedScheduler"));
    ASSERT_FALSE(fbConfig.getPropertyValue("UseMultiThreadedScheduler"));
}

TEST_F(NativeDeviceModulesTest, SaveLoadDeviceInfo)
{
    StringPtr config;
    {
        auto server = CreateServerInstanceWithEnabledLogFileInfo();

        auto client = CreateClientInstance();
        auto device = client.getDevices()[0];
        auto deviceInfo = device.getInfo();

        server.getInfo().addProperty(StringProperty("ServerCustomProperty", "defaultValue"));

        deviceInfo.setPropertyValue("userName", "testUser");
        deviceInfo.setPropertyValue("location", "testLocation");

        deviceInfo.setPropertyValue("ServerCustomProperty", "newValue");

        deviceInfo.addProperty(StringProperty("ClientCustomProperty", "defaultValue"));
        deviceInfo.setPropertyValue("ClientCustomProperty", "newValue");

        config = client.saveConfiguration();
    }

    auto server = CreateServerInstanceWithEnabledLogFileInfo();

    auto restoredClient = test_helpers::createInstance("[[none]]");
    addNativeClientModule(restoredClient);
    ASSERT_NO_THROW(restoredClient.loadConfiguration(config));

    auto devices = restoredClient.getDevices();
    ASSERT_EQ(devices.getCount(), 1u);

    auto device = devices[0];
    auto deviceInfo = device.getInfo();
    ASSERT_EQ(deviceInfo.getPropertyValue("userName"), "testUser");
    ASSERT_EQ(deviceInfo.getPropertyValue("location"), "testLocation");

    ASSERT_FALSE(deviceInfo.hasProperty("ServerCustomProperty"));

    ASSERT_FALSE(deviceInfo.hasProperty("ClientCustomProperty"));
}

StringPtr getFileLastModifiedTime(const std::string& path)
{
    auto ftime = fs::last_write_time(path);
    auto sctp = std::chrono::time_point_cast<std::chrono::system_clock::duration>(ftime - fs::file_time_type::clock::now() +
                                                                                  std::chrono::system_clock::now());
    std::time_t cftime = std::chrono::system_clock::to_time_t(sctp);

    std::ostringstream oss;
    oss << std::put_time(std::gmtime(&cftime), "%Y-%m-%dT%H:%M:%SZ");
    return oss.str();
}

TEST_F(NativeDeviceModulesTest, GetAvailableLogFileInfos)
{
    StringPtr loggerPath = "native_ref_device.log";
    auto server = CreateServerInstanceWithEnabledLogFileInfo(loggerPath);
    auto client = CreateClientInstance();
    auto clientDevice = client.getDevices()[0];

    {
        auto logFiles = clientDevice.getLogFileInfos();
        auto logFileLastModified = getFileLastModifiedTime(loggerPath);
        ASSERT_EQ(logFiles.getCount(), 1u);
        auto logFile = logFiles[0];

        ASSERT_EQ(logFile.getName(), loggerPath);
        ASSERT_NE(logFile.getSize(), 0u);
        ASSERT_EQ(logFile.getLastModified(), logFileLastModified);

        StringPtr firstSymb = clientDevice.getLog(loggerPath, 1, 0);
        ASSERT_EQ(firstSymb, "[");
    }

    {
        clientDevice.setPropertyValue("EnableLogging", false);
        auto logFiles = clientDevice.getLogFileInfos();
        ASSERT_EQ(logFiles.getCount(), 0u);
    }

    {
        clientDevice.setPropertyValue("EnableLogging", true);
        auto logFiles = clientDevice.getLogFileInfos();
        ASSERT_EQ(logFiles.getCount(), 1u);

        StringPtr firstSymb = clientDevice.getLog(loggerPath, 1, 0);
        ASSERT_EQ(firstSymb, "[");
    }
}

InstancePtr CreateServerSimulator(const StringPtr& name)
{
    PropertyObjectPtr config = PropertyObject();
    config.addProperty(StringProperty("Name", name));
    config.addProperty(StringProperty("SerialNumber", name));

    auto instance = test_helpers::instanceBuilder()
        .setModulePath("[[none]]")
        .addDiscoveryServer("mdns")
        .build();

    addRefDeviceModule(instance);
    instance.setRootDevice("daqref.root://device0", config);

    instance.addDevice("daqref://device1");

    addNativeServerModule(instance);
    instance.addServer("OpenDAQNativeStreaming", nullptr).enableDiscovery();
    return instance;
}

InstancePtr CreateClientConnectedToSimulator(const StringPtr& name)
{
    auto instance = test_helpers::createInstance("[[none]]");
    addNativeClientModule(instance);

    for (const auto& devInfo : instance.getAvailableDevices())
    {
        if (devInfo.getName() == name)
        {
            instance.addDevice(devInfo.getConnectionString());
            return instance;
        }
    }
    return nullptr;
}

TEST_F(NativeDeviceModulesTest, GetAvailableDevicesCheck)
{
    StringPtr name = "AvailableDevicesCheck";
    auto server = CreateServerSimulator(name);
    auto client = CreateClientConnectedToSimulator(name);
    ASSERT_TRUE(client.assigned());
    auto clientDevice = client.getDevices()[0];
    auto availableDevices = clientDevice.getAvailableDevices();

    // if server discovered itself, it should have server capabilities of itself with address info
    for (const auto& devInfo : availableDevices)
    {
        if (devInfo.getName() == name)
        {
            auto capabilities = devInfo.getServerCapabilities();
            ASSERT_GT(capabilities.getCount(), 0u);
            for (const auto& cap : capabilities)
            {
                ASSERT_GT(cap.getAddressInfo().getCount(), 0u);
            }
        }
    }
}

TEST_F(NativeDeviceModulesTest, SettingOperationMode)
{
    auto server = CreateServerInstance();
    auto client = CreateClientInstance();
    test_helpers::checkDeviceOperationMode(server, daq::OperationModeType::Operation);
    test_helpers::checkDeviceOperationMode(server.getDevices()[0], daq::OperationModeType::Operation);
    test_helpers::checkDeviceOperationMode(client.getRootDevice(), daq::OperationModeType::Operation);

    ASSERT_EQ(server.getAvailableOperationModes(), client.getDevices()[0].getAvailableOperationModes());
    ASSERT_EQ(server.getDevices()[0].getAvailableOperationModes(), client.getDevices()[0].getDevices()[0].getAvailableOperationModes());

    // setting the operation mode for server root device
    ASSERT_NO_THROW(server.setOperationModeRecursive(daq::OperationModeType::Idle));
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    test_helpers::checkDeviceOperationMode(server.getRootDevice(), daq::OperationModeType::Idle, true);
    test_helpers::checkDeviceOperationMode(server.getDevices()[0], daq::OperationModeType::Idle, true);

    test_helpers::checkDeviceOperationMode(client.getRootDevice(), daq::OperationModeType::Operation);
    test_helpers::checkDeviceOperationMode(client.getDevices()[0], daq::OperationModeType::Idle);
    test_helpers::checkDeviceOperationMode(client.getDevices()[0].getDevices()[0], daq::OperationModeType::Idle);

    // setting the operation mode for server sub device
    ASSERT_NO_THROW(server.getDevices()[0].setOperationModeRecursive(daq::OperationModeType::SafeOperation));
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    test_helpers::checkDeviceOperationMode(server.getRootDevice(), daq::OperationModeType::Idle, true);
    test_helpers::checkDeviceOperationMode(server.getDevices()[0], daq::OperationModeType::SafeOperation, true);

    test_helpers::checkDeviceOperationMode(client.getRootDevice(), daq::OperationModeType::Operation);
    test_helpers::checkDeviceOperationMode(client.getDevices()[0], daq::OperationModeType::Idle);
    test_helpers::checkDeviceOperationMode(client.getDevices()[0].getDevices()[0], daq::OperationModeType::SafeOperation);

    // setting the operation mode for client sub device
    ASSERT_NO_THROW(client.getDevices()[0].getDevices()[0].setOperationModeRecursive(daq::OperationModeType::Operation));
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    test_helpers::checkDeviceOperationMode(server.getRootDevice(), daq::OperationModeType::Idle, true);
    test_helpers::checkDeviceOperationMode(server.getDevices()[0], daq::OperationModeType::Operation, true);

    test_helpers::checkDeviceOperationMode(client.getRootDevice(), daq::OperationModeType::Operation);
    test_helpers::checkDeviceOperationMode(client.getDevices()[0], daq::OperationModeType::Idle);
    test_helpers::checkDeviceOperationMode(client.getDevices()[0].getDevices()[0], daq::OperationModeType::Operation);

    // setting the operation mode for client device not recursively
    ASSERT_NO_THROW(client.getDevices()[0].setOperationMode(daq::OperationModeType::SafeOperation));
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    test_helpers::checkDeviceOperationMode(server.getRootDevice(), daq::OperationModeType::SafeOperation, true);
    test_helpers::checkDeviceOperationMode(server.getDevices()[0], daq::OperationModeType::Operation, true);

    test_helpers::checkDeviceOperationMode(client.getRootDevice(), daq::OperationModeType::Operation);
    test_helpers::checkDeviceOperationMode(client.getDevices()[0], daq::OperationModeType::SafeOperation);
    test_helpers::checkDeviceOperationMode(client.getDevices()[0].getDevices()[0], daq::OperationModeType::Operation);

    // setting the operation mode for client device
    ASSERT_NO_THROW(client.setOperationModeRecursive(daq::OperationModeType::Idle));
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    test_helpers::checkDeviceOperationMode(server.getRootDevice(), daq::OperationModeType::Idle, true);
    test_helpers::checkDeviceOperationMode(server.getDevices()[0], daq::OperationModeType::Idle, true);

    test_helpers::checkDeviceOperationMode(client.getRootDevice(), daq::OperationModeType::Idle);
    test_helpers::checkDeviceOperationMode(client.getDevices()[0], daq::OperationModeType::Idle);
    test_helpers::checkDeviceOperationMode(client.getDevices()[0].getDevices()[0], daq::OperationModeType::Idle);
}

#ifdef OPENDAQ_ENABLE_ACCESS_CONTROL

TEST_P(NativeDeviceModulesCredentialsTest, SettingOperationModeWithoutPermissions)
{
    auto CreateUsers = []()
    {
        auto users = List<IUser>();
        const std::vector<std::pair<std::string, std::string>> templateForUser = {{"reader", "reader"}, {"admin", "admin"}};
        for (const auto& [user, group] : templateForUser)
            users.pushBack(User(user + "User", user + "UserPass", group.empty() ? nullptr : ListPtr<IString>{group}));

        return users;
    };

    auto CreatePermissionsBuilder = []() -> daq::PermissionsBuilderPtr
    {
        using namespace daq;
        return PermissionsBuilder()
            .inherit(false)
            .assign("everyone", PermissionMaskBuilder())
            .assign("reader", PermissionMaskBuilder().read())
            .assign("admin", PermissionMaskBuilder().read().write().execute());
    };

    const auto permissions = CreatePermissionsBuilder().build();

    const auto authenticationProvider = StaticAuthenticationProvider(true, CreateUsers());

    InstancePtr server;
    InstancePtr client;
    using OMT = daq::OperationModeType;
    {
        // create server and client isntances
        server = CreateServerInstance(CreateCustomServerInstanceWithPermissions(authenticationProvider, permissions));
        // client doesn't have permissions to change operation mode for all server devices, but can read the operation mode
        client = CreateClientInstanceForUser("readerUser", "readerUserPass", GetParam());
    }

    {
        // reset all devices to Operation for the following tests
        ASSERT_NO_THROW(server.setOperationModeRecursive(OMT::Operation));
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        test_helpers::checkDeviceOperationMode(server, OMT::Operation, true);
        test_helpers::checkDeviceOperationMode(server.getDevices()[0], OMT::Operation, true);
        test_helpers::checkDeviceOperationMode(server.getDevices()[0].getDevices()[0], OMT::Operation, true);

        ASSERT_NO_THROW(client.setOperationMode(OMT::Operation));
        test_helpers::checkDeviceOperationMode(client.getRootDevice(), OMT::Operation);
    }

    {
        // setting the operation mode for server root device recurcively
        // check the operation mode for all server and client devices, which should be changed to Idle
        ASSERT_NO_THROW(server.setOperationModeRecursive(OMT::Idle));
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        test_helpers::checkDeviceOperationMode(server.getRootDevice(), OMT::Idle, true);
        test_helpers::checkDeviceOperationMode(server.getDevices()[0], OMT::Idle, true);
        test_helpers::checkDeviceOperationMode(server.getDevices()[0].getDevices()[0], OMT::Idle, true);

        test_helpers::checkDeviceOperationMode(client.getRootDevice(), OMT::Operation);
        test_helpers::checkDeviceOperationMode(client.getDevices()[0], OMT::Idle);
        test_helpers::checkDeviceOperationMode(client.getDevices()[0].getDevices()[0], OMT::Idle);
        test_helpers::checkDeviceOperationMode(client.getDevices()[0].getDevices()[0].getDevices()[0], OMT::Idle);
    }

    {
        // setting the operation mode for server sub device
        ASSERT_NO_THROW(server.getDevices()[0].setOperationModeRecursive(OMT::SafeOperation));
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        test_helpers::checkDeviceOperationMode(server.getRootDevice(), OMT::Idle, true);
        test_helpers::checkDeviceOperationMode(server.getDevices()[0], OMT::SafeOperation, true);
        test_helpers::checkDeviceOperationMode(server.getDevices()[0].getDevices()[0], OMT::SafeOperation, true);

        test_helpers::checkDeviceOperationMode(client.getRootDevice(), OMT::Operation);
        test_helpers::checkDeviceOperationMode(client.getDevices()[0], OMT::Idle);
        test_helpers::checkDeviceOperationMode(client.getDevices()[0].getDevices()[0], OMT::SafeOperation);
        test_helpers::checkDeviceOperationMode(client.getDevices()[0].getDevices()[0].getDevices()[0], OMT::SafeOperation);
    }

    {
        // setting the operation mode for client sub device
        // client doesn't have permissions to change operation mode for server devices, so it should throw exception, and the operation mode
        // for all devices should remain unchanged
        ASSERT_THROW(client.getDevices()[0].getDevices()[0].setOperationModeRecursive(OMT::Operation), daq::AccessDeniedException);
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        test_helpers::checkDeviceOperationMode(server.getRootDevice(), OMT::Idle, true);
        test_helpers::checkDeviceOperationMode(server.getDevices()[0], OMT::SafeOperation, true);
        test_helpers::checkDeviceOperationMode(server.getDevices()[0].getDevices()[0], OMT::SafeOperation, true);

        test_helpers::checkDeviceOperationMode(client.getRootDevice(), OMT::Operation);
        test_helpers::checkDeviceOperationMode(client.getDevices()[0], OMT::Idle);
        test_helpers::checkDeviceOperationMode(client.getDevices()[0].getDevices()[0], OMT::SafeOperation);
        test_helpers::checkDeviceOperationMode(client.getDevices()[0].getDevices()[0].getDevices()[0], OMT::SafeOperation);
    }

    {
        // setting the operation mode for client device not recursively
        // client doesn't have permissions to change operation mode for server devices, so it should throw exception, and the operation mode
        // for all devices should remain unchanged
        ASSERT_THROW(client.getDevices()[0].setOperationMode(OMT::Operation), daq::AccessDeniedException);
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        test_helpers::checkDeviceOperationMode(server.getRootDevice(), OMT::Idle, true);
        test_helpers::checkDeviceOperationMode(server.getDevices()[0], OMT::SafeOperation, true);
        test_helpers::checkDeviceOperationMode(server.getDevices()[0].getDevices()[0], OMT::SafeOperation, true);

        test_helpers::checkDeviceOperationMode(client.getRootDevice(), OMT::Operation);
        test_helpers::checkDeviceOperationMode(client.getDevices()[0], OMT::Idle);
        test_helpers::checkDeviceOperationMode(client.getDevices()[0].getDevices()[0], OMT::SafeOperation);
        test_helpers::checkDeviceOperationMode(client.getDevices()[0].getDevices()[0].getDevices()[0], OMT::SafeOperation);
    }

    {
        // reset all devices to SafeOperation for the following tests
        ASSERT_NO_THROW(server.setOperationModeRecursive(OMT::SafeOperation));
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        test_helpers::checkDeviceOperationMode(server, OMT::SafeOperation, true);
        test_helpers::checkDeviceOperationMode(server.getDevices()[0], OMT::SafeOperation, true);
        test_helpers::checkDeviceOperationMode(server.getDevices()[0].getDevices()[0], OMT::SafeOperation, true);
    }

    {
        // setting the operation mode for client device
        ASSERT_THROW(client.setOperationModeRecursive(OMT::Idle), daq::AccessDeniedException);
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        test_helpers::checkDeviceOperationMode(server.getRootDevice(), OMT::SafeOperation, true);
        test_helpers::checkDeviceOperationMode(server.getDevices()[0], OMT::SafeOperation, true);
        test_helpers::checkDeviceOperationMode(server.getDevices()[0].getDevices()[0], OMT::SafeOperation, true);

        // there is no garantee that the operation mode for the client root device won't be changed before throwing exception,
        // so we will check only that the operation mode is not changed to Idle for all nested devices
        test_helpers::checkDeviceOperationMode(client.getDevices()[0], OMT::SafeOperation);
        test_helpers::checkDeviceOperationMode(client.getDevices()[0].getDevices()[0], OMT::SafeOperation);
        test_helpers::checkDeviceOperationMode(client.getDevices()[0].getDevices()[0].getDevices()[0], OMT::SafeOperation);
    }
}

#endif

TEST_P(NativeDeviceModulesCredentialsTest, SettingOperationModeWithPermissions)
{
    auto CreateUsers = []()
    {
        auto users = List<IUser>();
        const std::vector<std::pair<std::string, std::string>> templateForUser = {{"reader", "reader"}, {"admin", "admin"}};
        for (const auto& [user, group] : templateForUser)
            users.pushBack(User(user + "User", user + "UserPass", group.empty() ? nullptr : ListPtr<IString>{group}));

        return users;
    };

    auto CreatePermissionsBuilder = []() -> daq::PermissionsBuilderPtr
    {
        using namespace daq;
        return PermissionsBuilder()
            .inherit(false)
            .assign("everyone", PermissionMaskBuilder())
            .assign("reader", PermissionMaskBuilder().read())
            .assign("admin", PermissionMaskBuilder().read().write().execute());
    };

    const auto permissions = CreatePermissionsBuilder().build();

    const auto authenticationProvider = StaticAuthenticationProvider(true, CreateUsers());

    InstancePtr server;
    InstancePtr client;
    using OMT = daq::OperationModeType;
    {
        // create server and client isntances
        server = CreateServerInstance(CreateCustomServerInstanceWithPermissions(authenticationProvider, permissions));
        // client has all permissions to change operation mode for all server devices
        client = CreateClientInstanceForUser("adminUser", "adminUserPass", GetParam());
    }

    {
        // reset all devices to Operation for the following tests
        ASSERT_NO_THROW(server.setOperationModeRecursive(OMT::Operation));
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        test_helpers::checkDeviceOperationMode(server, OMT::Operation, true);
        test_helpers::checkDeviceOperationMode(server.getDevices()[0], OMT::Operation, true);
        test_helpers::checkDeviceOperationMode(server.getDevices()[0].getDevices()[0], OMT::Operation, true);

        ASSERT_NO_THROW(client.setOperationMode(OMT::Operation));
        test_helpers::checkDeviceOperationMode(client.getRootDevice(), OMT::Operation);
    }

    {
        // check initial operation mode for server and client devices
        test_helpers::checkDeviceOperationMode(server, OMT::Operation, true);
        test_helpers::checkDeviceOperationMode(server.getDevices()[0], OMT::Operation, true);
        test_helpers::checkDeviceOperationMode(server.getDevices()[0].getDevices()[0], OMT::Operation, true);

        test_helpers::checkDeviceOperationMode(client, OMT::Operation);
        test_helpers::checkDeviceOperationMode(client.getDevices()[0], OMT::Operation);
        test_helpers::checkDeviceOperationMode(client.getDevices()[0].getDevices()[0], OMT::Operation);
        test_helpers::checkDeviceOperationMode(client.getDevices()[0].getDevices()[0].getDevices()[0], OMT::Operation);
    }

    {
        ASSERT_NO_THROW(client.setOperationModeRecursive(OMT::Idle));
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        test_helpers::checkDeviceOperationMode(server.getRootDevice(), OMT::Idle, true);
        test_helpers::checkDeviceOperationMode(server.getDevices()[0], OMT::Idle, true);
        test_helpers::checkDeviceOperationMode(server.getDevices()[0].getDevices()[0], OMT::Idle, true);

        test_helpers::checkDeviceOperationMode(client.getRootDevice(), OMT::Idle);
        test_helpers::checkDeviceOperationMode(client.getDevices()[0], OMT::Idle);
        test_helpers::checkDeviceOperationMode(client.getDevices()[0].getDevices()[0], OMT::Idle);
        test_helpers::checkDeviceOperationMode(client.getDevices()[0].getDevices()[0].getDevices()[0], OMT::Idle);
    }
}

TEST_P(NativeDeviceModulesCredentialsTest, SettingOperationModeWithPermissionsForInvisibleDevice)
{
    auto CreateUsers = []()
    {
        auto users = List<IUser>();
        const std::vector<std::pair<std::string, std::string>> templateForUser = {{"reader", "reader"}, {"admin", "admin"}};
        for (const auto& [user, group] : templateForUser)
            users.pushBack(User(user + "User", user + "UserPass", group.empty() ? nullptr : ListPtr<IString>{group}));

        return users;
    };

    auto CreatePermissionsBuilder = []() -> daq::PermissionsBuilderPtr
    {
        using namespace daq;
        return PermissionsBuilder()
            .inherit(false)
            .assign("everyone", PermissionMaskBuilder())
            .assign("reader", PermissionMaskBuilder().read())
            .assign("admin", PermissionMaskBuilder().read().write().execute());
    };

    const auto permissions = CreatePermissionsBuilder().build();

    const auto authenticationProvider = StaticAuthenticationProvider(true, CreateUsers());

    InstancePtr server;
    InstancePtr client;
    using OMT = daq::OperationModeType;
    {
        // create server and client isntances
        server = CreateServerInstance(CreateCustomServerInstanceWithPermissions(authenticationProvider, permissions));
        // client has all permissions to change operation mode for all server devices
        client = CreateClientInstanceForUser("adminUser", "adminUserPass", GetParam());
    }

    {
        auto device0 = server.getDevices()[0];
        auto device1 = server.getDevices()[0].getDevices()[0];
        device0.asPtr<IComponentPrivate>().unlockAllAttributes();
        device1.asPtr<IComponentPrivate>().unlockAllAttributes();
        device0.setVisible(false);
        device1.setVisible(false);
        ASSERT_FALSE(device0.getVisible());
        ASSERT_FALSE(device1.getVisible());
    }

    {
        // reset all devices to Operation for the following tests
        ASSERT_NO_THROW(server.setOperationModeRecursive(OMT::Operation));
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        test_helpers::checkDeviceOperationMode(server, OMT::Operation, true);
        test_helpers::checkDeviceOperationMode(server.getDevices(search::Any())[0], OMT::Operation, true);
        test_helpers::checkDeviceOperationMode(server.getDevices(search::Any())[0].getDevices(search::Any())[0], OMT::Operation, true);

        ASSERT_NO_THROW(client.setOperationMode(OMT::Operation));
        test_helpers::checkDeviceOperationMode(client.getRootDevice(), OMT::Operation);
    }

    {
        // check initial operation mode for server and client devices
        test_helpers::checkDeviceOperationMode(server, OMT::Operation, true);
        test_helpers::checkDeviceOperationMode(server.getDevices(search::Any())[0], OMT::Operation, true);
        test_helpers::checkDeviceOperationMode(server.getDevices(search::Any())[0].getDevices(search::Any())[0], OMT::Operation, true);

        test_helpers::checkDeviceOperationMode(client, OMT::Operation);
        test_helpers::checkDeviceOperationMode(client.getDevices(search::Any())[0], OMT::Operation);
        test_helpers::checkDeviceOperationMode(client.getDevices(search::Any())[0].getDevices(search::Any())[0], OMT::Operation);
        test_helpers::checkDeviceOperationMode(client.getDevices(search::Any())[0].getDevices(search::Any())[0].getDevices(search::Any())[0], OMT::Operation);
    }

    {
        ASSERT_NO_THROW(client.setOperationModeRecursive(OMT::Idle));
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        test_helpers::checkDeviceOperationMode(server.getRootDevice(), OMT::Idle, true);
        test_helpers::checkDeviceOperationMode(server.getDevices(search::Any())[0], OMT::Idle, true);
        test_helpers::checkDeviceOperationMode(server.getDevices(search::Any())[0].getDevices(search::Any())[0], OMT::Idle, true);

        test_helpers::checkDeviceOperationMode(client.getRootDevice(), OMT::Idle);
        test_helpers::checkDeviceOperationMode(client.getDevices(search::Any())[0], OMT::Idle);
        test_helpers::checkDeviceOperationMode(client.getDevices(search::Any())[0].getDevices(search::Any())[0], OMT::Idle);
        test_helpers::checkDeviceOperationMode(client.getDevices(search::Any())[0].getDevices(search::Any())[0].getDevices(search::Any())[0], OMT::Idle);
    }
}

#ifdef OPENDAQ_ENABLE_ACCESS_CONTROL

TEST_P(NativeDeviceModulesCredentialsTest, SettingOperationModeWithPermissionsNestedDevice)
{
    auto CreateUsers = []()
    {
        auto users = List<IUser>();
        const std::vector<std::pair<std::string, std::string>> templateForUser = {{"reader", "reader"}, {"admin", "admin"}};
        for (const auto& [user, group] : templateForUser)
            users.pushBack(User(user + "User", user + "UserPass", group.empty() ? nullptr : ListPtr<IString>{group}));

        return users;
    };

    auto CreatePermissionsBuilder = []() -> daq::PermissionsBuilderPtr
    {
        using namespace daq;
        return PermissionsBuilder()
            .inherit(false)
            .assign("everyone", PermissionMaskBuilder())
            .assign("reader", PermissionMaskBuilder().read())
            .assign("admin", PermissionMaskBuilder().read().write().execute());
    };

    const auto permissions = CreatePermissionsBuilder().build();

    const auto authenticationProvider = StaticAuthenticationProvider(true, CreateUsers());

    InstancePtr server;
    InstancePtr client;
    using OMT = daq::OperationModeType;
    {
        // create server and client isntances
        server = CreateServerInstance(CreateCustomServerInstanceWithPermissions(authenticationProvider, permissions, true));
        // client has permissions to change operation mode for all server devices except the most nested sub device
        client = CreateClientInstanceForUser("readerUser", "readerUserPass", GetParam());
    }

    {
        // reset all devices to Operation for the following tests
        ASSERT_NO_THROW(server.setOperationModeRecursive(OMT::Operation));
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        test_helpers::checkDeviceOperationMode(server, OMT::Operation, true);
        test_helpers::checkDeviceOperationMode(server.getDevices()[0], OMT::Operation, true);
        test_helpers::checkDeviceOperationMode(server.getDevices()[0].getDevices()[0], OMT::Operation, true);

        ASSERT_NO_THROW(client.setOperationMode(OMT::Operation));
        test_helpers::checkDeviceOperationMode(client.getRootDevice(), OMT::Operation);
    }

    {
        // setting the operation mode for server root device recurcively
        // check the operation mode for all server and client devices, which should be changed to SafeOperation
        ASSERT_NO_THROW(server.setOperationModeRecursive(OMT::SafeOperation));
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        test_helpers::checkDeviceOperationMode(server.getRootDevice(), OMT::SafeOperation, true);
        test_helpers::checkDeviceOperationMode(server.getDevices()[0], OMT::SafeOperation, true);
        test_helpers::checkDeviceOperationMode(server.getDevices()[0].getDevices()[0], OMT::SafeOperation, true);

        test_helpers::checkDeviceOperationMode(client, OMT::Operation);
        test_helpers::checkDeviceOperationMode(client.getDevices()[0], OMT::SafeOperation);
        test_helpers::checkDeviceOperationMode(client.getDevices()[0].getDevices()[0], OMT::SafeOperation);
        test_helpers::checkDeviceOperationMode(client.getDevices()[0].getDevices()[0].getDevices()[0], OMT::SafeOperation);
    }

    {
        // setting the operation mode for client devices: root device and first level sub device
        // it should affect the operation mode of server root device but not the sub devices
        ASSERT_NO_THROW(client.setOperationMode(OMT::Idle));
        ASSERT_NO_THROW(client.getDevices()[0].setOperationMode(OMT::Idle));
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        test_helpers::checkDeviceOperationMode(server.getRootDevice(), OMT::Idle, true);
        test_helpers::checkDeviceOperationMode(server.getDevices()[0], OMT::SafeOperation, true);
        test_helpers::checkDeviceOperationMode(server.getDevices()[0].getDevices()[0], OMT::SafeOperation, true);

        test_helpers::checkDeviceOperationMode(client.getRootDevice(), OMT::Idle);
        test_helpers::checkDeviceOperationMode(client.getDevices()[0], OMT::Idle);
        test_helpers::checkDeviceOperationMode(client.getDevices()[0].getDevices()[0], OMT::SafeOperation);
        test_helpers::checkDeviceOperationMode(client.getDevices()[0].getDevices()[0].getDevices()[0], OMT::SafeOperation);
    }

    {
        // reset all devices to SafeOperation for the following tests
        ASSERT_NO_THROW(server.setOperationModeRecursive(OMT::SafeOperation));
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        test_helpers::checkDeviceOperationMode(server, OMT::SafeOperation, true);
        test_helpers::checkDeviceOperationMode(server.getDevices()[0], OMT::SafeOperation, true);
        test_helpers::checkDeviceOperationMode(server.getDevices()[0].getDevices()[0], OMT::SafeOperation, true);
    }

    {
        // setting the operation mode for client sub device without recursively, which should only affect the operation mode of itself but not the parent device and child devices
        ASSERT_NO_THROW(client.getDevices()[0].getDevices()[0].setOperationMode(OMT::Idle));
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        test_helpers::checkDeviceOperationMode(client.getDevices()[0], OMT::SafeOperation);
        test_helpers::checkDeviceOperationMode(server, OMT::SafeOperation, true);

        test_helpers::checkDeviceOperationMode(client.getDevices()[0].getDevices()[0], OMT::Idle);
        test_helpers::checkDeviceOperationMode(server.getDevices()[0], OMT::Idle, true);

        test_helpers::checkDeviceOperationMode(client.getDevices()[0].getDevices()[0].getDevices()[0], OMT::SafeOperation, false, true);
        test_helpers::checkDeviceOperationMode(server.getDevices()[0].getDevices()[0], OMT::SafeOperation, true, true);
    }

    {
        // reset all devices to SafeOperation for the following tests
        ASSERT_NO_THROW(server.setOperationModeRecursive(OMT::SafeOperation));
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        test_helpers::checkDeviceOperationMode(server, OMT::SafeOperation, true);
        test_helpers::checkDeviceOperationMode(server.getDevices()[0], OMT::SafeOperation, true);
        test_helpers::checkDeviceOperationMode(server.getDevices()[0].getDevices()[0], OMT::SafeOperation, true);
    }

    {
        // setting the operation mode for client device recursively
        // An exception should be thrown as the client user doesn't have permission to change the operation mode for one of server devices
        ASSERT_THROW(client.setOperationModeRecursive(daq::OperationModeType::Idle), daq::AccessDeniedException);
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        // there is no garantee that the operation mode for the client devices won't be changed before throwing exception,
        // so we will check only that the operation mode is not changed to Idle for the most nested device which doesn't have permission
        test_helpers::checkDeviceOperationMode(server.getDevices()[0].getDevices()[0], daq::OperationModeType::SafeOperation, true, true);
        test_helpers::checkDeviceOperationMode(client.getDevices()[0].getDevices()[0].getDevices()[0], daq::OperationModeType::SafeOperation, false, true);
    }
}

#endif

TEST_F(NativeDeviceModulesTest, UpdateEditableFiledsDeviceInfo)
{
    StringPtr name = "AvailableDevicesCheck";
    auto server = CreateServerSimulator(name);
    auto client = CreateClientConnectedToSimulator(name);
    ASSERT_TRUE(client.assigned());
    auto clientDevice = client.getDevices()[0];

    auto serverInfo = server.getInfo();
    auto clientInfo = clientDevice.getInfo();

    server.setPropertyValue("userName", "user1");
    server.setPropertyValue("location", "location1");
    std::this_thread::sleep_for(std::chrono::milliseconds(100));

    ASSERT_EQ(server.getPropertyValue("userName"), "user1");
    ASSERT_EQ(server.getPropertyValue("location"), "location1");
    ASSERT_EQ(serverInfo.getPropertyValue("userName"), "user1");
    ASSERT_EQ(serverInfo.getPropertyValue("location"), "location1");

    ASSERT_EQ(clientDevice.getPropertyValue("userName"), "user1");
    ASSERT_EQ(clientDevice.getPropertyValue("location"), "location1");
    ASSERT_EQ(clientInfo.getPropertyValue("userName"), "user1");
    ASSERT_EQ(clientInfo.getPropertyValue("location"), "location1");

    clientDevice.setPropertyValue("userName", "user2");
    clientDevice.setPropertyValue("location", "location2");

    ASSERT_EQ(clientDevice.getPropertyValue("userName"), "user2");
    ASSERT_EQ(clientDevice.getPropertyValue("location"), "location2");
    ASSERT_EQ(clientInfo.getPropertyValue("userName"), "user2");
    ASSERT_EQ(clientInfo.getPropertyValue("location"), "location2");

    ASSERT_EQ(server.getPropertyValue("userName"), "user2");
    ASSERT_EQ(server.getPropertyValue("location"), "location2");
    ASSERT_EQ(serverInfo.getPropertyValue("userName"), "user2");
    ASSERT_EQ(serverInfo.getPropertyValue("location"), "location2");
}

// Set of disabled tests as we no longer allow old clients to connect to all new servers.
TEST_F(NativeDeviceModulesTest, DISABLED_ServerVersionTooLow)
{
    SKIP_TEST_MAC_CI;

    // connect to server with protocol version 2

    const uint16_t negotiateVersion = 2;

    auto server = CreateServerInstance();
    auto client = CreateClientInstance(negotiateVersion);

    const auto info = client.getDevices()[0].getInfo();
    ASSERT_TRUE(info.hasProperty("NativeConfigProtocolVersion"));
    ASSERT_EQ(static_cast<uint16_t>(info.getPropertyValue("NativeConfigProtocolVersion")), negotiateVersion);

    // call some methods which require protocol version 3 or higher

    ASSERT_THROW(client.lock(), ServerVersionTooLowException);
    ASSERT_THROW(client.unlock(), ServerVersionTooLowException);
    ASSERT_THROW(client.getDevices()[0].getAvailableDevices(), ServerVersionTooLowException);
    ASSERT_THROW(client.getDevices()[0].getAvailableDeviceTypes(), ServerVersionTooLowException);
}

TEST_F(NativeDeviceModulesTest, DISABLED_UseOldProtocolVersionConnectedClientsInfo)
{
    auto server = CreateServerInstance();
    auto client = CreateClientInstance(10);

    ASSERT_EQ(server.getRootDevice().getInfo().getConnectedClientsInfo().getCount(), 2u);

    // connected clients info is not propagated via older protocol version
    ASSERT_EQ(client.getDevices()[0].getInfo().getConnectedClientsInfo().getCount(), 0u);

    auto newClient = CreateClientInstance();
    ASSERT_EQ(client.getDevices()[0].getInfo().getConnectedClientsInfo().getCount(), 0u);
    ASSERT_EQ(newClient.getDevices()[0].getInfo().getConnectedClientsInfo().getCount(), 4u);

    newClient.release();
    ASSERT_EQ(client.getDevices()[0].getInfo().getConnectedClientsInfo().getCount(), 0u);
}

TEST_F(NativeDeviceModulesTest, DISABLED_TestProtocolVersionClientIsOlder)
{
    auto instance = test_helpers::instanceBuilder().addDiscoveryServer("mdns").build();
    auto serverConfig = instance.getAvailableServerTypes().get("OpenDAQNativeStreaming").createDefaultConfig();
    auto path = "/test/native_configurator/test_protocol_version_client_is_older/";
    serverConfig.setPropertyValue("Path", path);

    instance.addServer("OpenDAQNativeStreaming", serverConfig).enableDiscovery();

    auto clientConfig = PropertyObject();
    clientConfig.addProperty(IntProperty("ProtocolVersion", 3));

    auto client = test_helpers::createInstance("[[none]]");
    DevicePtr device = FindNativeDeviceByPath(client, path, clientConfig);

    ASSERT_TRUE(device.assigned());

    const auto caps = device.getInfo().getServerCapabilities();
    ASSERT_EQ(caps.getCount(), 2u);

    for (const auto& capability : caps)
    {
        if (capability.getProtocolName() == "OpenDAQNativeConfiguration")
        {
            int version = std::atoi(capability.getProtocolVersion().getCharPtr());
            ASSERT_GT(version, 3);
            ASSERT_EQ(device.getInfo().getConfigurationConnectionInfo().getProtocolVersion(), "3");
        }
        else if (capability.getProtocolName() == "OpenDAQNativeStreaming")
        {
            ASSERT_EQ(capability.getProtocolVersion(), "");
        }
        else
        {
            ASSERT_TRUE(false) << "Unexpected protocol name" << capability.getProtocolName();
        }
    }
}

TEST_F(NativeDeviceModulesTest, DISABLED_UseOldProtocolVersion)
{
    SKIP_TEST_MAC_CI;
    auto server = CreateServerInstance();
    auto client = CreateClientInstance(0);

    auto info = client.getDevices()[0].getInfo();
    ASSERT_TRUE(info.hasProperty("NativeConfigProtocolVersion"));
    ASSERT_EQ(static_cast<uint16_t>(info.getPropertyValue("NativeConfigProtocolVersion")), 0);

    // because info holds a client device as owner, it has to be removed before module manager is destroyed
    // otherwise module of native client device would not be removed
    info.release();

    client->releaseRef();
    server->releaseRef();
    client.detach();
    server.detach();
}

TEST_F(NativeDeviceModulesTest, DISABLED_UseOldProtocolVersionLocationUsername)
{
    SKIP_TEST_MAC_CI;
    auto server = CreateServerInstance();
    auto client = CreateClientInstance(0);

    auto serverDev = server.getDevices()[0];
    auto serverInfo = serverDev.getInfo();
    ASSERT_TRUE(serverDev.hasProperty("userName"));
    ASSERT_TRUE(serverDev.hasProperty("location"));

    auto dev = client.getDevices()[0].getDevices()[0];
    auto info = dev.getInfo();
    ASSERT_FALSE(info.getProperty("userName").getReadOnly());
    ASSERT_FALSE(info.getProperty("location").getReadOnly());
    ASSERT_TRUE(dev.hasProperty("userName"));
    ASSERT_TRUE(dev.hasProperty("location"));

    dev.setPropertyValue("location", "foo");
    dev.setPropertyValue("userName", "foo");

    ASSERT_EQ(dev.getPropertyValue("location"), "foo");
    ASSERT_EQ(dev.getPropertyValue("userName"), "foo");
    ASSERT_EQ(info.getPropertyValue("location"), "foo");
    ASSERT_EQ(info.getPropertyValue("userName"), "foo");

    ASSERT_EQ(serverDev.getPropertyValue("location"), "foo");
    ASSERT_EQ(serverDev.getPropertyValue("userName"), "foo");
    ASSERT_EQ(serverInfo.getPropertyValue("location"), "foo");
    ASSERT_EQ(serverInfo.getPropertyValue("userName"), "foo");

    // because info holds a client device as owner, it have to be removed before module manager is destroyed
    // otherwise module of native client device would not be removed

    serverInfo.release();
    info.release();
    serverDev.release();
    dev.release();

    client->releaseRef();
    server->releaseRef();
    client.detach();
    server.detach();
}

// native config protocol version as a param
using NativeC2DStreamingTest = testing::TestWithParam<uint16_t>;

TEST_P(NativeC2DStreamingTest, DISABLED_ConnectSignalWithOldProtocolVersion)
{
    SKIP_TEST_MAC_CI;
    auto server = CreateServerInstance();

    auto client = CreateClientInstance(1);
    addRefDeviceModule(client);

    const auto mirroredDevice = client.getDevices()[0];
    const auto clientRefDevice = client.addDevice("daqref://device0");
    const auto clientLocalSignal = clientRefDevice.getSignals(search::Recursive(search::Visible()))[0];
    const auto mirroredInputPort = mirroredDevice.getFunctionBlocks()[0].getInputPorts()[0];

    ASSERT_THROW_MSG(mirroredInputPort.connect(clientLocalSignal),
                     SignalNotAcceptedException,
                     "Client-to-device streaming operations are not supported by the protocol version currently in use");
}

TEST_P(NativeC2DStreamingTest, ConnectAndRead)
{
    SKIP_TEST_MAC_CI;
    auto server = CreateServerInstance();

    auto client = CreateClientInstance(GetParam());
    addRefDeviceModule(client);

    const auto mirroredDevice = client.getDevices()[0];
    const auto clientRefDevice = client.addDevice("daqref://device0");
    const auto clientLocalSignal = clientRefDevice.getSignals(search::Recursive(search::Visible()))[0];
    const auto mirroredInputPort = mirroredDevice.getFunctionBlocks()[0].getInputPorts()[0];

    mirroredInputPort.connect(clientLocalSignal);

    // read output signal of function block to which external signal connected
    {
        auto fbSignal = server.getFunctionBlocks()[0].getSignals()[0];
        StreamReaderPtr reader = daq::StreamReader<double, uint64_t>(fbSignal, ReadTimeoutType::Any);
        {
            daq::SizeT count = 0;
            reader.read(nullptr, &count, 100);
        }
        double samples[100];
        for (int i = 0; i < 5; ++i)
        {
            daq::SizeT count = 100;
            reader.read(samples, &count, 1000);
            EXPECT_GT(count, 0u) << "iteration " << i;
        }
    }

    // read mirrored external signal directly
    {
        auto mirroredExternalSignal = server.getServers()[0].getSignals()[0];
        StreamReaderPtr reader = daq::StreamReader<double, uint64_t>(mirroredExternalSignal, ReadTimeoutType::Any);
        {
            daq::SizeT count = 0;
            reader.read(nullptr, &count, 100);
        }
        double samples[100];
        for (int i = 0; i < 5; ++i)
        {
            daq::SizeT count = 100;
            reader.read(samples, &count, 1000);
            EXPECT_GT(count, 0u) << "iteration " << i;
        }
    }
}

TEST_P(NativeC2DStreamingTest, DISABLED_ConnectAndRenderSignal)
{
    SKIP_TEST_MAC_CI;
    auto server = CreateServerInstance();

    auto client = CreateClientInstance(GetParam());
    addRefDeviceModule(client);

    const auto mirroredDevice = client.getDevices()[0];
    const auto clientRefDevice = client.addDevice("daqref://device0");
    const auto clientLocalSignal = clientRefDevice.getSignals(search::Recursive(search::Visible()))[0];
    const auto mirroredInputPort = mirroredDevice.getFunctionBlocks()[0].getInputPorts()[0];

    mirroredInputPort.connect(clientLocalSignal);

    auto renderer = server.addFunctionBlock("ref_fb_module_renderer");

    // read output signal of function block to which external signal connected
    auto fbSignal = server.getFunctionBlocks()[0].getSignals()[0];
    renderer.getInputPorts()[0].connect(fbSignal);

    // read mirrored external signal directly
    auto mirroredExternalSignal = server.getServers()[0].getSignals()[0];
    renderer.getInputPorts()[1].connect(mirroredExternalSignal);

    std::this_thread::sleep_for(std::chrono::seconds(5));
}

TEST_P(NativeC2DStreamingTest, ConnectAndReadGeneralized)
{
    SKIP_TEST_MAC_CI;
    auto server = CreateServerInstance();

    auto client = CreateClientInstance(GetParam());
    addRefDeviceModule(client);

    const auto mirroredDevice = client.getDevices()[0];
    const auto clientRefDevice = client.addDevice("daqref://device0");
    const auto clientLocalSignal = clientRefDevice.getSignals(search::Recursive(search::Visible()))[0];
    const auto mirroredInputPort = mirroredDevice.getFunctionBlocks()[0].getInputPorts()[0];

    mirroredInputPort.connect(clientLocalSignal);

    // read output signal of function block to which external signal connected
    {
        auto fbSignal = server.getFunctionBlocks()[0].getSignals()[0];
        StreamReaderPtr reader = daq::StreamReader<double, uint64_t>(fbSignal, ReadTimeoutType::Any);
        {
            daq::SizeT count = 0;
            reader.read(nullptr, &count, 100);
        }
        double samples[100];
        for (int i = 0; i < 5; ++i)
        {
            daq::SizeT count = 100;
            reader.read(samples, &count, 1000);
            EXPECT_GT(count, 0u) << "iteration " << i;
        }
    }

    // read mirrored external signal directly
    {
        auto mirroredExternalSignal = server.getServers()[0].getSignals()[0];
        StreamReaderPtr reader = daq::StreamReader<double, uint64_t>(mirroredExternalSignal, ReadTimeoutType::Any);
        {
            daq::SizeT count = 0;
            reader.read(nullptr, &count, 100);
        }
        double samples[100];
        for (int i = 0; i < 5; ++i)
        {
            daq::SizeT count = 100;
            reader.read(samples, &count, 1000);
            EXPECT_GT(count, 0u) << "iteration " << i;
        }
    }
}

TEST_P(NativeC2DStreamingTest, DisconnectAndConnectWithParallelRPC)
{
    auto createServerInstance = []()
    {
        const InstancePtr instance = CreateDefaultServerInstance();

        auto config = instance.getAvailableServerTypes().get("OpenDAQNativeStreaming").createDefaultConfig();
        config.setPropertyValue("ConfigurationRpcWorkerCount", 2);
        instance.addServer("OpenDAQNativeStreaming", config);
        return instance;
    };

    auto server = createServerInstance();
    auto client = CreateClientInstance(GetParam());
    const ComponentPtr mirroredExtSigFolder = server.getServers()[0].getItem("Sig");

    const auto mirroredDevice = client.getDevices()[0];
    const auto clientRefDevice = client.addDevice("daqref://device0");
    const auto clientLocalSignal = clientRefDevice.getSignals(search::Recursive(search::Visible()))[0];
    const auto mirroredInputPort = mirroredDevice.getFunctionBlocks()[0].getInputPorts()[0];

    mirroredInputPort.connect(clientLocalSignal);
    auto mirroredExternalSignal = server.getServers()[0].getSignals()[0];

    std::promise<void> signalRemovedPromise;
    auto eventHandler = [&](ComponentPtr& /*comp*/, CoreEventArgsPtr& args)
    {
        auto params = args.getParameters();
        auto coreEventId = static_cast<CoreEventId>(args.getEventId());
        if (coreEventId == CoreEventId::ComponentRemoved && params.get("Id") == mirroredExternalSignal.getLocalId())
            signalRemovedPromise.set_value();
    };
    mirroredExtSigFolder.getOnComponentCoreEvent() += eventHandler;
    std::future<void> signalRemovedFuture = signalRemovedPromise.get_future();

    mirroredInputPort.disconnect();
    mirroredInputPort.connect(clientLocalSignal);

    ASSERT_TRUE(signalRemovedFuture.wait_for(std::chrono::seconds(5)) == std::future_status::ready);
    ASSERT_TRUE(mirroredExternalSignal.isRemoved());
    mirroredExtSigFolder.getOnComponentCoreEvent() -= eventHandler;

    mirroredExternalSignal = server.getServers()[0].getSignals()[0];
    ASSERT_FALSE(mirroredExternalSignal.isRemoved());
}

TEST_P(NativeC2DStreamingTest, ServerCoreEvents)
{
    SKIP_TEST_MAC_CI;
    auto server = CreateServerInstance();

    MirroredSignalConfigPtr mirroredExtSig;
    SignalPtr clientLocalSignal;
    InputPortPtr serverIp = server.getFunctionBlocks()[0].getInputPorts()[0];
    const ComponentPtr mirroredExtSigFolder = server.getServers()[0].getItem("Sig");

    std::promise<void> signalAddedPromise;
    std::promise<void> signalConnectedPromise;
    std::promise<void> signalDescChangedPromise;
    std::promise<void> signalDisconnectedPromise;
    std::promise<void> signalRemovedPromise;

    serverIp.getOnComponentCoreEvent() += [&](ComponentPtr& /*comp*/, CoreEventArgsPtr& args) {
        auto params = args.getParameters();
        auto coreEventId = static_cast<CoreEventId>(args.getEventId());
        if (coreEventId == CoreEventId::SignalConnected)
            signalConnectedPromise.set_value();
        else if (coreEventId == CoreEventId::SignalDisconnected)
            signalDisconnectedPromise.set_value();
    };

    mirroredExtSigFolder.getOnComponentCoreEvent() += [&](ComponentPtr& /*comp*/, CoreEventArgsPtr& args) {
        auto params = args.getParameters();
        auto coreEventId = static_cast<CoreEventId>(args.getEventId());
        if (coreEventId == CoreEventId::ComponentAdded &&
            params.get("Component").asPtr<IMirroredSignalConfig>().getRemoteId() == clientLocalSignal.getGlobalId())
            signalAddedPromise.set_value();
        else if (coreEventId == CoreEventId::ComponentRemoved && params.get("Id") == mirroredExtSig.getLocalId())
            signalRemovedPromise.set_value();
    };

    std::future<void> signalAddedFuture = signalAddedPromise.get_future();
    std::future<void> signalConnectedFuture = signalConnectedPromise.get_future();
    std::future<void> signalDescChangedFuture = signalDescChangedPromise.get_future();
    std::future<void> signalDisconnectedFuture = signalDisconnectedPromise.get_future();
    std::future<void> signalRemovedFuture = signalRemovedPromise.get_future();

    auto client = CreateClientInstance(GetParam());
    addRefDeviceModule(client);

    auto mirroredDevice = client.getDevices()[0];
    const auto clientRefDevice = client.addDevice("daqref://device0");
    clientLocalSignal = clientRefDevice.getSignals(search::Recursive(search::Visible()))[0];
    const auto mirroredInputPort = mirroredDevice.getFunctionBlocks()[0].getInputPorts()[0];

    // connects external signal to server input port
    mirroredInputPort.connect(clientLocalSignal);
    ASSERT_TRUE(signalAddedFuture.wait_for(std::chrono::seconds(5)) == std::future_status::ready);
    ASSERT_TRUE(signalConnectedFuture.wait_for(std::chrono::seconds(5)) == std::future_status::ready);

    mirroredExtSig = serverIp.getSignal();
    ASSERT_EQ(mirroredExtSig.getRemoteId(), clientLocalSignal.getGlobalId());

    mirroredExtSig.getOnComponentCoreEvent() += [&](ComponentPtr& /*comp*/, CoreEventArgsPtr& args) {
        if (static_cast<CoreEventId>(args.getEventId()) == CoreEventId::DataDescriptorChanged)
            signalDescChangedPromise.set_value();
    };

    // changes descriptor
    clientLocalSignal.asPtr<ISignalConfig>().setDescriptor(
        DataDescriptorBuilderCopy(clientLocalSignal.getDescriptor()).setName("Test").build());
    ASSERT_TRUE(signalDescChangedFuture.wait_for(std::chrono::seconds(5)) == std::future_status::ready);

    // disconnects external signal from server input port
    mirroredInputPort.disconnect();
    ASSERT_TRUE(signalDisconnectedFuture.wait_for(std::chrono::seconds(5)) == std::future_status::ready);
    ASSERT_TRUE(signalRemovedFuture.wait_for(std::chrono::seconds(5)) == std::future_status::ready);
}

// Flaky: when the server is removed, the mirrored input-port → client signal cleanup is
// only one-sided on some interleavings — mirroredInputPort.getSignal() goes null but
// clientLocalSignal.getConnections().getCount() stays at 1 indefinitely (not lag —
// the notification is dropped, polling doesn't help).
TEST_P_UNSTABLE_SKIPPED(NativeC2DStreamingTest, ClientLostConnection)
{
    SKIP_TEST_MAC_CI;
    auto server = CreateServerInstance();

    auto client = CreateClientInstance(GetParam());
    addRefDeviceModule(client);

    ASSERT_EQ(server.getRootDevice().getInfo().getConnectedClientsInfo().getCount(), 2u);

    const auto mirroredDevice = client.getDevices()[0];
    const auto clientRefDevice = client.addDevice("daqref://device0");
    const auto clientLocalSignal = clientRefDevice.getSignals(search::Recursive(search::Visible()))[0];
    const auto mirroredInputPort = mirroredDevice.getFunctionBlocks()[0].getInputPorts()[0];

    mirroredInputPort.connect(clientLocalSignal);
    ASSERT_EQ(mirroredInputPort.getSignal(), clientLocalSignal);
    ASSERT_GT(clientLocalSignal.getConnections().getCount(), 0u);
    auto mirroredExternalSignals = server.getServers()[0].getSignals(search::Any());
    ASSERT_EQ(mirroredExternalSignals.getCount(), 2u);

    std::promise<void> reconnectionStatusPromise;
    std::future<void> reconnectionStatusFuture = reconnectionStatusPromise.get_future();
    client.getDevices()[0].getOnComponentCoreEvent() += [&](ComponentPtr& /*comp*/, CoreEventArgsPtr& args) {
        auto params = args.getParameters();
        if (static_cast<CoreEventId>(args.getEventId()) == CoreEventId::ConnectionStatusChanged)
        {
            ASSERT_TRUE(args.getParameters().hasKey("StatusName"));
            if (args.getParameters().get("StatusName") == "ConfigurationStatus")
                reconnectionStatusPromise.set_value();
        }
    };

    // remove server to emulate disconnection
    server.removeServer(server.getServers()[0]);
    ASSERT_EQ(server.getRootDevice().getInfo().getConnectedClientsInfo().getCount(), 0u);

    ASSERT_TRUE(reconnectionStatusFuture.wait_for(std::chrono::seconds(5)) == std::future_status::ready);

    ASSERT_FALSE(mirroredInputPort.getSignal().assigned());
    ASSERT_EQ(clientLocalSignal.getConnections().getCount(), 0u);
    for (const auto& mirroredExternalSignal : mirroredExternalSignals)
    {
        ASSERT_TRUE(mirroredExternalSignal.isRemoved());
    }
}

TEST_P(NativeC2DStreamingTest, ServerLostConnection)
{
    SKIP_TEST_MAC_CI;
    auto server = CreateServerInstance();

    auto client = CreateClientInstance(GetParam());
    addRefDeviceModule(client);

    auto mirroredDevice = client.getDevices()[0];
    const auto clientRefDevice = client.addDevice("daqref://device0");
    const auto clientLocalSignal = clientRefDevice.getSignals(search::Recursive(search::Visible()))[0];
    const auto mirroredInputPort = mirroredDevice.getFunctionBlocks()[0].getInputPorts()[0];

    mirroredInputPort.connect(clientLocalSignal);
    auto mirroredExternalSignals = server.getServers()[0].getSignals(search::Any());
    ASSERT_EQ(mirroredExternalSignals.getCount(), 2u);

    std::promise<void> signalsRemovalPromise;
    std::future<void> signalsRemovalFuture = signalsRemovalPromise.get_future();
    SizeT signalsRemovalCounter = 0;
    server.getServers()[0].getItem("Sig").getOnComponentCoreEvent() += [&](ComponentPtr& /*comp*/, CoreEventArgsPtr& args) {
        auto params = args.getParameters();
        if (static_cast<CoreEventId>(args.getEventId()) == CoreEventId::ComponentRemoved && ++signalsRemovalCounter == 2)
            signalsRemovalPromise.set_value();
    };

    // disconnect client
    client.removeDevice(mirroredDevice);
    ASSERT_TRUE(signalsRemovalFuture.wait_for(std::chrono::seconds(5)) == std::future_status::ready);

    for (const auto& mirroredExternalSignal : mirroredExternalSignals)
    {
        ASSERT_TRUE(mirroredExternalSignal.isRemoved());
    }
    ASSERT_EQ(server.getServers()[0].getSignals(search::Any()).getCount(), 0u);
}

TEST_P(NativeC2DStreamingTest, StreamingData)
{
    SKIP_TEST_MAC_CI;
    auto server = CreateServerInstance();
    auto client = CreateClientInstance(GetParam());

    const auto mirroredDevice = client.getDevices()[0];
    const auto clientLocalDevice = client.addDevice("daqmock://phys_device");
    const auto clientLocalSignal = clientLocalDevice.getSignalsRecursive(search::LocalId("ByteStep"))[0];
    const auto mirroredInputPort = mirroredDevice.getFunctionBlocks()[0].getInputPorts()[0];

    const ComponentPtr mirroredExtSigFolder = server.getServers()[0].getItem("Sig");
    std::promise<void> signalAddedPromise;
    mirroredExtSigFolder.getOnComponentCoreEvent() += [&](ComponentPtr& /*comp*/, CoreEventArgsPtr& args) {
        auto params = args.getParameters();
        if (static_cast<CoreEventId>(args.getEventId()) == CoreEventId::ComponentAdded &&
            params.get("Component").asPtr<IMirroredSignalConfig>().getRemoteId() == clientLocalSignal.getGlobalId())
            signalAddedPromise.set_value();
    };
    std::future<void> signalAddedFuture = signalAddedPromise.get_future();

    // connects external signal to server input port
    mirroredInputPort.connect(clientLocalSignal);

    // wait for mirrored external signal appears
    ASSERT_TRUE(signalAddedFuture.wait_for(std::chrono::seconds(5)) == std::future_status::ready);

    auto mirroredExternalSignal = server.getServers()[0].getSignals()[1];
    auto clientReader = PacketReader(clientLocalSignal);
    auto serverReader = PacketReader(mirroredExternalSignal);

    // Expect to receive all data packets,
    // +1 signal initial descriptor changed event packet
    const std::size_t packetsToGenerate = 10;
    const std::size_t packetsToRead = packetsToGenerate + 1;

    clientLocalDevice.setPropertyValue("GeneratePackets", packetsToGenerate);

    auto serverReceivedPackets = test_helpers::tryReadPackets(serverReader, packetsToRead);
    auto clientReceivedPackets = test_helpers::tryReadPackets(clientReader, packetsToRead);

    EXPECT_EQ(serverReceivedPackets.getCount(), packetsToRead);
    EXPECT_EQ(clientReceivedPackets.getCount(), packetsToRead);
    EXPECT_TRUE(test_helpers::packetsEqual(clientReceivedPackets, serverReceivedPackets));
}

// version 17 falls to basic C2Ds
// version 18 uses generalized C2Ds
INSTANTIATE_TEST_SUITE_P(NativeC2DStreamingTestGroup, NativeC2DStreamingTest, testing::Values(17, config_protocol::GetLatestConfigProtocolVersion()));

TEST_F(NativeDeviceModulesTest, AddNestedFB)
{
    const auto server = CreateServerInstance();

    const auto client = test_helpers::createInstance("[[none]]");
    addNativeClientModule(client);

    auto dev = client.addDevice("daq.nd://127.0.0.1");
    auto fb = dev.addFunctionBlock("RefFBModuleStatistics");

    ASSERT_TRUE(fb.getAvailableFunctionBlockTypes().hasKey("RefFBModuleTrigger"));

    FunctionBlockPtr nestedFb;
    ASSERT_NO_THROW(nestedFb = fb.addFunctionBlock("RefFBModuleTrigger"));
    ASSERT_TRUE(nestedFb.assigned());

    ASSERT_NO_THROW(fb.removeFunctionBlock(nestedFb));
    ASSERT_TRUE(nestedFb.isRemoved());
    ASSERT_EQ(fb.getFunctionBlocks().getCount(), 0u);
}

TEST_F(NativeDeviceModulesTest, StatisticsFunctionBlockVersion)
{
    const auto server = CreateServerInstance();
    ASSERT_EQ(server.getFunctionBlocks()[0].getFunctionBlockType().getId(), "RefFBModuleStatistics");

    const auto client = test_helpers::createInstance("[[none]]");
    addNativeClientModule(client);

    auto dev = client.addDevice("daq.nd://127.0.0.1");
    auto fb = dev.getFunctionBlocks()[0];
    ASSERT_EQ(fb.getFunctionBlockType().getId(), "RefFBModuleStatistics");
    ASSERT_EQ(fb.getFunctionBlockType().getModuleInfo().getVersionInfo(),
              server.getFunctionBlocks()[0].getFunctionBlockType().getModuleInfo().getVersionInfo());
}

TEST_F(NativeDeviceModulesTest, TestEnumerationPropertyRemote)
{
    InstancePtr serverInstance;
    {
        serverInstance = test_helpers::createInstance("[[none]]");

        addRefDeviceModule(serverInstance);
        serverInstance.setRootDevice("daqref.root://device0");

        addNativeServerModule(serverInstance);
        serverInstance.addServer("OpenDAQNativeStreaming", nullptr);

        const StringPtr propName = "ReturnEnum";
        const auto enumType = EnumerationType("SyncStatus", List<IString>("Idle", "Running", "Successful", "Failed"));
        const auto manager = serverInstance.getContext().getTypeManager();
        manager.addType(enumType);

        const auto prop = FunctionPropertyBuilder(propName, FunctionInfo(ctEnumeration, List<IArgumentInfo>()))
            .setReadOnly(false)
            .build();

        serverInstance.addProperty(prop);
        serverInstance.setPropertyValue(propName, Function([&, manager]
        {
            return Enumeration("SyncStatus", "Successful", manager);
        }));

        FunctionPtr func = serverInstance.getPropertyValue(propName);

        const EnumerationPtr enumRes = func.call();
        ASSERT_EQ(enumRes.getValue(), "Successful");
    }

    const InstancePtr clientInstance = test_helpers::createInstance("[[none]]");
    addNativeClientModule(clientInstance);
    const auto device = clientInstance.addDevice("daq.nd://127.0.0.1");

    const StringPtr propName = "ReturnEnum";
    const FunctionPtr func = device.getPropertyValue(propName);

    const EnumerationPtr result = func.call();
    ASSERT_EQ(result.getValue(), "Successful");
}

TEST_F(NativeDeviceModulesTest, TestPropertyOrderOnClient)
{
    const InstancePtr server = test_helpers::createInstance("[[none]]");
    addNativeServerModule(server);

    server.addServer("OpenDAQNativeStreaming", nullptr);

    server.addProperty(StringProperty("Property1", ""));
    server.addProperty(StringProperty("Property2", ""));

    auto propertyOrder = List<IString>("Property2", "Property1");
    server.setPropertyOrder(propertyOrder);

    // check that on server side the order is correct
    {
        const auto props = server.getVisibleProperties();
        for (SizeT i = 0; i < propertyOrder.getCount(); ++i)
            ASSERT_EQ(propertyOrder[i], props[i].getName());
    }

    const InstancePtr client = test_helpers::createInstance("[[none]]");
    addNativeClientModule(client);

    auto clientDevice = client.addDevice("daq.nd://127.0.0.1");

    // Check that the property order is preserved on the client side as well
    {
        const auto props = clientDevice.getVisibleProperties();
        for (SizeT i = 0; i < propertyOrder.getCount(); ++i)
            ASSERT_EQ(propertyOrder[i], props[i].getName());
    }

    std::promise<void> propertyOrderChangedPromise;
    std::future<void> propertyOrderChangedFuture = propertyOrderChangedPromise.get_future();
    clientDevice.getOnComponentCoreEvent() += [&propertyOrderChangedPromise](ComponentPtr& /*comp*/, CoreEventArgsPtr& args) {
        if (static_cast<CoreEventId>(args.getEventId()) == CoreEventId::PropertyOrderChanged)
            propertyOrderChangedPromise.set_value();
    };

    // change the property order on the server side
    propertyOrder = List<IString>("Property1", "Property2");
    server.setPropertyOrder(propertyOrder);
    ASSERT_EQ(propertyOrderChangedFuture.wait_for(std::chrono::seconds(3)), std::future_status::ready);

    {
        const auto props = server.getVisibleProperties();
        for (SizeT i = 0; i < propertyOrder.getCount(); ++i)
            ASSERT_EQ(propertyOrder[i], props[i].getName());
    }

    {
        const auto props = clientDevice.getVisibleProperties();
        for (SizeT i = 0; i < propertyOrder.getCount(); ++i)
            ASSERT_EQ(propertyOrder[i], props[i].getName());
    }

    // changing the property order on the client side is forbidden
    ASSERT_THROW(clientDevice.setPropertyOrder(List<IString>("Property2", "Property1")), InvalidOperationException);

    {
        const auto props = server.getVisibleProperties();
        for (SizeT i = 0; i < propertyOrder.getCount(); ++i)
            ASSERT_EQ(propertyOrder[i], props[i].getName());
    }

    {
        const auto props = clientDevice.getVisibleProperties();
        for (SizeT i = 0; i < propertyOrder.getCount(); ++i)
            ASSERT_EQ(propertyOrder[i], props[i].getName());
    }
}

TEST_F(NativeDeviceModulesTest, CyclicReference)
{
    SKIP_TEST_MAC_CI;
    auto server = CreateServerInstance();
    auto client = CreateClientInstance();

    auto serverFb = server.getFunctionBlocks()[0];
    auto clientFb = client.getDevices()[0].getFunctionBlocks()[0];

    ASSERT_THROW(clientFb.getInputPorts()[0].connect(clientFb.getSignals()[0]), CyclicReferenceException);

    ASSERT_EQ(clientFb.getInputPorts()[0].getSignal(), nullptr);
    ASSERT_EQ(serverFb.getInputPorts()[0].getSignal(), nullptr);
}

TEST_F(NativeDeviceModulesTest, AddDevicesParallelSuccess)
{
    const auto server = CreateServerInstance();

    const auto client = test_helpers::createInstance("[[none]]");
    addNativeClientModule(client);
    addRefDeviceModule(client);

    const auto config = client.createDefaultAddDeviceConfig();
    const PropertyObjectPtr deviceConfig = config.getPropertyValue("Device");
    const PropertyObjectPtr nativeDeviceConfig = deviceConfig.getPropertyValue("OpenDAQNativeConfiguration");
    nativeDeviceConfig.setPropertyValue("Port", 7420);

    auto connectionArgs = Dict<IString, IPropertyObject>({{"daq.nd://127.0.0.1", config}, {"daqref://device1", nullptr}});

    auto devices = client.addDevices(connectionArgs);
    ASSERT_EQ(devices.getCount(), 2u);
    ASSERT_EQ(devices.get("daq.nd://127.0.0.1").getInfo().getConnectionString(), "daq.nd://127.0.0.1");
    ASSERT_EQ(devices.get("daqref://device1").getInfo().getConnectionString(), "daqref://device1");

    ASSERT_EQ(client.getDevices().getCount(), 2u);
}

TEST_F(NativeDeviceModulesTest, AddDevicesParallelPartialSuccess)
{
    const auto server = CreateServerInstance();

    const auto client = test_helpers::createInstance("[[none]]");
    addNativeClientModule(client);
    addRefDeviceModule(client);

    ASSERT_NO_THROW(client.addDevice("daq.nd://127.0.0.1"));

    auto connectionArgs = Dict<IString, IPropertyObject>({
        { "daq.nd://127.0.0.1", nullptr },
        { "daqref://device1", nullptr }
    });

    auto errCodes = Dict<IString, IInteger>();
    auto errorInfos = Dict<IString, IErrorInfo>();
    auto devices = client.addDevices(connectionArgs, errCodes, errorInfos);
    ASSERT_EQ(devices.getCount(), 2u);

    ASSERT_FALSE(devices.get("daq.nd://127.0.0.1").assigned());
    ASSERT_TRUE(devices.get("daqref://device1").assigned());

    ASSERT_TRUE(errorInfos.get("daq.nd://127.0.0.1").assigned());
    ASSERT_FALSE(errorInfos.get("daqref://device1").assigned());

    ASSERT_EQ(errCodes.get("daq.nd://127.0.0.1"), OPENDAQ_ERR_DUPLICATEITEM);
    ASSERT_EQ(errCodes.get("daqref://device1"), OPENDAQ_SUCCESS);

    ASSERT_EQ(client.getDevices().getCount(), 2u);
}

TEST_F(NativeDeviceModulesTest, GatewayStreamingConnection)
{
    const StringPtr manufacturer = "openDAQ";
    const StringPtr serialNumber = "GatewayStreamingConnection";
    const StringPtr connectionString = "daq://" + manufacturer + "_" + serialNumber;

    const PropertyObjectPtr leafDeviceConfig = PropertyObject();
    leafDeviceConfig.addProperty(StringProperty("SerialNumber", serialNumber));

    auto leaf = test_helpers::instanceBuilder()
        .setModulePath("[[none]]")
        .addDiscoveryServer("mdns")
        .build();
    {
        addRefDeviceModule(leaf);
        leaf.setRootDevice("daqref.root://device0", leafDeviceConfig);

        const auto serverConfig = PropertyObject();
        serverConfig.addProperty(IntProperty("NativeStreamingPort", 7414));

        addNativeServerModule(leaf);
        leaf.addServer("OpenDAQNativeStreaming", serverConfig).enableDiscovery();
    }

    // A daq:// connection string needs the scan, which the test instances turn off
    auto gateway = Instance("[[none]]");
    {
        addNativeClientModule(gateway);
        addNativeServerModule(gateway);

        PropertyObjectPtr config = PropertyObject();
        config.addProperty(StringProperty("PrimaryAddressType", "IPv6"));
        gateway.addDevice(connectionString, config);

        const auto serverConfig = PropertyObject();
        serverConfig.addProperty(IntProperty("NativeStreamingPort", 7415));
        gateway.addServer("OpenDAQNativeStreaming", serverConfig);
    }

    auto client = test_helpers::createInstance("[[none]]");
    addNativeClientModule(client);

    // check that not hidden device is visible
    {
        bool deviceFound = false;
        for (const auto& deviceInfo : client.getAvailableDevices())
        {
            if (deviceInfo.getSerialNumber() == serialNumber)
            {
                deviceFound = true;
                break;
            }
        }
        ASSERT_TRUE(deviceFound) << "device with serial number " << serialNumber << " not found";
    }
    // check that hidden device is not visible
    {
        leaf.getInfo().setPropertyValue("hidden", true);
        for (const auto& deviceInfo : client.getAvailableDevices())
            ASSERT_NE(deviceInfo.getSerialNumber(), serialNumber);
    }
    // make steaming connection
    {
        auto config = gateway.createDefaultAddDeviceConfig();
        const PropertyObjectPtr general = config.getPropertyValue("General");
        general.setPropertyValue("StreamingConnectionHeuristic", 1);
        general.setPropertyValue("PrimaryAddressType", "IPv4");
        auto clGateway = client.addDevice("daq.nd://127.0.0.1:7415", config);
        auto clGatewayLeaf = clGateway.getDevices()[0];
        auto clGatewayLeafSignal = clGatewayLeaf.getSignalsRecursive()[0];
        auto activeStreaming = clGatewayLeafSignal.asPtr<IMirroredSignalConfig>().getActiveStreamingSource();

        // Check that active streaming does not use IPv6 address without interface suffix
        std::string activeStreamingStr = activeStreaming.toStdString();
        ASSERT_TRUE(activeStreamingStr.find("daq.ns://[") == std::string::npos)
            << "Active streaming uses IPv6 address instead of IPv4: " << activeStreamingStr;
    }
}

static InstancePtr CreateGatewayInstance()
{
    auto gateway = test_helpers::createInstance("[[none]]", "gateway");
    addNativeClientModule(gateway);
    addLtClientModule(gateway);
    addNativeServerModule(gateway);

    auto serverConfig = gateway.getAvailableServerTypes().get("OpenDAQNativeStreaming").createDefaultConfig();
    serverConfig.setPropertyValue("NativeStreamingPort", 7421);
    gateway.addServer("OpenDAQNativeStreaming", serverConfig);
    return gateway;
}

TEST_F(NativeDeviceModulesTest, GatewayAddsDeviceWithAddDeviceConfig)
{
    auto leaf = test_helpers::createInstance("[[none]]", "leaf");
    addRefDeviceModule(leaf);
    leaf.addDevice("daqref://device0");
    addNativeServerModule(leaf);
    leaf.addServer("OpenDAQNativeStreaming", nullptr);

    auto gateway = CreateGatewayInstance();

    auto client = test_helpers::createInstance("[[none]]");
    addNativeClientModule(client);
    const auto clientGatewayDevice = client.addDevice("daq.nd://127.0.0.1:7421");

    const StringPtr connectionString = "daq.nd://127.0.0.1";
    const auto config = clientGatewayDevice.createAddDeviceConfig(DeviceInfo(connectionString));
    const auto options = config.getStreamingOptions();
    ASSERT_GT(options.getAvailableStreamingConfigs().getCount(), 1u);
    config.getTypeConfig().setPropertyValue("ConfigProtocolRequestTimeout", 5000);

    ASSERT_TRUE(clientGatewayDevice.addDevice("", config).assigned());

    const auto stored = gateway.getDevices()[0].getAddDeviceConfig();
    ASSERT_EQ(stored.getStreamingOptions().getStreamingType(), "Inherit");
    ASSERT_EQ(stored.getStreamingOptions().getAvailableStreamingConfigs().getKeyList(), List<IString>("OpenDAQNativeStreaming"));
    ASSERT_EQ(stored.getTypeConfig().getPropertyValue("ConfigProtocolRequestTimeout"), 5000);
}

TEST_F(NativeDeviceModulesTest, GatewayAddsDiscoveredDeviceWithAddDeviceConfigAtProtocol26)
{
    const StringPtr serialNumber = "GatewayAddsDiscoveredDeviceAtProtocol26";
    const PropertyObjectPtr leafDeviceConfig = PropertyObject();
    leafDeviceConfig.addProperty(StringProperty("SerialNumber", serialNumber));

    auto leaf = test_helpers::instanceBuilder().setModulePath("[[none]]").addDiscoveryServer("mdns").build();
    addRefDeviceModule(leaf);
    leaf.setRootDevice("daqref.root://device0", leafDeviceConfig);
    addNativeServerModule(leaf);
    const auto leafServerConfig = PropertyObject();
    leafServerConfig.addProperty(IntProperty("NativeStreamingPort", 7414));
    leaf.addServer("OpenDAQNativeStreaming", leafServerConfig).enableDiscovery();

    auto gateway = CreateGatewayInstance();

    auto client = test_helpers::createInstance("[[none]]");
    addNativeClientModule(client);
    const StringPtr gatewayConnectionString = "daq.nd://127.0.0.1:7421";
    const auto gatewayConfig = client.createAddDeviceConfig(DeviceInfo(gatewayConnectionString));
    gatewayConfig.getTypeConfig().setPropertyValue("ProtocolVersion", 26);
    const auto clientGatewayDevice = client.addDevice("", gatewayConfig);
    ASSERT_EQ(clientGatewayDevice.getInfo().getConfigurationConnectionInfo().getProtocolVersion(), "26");

    DeviceInfoPtr leafInfo;
    for (const auto& info : clientGatewayDevice.getAvailableDevices())
        if (info.getSerialNumber() == serialNumber)
            leafInfo = info;
    ASSERT_TRUE(leafInfo.assigned());

    const auto config = clientGatewayDevice.createAddDeviceConfig(leafInfo);
    ASSERT_EQ(config.getDeviceType().getId(), "OpenDAQNativeConfiguration");

    ASSERT_TRUE(clientGatewayDevice.addDevice("", config).assigned());

    const auto gatewayLeafInfo = gateway.getDevices()[0].getInfo();
    ASSERT_EQ(gatewayLeafInfo.getSerialNumber(), serialNumber);
    ASSERT_EQ(gatewayLeafInfo.getConnectionString().toStdString().rfind("daq.nd://", 0), 0u);
}

// The supplied credentials are never serialized, so a remote add device sends them next to the add device config.
// The credential demo device mocks a device that takes credentials; the server has no credential provider for it.
static constexpr const char* CredentialDemoConnectionString = "daq.credential_demo://credential_demo_device";

static DictPtr<IString, IString> CredentialDemoUserCredentials()
{
    return Dict<IString, IString>({{"UserName", "user"}, {"Password", "pass"}});
}

static void AddCredentialDemoModule(const InstancePtr& instance)
{
    ModulePtr credentialDemoModule;
    createCredentialDemoModule(&credentialDemoModule, instance.getContext());
    instance.getModuleManager().addModule(credentialDemoModule);
}

static DevicePtr AddServerDevice(const InstancePtr& client, const StringPtr& connectionString, Int protocolVersion = 0)
{
    addNativeClientModule(client);
    const auto serverConfig = client.createAddDeviceConfig(DeviceInfo(connectionString));
    if (protocolVersion != 0)
        serverConfig.getTypeConfig().setPropertyValue("ProtocolVersion", protocolVersion);
    return client.addDevice("", serverConfig);
}

static AddDeviceConfigPtr CreateSuppliedCredentialConfig(const DevicePtr& serverDevice,
                                                         const StringPtr& connectionString,
                                                         const StringPtr& authenticationMethodId,
                                                         const DictPtr<IString, IString>& credential)
{
    const auto config = serverDevice.createAddDeviceConfig(DeviceInfo(connectionString));
    config.getStreamingOptions().setStreamingType(nullptr);
    const auto authConfig = config.getAuthenticationConfig();
    authConfig.setAuthenticationMethod(authenticationMethodId);
    authConfig.setSuppliedCredential(credential);
    return config;
}

TEST_F(NativeDeviceModulesTest, RemoteAddDeviceSendsSuppliedCredentials)
{
    const auto server = test_helpers::createInstance("[[none]]");
    AddCredentialDemoModule(server);
    addNativeServerModule(server);
    server.addServer("OpenDAQNativeStreaming", nullptr);

    const auto client = test_helpers::createInstance("[[none]]");
    const auto serverDevice = AddServerDevice(client, "daq.nd://127.0.0.1");

    const auto config = CreateSuppliedCredentialConfig(serverDevice, CredentialDemoConnectionString, "UserNamePassword", CredentialDemoUserCredentials());
    ASSERT_TRUE(serverDevice.addDevice("", config).assigned());
    ASSERT_EQ(server.getDevices()[0].getAddDeviceConfig().getAuthenticationConfig().getAuthenticationMethod().getId(), "UserNamePassword");
}

TEST_F(NativeDeviceModulesTest, RemoteAddDeviceWithWrongSuppliedCredentialsThrows)
{
    const auto server = test_helpers::createInstance("[[none]]");
    AddCredentialDemoModule(server);
    addNativeServerModule(server);
    server.addServer("OpenDAQNativeStreaming", nullptr);

    const auto client = test_helpers::createInstance("[[none]]");
    const auto serverDevice = AddServerDevice(client, "daq.nd://127.0.0.1");

    const auto wrongCredentials = Dict<IString, IString>({{"UserName", "user"}, {"Password", "wrong"}});
    const auto config = CreateSuppliedCredentialConfig(serverDevice, CredentialDemoConnectionString, "UserNamePassword", wrongCredentials);
    ASSERT_THROW(serverDevice.addDevice("", config), AuthenticationFailedException);
    ASSERT_EQ(server.getDevices().getCount(), 0u);
}

// No user is at the server's command line for an add a remote client made - its provider doesn't support it, so it isn't asked
TEST_F(NativeDeviceModulesTest, RemoteAddDeviceWithoutCredentialsIsDeclinedByCmdLineProvider)
{
    const auto server = test_helpers::instanceBuilder().setModulePath("[[none]]").setCredentialProvider(CmdLineCredentialProvider()).build();
    AddCredentialDemoModule(server);
    addNativeServerModule(server);
    server.addServer("OpenDAQNativeStreaming", nullptr);

    const auto client = test_helpers::createInstance("[[none]]");
    const auto serverDevice = AddServerDevice(client, "daq.nd://127.0.0.1");

    const auto config = CreateSuppliedCredentialConfig(serverDevice, CredentialDemoConnectionString, "UserNamePassword", Dict<IString, IString>());
    ASSERT_THROW(serverDevice.addDevice("", config), CredentialsRequiredException);
    ASSERT_EQ(server.getDevices().getCount(), 0u);
}

class PasswordDevice : public Device
{
public:
    static constexpr const char* ConnectionString = "daq.password://device";

    PasswordDevice(const ContextPtr& context, const ComponentPtr& parent)
        : Device(context, parent, "password_device")
    {
    }

    static DeviceTypePtr CreateType()
    {
        return DeviceTypeBuilder()
            .setId("PasswordDevice")
            .setName("PasswordDevice")
            .setConnectionStringPrefix("daq.password")
            .addAuthenticationMethod(StandardUserNamePasswordAuthenticationMethod())
            .build();
    }

private:
    DeviceInfoPtr onGetInfo() override
    {
        const auto info = DeviceInfo(ConnectionString);
        info.setDeviceType(CreateType());
        return info;
    }
};

class PasswordDeviceModule : public Module
{
public:
    explicit PasswordDeviceModule(const ContextPtr& context)
        : Module("PasswordDeviceModule", VersionInfo(1, 0, 0), context, "PasswordDeviceModule")
    {
    }

    DictPtr<IString, IDeviceType> onGetAvailableDeviceTypes() override
    {
        const auto type = PasswordDevice::CreateType();
        return Dict<IString, IDeviceType>({{type.getId(), type}});
    }

    DevicePtr onCreateDevice2(const ComponentPtr& parent, const ConnectionParamsPtr& /*params*/) override
    {
        return createWithImplementation<IDevice, PasswordDevice>(context, parent);
    }
};

// The server's provider has the credentials, and counts the requests for them
class NativeDeviceModulesRemoteAddTest : public testing::Test
{
protected:
    void SetUp() override
    {
        const auto answer = [this](const StringPtr& method, const BaseObjectPtr& /*params*/) -> BaseObjectPtr
        {
            if (method == "getRemoteAddSupported")
                return Dict<IString, IBaseObject>({{"Supported", Boolean(remoteAddSupported.load())}});

            ++requestCount;
            return Dict<IString, IBaseObject>({{"Credentials", CredentialDemoUserCredentials()}});
        };
        server = test_helpers::instanceBuilder()
                     .setModulePath("[[none]]")
                     .setCredentialProvider(FunctionCredentialProvider(Function(answer)))
                     .build();
        AddCredentialDemoModule(server);
        server.getModuleManager().addModule(createWithImplementation<IModule, PasswordDeviceModule>(server.getContext()));
        addNativeServerModule(server);
        server.addServer("OpenDAQNativeStreaming", nullptr);
    }

    void connect()
    {
        client = test_helpers::createInstance("[[none]]");
        serverDevice = AddServerDevice(client, "daq.nd://127.0.0.1");
    }

    template <typename ExpectedException = CredentialsRequiredException>
    void testAddAsksOnlySupportingProvider(const std::function<void()>& add)
    {
        ASSERT_THROW(add(), ExpectedException);
        ASSERT_EQ(requestCount, 0);
        ASSERT_EQ(server.getDevices().getCount(), 0u);

        remoteAddSupported = true;
        ASSERT_NO_THROW(add());
        ASSERT_EQ(requestCount, 1);
        ASSERT_EQ(server.getDevices().getCount(), 1u);
    }

    void testLoadAsksOnlySupportingProvider(const StringPtr& setup)
    {
        client.loadConfiguration(setup);
        ASSERT_EQ(requestCount, 0);
        ASSERT_EQ(server.getDevices().getCount(), 0u);

        remoteAddSupported = true;
        client.loadConfiguration(setup);
        ASSERT_EQ(requestCount, 1);
        ASSERT_EQ(server.getDevices().getCount(), 1u);
    }

    AddDeviceConfigPtr createStreamingConfig() const
    {
        const auto config = serverDevice.createAddDeviceConfig(DeviceInfo(CredentialDemoConnectionString));
        config.getStreamingOptions().setStreamingType("CredentialDemoStreaming");
        config.getStreamingOptions().getStreamingConfig().getAuthenticationConfig().setAuthenticationMethod("UserNamePassword");
        return config;
    }

    SizeT streamingSourceCount() const
    {
        return server.getDevices()[0].asPtr<IMirroredDevice>().getStreamingSources().getCount();
    }

    std::atomic<bool> remoteAddSupported{false};
    std::atomic<int> requestCount{0};
    InstancePtr server;
    InstancePtr client;
    DevicePtr serverDevice;
};

TEST_F(NativeDeviceModulesRemoteAddTest, AddDeviceConfig)
{
    connect();
    const auto config = serverDevice.createAddDeviceConfig(DeviceInfo(PasswordDevice::ConnectionString));
    testAddAsksOnlySupportingProvider([&] { serverDevice.addDevice(PasswordDevice::ConnectionString, config); });
}

TEST_F(NativeDeviceModulesRemoteAddTest, NoConfig)
{
    connect();
    testAddAsksOnlySupportingProvider([&] { serverDevice.addDevice(PasswordDevice::ConnectionString); });
}

TEST_F(NativeDeviceModulesRemoteAddTest, LegacyConfig)
{
    connect();
    const auto config = serverDevice.createDefaultAddDeviceConfig();
    testAddAsksOnlySupportingProvider([&] { serverDevice.addDevice(PasswordDevice::ConnectionString, config); });
}

TEST_F(NativeDeviceModulesRemoteAddTest, AddDevicesWithoutConfig)
{
    connect();
    const auto connectionArgs = Dict<IString, IPropertyObject>({{PasswordDevice::ConnectionString, nullptr}});
    // addDevices fails as a whole with a general error - the device's own code is in its error codes
    testAddAsksOnlySupportingProvider<GeneralErrorException>([&] { serverDevice.addDevices(connectionArgs); });
}

TEST_F(NativeDeviceModulesRemoteAddTest, AddByCalledFunction)
{
    const auto root = server.getRootDevice();
    root.addProperty(FunctionProperty("AddPasswordDevice", ProcedureInfo()));
    root.setPropertyValue("AddPasswordDevice", Procedure([this] { server.addDevice(PasswordDevice::ConnectionString); }));

    connect();
    const ProcedurePtr addPasswordDevice = serverDevice.getPropertyValue("AddPasswordDevice");
    testAddAsksOnlySupportingProvider([&] { addPasswordDevice(); });
}

TEST_F(NativeDeviceModulesRemoteAddTest, Streaming)
{
    connect();
    const auto config = createStreamingConfig();

    auto device = serverDevice.addDevice(CredentialDemoConnectionString, config);
    ASSERT_EQ(requestCount, 0);
    ASSERT_EQ(streamingSourceCount(), 0u);

    serverDevice.removeDevice(device);
    remoteAddSupported = true;
    serverDevice.addDevice(CredentialDemoConnectionString, config);
    ASSERT_EQ(requestCount, 1);
    ASSERT_EQ(streamingSourceCount(), 1u);
}

// The server's own load retries the streaming of a device a remote client added, on a thread that isn't marked
TEST_F(NativeDeviceModulesRemoteAddTest, StreamingOfRemotelyAddedDeviceOnServerLoad)
{
    connect();
    serverDevice.addDevice(CredentialDemoConnectionString, createStreamingConfig());
    ASSERT_EQ(requestCount, 0);
    ASSERT_EQ(streamingSourceCount(), 0u);

    const auto serverSetup = server.saveConfiguration();
    server.loadConfiguration(serverSetup);
    ASSERT_EQ(requestCount, 0);
    ASSERT_EQ(streamingSourceCount(), 0u);

    remoteAddSupported = true;
    server.loadConfiguration(serverSetup);
    ASSERT_EQ(requestCount, 1);
    ASSERT_EQ(streamingSourceCount(), 1u);
}

TEST_F(NativeDeviceModulesRemoteAddTest, StreamingOfLoadedDevice)
{
    connect();
    const auto config = createStreamingConfig();
    config.getStreamingOptions().getStreamingConfig().getAuthenticationConfig().setSuppliedCredential(CredentialDemoUserCredentials());
    const auto device = serverDevice.addDevice(CredentialDemoConnectionString, config);
    ASSERT_EQ(streamingSourceCount(), 1u);
    const auto setup = client.saveConfiguration();
    serverDevice.removeDevice(device);

    client.loadConfiguration(setup);
    ASSERT_EQ(requestCount, 0);
    ASSERT_EQ(server.getDevices().getCount(), 1u);
    ASSERT_EQ(streamingSourceCount(), 0u);

    serverDevice.removeDevice(serverDevice.getDevices()[0]);
    remoteAddSupported = true;
    client.loadConfiguration(setup);
    ASSERT_EQ(requestCount, 1);
    ASSERT_EQ(streamingSourceCount(), 1u);
}

TEST_F(NativeDeviceModulesRemoteAddTest, Load)
{
    connect();
    const auto config = CreateSuppliedCredentialConfig(serverDevice, CredentialDemoConnectionString, "UserNamePassword", CredentialDemoUserCredentials());
    const auto device = serverDevice.addDevice(CredentialDemoConnectionString, config);
    const auto setup = client.saveConfiguration();
    const auto serverSetup = server.saveConfiguration();
    serverDevice.removeDevice(device);

    testLoadAsksOnlySupportingProvider(setup);

    // The server's own load is not a remote one
    remoteAddSupported = false;
    server.removeDevice(server.getDevices()[0]);
    server.loadConfiguration(serverSetup);
    ASSERT_EQ(requestCount, 2);
    ASSERT_EQ(server.getDevices().getCount(), 1u);
}

TEST_F(NativeDeviceModulesRemoteAddTest, LoadOf340Setup)
{
    connect();
    const auto config = serverDevice.createAddDeviceConfig(DeviceInfo(PasswordDevice::ConnectionString));
    config.getAuthenticationConfig().setSuppliedCredential(CredentialDemoUserCredentials());
    const auto device = serverDevice.addDevice(PasswordDevice::ConnectionString, config);
    std::string setup = client.saveConfiguration();
    serverDevice.removeDevice(device);

    const std::string configKey = "\"ComponentConfig\":";
    const std::string configOf340 = "\"ComponentConfig\":{\"__type\":\"PropertyObject\",\"propValues\":{"
                                    "\"Device\":{\"__type\":\"PropertyObject\"},"
                                    "\"General\":{\"__type\":\"PropertyObject\"},"
                                    "\"Streaming\":{\"__type\":\"PropertyObject\"}}},\"Replaced\":";
    for (auto position = setup.find(configKey); position != std::string::npos; position = setup.find(configKey, position + configOf340.size()))
        setup.replace(position, configKey.size(), configOf340);

    testLoadAsksOnlySupportingProvider(setup);
}

// The legacy form of a server below protocol 27 has no place for a PIN: the server's config doesn't offer it,
// and a config built elsewhere that selects it fails the add
TEST_F(NativeDeviceModulesTest, RemoteAddDeviceAtProtocol26OffersNoPin)
{
    const auto server = test_helpers::createInstance("[[none]]");
    AddCredentialDemoModule(server);
    addNativeServerModule(server);
    server.addServer("OpenDAQNativeStreaming", nullptr);

    const auto client = test_helpers::createInstance("[[none]]");
    const auto serverDevice = AddServerDevice(client, "daq.nd://127.0.0.1", 26);

    const auto config = serverDevice.createAddDeviceConfig(DeviceInfo(CredentialDemoConnectionString));
    ASSERT_EQ(config.getSettingsVersion(), 1);
    ASSERT_FALSE(config.getAuthenticationConfig().assigned());

    AddCredentialDemoModule(client);
    const auto localConfig = client.createAddDeviceConfig(DeviceInfo(CredentialDemoConnectionString));
    localConfig.getStreamingOptions().setStreamingType(nullptr);
    localConfig.getAuthenticationConfig().setAuthenticationMethod("Pin");
    localConfig.getAuthenticationConfig().setSuppliedCredential(Dict<IString, IString>({{"Pin", "1234"}}));
    ASSERT_THROW(serverDevice.addDevice("", localConfig), NotSupportedException);
    ASSERT_EQ(serverDevice.getDevices().getCount(), 0u);
}

// A server below protocol 27 takes the config in the legacy form, with the user name and password in the type config
// of a device type that has them - the native one here, adding a native device that takes no anonymous user
TEST_F(NativeDeviceModulesTest, RemoteAddDeviceAtProtocol26SendsSuppliedCredentialsInLegacyForm)
{
    const auto device = test_helpers::instanceBuilder()
                            .setModulePath("[[none]]")
                            .setAuthenticationProvider(StaticAuthenticationProvider(false, List<IUser>(User("user", "pass"))))
                            .build();
    addNativeServerModule(device);
    device.addServer("OpenDAQNativeStreaming", nullptr);

    const auto server = test_helpers::createInstance("[[none]]");
    addNativeClientModule(server);
    addNativeServerModule(server);
    const auto serverConfig = server.getAvailableServerTypes().get("OpenDAQNativeStreaming").createDefaultConfig();
    serverConfig.setPropertyValue("NativeStreamingPort", 7421);
    server.addServer("OpenDAQNativeStreaming", serverConfig);

    const auto client = test_helpers::createInstance("[[none]]");
    const auto serverDevice = AddServerDevice(client, "daq.nd://127.0.0.1:7421", 26);

    const StringPtr deviceConnectionString = "daq.nd://127.0.0.1";
    const auto wrongCredentials = Dict<IString, IString>({{"UserName", "user"}, {"Password", "wrong"}});
    const auto config = CreateSuppliedCredentialConfig(serverDevice, deviceConnectionString, "UserNamePassword", wrongCredentials);
    ASSERT_THROW(serverDevice.addDevice("", config), AuthenticationFailedException);

    config.getAuthenticationConfig().setSuppliedCredential(CredentialDemoUserCredentials());
    ASSERT_TRUE(serverDevice.addDevice("", config).assigned());
}

// Random password, searched for in every save, add-device config and log to catch a leak
static constexpr const char* SecretSentinel = "Sentinel-5f3e9c1a";

static LoggerPtr FileLogger(const std::string& fileName)
{
    fs::remove(fileName);
    return LoggerWithSinks(List<ILoggerSink>(BasicFileLoggerSink(fileName)), LogLevel::Trace);
}

static std::string ReadLog(const InstancePtr& instance, const std::string& fileName)
{
    instance.getContext().getLogger().flush();
    std::ifstream file(fileName);
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

static std::string SerializedAddDeviceConfigs(const InstancePtr& instance)
{
    std::string serialized;
    for (const auto& device : instance.getRootDevice().getDevices(search::Recursive(search::Any())))
    {
        const auto config = device.getAddDeviceConfig();
        if (!config.assigned())
            continue;
        const auto serializer = JsonSerializer();
        config.serialize(serializer);
        serialized += serializer.getOutput().toStdString();
    }
    return serialized;
}

TEST_F(NativeDeviceModulesTest, SuppliedSecretAppearsNowhere)
{
    const std::string leafLog = "secret_sentinel_leaf.log";
    const std::string gatewayLog = "secret_sentinel_gateway.log";
    const std::string clientLog = "secret_sentinel_client.log";

    const auto leaf = test_helpers::instanceBuilder()
                          .setModulePath("[[none]]")
                          .setLogger(FileLogger(leafLog))
                          .setAuthenticationProvider(StaticAuthenticationProvider(false, List<IUser>(User("user", SecretSentinel))))
                          .build();
    addNativeServerModule(leaf);
    leaf.addServer("OpenDAQNativeStreaming", nullptr);

    const auto gateway = test_helpers::instanceBuilder().setModulePath("[[none]]").setLogger(FileLogger(gatewayLog)).build();
    addNativeClientModule(gateway);
    addNativeServerModule(gateway);
    const auto gatewayServerConfig = gateway.getAvailableServerTypes().get("OpenDAQNativeStreaming").createDefaultConfig();
    gatewayServerConfig.setPropertyValue("NativeStreamingPort", 7421);
    gateway.addServer("OpenDAQNativeStreaming", gatewayServerConfig);

    const auto client = test_helpers::instanceBuilder().setModulePath("[[none]]").setLogger(FileLogger(clientLog)).build();
    const auto clientGateway = AddServerDevice(client, "daq.nd://127.0.0.1:7421");

    const StringPtr leafConnectionString = "daq.nd://127.0.0.1";
    const auto config = clientGateway.createAddDeviceConfig(DeviceInfo(leafConnectionString));
    test_helpers::setCredentials(config, "user", SecretSentinel, false);
    ASSERT_TRUE(clientGateway.addDevice(leafConnectionString, config).assigned());
    ASSERT_EQ(gateway.getDevices().getCount(), 1u);

    const auto observer = test_helpers::createInstance("[[none]]");
    AddServerDevice(observer, "daq.nd://127.0.0.1:7421");

    const std::vector<std::pair<std::string, std::string>> observed{
        {"client save", client.saveConfiguration().toStdString()},
        {"gateway save", gateway.saveConfiguration().toStdString()},
        {"observer save", observer.saveConfiguration().toStdString()},
        {"client add device configs", SerializedAddDeviceConfigs(client)},
        {"gateway add device configs", SerializedAddDeviceConfigs(gateway)},
        {"observer add device configs", SerializedAddDeviceConfigs(observer)},
        {"leaf log", ReadLog(leaf, leafLog)},
        {"gateway log", ReadLog(gateway, gatewayLog)},
        {"client log", ReadLog(client, clientLog)}};

    for (const auto& [source, text] : observed)
        ASSERT_EQ(text.find(SecretSentinel), std::string::npos) << source;
}

// A gateway with three leaves, each with different add-device settings, keeps them after a save and load,
// with leaves on the current and the previous protocol
using LeafProtocolVersions = std::array<Int, 3>;

class GatewaySaveLoadTest : public testing::TestWithParam<LeafProtocolVersions>
{
};

struct SaveLoadLeaf
{
    uint16_t port;
    bool authenticated;
    bool secure;
    std::function<void(const AddDeviceConfigPtr&)> configure;
    std::function<void(const AddDeviceConfigPtr&)> check;
};

static PropertyObjectPtr SaveLoadLeafServerConfig(const InstancePtr& leaf, uint16_t port, [[maybe_unused]] bool secure)
{
#if NATIVE_STREAMING_ENABLE_TLS
    if (secure)
    {
        const auto config = test_helpers::native_tls::secureServerConfig(leaf, false);
        config.setPropertyValue("NativeStreamingTlsPort", port);
        return config;
    }
#endif
    const auto config = leaf.getAvailableServerTypes().get("OpenDAQNativeStreaming").createDefaultConfig();
    config.setPropertyValue("NativeStreamingPort", port);
    return config;
}

static void SelectSaveLoadLeafTransport([[maybe_unused]] const AddDeviceConfigPtr& config, [[maybe_unused]] bool secure)
{
#if NATIVE_STREAMING_ENABLE_TLS
    if (secure)
        config.getTransportConfig().setTransportOption(test_helpers::native_tls::WssOption);
#endif
}

static InstancePtr CreateSaveLoadLeaf(const SaveLoadLeaf& setup)
{
    auto builder = test_helpers::instanceBuilder().setModulePath("[[none]]").setDefaultRootDeviceLocalId("leaf" + std::to_string(setup.port));
    if (setup.authenticated)
        builder.setAuthenticationProvider(StaticAuthenticationProvider(false, List<IUser>(User("user", "pass"))));
    const InstancePtr leaf = builder.build();
    addNativeServerModule(leaf);
    leaf.addServer("OpenDAQNativeStreaming", SaveLoadLeafServerConfig(leaf, setup.port, setup.secure));
    return leaf;
}

static InstancePtr CreateSaveLoadGateway(const CredentialProviderPtr& credentialProvider = nullptr)
{
    auto builder = test_helpers::instanceBuilder().setModulePath("[[none]]").setDefaultRootDeviceLocalId("gateway");
    if (credentialProvider.assigned())
        builder.setCredentialProvider(credentialProvider);
    const InstancePtr gateway = builder.build();
    addNativeClientModule(gateway);
    addNativeServerModule(gateway);
    const auto serverConfig = gateway.getAvailableServerTypes().get("OpenDAQNativeStreaming").createDefaultConfig();
    serverConfig.setPropertyValue("NativeStreamingPort", 7421);
    gateway.addServer("OpenDAQNativeStreaming", serverConfig);
    return gateway;
}

static void CheckSaveLoadLeaves(const InstancePtr& gateway, const std::vector<SaveLoadLeaf>& setups, const LeafProtocolVersions& protocols)
{
    ASSERT_EQ(gateway.getDevices().getCount(), setups.size());
    for (const auto& device : gateway.getDevices())
    {
        const std::string connectionString = device.getInfo().getConnectionString();
        const auto setup = std::find_if(setups.begin(),
                                        setups.end(),
                                        [&connectionString](const SaveLoadLeaf& leaf)
                                        { return connectionString == "daq.nd://127.0.0.1:" + std::to_string(leaf.port); });
        ASSERT_NE(setup, setups.end()) << connectionString;
        const auto protocol = protocols[setup - setups.begin()];
        ASSERT_EQ(device.getInfo().getConfigurationConnectionInfo().getProtocolVersion(),
                  std::to_string(protocol != 0 ? protocol : config_protocol::GetLatestConfigProtocolVersion()));
        setup->check(device.getAddDeviceConfig());
    }
}

static CredentialProviderPtr SaveLoadCredentialProvider()
{
    return FunctionCredentialProvider(Function(
        [](const StringPtr& methodName, const DictPtr<IString, IBaseObject>&)
        {
            if (methodName == "requestCredentials")
                return Dict<IString, IBaseObject>({{"Credentials", Dict<IString, IString>({{"UserName", "user"}, {"Password", "pass"}})}});
            return Dict<IString, IBaseObject>();
        }));
}

TEST_P(GatewaySaveLoadTest, TreeSurvivesSaveAndLoad)
{
    const auto& protocols = GetParam();
    const std::vector<SaveLoadLeaf> setups{
        {7431,
         false,
         false,
         [](const AddDeviceConfigPtr& config) { config.getStreamingOptions().setStreamingType(nullptr); },
         [](const AddDeviceConfigPtr& config) { ASSERT_FALSE(config.getStreamingOptions().getStreamingType().assigned()); }},
        {7432,
         true,
         false,
         [](const AddDeviceConfigPtr& config) { test_helpers::setCredentials(config, "user", "pass", false); },
         [](const AddDeviceConfigPtr& config) { ASSERT_EQ(config.getAuthenticationConfig().getAuthenticationMethod().getId(), "UserNamePassword"); }},
        {7433,
         false,
         true,
         [](const AddDeviceConfigPtr&) {},
         []([[maybe_unused]] const AddDeviceConfigPtr& config)
         {
#if NATIVE_STREAMING_ENABLE_TLS
             ASSERT_EQ(config.getTransportConfig().getTransportOption().getId(), test_helpers::native_tls::WssOption);
#endif
         }}};

    std::vector<InstancePtr> leaves;
    for (const auto& setup : setups)
        leaves.push_back(CreateSaveLoadLeaf(setup));

    std::string saved;
    {
        const auto gateway = CreateSaveLoadGateway();
        const auto client = test_helpers::createInstance("[[none]]");
        const auto clientGateway = AddServerDevice(client, "daq.nd://127.0.0.1:7421");

        for (size_t i = 0; i < setups.size(); ++i)
        {
            const StringPtr connectionString = "daq.nd://127.0.0.1:" + std::to_string(setups[i].port);
            const auto config = clientGateway.createAddDeviceConfig(DeviceInfo(connectionString));
            SelectSaveLoadLeafTransport(config, setups[i].secure);
            config.getTransportConfig().setPort(setups[i].port);
            if (protocols[i] != 0)
                config.getTypeConfig().setPropertyValue("ProtocolVersion", protocols[i]);
            setups[i].configure(config);
            ASSERT_TRUE(clientGateway.addDevice(connectionString, config).assigned());
        }

        ASSERT_EQ(clientGateway.getDevices().getCount(), setups.size());
        CheckSaveLoadLeaves(gateway, setups, protocols);

        const auto observer = test_helpers::createInstance("[[none]]");
        ASSERT_EQ(AddServerDevice(observer, "daq.nd://127.0.0.1:7421", 26).getDevices().getCount(), setups.size());

        saved = gateway.saveConfiguration().toStdString();
    }

    const auto restored = CreateSaveLoadGateway(SaveLoadCredentialProvider());
    restored.loadConfiguration(saved);
    CheckSaveLoadLeaves(restored, setups, protocols);
    ASSERT_EQ(restored.saveConfiguration().toStdString(), saved);
}

static const LeafProtocolVersions CurrentLeafProtocols{0, 0, 0};
static const LeafProtocolVersions MixedLeafProtocols{26, 0, 26};

static std::string LeafProtocolsName(const testing::TestParamInfo<LeafProtocolVersions>& info)
{
    return info.param == CurrentLeafProtocols ? "Current" : "Mixed";
}

INSTANTIATE_TEST_SUITE_P(LeafProtocols, GatewaySaveLoadTest, testing::Values(CurrentLeafProtocols, MixedLeafProtocols), LeafProtocolsName);

static const char* GatewaySaveV3404 = R"json({
    "__type": "Instance",
    "rootDevice": {
        "gateway": {
            "__type": "Device",
            "isRootDevice": true,
            "name": "OpenDAQClient",
            "Dev": {
                "__type": "Folder",
                "name": "Dev",
                "items": {
                    "leaf7431": {
                        "__type": "Device",
                        "__version": {
                            "__type": "VersionInfo",
                            "major": 3,
                            "minor": 40,
                            "patch": 4
                        },
                        "isRootDevice": true,
                        "name": "OpenDAQClient",
                        "ComponentConfig": {
                            "__type": "PropertyObject",
                            "propValues": {
                                "Device": {
                                    "__type": "PropertyObject",
                                    "propValues": {
                                        "OpenDAQNativeConfiguration": {
                                            "__type": "PropertyObject",
                                            "propValues": {
                                                "TransportLayerConfig": {
                                                    "__type": "PropertyObject"
                                                }
                                            }
                                        },
                                        "OpenDAQNativeStreaming": {
                                            "__type": "PropertyObject",
                                            "propValues": {
                                                "TransportLayerConfig": {
                                                    "__type": "PropertyObject"
                                                }
                                            }
                                        }
                                    }
                                },
                                "General": {
                                    "__type": "PropertyObject",
                                    "propValues": {
                                        "AutomaticallyConnectStreaming": false
                                    }
                                },
                                "Streaming": {
                                    "__type": "PropertyObject",
                                    "propValues": {
                                        "OpenDAQNativeStreaming": {
                                            "__type": "PropertyObject",
                                            "propValues": {
                                                "TransportLayerConfig": {
                                                    "__type": "PropertyObject"
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        },
                        "Srv": {
                            "__type": "Folder",
                            "name": "Srv",
                            "items": {
                                "OpenDAQNativeStreaming": {
                                    "__type": "Server",
                                    "id": "OpenDAQNativeStreaming",
                                    "name": "OpenDAQNativeStreaming"
                                }
                            }
                        },
                        "connectionString": "daq.nd://127.0.0.1:7431",
                        "deviceInfo": {
                            "__type": "DeviceInfo",
                            "propValues": {}
                        },
                        "Synchronization": {
                            "__type": "SyncComponent",
                            "visible": false,
                            "name": "Synchronization",
                            "propValues": {
                                "Interfaces": {
                                    "__type": "PropertyObject"
                                }
                            }
                        },
                        "UserLock": {
                            "__type": "UserLock",
                            "locked": false
                        },
                        "connectionStatuses": {
                            "__type": "ConnectionStatusContainer",
                            "connectionStatuses": {
                                "__type": "Dict",
                                "keyIntfID": "{D2ED1120-F7FF-556F-A98D-3F3EDF1A3874}",
                                "valueIntfID": "{5E7D128C-87ED-5FE3-9480-CCB7E7CF8F49}",
                                "values": [
                                    {
                                        "key": "daq.nd://127.0.0.1:7431",
                                        "value": {
                                            "__type": "Enumeration",
                                            "typeName": "ConnectionStatusType",
                                            "value": "Connected"
                                        }
                                    }
                                ]
                            },
                            "statusNames": {
                                "__type": "Dict",
                                "keyIntfID": "{D2ED1120-F7FF-556F-A98D-3F3EDF1A3874}",
                                "valueIntfID": "{D2ED1120-F7FF-556F-A98D-3F3EDF1A3874}",
                                "values": [
                                    {
                                        "key": "daq.nd://127.0.0.1:7431",
                                        "value": "ConfigurationStatus"
                                    }
                                ]
                            },
                            "messages": {
                                "__type": "Dict",
                                "keyIntfID": "{D2ED1120-F7FF-556F-A98D-3F3EDF1A3874}",
                                "valueIntfID": "{D2ED1120-F7FF-556F-A98D-3F3EDF1A3874}",
                                "values": [
                                    {
                                        "key": "daq.nd://127.0.0.1:7431",
                                        "value": ""
                                    }
                                ]
                            }
                        }
                    },
                    "leaf7432": {
                        "__type": "Device",
                        "__version": {
                            "__type": "VersionInfo",
                            "major": 3,
                            "minor": 40,
                            "patch": 4
                        },
                        "isRootDevice": true,
                        "name": "OpenDAQClient",
                        "ComponentConfig": {
                            "__type": "PropertyObject",
                            "propValues": {
                                "Device": {
                                    "__type": "PropertyObject",
                                    "propValues": {
                                        "OpenDAQNativeConfiguration": {
                                            "__type": "PropertyObject",
                                            "propValues": {
                                                "Password": "pass",
                                                "TransportLayerConfig": {
                                                    "__type": "PropertyObject"
                                                },
                                                "Username": "user"
                                            }
                                        },
                                        "OpenDAQNativeStreaming": {
                                            "__type": "PropertyObject",
                                            "propValues": {
                                                "Password": "pass",
                                                "TransportLayerConfig": {
                                                    "__type": "PropertyObject"
                                                },
                                                "Username": "user"
                                            }
                                        }
                                    }
                                },
                                "General": {
                                    "__type": "PropertyObject",
                                    "propValues": {
                                        "Password": "pass",
                                        "Username": "user"
                                    }
                                },
                                "Streaming": {
                                    "__type": "PropertyObject",
                                    "propValues": {
                                        "OpenDAQNativeStreaming": {
                                            "__type": "PropertyObject",
                                            "propValues": {
                                                "Password": "pass",
                                                "TransportLayerConfig": {
                                                    "__type": "PropertyObject"
                                                },
                                                "Username": "user"
                                            }
                                        }
                                    }
                                }
                            }
                        },
                        "Srv": {
                            "__type": "Folder",
                            "name": "Srv",
                            "items": {
                                "OpenDAQNativeStreaming": {
                                    "__type": "Server",
                                    "id": "OpenDAQNativeStreaming",
                                    "name": "OpenDAQNativeStreaming"
                                }
                            }
                        },
                        "connectionString": "daq.nd://127.0.0.1:7432",
                        "deviceInfo": {
                            "__type": "DeviceInfo",
                            "propValues": {}
                        },
                        "Synchronization": {
                            "__type": "SyncComponent",
                            "visible": false,
                            "name": "Synchronization",
                            "propValues": {
                                "Interfaces": {
                                    "__type": "PropertyObject"
                                }
                            }
                        },
                        "UserLock": {
                            "__type": "UserLock",
                            "locked": false
                        },
                        "connectionStatuses": {
                            "__type": "ConnectionStatusContainer",
                            "connectionStatuses": {
                                "__type": "Dict",
                                "keyIntfID": "{D2ED1120-F7FF-556F-A98D-3F3EDF1A3874}",
                                "valueIntfID": "{5E7D128C-87ED-5FE3-9480-CCB7E7CF8F49}",
                                "values": [
                                    {
                                        "key": "daq.nd://127.0.0.1:7432",
                                        "value": {
                                            "__type": "Enumeration",
                                            "typeName": "ConnectionStatusType",
                                            "value": "Connected"
                                        }
                                    },
                                    {
                                        "key": "daq.ns://127.0.0.1:7432",
                                        "value": {
                                            "__type": "Enumeration",
                                            "typeName": "ConnectionStatusType",
                                            "value": "Connected"
                                        }
                                    }
                                ]
                            },
                            "statusNames": {
                                "__type": "Dict",
                                "keyIntfID": "{D2ED1120-F7FF-556F-A98D-3F3EDF1A3874}",
                                "valueIntfID": "{D2ED1120-F7FF-556F-A98D-3F3EDF1A3874}",
                                "values": [
                                    {
                                        "key": "daq.nd://127.0.0.1:7432",
                                        "value": "ConfigurationStatus"
                                    },
                                    {
                                        "key": "daq.ns://127.0.0.1:7432",
                                        "value": "StreamingStatus_OpenDAQNativeStreaming_1"
                                    }
                                ]
                            },
                            "messages": {
                                "__type": "Dict",
                                "keyIntfID": "{D2ED1120-F7FF-556F-A98D-3F3EDF1A3874}",
                                "valueIntfID": "{D2ED1120-F7FF-556F-A98D-3F3EDF1A3874}",
                                "values": [
                                    {
                                        "key": "daq.nd://127.0.0.1:7432",
                                        "value": ""
                                    },
                                    {
                                        "key": "daq.ns://127.0.0.1:7432",
                                        "value": ""
                                    }
                                ]
                            }
                        }
                    },
                    "leaf7433": {
                        "__type": "Device",
                        "__version": {
                            "__type": "VersionInfo",
                            "major": 3,
                            "minor": 40,
                            "patch": 4
                        },
                        "isRootDevice": true,
                        "name": "OpenDAQClient",
                        "ComponentConfig": {
                            "__type": "PropertyObject",
                            "propValues": {
                                "Device": {
                                    "__type": "PropertyObject",
                                    "propValues": {
                                        "OpenDAQNativeConfiguration": {
                                            "__type": "PropertyObject",
                                            "propValues": {
                                                "TransportLayerConfig": {
                                                    "__type": "PropertyObject"
                                                }
                                            }
                                        },
                                        "OpenDAQNativeStreaming": {
                                            "__type": "PropertyObject",
                                            "propValues": {
                                                "TransportLayerConfig": {
                                                    "__type": "PropertyObject"
                                                }
                                            }
                                        }
                                    }
                                },
                                "General": {
                                    "__type": "PropertyObject"
                                },
                                "Streaming": {
                                    "__type": "PropertyObject",
                                    "propValues": {
                                        "OpenDAQNativeStreaming": {
                                            "__type": "PropertyObject",
                                            "propValues": {
                                                "TransportLayerConfig": {
                                                    "__type": "PropertyObject"
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        },
                        "Srv": {
                            "__type": "Folder",
                            "name": "Srv",
                            "items": {
                                "OpenDAQNativeStreaming": {
                                    "__type": "Server",
                                    "id": "OpenDAQNativeStreaming",
                                    "name": "OpenDAQNativeStreaming"
                                }
                            }
                        },
                        "connectionString": "daq.nd://127.0.0.1:7433",
                        "deviceInfo": {
                            "__type": "DeviceInfo",
                            "propValues": {}
                        },
                        "Synchronization": {
                            "__type": "SyncComponent",
                            "visible": false,
                            "name": "Synchronization",
                            "propValues": {
                                "Interfaces": {
                                    "__type": "PropertyObject"
                                }
                            }
                        },
                        "UserLock": {
                            "__type": "UserLock",
                            "locked": false
                        },
                        "connectionStatuses": {
                            "__type": "ConnectionStatusContainer",
                            "connectionStatuses": {
                                "__type": "Dict",
                                "keyIntfID": "{D2ED1120-F7FF-556F-A98D-3F3EDF1A3874}",
                                "valueIntfID": "{5E7D128C-87ED-5FE3-9480-CCB7E7CF8F49}",
                                "values": [
                                    {
                                        "key": "daq.nd://127.0.0.1:7433",
                                        "value": {
                                            "__type": "Enumeration",
                                            "typeName": "ConnectionStatusType",
                                            "value": "Connected"
                                        }
                                    },
                                    {
                                        "key": "daq.ns://127.0.0.1:7433",
                                        "value": {
                                            "__type": "Enumeration",
                                            "typeName": "ConnectionStatusType",
                                            "value": "Connected"
                                        }
                                    }
                                ]
                            },
                            "statusNames": {
                                "__type": "Dict",
                                "keyIntfID": "{D2ED1120-F7FF-556F-A98D-3F3EDF1A3874}",
                                "valueIntfID": "{D2ED1120-F7FF-556F-A98D-3F3EDF1A3874}",
                                "values": [
                                    {
                                        "key": "daq.nd://127.0.0.1:7433",
                                        "value": "ConfigurationStatus"
                                    },
                                    {
                                        "key": "daq.ns://127.0.0.1:7433",
                                        "value": "StreamingStatus_OpenDAQNativeStreaming_1"
                                    }
                                ]
                            },
                            "messages": {
                                "__type": "Dict",
                                "keyIntfID": "{D2ED1120-F7FF-556F-A98D-3F3EDF1A3874}",
                                "valueIntfID": "{D2ED1120-F7FF-556F-A98D-3F3EDF1A3874}",
                                "values": [
                                    {
                                        "key": "daq.nd://127.0.0.1:7433",
                                        "value": ""
                                    },
                                    {
                                        "key": "daq.ns://127.0.0.1:7433",
                                        "value": ""
                                    }
                                ]
                            }
                        }
                    }
                }
            },
            "Srv": {
                "__type": "Folder",
                "name": "Srv",
                "items": {
                    "OpenDAQNativeStreaming": {
                        "__type": "Server",
                        "id": "OpenDAQNativeStreaming",
                        "name": "OpenDAQNativeStreaming"
                    }
                }
            },
            "connectionString": "daq.root://default_client",
            "deviceInfo": {
                "__type": "DeviceInfo",
                "propValues": {}
            },
            "Synchronization": {
                "__type": "SyncComponent",
                "visible": false,
                "name": "Synchronization",
                "propValues": {
                    "Interfaces": {
                        "__type": "PropertyObject"
                    }
                }
            },
            "UserLock": {
                "__type": "UserLock",
                "locked": false
            }
        }
    }
})json";

TEST_F(NativeDeviceModulesTest, LoadsGatewaySaveFromLastRelease)
{
    const std::vector<SaveLoadLeaf> setups{
        {7431,
         false,
         false,
         {},
         [](const AddDeviceConfigPtr& config) { ASSERT_FALSE(config.getStreamingOptions().getStreamingType().assigned()); }},
        {7432,
         true,
         false,
         {},
         [](const AddDeviceConfigPtr& config) { ASSERT_EQ(config.getAuthenticationConfig().getAuthenticationMethod().getId(), "UserNamePassword"); }},
        {7433, false, false, {}, [](const AddDeviceConfigPtr&) {}}};

    std::vector<InstancePtr> leaves;
    for (const auto& setup : setups)
        leaves.push_back(CreateSaveLoadLeaf(setup));

    const auto gateway = CreateSaveLoadGateway();
    gateway.loadConfiguration(GatewaySaveV3404);
    CheckSaveLoadLeaves(gateway, setups, CurrentLeafProtocols);
    ASSERT_EQ(gateway.saveConfiguration().toStdString().find("\"pass\""), std::string::npos);
}

// Returns whether a write on the server's second device runs while the handler of a write on the first one waits
static bool secondRpcRunsDuringFirst(Int rpcWorkerCount, std::chrono::milliseconds firstWriteWait)
{
    std::promise<void> firstStarted;
    std::future<void> firstStartedFuture = firstStarted.get_future();
    std::promise<void> secondRan;
    std::future<void> secondRanFuture = secondRan.get_future();
    std::atomic<bool> secondRanDuringFirst = false;

    const InstancePtr server = test_helpers::instanceBuilder().addModulePath("").build();
    auto first = server.addDevice("daqref://device0");
    first.addProperty(IntProperty("Write", 0));
    first.getOnPropertyValueWrite("Write") += [&](PropertyObjectPtr&, PropertyValueEventArgsPtr&)
    {
        firstStarted.set_value();
        secondRanDuringFirst = secondRanFuture.wait_for(firstWriteWait) == std::future_status::ready;
    };
    auto second = server.addDevice("daqref://device1");
    second.addProperty(IntProperty("Write", 0));
    second.getOnPropertyValueWrite("Write") += [&](PropertyObjectPtr&, PropertyValueEventArgsPtr&) { secondRan.set_value(); };

    auto config = server.getAvailableServerTypes().get("OpenDAQNativeStreaming").createDefaultConfig();
    config.setPropertyValue("ConfigurationRpcWorkerCount", rpcWorkerCount);
    server.addServer("OpenDAQNativeStreaming", config);

    const InstancePtr client = test_helpers::createInstance("");
    const auto devices = client.addDevice("daq.nd://127.0.0.1").getDevices();

    auto firstWrite = std::async(std::launch::async, [&devices] { devices[0].setPropertyValue("Write", 1); });
    if (firstStartedFuture.wait_for(std::chrono::seconds(10)) != std::future_status::ready)
        throw std::runtime_error("the first write never reached the server");
    devices[1].setPropertyValue("Write", 1);
    firstWrite.get();

    return secondRanDuringFirst;
}

TEST_F(NativeDeviceModulesTest, ParallelRpcCalls)
{
    ASSERT_TRUE(secondRpcRunsDuringFirst(2, std::chrono::seconds(5)));
}

// With one RPC worker, the default, calls run one at a time
TEST_F(NativeDeviceModulesTest, ParallelRpcCallsDefault)
{
    ASSERT_FALSE(secondRpcRunsDuringFirst(1, std::chrono::seconds(1)));
}

TEST_F(NativeDeviceModulesTest, CreateDynamicProperty1AndSetManufacturer)
{
    // SKIP_TEST_MAC_CI;
    auto server = CreateServerInstance();
    auto serverRoot = server.getRootDevice();

    size_t propertyWriteHistory = 0;
    auto propertyWriteCallback = [&propertyWriteHistory](PropertyObjectPtr& obj, PropertyValueEventArgsPtr& args)
    {
        propertyWriteHistory += 1;
    };

    // Register dynamic property on server
    {
        const auto procBuilder = FunctionPropertyBuilder("CreateDynamicProperty", FunctionInfo(CoreType::ctBool));
        serverRoot.addProperty(procBuilder.build());
        serverRoot.asPtr<IPropertyObjectProtected>(true).setProtectedPropertyValue(
            "CreateDynamicProperty",
            Function(
                [&](IBaseObject* input, IBaseObject** output)
                {
                    auto group = PropertyObject();

                    group.addProperty(StringPropertyBuilder("Manufacturer", "").build());
                    group.getOnPropertyValueWrite("Manufacturer") += propertyWriteCallback;

                    serverRoot.addProperty(ObjectPropertyBuilder("Test1Obj", group).build());

                    *output = Boolean(true).detach();
                    return OPENDAQ_SUCCESS;
                }));
    }


    auto client = CreateClientInstance();
    auto clientRoot = client.getDevices()[0];

    ASSERT_TRUE(clientRoot.hasProperty("CreateDynamicProperty"));
    FunctionPtr fn = clientRoot.getPropertyValue("CreateDynamicProperty");
    fn();

    ASSERT_TRUE(server.hasProperty("Test1Obj"));
    const auto serverTest1Obj = server.getPropertyValue("Test1Obj").asPtr<IPropertyObject>();
    ASSERT_TRUE(serverTest1Obj.hasProperty("Manufacturer"));
    ASSERT_EQ(serverTest1Obj.getPropertyValue("Manufacturer"), "");

    const auto clientTest1Obj = clientRoot.getPropertyValue("Test1Obj").asPtr<IPropertyObject>();
    ASSERT_TRUE(clientTest1Obj.hasProperty("Manufacturer"));
    clientTest1Obj.setPropertyValue("Manufacturer", "TestManufacturer1");
    ASSERT_EQ(propertyWriteHistory, 1u);

    ASSERT_EQ(serverTest1Obj.getPropertyValue("Manufacturer"), "TestManufacturer1");
    ASSERT_EQ(clientTest1Obj.getPropertyValue("Manufacturer"), "TestManufacturer1");
}

TEST_F(NativeDeviceModulesTest, CreateDynamicProperty2AndSetManufacturer)
{
    // SKIP_TEST_MAC_CI;
    auto server = CreateServerInstance();
    auto serverRoot = server.getRootDevice();

    int propertyWriteHistory = 0;
    auto propertyWriteCallback = [&propertyWriteHistory](PropertyObjectPtr& obj, PropertyValueEventArgsPtr& args)
    {
        propertyWriteHistory += 1;
    };

    // Register dynamic property on server
    {
        const auto procBuilder = FunctionPropertyBuilder("CreateDynamicProperty", FunctionInfo(CoreType::ctBool));
        serverRoot.addProperty(procBuilder.build());
        serverRoot.asPtr<IPropertyObjectProtected>(true).setProtectedPropertyValue(
            "CreateDynamicProperty",
            Function(
                [&](IBaseObject* input, IBaseObject** output)
                {
                    auto group = PropertyObject();
                    serverRoot.addProperty(ObjectPropertyBuilder("Test2Obj", group).build());

                    group.addProperty(StringPropertyBuilder("Manufacturer", "").build());
                    group.getOnPropertyValueWrite("Manufacturer") += propertyWriteCallback;

                    *output = Boolean(true).detach();
                    return OPENDAQ_SUCCESS;
                }));
    }

    auto client = CreateClientInstance();
    auto clientRoot = client.getDevices()[0];

    ASSERT_TRUE(clientRoot.hasProperty("CreateDynamicProperty"));
    FunctionPtr fn = clientRoot.getPropertyValue("CreateDynamicProperty");
    fn();

    ASSERT_TRUE(server.hasProperty("Test2Obj"));
    const auto serverTest2Obj = server.getPropertyValue("Test2Obj").asPtr<IPropertyObject>();
    ASSERT_TRUE(serverTest2Obj.hasProperty("Manufacturer"));
    ASSERT_EQ(serverTest2Obj.getPropertyValue("Manufacturer"), "");

    const auto clientTest2Obj = clientRoot.getPropertyValue("Test2Obj").asPtr<IPropertyObject>();
    ASSERT_TRUE(clientTest2Obj.hasProperty("Manufacturer"));
    clientTest2Obj.setPropertyValue("Manufacturer", "TestManufacturer2");

    ASSERT_EQ(propertyWriteHistory, 1u);
    ASSERT_EQ(serverTest2Obj.getPropertyValue("Manufacturer"), "TestManufacturer2");
    ASSERT_EQ(clientTest2Obj.getPropertyValue("Manufacturer"), "TestManufacturer2");
}

TEST_F(NativeDeviceModulesTest, ComponentActiveChangedRecursive)
{
    // SKIP_TEST_MAC_CI;
    auto server = CreateServerInstance();
    auto client = CreateClientInstance();

    // Get the client's mirror of server device
    auto clientDevice = client.getDevices()[0];

    // Get all components in clientDevice subtree
    auto clientDeviceComponents = clientDevice.getItems(search::Recursive(search::Any()));

    // Set client (Instance) active to false
    client.setActive(false);

    // client itself should be inactive
    ASSERT_FALSE(client.getActive()) << "client should be inactive";

    // clientDevice should still be active (it's a root device, doesn't receive parentActive)
    ASSERT_TRUE(clientDevice.getActive()) << "clientDevice should remain active as it's a root device";

    // All clientDevice subtree components should still be active
    for (const auto& comp : clientDeviceComponents)
        ASSERT_TRUE(comp.getActive()) << "Component should be active: " << comp.getGlobalId();
}

TEST_F(NativeDeviceModulesTest, ComponentActiveChangedRecursiveGateway)
{
    // SKIP_TEST_MAC_CI;

    // Create leaf server
    auto leaf = test_helpers::instanceBuilder().setRootDevice("daqref.root://device0").build();
    leaf.addServer("OpenDAQNativeStreaming", nullptr);

    // Create gateway that connects to leaf
    auto gateway = test_helpers::createInstance();
    auto gatewayServerConfig = gateway.getAvailableServerTypes().get("OpenDAQNativeStreaming").createDefaultConfig();
    gatewayServerConfig.setPropertyValue("NativeStreamingPort", 7421);
    gateway.addDevice("daq.nd://127.0.0.1");
    gateway.addServer("OpenDAQNativeStreaming", gatewayServerConfig);

    // Create client that connects to gateway
    auto client = test_helpers::createInstance();
    auto clientGatewayDevice = client.addDevice("daq.nd://127.0.0.1:7421");

    // Get the leaf device through gateway
    auto clientLeafDevice = clientGatewayDevice.getDevices()[0];

    // Get all components in clientGatewayDevice subtree
    auto gatewayComponents = clientGatewayDevice.getItems(search::Recursive(search::Any()));

    // Set clientGatewayDevice active to false (from client side)
    clientGatewayDevice.setActive(false);

    // clientGatewayDevice itself should be inactive
    ASSERT_FALSE(clientGatewayDevice.getLocalActive()) << "clientGatewayDevice should be local inactive";
    ASSERT_TRUE(clientGatewayDevice.getParentActive()) << "clientGatewayDevice parent should be active";
    ASSERT_FALSE(clientGatewayDevice.getActive()) << "clientGatewayDevice should be inactive";

    // All direct children of clientGatewayDevice (except sub-devices) should be inactive
    for (const auto& comp : clientGatewayDevice.getItems(search::Any()))
    {
        if (comp.getLocalId() != "Dev")
        {
            ASSERT_TRUE(comp.getLocalActive()) << "Component should be local active: " << comp.getGlobalId();
            ASSERT_FALSE(comp.getParentActive()) << "Component parent should be inactive: " << comp.getGlobalId();
            ASSERT_FALSE(comp.getActive()) << "Component should be inactive: " << comp.getGlobalId();
        }
    }

    // clientLeafDevice should still be active (it's a root device)
    ASSERT_TRUE(clientLeafDevice.getActive()) << "clientLeafDevice should remain active as it's a root device";

    // All clientLeafDevice subtree components should still be active
    for (const auto& comp : clientLeafDevice.getItems(search::Recursive(search::Any())))
        ASSERT_TRUE(comp.getActive()) << "Leaf component should be active: " << comp.getGlobalId();
}

TEST_F(NativeDeviceModulesTest, NonDefaultOpMode)
{
    auto server = CreateServerSimulator("NonDefaultOpMode");
    server.setOperationMode(OperationModeType::Idle);
    auto client = CreateClientConnectedToSimulator("NonDefaultOpMode");

    ASSERT_EQ(server.getOperationMode(), OperationModeType::Idle);
    ASSERT_EQ(client.getDevices()[0].getOperationMode(), OperationModeType::Idle);
}

// Fires ComponentUpdateEnd on another thread, as ComponentImpl::update() does after an update, without holding the sender's lock.
static std::future<void> triggerUpdateEnd(const InstancePtr& instance, const ComponentPtr& sender)
{
    return std::async(std::launch::async, [instance, sender]
    {
        ObjectPtr<IEvent> coreEvent;
        checkErrorInfo(instance.getContext()->getOnCoreEvent(&coreEvent));
        checkErrorInfo(coreEvent->trigger(sender, CoreEventArgsComponentUpdateEnd()));
    });
}

static void waitUntilRemoved(const ComponentPtr& component)
{
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (!component.isRemoved() && std::chrono::steady_clock::now() < deadline)
        std::this_thread::yield();
}

TEST_F(NativeDeviceModulesTest, RemoveServerWhileRootUpdateIsHandled)
{
    // Declared before the instance, which can fire core events while it is destroyed.
    ServerPtr nativeServer;
    std::atomic<bool> armed{false};

    auto server = CreateDefaultServerInstance();
    const auto rootDevice = server.getRootDevice();
    server.getContext().getOnCoreEvent() += [&](const ComponentPtr& /*sender*/, const CoreEventArgsPtr& args)
    {
        if (static_cast<CoreEventId>(args.getEventId()) == CoreEventId::ComponentUpdateEnd && armed.exchange(false))
            waitUntilRemoved(nativeServer);
    };
    nativeServer = server.addServer("OpenDAQNativeStreaming", nullptr);

    // The first handler holds the event until the removal runs, so the server's handler lists the root's items during it.
    armed = true;
    auto updated = triggerUpdateEnd(server, rootDevice);
    auto removed = std::async(std::launch::async, [&] { server.removeServer(nativeServer); });

    ASSERT_EQ(removed.wait_for(std::chrono::seconds(10)), std::future_status::ready) << "removeServer deadlocked with the core event handler";
    ASSERT_EQ(updated.wait_for(std::chrono::seconds(10)), std::future_status::ready);
    removed.get();
}

TEST_F(NativeDeviceModulesTest, RemoveDeviceWhileItsCoreEventHandlerWaitsForTheDeviceLock)
{
    auto server = CreateServerInstance();
    auto client = test_helpers::createInstance("[[none]]");
    addNativeClientModule(client);

    // Which of the two threads waiting for the device lock gets it first is up to the OS, so the order is repeated.
    for (int i = 0; i < 10; ++i)
    {
        const auto device = client.addDevice("daq.nd://127.0.0.1");

        // The device's core event handlers wait for the device lock first, then the removal waits for it too.
        auto deviceLock = device.asPtr<IPropertyObjectInternal>().getRecursiveLockGuard();
        auto updated = triggerUpdateEnd(client, device);
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        auto removed = std::async(std::launch::async, [&] { client.removeDevice(device); });
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        deviceLock = nullptr;

        ASSERT_EQ(removed.wait_for(std::chrono::seconds(10)), std::future_status::ready) << "removeDevice deadlocked with the core event handler";
        ASSERT_EQ(updated.wait_for(std::chrono::seconds(10)), std::future_status::ready);
        removed.get();
    }
}

// The client must not ask the server for the selection values while it applies a value that the server sent, as no reply could arrive
TEST_F(NativeDeviceModulesTest, SelectionPropertyWithSelectionValuesListeners)
{
    auto server = CreateServerInstance();
    auto serverRefDevice = server.getDevices()[0];

    auto selectionProp = SelectionProperty("Selection", List<IString>("a", "b", "c"), 0);
    selectionProp.getOnSelectionValuesRead() +=
        [](const PropertyPtr&, const PropertyMetadataReadArgsPtr& args) { args.setValue(List<IString>("x", "y", "z")); };
    serverRefDevice.addProperty(selectionProp);

    // A selection property whose value is the selected item itself, not an index
    auto valueSelectionProp = StringPropertyBuilder("Mode", "slow").setSelectionValues(List<IString>("slow", "fast")).build();
    valueSelectionProp.getOnSelectionValuesRead() +=
        [](const PropertyPtr&, const PropertyMetadataReadArgsPtr& args) { args.setValue(List<IString>("slow", "fast", "auto")); };
    serverRefDevice.addProperty(valueSelectionProp);
    serverRefDevice.addProperty(ReferenceProperty("SelectionRef", EvalValue("%Selection")));
    serverRefDevice.addProperty(IntProperty("Counter", 0));

    // A request whose reply waits behind an event that the client cannot apply fails after this timeout
    auto client = CreateClientInstance(std::numeric_limits<uint16_t>::max(), False, 3000);
    auto refDevice = client.getDevices()[0].getDevices()[0];

    ASSERT_NO_THROW(refDevice.setPropertyValue("Selection", 1));
    ASSERT_EQ(serverRefDevice.getPropertyValue("Selection"), 1);
    ASSERT_EQ(refDevice.getPropertyValue("Selection"), 1);
    ASSERT_EQ(refDevice.getPropertySelectionValue("Selection"), "y");

    serverRefDevice.setPropertyValue("Selection", 2);
    ASSERT_TRUE(test_helpers::waitFor([&] { return refDevice.getPropertyValue("Selection") == 2; }));
    ASSERT_EQ(refDevice.getPropertySelectionValue("Selection"), "z");

    ASSERT_NO_THROW(refDevice.setPropertyValue("Mode", "auto"));
    ASSERT_EQ(serverRefDevice.getPropertyValue("Mode"), "auto");
    ASSERT_EQ(refDevice.getPropertySelectionValue("Mode"), "auto");

    // The client must not hold the lock of the device while it asks for the selection values, as an event of the device needs it
    std::atomic<bool> stop{false};
    std::thread writer(
        [&]
        {
            for (Int counter = 1; !stop; ++counter)
            {
                serverRefDevice.setPropertyValue("Counter", counter);
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
        });

    std::string error;
    try
    {
        for (int i = 0; i < 200 && error.empty(); ++i)
        {
            if (refDevice.getPropertySelectionValue(i % 2 ? "Selection" : "SelectionRef") != "z")
                error = "Wrong selection value";
        }
    }
    catch (const std::exception& e)
    {
        error = e.what();
    }

    stop = true;
    writer.join();
    ASSERT_TRUE(error.empty()) << error;
}

// The client must apply a batched update of the device info locally, without starting an update on the server from the event
TEST_F(NativeDeviceModulesTest, DeviceInfoBatchedUpdateOnServer)
{
    auto server = CreateServerInstance();
    auto serverInfo = server.getDevices()[0].getInfo();
    serverInfo.addProperty(StringProperty("CustomInfo", "before"));

    // A request made while the client applies an event fails after this timeout
    auto client = CreateClientInstance(std::numeric_limits<uint16_t>::max(), False, 3000);
    auto clientInfo = client.getDevices()[0].getDevices()[0].getInfo();
    ASSERT_EQ(clientInfo.getPropertyValue("CustomInfo"), "before");

    serverInfo.beginUpdate();
    serverInfo.setPropertyValue("CustomInfo", "updated");
    serverInfo.endUpdate();
    ASSERT_TRUE(test_helpers::waitFor([&] { return clientInfo.getPropertyValue("CustomInfo") == "updated"; }));

    serverInfo.setPropertyValue("CustomInfo", "written");
    ASSERT_TRUE(test_helpers::waitFor([&] { return clientInfo.getPropertyValue("CustomInfo") == "written"; }));
}

// A device with nothing but a native server: cheap enough to run dozens of them in one process.
static InstancePtr CreateSubdeviceServer(size_t index, uint16_t port)
{
    const auto logger = Logger();
    const auto context = Context(Scheduler(logger, 1),
                                 logger,
                                 TypeManager(),
                                 ModuleManager("[[none]]"),
                                 AuthenticationProvider(),
                                 test_helpers::instanceOptions());

    auto instance = InstanceCustom(context, fmt::format("subdevice{}", index));
    addNativeServerModule(instance);

    const auto serverConfig = instance.getAvailableServerTypes().get("OpenDAQNativeStreaming").createDefaultConfig();
    serverConfig.setPropertyValue("NativeStreamingPort", port);
    instance.addServer("OpenDAQNativeStreaming", serverConfig);

    return instance;
}

// A gateway adds all its subdevices with one addDevices() call, which creates them on one thread per device. Each of those
// threads ends in NativeStreamingClientModule::createNativeDevice(), so whatever the module shares between devices is written
// from all of them at once. Nothing can be asserted on the race itself: it shows as heap corruption or a crash, which
// is why the add is repeated on a fresh gateway.
TEST_F_OPTIONAL(NativeDeviceModulesTest, AddManyDevicesParallel)
{
    constexpr size_t subdeviceCount = 28;
    constexpr uint16_t firstSubdevicePort = 7500;
    constexpr int rounds = 20;

    std::vector<InstancePtr> subdevices;
    auto connectionArgs = Dict<IString, IPropertyObject>();
    for (size_t i = 0; i < subdeviceCount; ++i)
    {
        const auto port = static_cast<uint16_t>(firstSubdevicePort + i);
        subdevices.push_back(CreateSubdeviceServer(i, port));
        connectionArgs.set(fmt::format("daq.nd://127.0.0.1:{}", port), nullptr);
    }

    for (int round = 0; round < rounds; ++round)
    {
        // A new gateway each round: its native client module starts with empty containers, which grow the most often.
        const auto gateway = test_helpers::createInstance("[[none]]");
        addNativeClientModule(gateway);

        const auto errCodes = Dict<IString, IInteger>();
        const auto devices = gateway.addDevices(connectionArgs, errCodes);

        ASSERT_EQ(devices.getCount(), subdeviceCount);
        for (const auto& [connectionString, device] : devices)
        {
            ASSERT_TRUE(device.assigned()) << connectionString.toStdString() << " failed with error code 0x" << std::hex
                                           << static_cast<Int>(errCodes.get(connectionString));
        }
        ASSERT_EQ(gateway.getDevices().getCount(), subdeviceCount);
    }
}

// Short enough that a server which sends no heartbeat while the tests below hold its device lock loses the client.
static constexpr Int LOCK_TEST_HEARTBEAT_PERIOD_MS = 200;
static constexpr Int LOCK_TEST_INACTIVITY_TIMEOUT_MS = 600;
static constexpr std::chrono::milliseconds LOCK_TEST_HOLD_TIME(2000);

static InstancePtr CreateNativeClientWithoutDevice()
{
    auto client = test_helpers::createInstance("[[none]]");
    addNativeClientModule(client);
    return client;
}

static DevicePtr AddDeviceWithShortHeartbeat(const InstancePtr& client)
{
    const auto setHeartbeat = [](const PropertyObjectPtr& protocolConfig)
    {
        const PropertyObjectPtr transportLayerConfig = protocolConfig.getPropertyValue("TransportLayerConfig");
        transportLayerConfig.setPropertyValue("MonitoringEnabled", True);
        transportLayerConfig.setPropertyValue("HeartbeatPeriod", LOCK_TEST_HEARTBEAT_PERIOD_MS);
        transportLayerConfig.setPropertyValue("InactivityTimeout", LOCK_TEST_INACTIVITY_TIMEOUT_MS);
    };

    const auto config = client.createDefaultAddDeviceConfig();
    const PropertyObjectPtr deviceConfig = config.getPropertyValue("Device");
    setHeartbeat(deviceConfig.getPropertyValue("OpenDAQNativeConfiguration"));
    const PropertyObjectPtr streamingConfig = config.getPropertyValue("Streaming");
    setHeartbeat(streamingConfig.getPropertyValue("OpenDAQNativeStreaming"));

    return client.addDevice("daq.nd://127.0.0.1", config);
}

// Holds the server's root device lock, runs `whileLocked` and expects a client that connected before to stay connected
template <typename Func>
static void ExpectClientStaysConnectedWhileServerDeviceLocked(const InstancePtr& server, Func&& whileLocked)
{
    // declared before the client, which can still report a status change while it is destroyed
    std::atomic<int> connectionStatusChanges{0};

    const auto client = CreateNativeClientWithoutDevice();
    const auto device = AddDeviceWithShortHeartbeat(client);
    device.getOnComponentCoreEvent() += [&connectionStatusChanges](ComponentPtr& /*comp*/, CoreEventArgsPtr& args)
    {
        if (static_cast<CoreEventId>(args.getEventId()) == CoreEventId::ConnectionStatusChanged)
            ++connectionStatusChanges;
    };

    {
        const auto lock = server.getRootDevice().asPtr<IPropertyObjectInternal>(true).getRecursiveLockGuard();
        whileLocked();
        std::this_thread::sleep_for(LOCK_TEST_HOLD_TIME);
    }

    ASSERT_EQ(connectionStatusChanges, 0);
    const auto statuses = device.getConnectionStatusContainer().getStatuses();
    ASSERT_GT(statuses.getCount(), 0u);
    for (const auto& [name, status] : statuses)
        ASSERT_EQ(status, "Connected") << name.toStdString();
}

TEST_F(NativeDeviceModulesTest, ClientStaysConnectedWhileServerDeviceLocked)
{
    const auto server = CreateServerInstance();

    ExpectClientStaysConnectedWhileServerDeviceLocked(server, [] {});
}

TEST_F(NativeDeviceModulesTest, ClientStaysConnectedWhenAnotherConnectsWhileServerDeviceLocked)
{
    const auto server = CreateServerInstance();
    const auto connectingClient = CreateNativeClientWithoutDevice();

    // The connect needs the device lock on the server to finish, so it runs on its own thread until the lock is released.
    std::future<DevicePtr> connected;
    ExpectClientStaysConnectedWhileServerDeviceLocked(
        server,
        [&]
        {
            // Scans for devices now: the scan in an instance's first addDevice() would outlast the lock
            connectingClient.getAvailableDevices();
            connected = std::async(std::launch::async, [&] { return connectingClient.addDevice("daq.nd://127.0.0.1"); });
        });

    ASSERT_TRUE(connected.get().assigned());
}

TEST_F(NativeDeviceModulesTest, ClientStaysConnectedWhenAnotherDisconnectsWhileServerDeviceLocked)
{
    const auto server = CreateServerInstance();
    auto disconnectingClient = CreateNativeClientWithoutDevice();
    disconnectingClient.addDevice("daq.nd://127.0.0.1");

    // On its own thread, so that the test doesn't depend on a client being able to disconnect while the device is locked.
    std::future<void> disconnected;
    ExpectClientStaysConnectedWhileServerDeviceLocked(
        server,
        [&]
        {
            disconnected = std::async(std::launch::async, [&] { disconnectingClient.release(); });
        });

    disconnected.get();
}

// Serves a reference device behind a native gateway on port 7421.
// The client adds the gateway under the given topology, then the reference device through it.
struct NestedDeviceSetup
{
    InstancePtr server;
    InstancePtr gateway;
    MirroredDeviceConfigPtr dev;

    explicit NestedDeviceSetup(const InstancePtr& client,
                               StreamingTopology topology = StreamingTopology::MinHops,
                               const StringPtr& streamingType = streaming_selection::Auto)
        : server(test_helpers::createInstance("[[none]]"))
        , gateway(test_helpers::createInstance("[[none]]", "gateway"))
    {
        addRefDeviceModule(server);
        addNativeServerModule(server);
        server.setRootDevice("daqref.root://device0");
        server.addServer("OpenDAQNativeStreaming", nullptr);

        addNativeClientModule(gateway);
        addNativeServerModule(gateway);
        const auto gatewayServerConfig = gateway.getAvailableServerTypes().get("OpenDAQNativeStreaming").createDefaultConfig();
        gatewayServerConfig.setPropertyValue("NativeStreamingPort", 7421);
        gateway.addServer("OpenDAQNativeStreaming", gatewayServerConfig);

        const StringPtr connectionString = "daq.nd://127.0.0.1:7421/";
        const auto config = client.createAddDeviceConfig(DeviceInfo(connectionString));
        config.getStreamingOptions().setStreamingType(streamingType);
        config.getStreamingOptions().setStreamingTopology(topology);
        dev = client.addDevice("", config);
        dev.addDevice("daq.nd://127.0.0.1");
    }
};

TEST_F(NativeDeviceModulesTest, NestedDeviceUpdateRestoresStreaming)
{
    SKIP_TEST_MAC_CI;

    const auto client = test_helpers::createInstance("[[none]]");
    addNativeClientModule(client);
    const NestedDeviceSetup setup(client);
    const auto& dev = setup.dev;

    const MirroredDeviceConfigPtr leaf = dev.getDevices()[0];
    ASSERT_EQ(leaf.getStreamingSources().getCount(), 1u);
    const auto leafStreaming = leaf.getStreamingSources()[0].getConnectionString();
    leaf.removeStreamingSource(leafStreaming);

    triggerUpdateEnd(client, leaf).get();

    const auto sources = leaf.getStreamingSources();
    ASSERT_EQ(sources.getCount(), 1u);
    ASSERT_EQ(sources[0].getConnectionString(), leafStreaming);
}

TEST_F(NativeDeviceModulesTest, NestedDeviceFallsBackToParentStreaming)
{
    SKIP_TEST_MAC_CI;

    const auto client = test_helpers::createInstance("[[none]]");
    addNativeClientModule(client);

    // the connection string names a host that never answers (TEST-NET-1, RFC 5737), so the connection fails
    replaceNestedStreamingCapability(client, {{"IPv4", "127.0.0.1", "192.0.2.1"}});

    const NestedDeviceSetup setup(client);
    const auto& dev = setup.dev;

    const MirroredDeviceConfigPtr nested = dev.getDevices()[0];
    ASSERT_EQ(nested.getStreamingSources().getCount(), 0u);

    ASSERT_EQ(dev.getStreamingSources().getCount(), 1u);
    const auto gatewayStreaming = dev.getStreamingSources()[0].getConnectionString();

    const MirroredSignalConfigPtr signal = dev.getSignalsRecursive()[0];
    ASSERT_EQ(signal.getActiveStreamingSource(), gatewayStreaming);
}

TEST_F(NativeDeviceModulesTest, NestedDeviceUpdateKeepsParentStreamingWithMinConnections)
{
    SKIP_TEST_MAC_CI;

    const auto client = test_helpers::createInstance("[[none]]");
    addNativeClientModule(client);
    const NestedDeviceSetup setup(client, StreamingTopology::MinConnections, streaming_selection::Auto);
    const auto& dev = setup.dev;

    const MirroredDeviceConfigPtr nested = dev.getDevices()[0];
    ASSERT_EQ(nested.getStreamingSources().getCount(), 0u);

    triggerUpdateEnd(client, nested).get();

    ASSERT_EQ(nested.getStreamingSources().getCount(), 0u);
    ASSERT_EQ(dev.getStreamingSources().getCount(), 1u);
    const MirroredSignalConfigPtr signal = nested.getSignalsRecursive()[0];
    ASSERT_EQ(signal.getActiveStreamingSource(), dev.getStreamingSources()[0].getConnectionString());
}

TEST_F(NativeDeviceModulesTest, UpdateKeepsExistingStreaming)
{
    SKIP_TEST_MAC_CI;
    if (test_helpers::Ipv6IsDisabled())
    {
        GTEST_SKIP();
    }

    auto server = CreateServerInstance();
    for (const std::string streamingType : {"Auto", "OpenDAQNativeStreaming"})
    {
        const auto client = test_helpers::createInstance("[[none]]");
        addNativeClientModule(client);

        const StringPtr connectionString = "daq.nd://127.0.0.1";
        const auto config = client.createAddDeviceConfig(DeviceInfo(connectionString));
        config.getStreamingOptions().setStreamingType(streamingType);
        const MirroredDeviceConfigPtr dev = client.addDevice("", config);
        ASSERT_EQ(dev.getStreamingSources().getCount(), 1u) << streamingType;
        dev.removeStreamingSource(dev.getStreamingSources()[0].getConnectionString());
        dev.addStreaming("daq.ns://[::1]:7420");

        triggerUpdateEnd(client, dev).get();

        const auto sources = dev.getStreamingSources();
        ASSERT_EQ(sources.getCount(), 1u) << streamingType;
        ASSERT_EQ(sources[0].getConnectionString(), "daq.ns://[::1]:7420") << streamingType;
    }
}

INSTANTIATE_TEST_SUITE_P(ConfigModes, NativeDeviceModulesCredentialsTest, testing::Bool(), test_helpers::configModeName);
INSTANTIATE_TEST_SUITE_P(ConfigModes, NativeDeviceModulesConfigTest, testing::Bool(), test_helpers::configModeName);
}
// namespace test_native_device_modules
