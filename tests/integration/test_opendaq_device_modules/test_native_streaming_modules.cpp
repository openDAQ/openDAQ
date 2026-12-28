#include <atomic>
#include <thread>
#include <coreobjects/authentication_provider_factory.h>
#include <coreobjects/permission_mask_builder_factory.h>
#include <coreobjects/permissions_builder_factory.h>
#include <coreobjects/user_factory.h>
#include <opendaq/mock/mock_device_module.h>
#include "test_helpers/device_modules.h"
#include "test_helpers/test_helpers.h"

using NativeStreamingModulesTest = testing::Test;

// The parameter is true when the credentials are supplied through the legacy config (see test_helpers::configModeName)
class NativeStreamingModulesCredentialsTest : public testing::TestWithParam<bool>
{
};

using namespace daq;

namespace test_native_streaming_modules
{

static InstancePtr CreateServerInstance(const AuthenticationProviderPtr& authenticationProvider)
{
    auto logger = Logger();
    auto scheduler = Scheduler(logger);
    auto moduleManager = ModuleManager("[[none]]");
    auto context = Context(scheduler, logger, TypeManager(), moduleManager, authenticationProvider);

    auto instance = InstanceCustom(context, "local");
    addRefDeviceModule(instance);
    addNativeServerModule(instance);

    const auto refDevice = instance.addDevice("daqref://device1");

    instance.addServer("OpenDAQNativeStreaming", nullptr);

    return instance;
}

static InstancePtr CreateServerInstance()
{
    auto authenticationProvider = AuthenticationProvider();
    return CreateServerInstance(authenticationProvider);
}

static InstancePtr CreateClientInstance(const std::string& username, const std::string& password, bool useLegacyConfig)
{
    auto instance = test_helpers::createInstance("[[none]]");
    addNativeClientModule(instance);

    auto config = test_helpers::createAddDeviceConfig(instance, "daq.ns://127.0.0.1/", useLegacyConfig);
    test_helpers::setCredentials(config, username, password, useLegacyConfig);

    auto refDevice = instance.addDevice(useLegacyConfig ? "daq.ns://127.0.0.1/" : "", config);
    return instance;
}

static InstancePtr CreateClientInstance()
{
    auto instance = test_helpers::createInstance("[[none]]");
    addNativeClientModule(instance);

    auto refDevice = instance.addDevice("daq.ns://127.0.0.1/");
    return instance;
}

TEST_F(NativeStreamingModulesTest, ConnectFail)
{
    ASSERT_THROW(CreateClientInstance(), NotFoundException);
}

TEST_F(NativeStreamingModulesTest, ConnectAndDisconnect)
{
    auto server = CreateServerInstance();
    auto client = CreateClientInstance();
}

TEST_F(NativeStreamingModulesTest, ConnectViaIpv6)
{
    if (test_helpers::Ipv6IsDisabled())
        return;

    {
        auto server = CreateServerInstance();

        auto client = test_helpers::createInstance("[[none]]");
        addNativeClientModule(client);

        ASSERT_NO_THROW(client.addDevice("daq.ns://[::1]", nullptr));
    }
}

TEST_F(NativeStreamingModulesTest, PopulateDefaultConfigFromProvider)
{
    std::string filename = "populateDefaultConfig.json";
    std::string json = R"(
        {
            "Modules":
            {
                "OpenDAQNativeStreamingServerModule":
                {
                    "NativeStreamingPort": 1234,
                    "Path": "/some/path"
                }
            }
        }
    )";

    auto finally = test_helpers::CreateConfigFile(filename, json);

    auto provider = JsonConfigProvider(filename);
    auto instance = test_helpers::instanceBuilder()
        .setModulePath("[[none]]")
        .addConfigProvider(provider)
        .build();

    addNativeServerModule(instance);

    auto serverConfig = instance.getAvailableServerTypes().get("OpenDAQNativeStreaming").createDefaultConfig();

    ASSERT_EQ(serverConfig.getPropertyValue("NativeStreamingPort").asPtr<IInteger>(), 1234);
    ASSERT_EQ(serverConfig.getPropertyValue("Path").asPtr<IString>(), "/some/path");
}

TEST_F(NativeStreamingModulesTest, DiscoveringServer)
{
    auto server = test_helpers::instanceBuilder().setModulePath("[[none]]").addDiscoveryServer("mdns").setDefaultRootDeviceLocalId("local").build();

    addRefDeviceModule(server);
    server.addDevice("daqref://device1");

    addNativeServerModule(server);

    auto serverConfig = server.getAvailableServerTypes().get("OpenDAQNativeStreaming").createDefaultConfig();
    auto path = "/test/native_streaming/discovery/";
    serverConfig.setPropertyValue("Path", path);
    server.addServer("OpenDAQNativeStreaming", serverConfig).enableDiscovery();

    auto client = test_helpers::createInstance("[[none]]");
    addNativeClientModule(client);

    DevicePtr device;
    for (const auto& deviceInfo : client.getAvailableDevices())
    {
        for (const auto& capability : deviceInfo.getServerCapabilities())
        {
            if (!test_helpers::isSufix(capability.getConnectionString(), path))
            {
                break;
            }
            if (capability.getProtocolName() == "OpenDAQNativeStreaming")
            {
                device = client.addDevice(capability.getConnectionString(), nullptr);
                return;
            }
        }
    }
    ASSERT_TRUE(false) << "Device not found";
}

