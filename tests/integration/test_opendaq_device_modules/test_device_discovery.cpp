#include <native_streaming_client_module/module_dll.h>
#include <native_streaming_server_module/module_dll.h>
#include <opcua_client_module/module_dll.h>
#include <opcua_server_module/module_dll.h>
#include <websocket_streaming_client_module/module_dll.h>
#include <websocket_streaming_server_module/module_dll.h>

#include "opendaq/mock/mock_device_module.h"
#include "opendaq/mock/mock_physical_device.h"
#include "test_helpers/device_modules.h"
#include "test_helpers/test_helpers.h"

#include <chrono>
#include <future>
#include <cstdlib>
#include <mutex>
#include <thread>

using ModulesDeviceDiscoveryTest = testing::Test;

using namespace daq;

static MockPhysicalDeviceImpl* mockRootDevice(const InstancePtr& instance)
{
    return dynamic_cast<MockPhysicalDeviceImpl*>(instance.getRootDevice().getObject());
}

TEST_F(ModulesDeviceDiscoveryTest, ChangeIpConfig)
{
    const auto dhcp4 = False;
    const auto address4 = String("192.168.2.100/24");
    const auto gateway4 = String("192.168.2.1");
    const auto dhcp6 = True;
    const auto address6 = String("");
    const auto gateway6 = String("");

    SizeT modifyCallCount = 0;
    ProcedurePtr modifyIpConfigCallback = Procedure([&](StringPtr ifaceName, PropertyObjectPtr config)
    {
        ++modifyCallCount;
        EXPECT_EQ(ifaceName, "eth0");
        EXPECT_EQ(config.getPropertyValue("dhcp4"), dhcp4);
        EXPECT_EQ(config.getPropertyValue("address4"), address4);
        EXPECT_EQ(config.getPropertyValue("gateway4"), gateway4);
        EXPECT_EQ(config.getPropertyValue("dhcp6"), dhcp6);
        EXPECT_EQ(config.getPropertyValue("address6"), address6);
        EXPECT_EQ(config.getPropertyValue("gateway6"), gateway6);
    });

    const auto serverInstance = test_helpers::instanceBuilder()
        .setModulePath("[[none]]")
        .addDiscoveryServer("mdns")
        .build();

    addNativeServerModule(serverInstance);

    const ModulePtr deviceModule(MockDeviceModule_Create(serverInstance.getContext()));
    serverInstance.getModuleManager().addModule(deviceModule);

    auto deviceTypes = serverInstance.getAvailableDeviceTypes();
    auto mockDeviceConfig = deviceTypes.get("mock_phys_device").createDefaultConfig();
    mockDeviceConfig.setPropertyValue("netConfigEnabled", True);
    mockDeviceConfig.setPropertyValue("ifaceNames", List<IString>("eth0", "eth1"));

    serverInstance.setRootDevice("daqmock://phys_device", mockDeviceConfig);
    mockRootDevice(serverInstance)->setOnSubmitNetworkConfig(modifyIpConfigCallback);
    serverInstance.addServer("OpenDAQNativeStreaming", nullptr);

    for (const auto& server : serverInstance.getServers())
        server.enableDiscovery();

    const auto client = test_helpers::createInstance("[[none]]");
    addNativeClientModule(client);

    auto availableDevices = client.getAvailableDevices();

    for (const auto& devInfo : availableDevices)
    {
        if (devInfo.getConnectionString() == "daq://manufacturer_serial_number")
        {
            EXPECT_TRUE(devInfo.getNetworkInterfaces().hasKey("eth0"));
            EXPECT_TRUE(devInfo.getNetworkInterfaces().hasKey("eth1"));
            auto ipConfig = devInfo.getNetworkInterface("eth0").createDefaultConfiguration();
            ipConfig.setPropertyValue("dhcp4", dhcp4);
            ipConfig.setPropertyValue("address4", address4);
            ipConfig.setPropertyValue("gateway4", gateway4);
            ipConfig.setPropertyValue("dhcp6", dhcp6);
            ipConfig.setPropertyValue("address6", address6);
            ipConfig.setPropertyValue("gateway6", gateway6);
            EXPECT_NO_THROW(devInfo.getNetworkInterface("eth0").submitConfiguration(ipConfig));
        }
    }

    EXPECT_EQ(modifyCallCount, 1u);
}