TEST_F(NativeStreamingModulesTest, DiscoveringServerUsernameLocation)
{
    auto path = "/test/native_streaming/discovery/username_location/";

    auto server = test_helpers::instanceBuilder()
        .setModulePath("[[none]]")
        .addDiscoveryServer("mdns")
        .setDefaultRootDeviceLocalId("local")
        .build();
    {
        addRefDeviceModule(server);
        server.setRootDevice("daqref.root://device1");

        // set initial username and location
        server.setPropertyValue("userName", "testUser1");
        server.setPropertyValue("location", "testLocation1");

        auto serverInfo = server.getInfo();
        serverInfo.setPropertyValue("SetupDate", "2025-01-16T08:23:22Z");

        ASSERT_EQ(serverInfo.getPropertyValue("userName"), "testUser1");
        ASSERT_EQ(serverInfo.getPropertyValue("location"), "testLocation1");
        ASSERT_EQ(serverInfo.getPropertyValue("SetupDate"), "2025-01-16T08:23:22Z");

        addNativeServerModule(server);
        auto serverConfig = server.getAvailableServerTypes().get("OpenDAQNativeStreaming").createDefaultConfig();
        serverConfig.setPropertyValue("Path", path);
        server.addServer("OpenDAQNativeStreaming", serverConfig).enableDiscovery();

        // update the username and location after server creation
        server.setPropertyValue("userName", "testUser2");
        server.setPropertyValue("location", "testLocation2");
        serverInfo.setPropertyValue("SetupDate", "2025-01-17T08:23:22Z");
    }

    std::this_thread::sleep_for(std::chrono::milliseconds(100));

    auto client = test_helpers::createInstance("[[none]]");
    addNativeClientModule(client);

    DevicePtr device;
    for (const auto& deviceInfo : client.getAvailableDevices())
    {
        for (const auto& capability : deviceInfo.getServerCapabilities())
        {
            if (!test_helpers::isSufix(capability.getConnectionString(), path))
                break;

            ASSERT_EQ(deviceInfo.getPropertyValue("userName"), "testUser2");
            ASSERT_EQ(deviceInfo.getPropertyValue("location"), "testLocation2");
            ASSERT_EQ(deviceInfo.getPropertyValue("SetupDate"), "2025-01-17T08:23:22Z");
            if (capability.getProtocolName() == "OpenDAQNativeStreaming")
                return;
        }
    }
    ASSERT_TRUE(false) << "Device not found";
}

TEST_F(NativeStreamingModulesTest, TestDiscoveryReachability)
{
    bool checkIPv6 = !test_helpers::Ipv6IsDisabled();
    // Discovery pings IPv4 and IPv6 addresses whenever this process may send ICMP.
    const auto expectedReachability =
        test_helpers::icmpPingAvailable() ? AddressReachabilityStatus::Reachable : AddressReachabilityStatus::Unknown;

    auto instance = test_helpers::instanceBuilder()
        .setModulePath("[[none]]")
        .addDiscoveryServer("mdns")
        .build();

    addNativeServerModule(instance);
    auto serverConfig = instance.getAvailableServerTypes().get("OpenDAQNativeStreaming").createDefaultConfig();
    auto path = "/test/native_streaming/discovery_reachability/";
    serverConfig.setPropertyValue("Path", path);

    instance.addServer("OpenDAQNativeStreaming", serverConfig).enableDiscovery();

    auto client = test_helpers::createInstance("[[none]]");
    addNativeClientModule(client);

    for (const auto& deviceInfo : client.getAvailableDevices())
    {
        for (const auto& capability : deviceInfo.getServerCapabilities())
        {
            if (!test_helpers::isSufix(capability.getConnectionString(), path))
                break;

            if (capability.getProtocolName() != "OpenDAQNativeStreaming")
                continue;

            bool hasIPv4 = false;
            bool hasIPv6 = false;
            int cnt = 0;
            for (const auto& addresInfo : capability.getAddressInfo())
            {
                ASSERT_EQ(addresInfo.getConnectionString(), capability.getConnectionStrings()[cnt]);
                ASSERT_EQ(addresInfo.getAddress(), capability.getAddresses()[cnt]);
                if (addresInfo.getType() == "IPv4")
                {
                    hasIPv4 = true;
                    ASSERT_EQ(addresInfo.getReachabilityStatus(), expectedReachability);
                }
                else if (addresInfo.getType() == "IPv6")
                {
                    hasIPv6 = true;
                    ASSERT_EQ(addresInfo.getReachabilityStatus(), expectedReachability);
                }

                if (hasIPv4 && (hasIPv6 || !checkIPv6))
                    return;

                cnt++;
            }
        }
    }

    ASSERT_TRUE(false) << "Device not found";
}

TEST_F(NativeStreamingModulesTest, CheckDeviceInfoPopulatedWithProvider)
{
    std::string filename = "populateDefaultConfig.json";
    std::string json = R"(
        {
            "Modules":
            {
                "OpenDAQNativeStreamingServerModule":
                {
                    "NativeStreamingPort": 1234,
                    "Path": "/test/native/checkDeviceInfoPopulated/"
                }
            }
        }
    )";
    auto path = "/test/native/checkDeviceInfoPopulated/";
    auto finally = test_helpers::CreateConfigFile(filename, json);

    auto rootInfo = DeviceInfo("");
    rootInfo.setName("TestName");
    rootInfo.setManufacturer("TestManufacturer");
    rootInfo.setModel("TestModel");
    rootInfo.setSerialNumber("TestSerialNumber");

    auto provider = JsonConfigProvider(filename);
    auto instance = test_helpers::instanceBuilder()
        .setModulePath("[[none]]")
        .addDiscoveryServer("mdns")
        .addConfigProvider(provider)
        .setDefaultRootDeviceInfo(rootInfo)
        .build();

    addNativeServerModule(instance);

    auto serverConfig = instance.getAvailableServerTypes().get("OpenDAQNativeStreaming").createDefaultConfig();
    instance.addServer("OpenDAQNativeStreaming", serverConfig).enableDiscovery();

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
            if (capability.getProtocolName() == "OpenDAQNativeStreaming")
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