TEST_F(ModulesDeviceDiscoveryTest, ChangeIpConfigError)
{
    const auto serverInstance = test_helpers::instanceBuilder()
        .setModulePath("[[none]]")
        .addDiscoveryServer("mdns")
        .build();

    const ModulePtr deviceModule(MockDeviceModule_Create(serverInstance.getContext()));
    serverInstance.getModuleManager().addModule(deviceModule);
    auto deviceTypes = serverInstance.getAvailableDeviceTypes();
    auto mockDeviceConfig = deviceTypes.get("mock_phys_device").createDefaultConfig();
    mockDeviceConfig.setPropertyValue("netConfigEnabled", True);
    mockDeviceConfig.setPropertyValue("ifaceNames", List<IString>("eth0"));
    serverInstance.setRootDevice("daqmock://phys_device", mockDeviceConfig);

    addNativeServerModule(serverInstance);
    serverInstance.addServer("OpenDAQNativeStreaming", nullptr);

    // Truncated error message with disallowed symbols replaced.
    auto retrievedErrorMessage = "This Is An Extremely Long Test String With Invalid Characters Like  Tabs, NewLines , "
                                 "and equals signs                                                                               "
                                 "?!.,:;-+*/|&^~_\\@#$%\"'`()<>[]             Truncated after this";

    for (const auto& server : serverInstance.getServers())
        server.enableDiscovery();

    const auto instance = test_helpers::createInstance("[[none]]");
    addNativeClientModule(instance);

    auto availableDevices = instance.getAvailableDevices();

    for (const auto& devInfo : availableDevices)
    {
        if (devInfo.getConnectionString() == "daq://manufacturer_serial_number")
        {
            EXPECT_TRUE(devInfo.getNetworkInterfaces().hasKey("eth0"));
            EXPECT_FALSE(devInfo.getNetworkInterfaces().hasKey("eth1"));
            auto networInterface = devInfo.getNetworkInterface("eth0");
            auto ipConfig = devInfo.getNetworkInterface("eth0").createDefaultConfiguration();
            ASSERT_THROW_MSG(networInterface.submitConfiguration(ipConfig), NotImplementedException, retrievedErrorMessage);
            ASSERT_THROW_MSG(networInterface.requestCurrentConfiguration(), NotImplementedException, retrievedErrorMessage);
        }
    }
}

TEST_F(ModulesDeviceDiscoveryTest, RetrieveIpConfig)
{
    const auto dhcp4 = False;
    const auto address4 = String("192.168.2.100/24");
    const auto gateway4 = String("192.168.2.1");
    const auto dhcp6 = False;
    const auto address6 = String("2001:db8:1:0::100/64");
    const auto gateway6 = String("2001:db8:1:0::1");

    SizeT retrieveCallCount = 0;
    FunctionPtr retrieveIpConfigCallback = Function([&](StringPtr ifaceName) -> PropertyObjectPtr {
        ++retrieveCallCount;
        EXPECT_EQ(ifaceName, "eth0");

        auto config = PropertyObject();
        config.addProperty(BoolProperty("dhcp4", dhcp4));
        config.addProperty(StringProperty("address4", address4));
        config.addProperty(StringProperty("gateway4", gateway4));
        config.addProperty(BoolProperty("dhcp6", dhcp6));
        config.addProperty(StringProperty("address6", address6));
        config.addProperty(StringProperty("gateway6", gateway6));

        return config;
    });

    const auto serverInstance = test_helpers::instanceBuilder()
        .setModulePath("[[none]]")
        .addDiscoveryServer("mdns")
        .build();

    const ModulePtr deviceModule(MockDeviceModule_Create(serverInstance.getContext()));
    serverInstance.getModuleManager().addModule(deviceModule);

    auto deviceTypes = serverInstance.getAvailableDeviceTypes();
    auto mockDeviceConfig = deviceTypes.get("mock_phys_device").createDefaultConfig();
    mockDeviceConfig.setPropertyValue("netConfigEnabled", True);
    mockDeviceConfig.setPropertyValue("ifaceNames", List<IString>("eth0", "eth1"));

    serverInstance.setRootDevice("daqmock://phys_device", mockDeviceConfig);
    const auto mockDevice = mockRootDevice(serverInstance);
    mockDevice->setOnSubmitNetworkConfig(Procedure([](StringPtr, PropertyObjectPtr) {}));
    mockDevice->setOnRetrieveNetworkConfig(retrieveIpConfigCallback);

    addNativeServerModule(serverInstance);
    serverInstance.addServer("OpenDAQNativeStreaming", nullptr).enableDiscovery();

    const auto client = test_helpers::createInstance("[[none]]");
    addNativeClientModule(client);

    auto availableDevices = client.getAvailableDevices();
    for (const auto& devInfo : availableDevices)
    {
        if (devInfo.getConnectionString() == "daq://manufacturer_serial_number")
        {
            EXPECT_TRUE(devInfo.getNetworkInterfaces().hasKey("eth0"));
            EXPECT_TRUE(devInfo.getNetworkInterfaces().hasKey("eth1"));
            PropertyObjectPtr config;
            ASSERT_NO_THROW(config = devInfo.getNetworkInterface("eth0").requestCurrentConfiguration());
            EXPECT_EQ(config.getPropertyValue("dhcp4"), dhcp4);
            EXPECT_EQ(config.getPropertyValue("address4"), address4);
            EXPECT_EQ(config.getPropertyValue("gateway4"), gateway4);
            EXPECT_EQ(config.getPropertyValue("dhcp6"), dhcp6);
            EXPECT_EQ(config.getPropertyValue("address6"), address6);
            EXPECT_EQ(config.getPropertyValue("gateway6"), gateway6);
        }
    }

    EXPECT_EQ(retrieveCallCount, 1u);
}