TEST_F(NativeStreamingModulesTest, GetConnectedClientsInfo)
{
    auto server = CreateServerInstance();
    auto client = CreateClientInstance();

    // one streaming connection
    auto serverSideClientsInfo = server.getRootDevice().getInfo().getConnectedClientsInfo();
    ASSERT_EQ(serverSideClientsInfo.getCount(), 1u);
    ASSERT_EQ(serverSideClientsInfo[0].getProtocolName(), "OpenDAQNativeStreaming");
    ASSERT_NE(serverSideClientsInfo[0].getHostName(), "");
    ASSERT_TRUE(serverSideClientsInfo[0].getAddress().toStdString().find("127.0.0.1") != std::string::npos);
    ASSERT_EQ(serverSideClientsInfo[0].getClientTypeName(), "");
    ASSERT_EQ(serverSideClientsInfo[0].getProtocolType(), ProtocolType::Streaming);
}

TEST_F(NativeStreamingModulesTest, GetRemoteDeviceObjects)
{
    auto server = CreateServerInstance();
    auto serverSignals = server.getSignals(search::Recursive(search::Any()));
    serverSignals[0].setName("NewName");
    serverSignals[0].setDescription("NewDescription");

    auto client = CreateClientInstance();

    ASSERT_EQ(client.getDevices().getCount(), 1u);
    auto clientSignals = client.getSignals(search::Recursive(search::Any()));
    ASSERT_EQ(clientSignals.getCount(), 5u);

    ASSERT_EQ(clientSignals[0].getDomainSignal(), clientSignals[1]);
    ASSERT_TRUE(!clientSignals[1].getDomainSignal().assigned());
    ASSERT_EQ(clientSignals[2].getDomainSignal(), clientSignals[3]);
    ASSERT_TRUE(!clientSignals[3].getDomainSignal().assigned());

    for (size_t i = 0; i < clientSignals.getCount(); ++i)
    {
        auto serverSignal = serverSignals[i];
        auto clientSignal = clientSignals[i];
        auto serverDataDescriptor = serverSignal.getDescriptor();
        auto clientDataDescriptor = clientSignal.getDescriptor();

        ASSERT_EQ(clientDataDescriptor, serverDataDescriptor);

        ASSERT_EQ(serverSignal.getName(), clientSignal.getName());
        ASSERT_EQ(serverSignal.getDescription(), clientSignal.getDescription());

        auto mirroredSignalPtr = clientSignal.asPtr<IMirroredSignalConfig>();
        ASSERT_GT(mirroredSignalPtr.getStreamingSources().getCount(), 0u) << clientSignal.getGlobalId();
        ASSERT_TRUE(mirroredSignalPtr.getActiveStreamingSource().assigned()) << clientSignal.getGlobalId();
    }

    ASSERT_EQ(serverSignals[0].getName(), clientSignals[0].getName());

    DeviceInfoPtr info;
    ASSERT_NO_THROW(info = client.getDevices()[0].getInfo());
    ASSERT_TRUE(info.assigned());
    ASSERT_EQ(info.getConnectionString(), "daq.ns://127.0.0.1/");
    ASSERT_EQ(info.getName(), "NativeStreamingClientPseudoDevice");
}

TEST_F(NativeStreamingModulesTest, RemoveDevice)
{
    auto server = CreateServerInstance();
    auto client = test_helpers::createInstance("[[none]]");

    addNativeClientModule(client);
    auto device = client.addDevice("daq.ns://127.0.0.1/");

    ASSERT_NO_THROW(client.removeDevice(device));
    ASSERT_TRUE(device.isRemoved());
}