class ConnectedClientsDiscoveryTest : public ModulesDeviceDiscoveryTest
{
public:
    void SetUp() override
    {
        serverInstance = test_helpers::instanceBuilder().setModulePath("[[none]]").addDiscoveryServer("mdns").build();

        const ModulePtr deviceModule(MockDeviceModule_Create(serverInstance.getContext()));
        serverInstance.getModuleManager().addModule(deviceModule);
        serverInstance.setRootDevice("daqmock://phys_device");

        clientInstance = test_helpers::createInstance("[[none]]");
    }

protected:
    ListPtr<IConnectedClientInfo> getConnectedClients()
    {
        ListPtr<IConnectedClientInfo> connectedClients = List<IConnectedClientInfo>();
        for (const auto& deviceInfo : clientInstance.getAvailableDevices())
            if (deviceInfo.getConnectionString() == "daq://manufacturer_serial_number")
                connectedClients = deviceInfo.getConnectedClientsInfo();
        return connectedClients;
    }

    // The advertised connected-clients info converges asynchronously (server-side connection
    // handling plus mDNS re-advertisement), so poll instead of asserting a momentary snapshot.
    ListPtr<IConnectedClientInfo> waitForConnectedClients(
        size_t expectedCount,
        std::chrono::milliseconds timeout = std::chrono::seconds(15))
    {
        const auto deadline = std::chrono::steady_clock::now() + timeout;

        auto connectedClients = getConnectedClients();
        while (connectedClients.getCount() != expectedCount && std::chrono::steady_clock::now() < deadline)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            connectedClients = getConnectedClients();
        }
        return connectedClients;
    }

    InstancePtr serverInstance;
    InstancePtr clientInstance;
};

TEST_F(ConnectedClientsDiscoveryTest, NativeConnectedClients)
{
    addNativeServerModule(serverInstance);
    serverInstance.addServer("OpenDAQNativeStreaming", nullptr).enableDiscovery();

    ASSERT_EQ(getConnectedClients().getCount(), 0u);
    {
        addNativeClientModule(clientInstance);

        // native streaming client
        auto device = clientInstance.addDevice("daq.ns://127.0.0.1");
        auto connectedClientsInfo = waitForConnectedClients(1);
        ASSERT_EQ(connectedClientsInfo.getCount(), 1u);

        ASSERT_EQ(connectedClientsInfo[0].getProtocolType(), ProtocolType::Streaming);
        ASSERT_EQ(connectedClientsInfo[0].getProtocolName(), "OpenDAQNativeStreaming");
        ASSERT_EQ(connectedClientsInfo[0].getClientTypeName(), "");
        ASSERT_TRUE(connectedClientsInfo[0].getAddress().toStdString().find("127.0.0.1") != std::string::npos);

        clientInstance.removeDevice(device);
        ASSERT_EQ(waitForConnectedClients(0).getCount(), 0u);
    }
    {
        // native configuration & streaming client
        auto device = clientInstance.addDevice("daq.nd://127.0.0.1");
        auto connectedClientsInfo = waitForConnectedClients(2);
        ASSERT_EQ(connectedClientsInfo.getCount(), 2u);

        ASSERT_EQ(connectedClientsInfo[0].getProtocolType(), ProtocolType::Configuration);
        ASSERT_EQ(connectedClientsInfo[0].getProtocolName(), "OpenDAQNativeConfiguration");
        ASSERT_EQ(connectedClientsInfo[0].getClientTypeName(), "Control");
        ASSERT_TRUE(connectedClientsInfo[0].getAddress().toStdString().find("127.0.0.1") != std::string::npos);

        ASSERT_EQ(connectedClientsInfo[1].getProtocolType(), ProtocolType::Streaming);
        ASSERT_EQ(connectedClientsInfo[1].getProtocolName(), "OpenDAQNativeStreaming");
        ASSERT_EQ(connectedClientsInfo[1].getClientTypeName(), "");
        ASSERT_TRUE(connectedClientsInfo[1].getAddress().toStdString().find("127.0.0.1") != std::string::npos);

        ASSERT_EQ(connectedClientsInfo[0].getHostName(), connectedClientsInfo[1].getHostName());

        clientInstance.removeDevice(device);
        ASSERT_EQ(waitForConnectedClients(0).getCount(), 0u);
    }
    {
        // native configuration exclusive control client
        clientInstance = test_helpers::createInstance("[[none]]");
        addNativeClientModule(clientInstance);

        test_helpers::connectInstanceWithClientType(clientInstance, "daq.nd://127.0.0.1", ClientType::ExclusiveControl, false);
        auto device = clientInstance.getDevices()[0];
        auto connectedClientsInfo = waitForConnectedClients(2);
        ASSERT_EQ(connectedClientsInfo.getCount(), 2u);

        ASSERT_EQ(connectedClientsInfo[0].getProtocolType(), ProtocolType::Configuration);
        ASSERT_EQ(connectedClientsInfo[0].getProtocolName(), "OpenDAQNativeConfiguration");
        ASSERT_EQ(connectedClientsInfo[0].getClientTypeName(), "ExclusiveControl");
        ASSERT_TRUE(connectedClientsInfo[0].getAddress().toStdString().find("127.0.0.1") != std::string::npos);
    }
}

TEST_F(ConnectedClientsDiscoveryTest, LtConnectedClients)
{
    // Add LT Server Module
    {
        ModulePtr ltServerModule;

    #ifdef DAQMODULES_LT_LEGACY_MODULES
        createWebsocketStreamingServerModule(&ltServerModule, serverInstance.getContext());
    #else
        createWsStreamingServerModule(&ltServerModule, serverInstance.getContext());
    #endif

        serverInstance.getModuleManager().addModule(ltServerModule);
    }

    serverInstance.addServer("OpenDAQLTStreaming", nullptr).enableDiscovery();

    ASSERT_EQ(getConnectedClients().getCount(), 0u);
    {
        // Add LT Client Module
        {
            ModulePtr ltClientModule;
            createWebsocketStreamingClientModule(&ltClientModule, clientInstance.getContext());

            clientInstance.getModuleManager().addModule(ltClientModule);
        }

        auto device = clientInstance.addDevice("daq.lt://127.0.0.1");
        auto connectedClientsInfo = waitForConnectedClients(1);
        ASSERT_EQ(connectedClientsInfo.getCount(), 1u);

        ASSERT_EQ(connectedClientsInfo[0].getProtocolType(), ProtocolType::Streaming);
        ASSERT_EQ(connectedClientsInfo[0].getProtocolName(), "OpenDAQLTStreaming");
        ASSERT_EQ(connectedClientsInfo[0].getClientTypeName(), "");
        ASSERT_TRUE(connectedClientsInfo[0].getAddress().toStdString().find("127.0.0.1") != std::string::npos);

        clientInstance.removeDevice(device);
        ASSERT_EQ(waitForConnectedClients(0).getCount(), 0u);
    }
}

TEST_F(ConnectedClientsDiscoveryTest, OpcuaConnectedClients)
{
    // Add OpcUA Server Module
    {
        ModulePtr opcuaServerModule;
        createOpcUaServerModule(&opcuaServerModule, serverInstance.getContext());

        serverInstance.getModuleManager().addModule(opcuaServerModule);
    }

    serverInstance.addServer("OpenDAQOPCUA", nullptr).enableDiscovery();

    ASSERT_EQ(getConnectedClients().getCount(), 0u);
    {
        // Add OpcUA Client Module
        {
            ModulePtr opcuaClientModule;
            createOpcUaClientModule(&opcuaClientModule, clientInstance.getContext());

            clientInstance.getModuleManager().addModule(opcuaClientModule);
        }

        auto device = clientInstance.addDevice("daq.opcua://127.0.0.1");
        auto connectedClientsInfo = waitForConnectedClients(1);
        ASSERT_EQ(connectedClientsInfo.getCount(), 1u);

        ASSERT_EQ(connectedClientsInfo[0].getProtocolType(), ProtocolType::Configuration);
        ASSERT_EQ(connectedClientsInfo[0].getProtocolName(), "OpenDAQOPCUA");

        clientInstance.removeDevice(device);
        ASSERT_EQ(waitForConnectedClients(0).getCount(), 0u);
    }
}