TEST_F(NativeStreamingModulesTest, SubscribeReadUnsubscribe)
{
    SKIP_TEST_MAC_CI;
    auto server = CreateServerInstance();
    auto client = CreateClientInstance();

    auto signal = client.getSignalsRecursive()[0].template asPtr<IMirroredSignalConfig>();
    auto domainSignal = signal.getDomainSignal().template asPtr<IMirroredSignalConfig>();

    StringPtr streamingSource = signal.getActiveStreamingSource();
    ASSERT_TRUE(domainSignal.assigned());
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

TEST_F(NativeStreamingModulesTest, DISABLED_RenderSignal)
{
    auto server = CreateServerInstance();
    auto client = CreateClientInstance();

    auto signals = client.getSignals(search::Recursive(search::Visible()));
    const auto renderer = client.addFunctionBlock("RefFBModuleRenderer");
    renderer.getInputPorts()[0].connect(signals[0]);

    std::this_thread::sleep_for(std::chrono::milliseconds(5000));
}

TEST_F(NativeStreamingModulesTest, GetRemoteDeviceObjectsAfterReconnect)
{
    SKIP_TEST_MAC_CI;
    auto server = CreateServerInstance();
    auto client = CreateClientInstance();

    ASSERT_EQ(client.getDevices()[0].getConnectionStatusContainer().getStatus("StreamingStatus_OpenDAQNativeStreaming_1"), "Connected");
    ASSERT_EQ(client.getDevices()[0].getConnectionStatusContainer().getStatusMessage("StreamingStatus_OpenDAQNativeStreaming_1"), "");

    std::promise<StringPtr> connectionStatusPromise;
    std::future<StringPtr> connectionStatusFuture = connectionStatusPromise.get_future();
    client.getDevices()[0].getOnComponentCoreEvent() += [&](const ComponentPtr& /*comp*/, const CoreEventArgsPtr& args) {
        auto params = args.getParameters();
        if (static_cast<CoreEventId>(args.getEventId()) == CoreEventId::ConnectionStatusChanged)
        {
            ASSERT_TRUE(args.getParameters().hasKey("StatusName"));
            EXPECT_TRUE(args.getParameters().get("StatusName").assigned());
            ASSERT_TRUE(args.getParameters().hasKey("ConnectionString"));
            EXPECT_EQ(args.getParameters().get("ConnectionString"), "daq.ns://127.0.0.1/");
            ASSERT_TRUE(args.getParameters().hasKey("StreamingObject"));
            EXPECT_TRUE(args.getParameters().get("StreamingObject").assigned());
            ASSERT_TRUE(args.getParameters().hasKey("StatusValue"));
            const EnumerationPtr statusValue = args.getParameters().get("StatusValue");
            connectionStatusPromise.set_value(statusValue.toString());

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
        }
    };

    auto clientSignalsBeforeDisconnection = client.getSignals(search::Recursive(search::Any()));

    // destroy server to emulate disconnection
    server.release();
    ASSERT_TRUE(connectionStatusFuture.wait_for(std::chrono::seconds(5)) == std::future_status::ready);
    ASSERT_EQ(connectionStatusFuture.get(), "Reconnecting");
    ASSERT_EQ(client.getDevices()[0].getConnectionStatusContainer().getStatus("StreamingStatus_OpenDAQNativeStreaming_1"), "Reconnecting");
    ASSERT_EQ(client.getDevices()[0].getConnectionStatusContainer().getStatusMessage("StreamingStatus_OpenDAQNativeStreaming_1"),
              "Network connection interrupted or closed by the remote device");

    // reset future / promise
    connectionStatusPromise = std::promise<StringPtr>();
    connectionStatusFuture = connectionStatusPromise.get_future();

    // re-create server to enable reconnection
    server = CreateServerInstance();
    auto serverSignals = server.getSignals(search::Recursive(search::Any()));

    ASSERT_TRUE(connectionStatusFuture.wait_for(std::chrono::seconds(5)) == std::future_status::ready);
    ASSERT_EQ(connectionStatusFuture.get(), "Connected");
    ASSERT_EQ(client.getDevices()[0].getConnectionStatusContainer().getStatus("StreamingStatus_OpenDAQNativeStreaming_1"), "Connected");
    ASSERT_EQ(client.getDevices()[0].getConnectionStatusContainer().getStatusMessage("StreamingStatus_OpenDAQNativeStreaming_1"), "");

    auto clientSignalsAfterReconnection = client.getSignals(search::Recursive(search::Any()));
    ASSERT_EQ(clientSignalsAfterReconnection.getCount(), clientSignalsBeforeDisconnection.getCount());
    for (size_t i = 0; i < clientSignalsAfterReconnection.getCount(); ++i)
    {
        ASSERT_EQ(clientSignalsAfterReconnection[i], clientSignalsBeforeDisconnection[i]);
    }

    ASSERT_EQ(clientSignalsAfterReconnection[0].getDomainSignal(), clientSignalsAfterReconnection[1]);
    ASSERT_TRUE(!clientSignalsAfterReconnection[1].getDomainSignal().assigned());
    ASSERT_EQ(clientSignalsAfterReconnection[2].getDomainSignal(), clientSignalsAfterReconnection[3]);
    ASSERT_TRUE(!clientSignalsAfterReconnection[3].getDomainSignal().assigned());

    for (size_t i = 0; i < serverSignals.getCount(); ++i)
    {
        auto serverDataDescriptor = serverSignals[i].getDescriptor();
        auto clientDataDescriptor = clientSignalsAfterReconnection[i].getDescriptor();

        ASSERT_EQ(clientDataDescriptor, serverDataDescriptor);

        // ASSERT_EQ(serverSignals[i].getName(), clientSignalsAfterReconnection[i].getName());
        ASSERT_EQ(serverSignals[i].getDescription(), clientSignalsAfterReconnection[i].getDescription());
    }
}

TEST_F_UNSTABLE_SKIPPED(NativeStreamingModulesTest, ReconnectWhileRead)
{
    SKIP_TEST_MAC_CI;
    auto server = CreateServerInstance();
    auto client = CreateClientInstance();

    ASSERT_EQ(client.getDevices()[0].getStatusContainer().getStatus("ConnectionStatus"), "Connected");
    ASSERT_EQ(client.getDevices()[0].getConnectionStatusContainer().getStatus("StreamingStatus_OpenDAQNativeStreaming_1"), "Connected");

    std::promise<StringPtr> connectionOldStatusPromise;
    std::future<StringPtr> connectionOldStatusFuture = connectionOldStatusPromise.get_future();
    std::promise<StringPtr> connectionStatusPromise;
    std::future<StringPtr> connectionStatusFuture = connectionStatusPromise.get_future();
    client.getDevices()[0].getOnComponentCoreEvent() += [&](const ComponentPtr& /*comp*/, const CoreEventArgsPtr& args) {
        auto params = args.getParameters();
        if (static_cast<CoreEventId>(args.getEventId()) == CoreEventId::ConnectionStatusChanged)
        {
            ASSERT_TRUE(args.getParameters().hasKey("StatusName"));
            EXPECT_TRUE(args.getParameters().get("StatusName").assigned());
            ASSERT_TRUE(args.getParameters().hasKey("ConnectionString"));
            EXPECT_EQ(args.getParameters().get("ConnectionString"), "daq.ns://127.0.0.1/");
            ASSERT_TRUE(args.getParameters().hasKey("StreamingObject"));
            EXPECT_TRUE(args.getParameters().get("StreamingObject").assigned());
            ASSERT_TRUE(args.getParameters().hasKey("StatusValue"));
            connectionStatusPromise.set_value(args.getParameters().get("StatusValue").toString());
        }
        else if (static_cast<CoreEventId>(args.getEventId()) == CoreEventId::StatusChanged)
        {
            ASSERT_TRUE(args.getParameters().hasKey("ConnectionStatus"));
            connectionOldStatusPromise.set_value(args.getParameters().get("ConnectionStatus").toString());
        }
    };

    auto signal = client.getSignals(search::Recursive(search::Any()))[0].template asPtr<IMirroredSignalConfig>();
    auto domainSignal = signal.getDomainSignal().template asPtr<IMirroredSignalConfig>();

    std::promise<StringPtr> signalSubscribePromise;
    std::future<StringPtr> signalSubscribeFuture;
    std::promise<StringPtr> domainSubscribePromise;
    std::future<StringPtr> domainSubscribeFuture;

    const auto signalSubscribeAck = test_helpers::setupSubscribeAckHandler(signalSubscribePromise, signalSubscribeFuture, signal);
    const auto domainSubscribeAck = test_helpers::setupSubscribeAckHandler(domainSubscribePromise, domainSubscribeFuture, domainSignal);

    using namespace std::chrono_literals;
    StreamReaderPtr reader = daq::StreamReader<double, uint64_t>(signal, ReadTimeoutType::Any);

    // wait for subscribe ack before read
    ASSERT_TRUE(test_helpers::waitForAcknowledgement(signalSubscribeFuture));
    ASSERT_TRUE(test_helpers::waitForAcknowledgement(domainSubscribeFuture));

    {
        daq::SizeT count = 0;
        reader.read(nullptr, &count, 100);
    }

    // destroy server to emulate disconnection
    server.release();
    ASSERT_TRUE(connectionOldStatusFuture.wait_for(std::chrono::seconds(5)) == std::future_status::ready);
    ASSERT_EQ(connectionOldStatusFuture.get(), "Reconnecting");
    ASSERT_EQ(client.getDevices()[0].getStatusContainer().getStatus("ConnectionStatus"), "Reconnecting");
    ASSERT_TRUE(connectionStatusFuture.wait_for(std::chrono::seconds(5)) == std::future_status::ready);
    ASSERT_EQ(connectionStatusFuture.get(), "Reconnecting");
    ASSERT_EQ(client.getDevices()[0].getConnectionStatusContainer().getStatus("StreamingStatus_OpenDAQNativeStreaming_1"), "Reconnecting");

    // reset future / promise
    connectionOldStatusPromise = std::promise<StringPtr>();
    connectionOldStatusFuture = connectionOldStatusPromise.get_future();
    connectionStatusPromise = std::promise<StringPtr>();
    connectionStatusFuture = connectionStatusPromise.get_future();

    {
        double samples[1000];

        // read all data received from server before disconnection
        daq::SizeT count = 1000;
        reader.read(samples, &count, 100);

        count = 1000;
        reader.read(samples, &count, 100);
        EXPECT_EQ(count, 0u);
    }

    signalSubscribePromise = std::promise<StringPtr>();
    signalSubscribeFuture = signalSubscribePromise.get_future();
    domainSubscribePromise = std::promise<StringPtr>();
    domainSubscribeFuture = domainSubscribePromise.get_future();

    // re-create server to enable reconnection
    server = CreateServerInstance();

    ASSERT_TRUE(connectionOldStatusFuture.wait_for(std::chrono::seconds(5)) == std::future_status::ready);
    ASSERT_EQ(connectionOldStatusFuture.get(), "Connected");
    ASSERT_EQ(client.getDevices()[0].getStatusContainer().getStatus("ConnectionStatus"), "Connected");
    ASSERT_TRUE(connectionStatusFuture.wait_for(std::chrono::seconds(5)) == std::future_status::ready);
    ASSERT_EQ(connectionStatusFuture.get(), "Connected");
    ASSERT_EQ(client.getDevices()[0].getConnectionStatusContainer().getStatus("StreamingStatus_OpenDAQNativeStreaming_1"), "Connected");

    // wait for new subscribe ack before further reading
    ASSERT_TRUE(test_helpers::waitForAcknowledgement(signalSubscribeFuture));
    ASSERT_TRUE(test_helpers::waitForAcknowledgement(domainSubscribeFuture));

    // No descriptor changed packet, as the descriptor did not change
    // read data received from server after reconnection
    for (int i = 0; i < 5; ++i)
    {
        daq::SizeT count = 100;
        double samples[100];
        reader.read(samples, &count, 1000);
        EXPECT_GT(count, 0u) << "iteration " << i;
    }
}

TEST_F(NativeStreamingModulesTest, AddSignals)
{
    SKIP_TEST_MAC_CI;
    auto server = CreateServerInstance();
    auto client = CreateClientInstance();

    size_t addedSignalsCount = 0;
    std::promise<void> addSignalsPromise;
    std::future<void> addSignalsFuture = addSignalsPromise.get_future();
    client.getContext().getOnCoreEvent() += [&](const ComponentPtr& /*comp*/, const CoreEventArgsPtr& args) {
        auto params = args.getParameters();
        if (static_cast<CoreEventId>(args.getEventId()) == CoreEventId::ComponentAdded)
        {
            ComponentPtr component = params.get("Component");
            ASSERT_TRUE(component.asPtrOrNull<ISignal>().assigned());
            addedSignalsCount++;
            if (addedSignalsCount == 2)
            {
                addSignalsPromise.set_value();
            }
        }
    };

    auto serverRefDevice = server.getDevices()[0];
    serverRefDevice.setPropertyValue("NumberOfChannels", 3);

    ASSERT_TRUE(addSignalsFuture.wait_for(std::chrono::seconds(1)) == std::future_status::ready);

    auto serverSignals = server.getSignals(search::Recursive(search::Any()));
    auto clientSignals = client.getSignals(search::Recursive(search::Any()));
    ASSERT_EQ(clientSignals.getCount(), 7u);

    ASSERT_EQ(clientSignals[5].getDomainSignal(), clientSignals[6]);
    ASSERT_TRUE(!clientSignals[6].getDomainSignal().assigned());

    ASSERT_EQ(serverSignals[6].getDescriptor(), clientSignals[4].getDescriptor());

    removeDeviceDomainSignal(serverSignals);
    removeDeviceDomainSignal(clientSignals);

    for (size_t i = 0; i < clientSignals.getCount(); ++i)
    {
        auto serverDataDescriptor = serverSignals[i].getDescriptor();
        auto clientDataDescriptor = clientSignals[i].getDescriptor();

        ASSERT_EQ(clientDataDescriptor, serverDataDescriptor);

        auto mirroredSignalPtr = clientSignals[i].asPtr<IMirroredSignalConfig>();
        ASSERT_GT(mirroredSignalPtr.getStreamingSources().getCount(), 0u) << clientSignals[i].getGlobalId();
        ASSERT_TRUE(mirroredSignalPtr.getActiveStreamingSource().assigned()) << clientSignals[i].getGlobalId();
    }
}

TEST_F(NativeStreamingModulesTest, RemoveSignals)
{
    SKIP_TEST_MAC_CI;
    auto server = CreateServerInstance();
    auto client = CreateClientInstance();

    auto clientSignals = client.getSignals(search::Recursive(search::Any()));

    size_t removedSignalsCount = 0;
    std::promise<void> removedSignalsPromise;
    std::future<void> removedSignalsFuture = removedSignalsPromise.get_future();
    client.getContext().getOnCoreEvent() += [&](const ComponentPtr& comp, const CoreEventArgsPtr& args) {
        auto params = args.getParameters();
        if (static_cast<CoreEventId>(args.getEventId()) == CoreEventId::ComponentRemoved)
        {
            StringPtr id = params.get("Id");
            ASSERT_TRUE((comp.getGlobalId() + "/" + id) == clientSignals[2].getGlobalId() ||
                        (comp.getGlobalId() + "/" + id) == clientSignals[3].getGlobalId());
            removedSignalsCount++;
            if (removedSignalsCount == 2)
            {
                removedSignalsPromise.set_value();
            }
        }
    };

    auto serverRefDevice = server.getDevices()[0];
    serverRefDevice.setPropertyValue("NumberOfChannels", 1);

    ASSERT_TRUE(removedSignalsFuture.wait_for(std::chrono::seconds(1)) == std::future_status::ready);

    auto mirroredSignalPtr = clientSignals[2].asPtr<IMirroredSignalConfig>();
    ASSERT_EQ(mirroredSignalPtr.getStreamingSources().getCount(), 0u) << clientSignals[2].getGlobalId();
    ASSERT_FALSE(mirroredSignalPtr.getActiveStreamingSource().assigned()) << clientSignals[2].getGlobalId();
    ASSERT_TRUE(clientSignals[2].isRemoved());

    mirroredSignalPtr = clientSignals[3].asPtr<IMirroredSignalConfig>();
    ASSERT_EQ(mirroredSignalPtr.getStreamingSources().getCount(), 0u) << clientSignals[3].getGlobalId();
    ASSERT_FALSE(mirroredSignalPtr.getActiveStreamingSource().assigned()) << clientSignals[3].getGlobalId();
    ASSERT_TRUE(clientSignals[3].isRemoved());

    clientSignals = client.getSignals(search::Recursive(search::Any()));
    ASSERT_EQ(clientSignals.getCount(), 3u);
}

TEST_F(NativeStreamingModulesTest, GetConfigurationConnectionInfoIPv4)
{
    SKIP_TEST_MAC_CI;
    auto server = CreateServerInstance();
    auto client = CreateClientInstance();

    auto devices = client.getDevices();
    ASSERT_EQ(devices.getCount(), 1u);

    auto connectionInfo = devices[0].getInfo().getConfigurationConnectionInfo();
    ASSERT_EQ(connectionInfo.getProtocolId(), "OpenDAQNativeStreaming");
    ASSERT_EQ(connectionInfo.getProtocolName(), "OpenDAQNativeStreaming");
    ASSERT_EQ(connectionInfo.getProtocolType(), ProtocolType::Streaming);
    ASSERT_EQ(connectionInfo.getConnectionType(), "TCP/IP");
    ASSERT_EQ(connectionInfo.getAddresses()[0], "127.0.0.1");
    ASSERT_EQ(connectionInfo.getPort(), 7420);
    ASSERT_EQ(connectionInfo.getPrefix(), "daq.ns");
    ASSERT_EQ(connectionInfo.getConnectionString(), "daq.ns://127.0.0.1/");
}

TEST_F(NativeStreamingModulesTest, GetConfigurationConnectionInfoIPv6)
{
    SKIP_TEST_MAC_CI;

    auto server = CreateServerInstance();

    auto client = test_helpers::createInstance("[[none]]");

    addNativeClientModule(client);
    client.addDevice("daq.ns://[::1]", nullptr);

    auto devices = client.getDevices();
    ASSERT_EQ(devices.getCount(), 1u);

    auto connectionInfo = devices[0].getInfo().getConfigurationConnectionInfo();
    ASSERT_EQ(connectionInfo.getProtocolId(), "OpenDAQNativeStreaming");
    ASSERT_EQ(connectionInfo.getProtocolName(), "OpenDAQNativeStreaming");
    ASSERT_EQ(connectionInfo.getProtocolType(), ProtocolType::Streaming);
    ASSERT_EQ(connectionInfo.getConnectionType(), "TCP/IP");
    ASSERT_EQ(connectionInfo.getAddresses()[0], "[::1]");
    ASSERT_EQ(connectionInfo.getPort(), 7420);
    ASSERT_EQ(connectionInfo.getPrefix(), "daq.ns");
    ASSERT_EQ(connectionInfo.getConnectionString(), "daq.ns://[::1]");
}

TEST_P(NativeStreamingModulesCredentialsTest, ProtectedSignals)
{
    auto users = List<IUser>();
    users.pushBack(User("admin", "admin", {"admin"}));
    users.pushBack(User("opendaq", "opendaq"));
    auto authenticationProvider = StaticAuthenticationProvider(false, users);

    auto permissions = PermissionsBuilder().inherit(false).allow("admin", PermissionMaskBuilder().read().write().execute()).build();

    auto server = CreateServerInstance(authenticationProvider);
    auto serverSignals = server.getSignalsRecursive(search::Any());
    ASSERT_EQ(serverSignals.getCount(), 5u);

    serverSignals[0].getPermissionManager().setPermissions(permissions);
    serverSignals[1].getPermissionManager().setPermissions(permissions);

    {
        auto client = CreateClientInstance("admin", "admin", GetParam());
        auto clientSignals = client.getSignalsRecursive(search::Any());
        ASSERT_EQ(clientSignals.getCount(), 5u);
    }

    {
        auto client = CreateClientInstance("opendaq", "opendaq", GetParam());
        auto clientSignals = client.getSignalsRecursive(search::Any());

#ifdef OPENDAQ_ENABLE_ACCESS_CONTROL
        ASSERT_EQ(clientSignals.getCount(), 3u);
        ASSERT_EQ(clientSignals[0].getName(), "AI1");
        ASSERT_EQ(clientSignals[1].getName(), "AI1Time");
#else
        ASSERT_EQ(clientSignals.getCount(), 5u);
#endif
    }
}

TEST_F(NativeStreamingModulesTest, ProtectedSignalSubscribeDenied)
{
    auto server = CreateServerInstance();
    auto client = CreateClientInstance();

    auto signal = client.getSignalsRecursive()[0].template asPtr<IMirroredSignalConfig>();

    // deny everyone on signal
    auto permissionsDenyAll = PermissionsBuilder().inherit(false).build();
    auto serverSignal = server.getSignalsRecursive()[0];
    serverSignal.getPermissionManager().setPermissions(permissionsDenyAll);

    // try to subscribe
    std::promise<StringPtr> signalSubscribePromise;
    std::future<StringPtr> signalSubscribeFuture;
    const auto signalSubscribeAck = test_helpers::setupSubscribeAckHandler(signalSubscribePromise, signalSubscribeFuture, signal);

    auto reader = daq::StreamReader<double, uint64_t>(signal, ReadTimeoutType::Any);

#ifdef OPENDAQ_ENABLE_ACCESS_CONTROL
    ASSERT_FALSE(test_helpers::waitForAcknowledgement(signalSubscribeFuture, std::chrono::seconds(1)));
#else
    ASSERT_TRUE(test_helpers::waitForAcknowledgement(signalSubscribeFuture, std::chrono::seconds(1)));
#endif
}

TEST_P(NativeStreamingModulesCredentialsTest, ProtectedSignalSubscribeAllowed)
{
    auto users = List<IUser>();
    users.pushBack(User("admin", "admin", {"admin"}));
    auto authenticationProvider = StaticAuthenticationProvider(false, users);

    auto server = CreateServerInstance(authenticationProvider);
    auto client = CreateClientInstance("admin", "admin", GetParam());

    auto signal = client.getSignalsRecursive()[0].template asPtr<IMirroredSignalConfig>();

    // allow admin on signal
    auto permissionsAllowAdmin =
        PermissionsBuilder().inherit(false).assign("admin", PermissionMaskBuilder().read().write().execute()).build();
    auto serverSignal = server.getSignalsRecursive()[0];
    serverSignal.getPermissionManager().setPermissions(permissionsAllowAdmin);

    // subscribe
    std::promise<StringPtr> signalSubscribePromise;
    std::future<StringPtr> signalSubscribeFuture;
    const auto signalSubscribeAck = test_helpers::setupSubscribeAckHandler(signalSubscribePromise, signalSubscribeFuture, signal);

    auto reader = daq::StreamReader<double, uint64_t>(signal, ReadTimeoutType::Any);
    ASSERT_TRUE(test_helpers::waitForAcknowledgement(signalSubscribeFuture));

    // unsibscribe
    std::promise<StringPtr> signalUnsubscribePromise;
    std::future<StringPtr> signalUnsubscribeFuture;
    const auto signalUnsubscribeAck = test_helpers::setupUnsubscribeAckHandler(signalUnsubscribePromise, signalUnsubscribeFuture, signal);

    reader.release();
    ASSERT_TRUE(test_helpers::waitForAcknowledgement(signalUnsubscribeFuture));
}

TEST_F(NativeStreamingModulesTest, ProtectedSignalUnsubscribeDenied)
{
    auto server = CreateServerInstance();
    auto client = CreateClientInstance();

    auto signal = client.getSignalsRecursive()[0].template asPtr<IMirroredSignalConfig>();

    // subscribe
    std::promise<StringPtr> signalSubscribePromise;
    std::future<StringPtr> signalSubscribeFuture;
    const auto signalSubscribeAck = test_helpers::setupSubscribeAckHandler(signalSubscribePromise, signalSubscribeFuture, signal);

    auto reader = daq::StreamReader<double, uint64_t>(signal, ReadTimeoutType::Any);
    ASSERT_TRUE(test_helpers::waitForAcknowledgement(signalSubscribeFuture));

    // deny everyone on signal
    auto permissionsDenyAll = PermissionsBuilder().inherit(false).build();
    auto serverSignal = server.getSignalsRecursive()[0];
    serverSignal.getPermissionManager().setPermissions(permissionsDenyAll);

    // try to unsubscribe
    std::promise<StringPtr> signalUnsubscribePromise;
    std::future<StringPtr> signalUnsubscribeFuture;
    const auto signalUnsubscribeAck = test_helpers::setupUnsubscribeAckHandler(signalUnsubscribePromise, signalUnsubscribeFuture, signal);

    reader.release();

#ifdef OPENDAQ_ENABLE_ACCESS_CONTROL
    ASSERT_FALSE(test_helpers::waitForAcknowledgement(signalUnsubscribeFuture, std::chrono::seconds(1)));
#else
    ASSERT_TRUE(test_helpers::waitForAcknowledgement(signalUnsubscribeFuture, std::chrono::seconds(1)));
#endif
}

TEST_F(NativeStreamingModulesTest, PacketArrivalWakesServerBeforePollingTimeout)
{
    auto server = test_helpers::createInstance("[[none]]");
    const ModulePtr deviceModule(MockDeviceModule_Create(server.getContext()));
    server.getModuleManager().addModule(deviceModule);
    auto device = server.addDevice("daqmock://phys_device");
    addNativeServerModule(server);
    auto config = server.getAvailableServerTypes().get("OpenDAQNativeStreaming").createDefaultConfig();
    config.setPropertyValue("StreamingDataPollingPeriod", 10000);
    server.addServer("OpenDAQNativeStreaming", config);

    auto client = test_helpers::createInstance("[[none]]");
    addNativeClientModule(client);
    auto remote = client.addDevice("daq.nd://127.0.0.1");
    auto signal = remote.getSignalsRecursive(search::LocalId("ByteStep"))[0].asPtr<IMirroredSignalConfig>();
    test_helpers::SignalAckListener acks(signal);
    auto reader = PacketReader(signal);
    ASSERT_TRUE(acks.waitForSubscribeAck());

    // Each burst starts after the previous one was received, so a subscription wakeup alone cannot pass.
    ASSERT_EQ(test_helpers::tryReadPackets(reader, 1, std::chrono::seconds(2)).getCount(), 1u);
    for (size_t count : {1u, 2u})
    {
        device.setPropertyValue("GeneratePackets", count);
        auto packets = test_helpers::tryReadPackets(reader, count, std::chrono::seconds(2));
        ASSERT_EQ(packets.getCount(), count);
        for (const auto& packet : packets)
            EXPECT_EQ(packet.getType(), PacketType::Data);
    }

    reader.release();
    ASSERT_TRUE(acks.waitForUnsubscribeAck());
}

TEST_F(NativeStreamingModulesTest, StreamDataLowMaxPacketReadCount)
{
    DevicePtr serverDevice{};
    auto server = test_helpers::createInstance("[[none]]");
    {
        auto moduleManager = server.getModuleManager();
        const ModulePtr deviceModule(MockDeviceModule_Create(server.getContext()));
        moduleManager.addModule(deviceModule);

        serverDevice = server.addDevice("daqmock://phys_device");

        auto config = PropertyObject();
        config.addProperty(IntProperty("MaxPacketReadCount", 1));

        addNativeServerModule(server);
        server.addServer("OpenDAQNativeStreaming", config);
    }

    auto client = test_helpers::createInstance("[[none]]");

    addNativeClientModule(client);
    auto clientDevice = client.addDevice("daq.nd://127.0.0.1");

    auto clientSignal = clientDevice.getSignals(search::Recursive(search::LocalId("ByteStep")))[0];
    auto serverSignal = serverDevice.getSignals(search::Recursive(search::LocalId("ByteStep")))[0];

    auto mirroredSignalPtr = clientSignal.asPtr<IMirroredSignalConfig>();
    std::promise<StringPtr> subscribeCompletePromise;
    std::future<StringPtr> subscribeCompleteFuture;
    const auto subscribeCompleteAck = test_helpers::setupSubscribeAckHandler(subscribeCompletePromise, subscribeCompleteFuture, mirroredSignalPtr);

    auto serverReader = PacketReader(serverSignal);
    auto clientReader = PacketReader(clientSignal);

    ASSERT_TRUE(test_helpers::waitForAcknowledgement(subscribeCompleteFuture));

    const size_t packetsToGenerate = 50;
    const size_t packetsToRead = packetsToGenerate + 1;

    serverDevice.setPropertyValue("GeneratePackets", packetsToGenerate);

    auto serverReceivedPackets = test_helpers::tryReadPackets(serverReader, packetsToRead);
    auto clientReceivedPackets = test_helpers::tryReadPackets(clientReader, packetsToRead);

    EXPECT_EQ(serverReceivedPackets.getCount(), packetsToRead);
    EXPECT_EQ(clientReceivedPackets.getCount(), packetsToRead);
    EXPECT_TRUE(test_helpers::packetsEqual(serverReceivedPackets, clientReceivedPackets));
}

// Signal callbacks of the streaming connection must not reach a pseudo device that is destroyed while signals come and go.
// Without the guard this fails by a crash, which a release build shows only in some runs.
TEST_F(NativeStreamingModulesTest, DestroyDeviceWhileServerSignalsChange)
{
    auto server = CreateServerInstance();
    auto serverRefDevice = server.getDevices()[0];

    // The server changes its signals only while the client is destroyed, not while it connects
    std::atomic<bool> stop{false};
    std::atomic<bool> change{false};
    std::atomic<bool> idle{false};
    std::thread changer(
        [&]
        {
            for (Int channels = 1; !stop; channels = channels % 3 + 1)
            {
                idle = !change;
                if (change)
                    serverRefDevice.setPropertyValue("NumberOfChannels", channels);
                else
                    std::this_thread::yield();
            }
        });

    std::string error;
    try
    {
        for (int i = 0; i < 40; ++i)
        {
            const auto client = CreateClientInstance();
            change = true;
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
            client.removeDevice(client.getDevices()[0]);
            change = false;
            while (!idle)
                std::this_thread::yield();
        }
    }
    catch (const std::exception& e)
    {
        error = e.what();
    }

    stop = true;
    changer.join();
    ASSERT_TRUE(error.empty()) << error;
}

INSTANTIATE_TEST_SUITE_P(ConfigModes, NativeStreamingModulesCredentialsTest, testing::Bool(), test_helpers::configModeName);
}
// namespace test_native_streaming_modules