// Removing a server unregisters its service under the device lock, while a query being answered
// reads the device info; the answer must not hold the discovery server mutex over those reads.
TEST_F(ModulesDeviceDiscoveryTest, RemoveServerWhileAnsweringQuery)
{
    struct Gate
    {
        std::once_flag once;
        std::promise<void> answering;
    };
    const auto gate = std::make_shared<Gate>();
    auto answering = gate->answering.get_future();

    const auto serverInstance = InstanceBuilder()
        .setModulePath("[[none]]")
        .addDiscoveryServer("mdns")
        .build();
    addNativeServerModule(serverInstance);
    const auto server = serverInstance.addServer("OpenDAQNativeStreaming", nullptr);
    server.enableDiscovery();

    // First device info read of an answer: let the remover take the device lock before the next read
    serverInstance.getInfo().getOnPropertyValueRead("activeClientConnections") +=
        [gate](PropertyObjectPtr&, PropertyValueEventArgsPtr&)
        {
            std::call_once(gate->once, [&]
            {
                gate->answering.set_value();
                std::this_thread::sleep_for(std::chrono::milliseconds(500));
            });
        };

    const auto clientInstance = Instance("[[none]]");
    addNativeClientModule(clientInstance);
    std::thread query([&clientInstance] { clientInstance.getAvailableDevices(); });

    const bool queried = answering.wait_for(std::chrono::seconds(10)) == std::future_status::ready;
    if (queried)
    {
        auto remover = std::async(std::launch::async, [&] { serverInstance.removeServer(server); });
        if (remover.wait_for(std::chrono::seconds(10)) != std::future_status::ready)
        {
            // The remover and the mDNS thread wait for each other; nothing can unwind this process.
            ADD_FAILURE() << "removeServer deadlocked with the query answer";
            std::fflush(stdout);
            std::_Exit(EXIT_FAILURE);
        }
    }
    query.join();

    ASSERT_TRUE(queried) << "no mDNS query reached the server";
}


// With ScanOnAdd on, addDevice scans and resolves a smart connection string; with it off nothing is scanned
TEST_F(ModulesDeviceDiscoveryTest, ScanOnAddSmartConnectionString)
{
    auto deviceInfo = DeviceInfo("testdevice://");
    deviceInfo.setManufacturer("openDAQ");
    deviceInfo.setSerialNumber("scan_on_add");

    const auto serverInstance = test_helpers::instanceBuilder()
        .setModulePath("[[none]]")
        .addDiscoveryServer("mdns")
        .setDefaultRootDeviceInfo(deviceInfo)
        .build();
    addNativeServerModule(serverInstance);
    serverInstance.addServer("OpenDAQNativeStreaming", nullptr).enableDiscovery();

    const auto scanningClient = Instance("[[none]]");
    addNativeClientModule(scanningClient);
    const auto device = scanningClient.addDevice("daq://openDAQ_scan_on_add");
    ASSERT_TRUE(device.assigned());
    ASSERT_EQ(device.getInfo().getConnectionString().toStdString().rfind("daq.nd://", 0), 0u);

    const auto client = test_helpers::createInstance("[[none]]");
    addNativeClientModule(client);
    ASSERT_THROW(client.addDevice("daq://openDAQ_scan_on_add"), NotFoundException);
}

// Both native capabilities of a discovered device report the port the server advertises
TEST_F(ModulesDeviceDiscoveryTest, DiscoveredNativeCapabilitiesReportThePort)
{
    auto deviceInfo = DeviceInfo("testdevice://");
    deviceInfo.setManufacturer("openDAQ");
    deviceInfo.setSerialNumber("discovered_port");

    const auto serverInstance = test_helpers::instanceBuilder()
        .setModulePath("[[none]]")
        .addDiscoveryServer("mdns")
        .setDefaultRootDeviceInfo(deviceInfo)
        .build();
    addNativeServerModule(serverInstance);
    serverInstance.addServer("OpenDAQNativeStreaming", nullptr).enableDiscovery();

    const auto client = test_helpers::createInstance("[[none]]");
    addNativeClientModule(client);

    DeviceInfoPtr discovered;
    for (const auto& info : client.getAvailableDevices())
        if (info.getConnectionString() == "daq://openDAQ_discovered_port")
            discovered = info;
    ASSERT_TRUE(discovered.assigned());

    ASSERT_EQ(discovered.getServerCapability("OpenDAQNativeStreaming").getPort(), 7420);
    ASSERT_EQ(discovered.getServerCapability("OpenDAQNativeConfiguration").getPort(), 7420);
}
