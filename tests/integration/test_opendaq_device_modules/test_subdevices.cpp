#include <opendaq/server_capability.h>
#include <opendaq/network_interface.h>
#include <opendaq/connected_client_info.h>
#include <coreobjects/authentication_provider_factory.h>
#include <coreobjects/user_factory.h>
#include <opendaq/device_info_internal_ptr.h>
#include "test_helpers/test_helpers.h"
#include "test_helpers/device_modules.h"

using namespace daq;

enum class StreamingProtocolType
{
    WebsocketStreaming = 0,
    NativeStreaming
};

enum class StructureProtocolType
{
    OpcUa = 0,
    Native
};

// 1-st param: device configuration/structure protocol type
// 2-nd param: leaf device streaming type
// 3-rd param: gateway device streaming type
class SubDevicesTest : public testing::TestWithParam<std::tuple<StructureProtocolType, StreamingProtocolType, StreamingProtocolType>>
{
public:
    const uint16_t NATIVE_PORT = test_helpers::serverPort(7420);
    const uint16_t WEBSOCKET_STREAMING_PORT = test_helpers::serverPort(7414);
    const uint16_t OPCUA_PORT = test_helpers::serverPort(4840);
    const uint16_t WEBSOCKET_CONTROL_PORT = test_helpers::serverPort(7438);

    const uint16_t MIN_CONNECTIONS = 0;
    const uint16_t MIN_HOPS = 1;

    const char* ADDRESS = "127.0.0.1";

    PropertyObjectPtr createDeviceConfig(const InstancePtr& instance,
                                         ListPtr<IString> prioritizedStreamingProtocols,
                                         const IntegerPtr& heuristicValue)
    {
        auto config = OPENDAQ_SUPPRESS_DEPRECATED(instance.createDefaultAddDeviceConfig());
        PropertyObjectPtr general = config.getPropertyValue("General");
        general.setPropertyValue("PrioritizedStreamingProtocols", prioritizedStreamingProtocols);
        general.setPropertyValue("StreamingConnectionHeuristic", heuristicValue);

        return config;
    }

    StringPtr createStructureDeviceConnectionString(uint16_t portOffset)
    {
        auto structureProtocolType = std::get<0>(GetParam());
        uint16_t port = (structureProtocolType == StructureProtocolType::Native ? NATIVE_PORT : OPCUA_PORT) + portOffset;
        std::string prefix = structureProtocolType == StructureProtocolType::Native ? "daq.nd://" : "daq.opcua://";

        return String(fmt::format("{}{}:{}/", prefix, ADDRESS, port));
    }

    virtual void addLtServer(InstancePtr& instance, uint16_t streamingPort, uint16_t controlPort)
    {
        auto ws_config = instance.getAvailableServerTypes().get("OpenDAQLTStreaming").createDefaultConfig();
        ws_config.setPropertyValue("WebsocketStreamingPort", streamingPort);
        ws_config.setPropertyValue("WebsocketControlPort", controlPort);
        instance.addServer("OpenDAQLTStreaming", ws_config);
    }

    virtual void addNativeServer(InstancePtr& instance, uint16_t port)
    {
        auto ns_config = instance.getAvailableServerTypes().get("OpenDAQNativeStreaming").createDefaultConfig();
        ns_config.setPropertyValue("NativeStreamingPort", port);
        instance.addServer("OpenDAQNativeStreaming", ns_config);
    }

    virtual void addOpcuaServer(InstancePtr& instance, uint16_t port)
    {
        auto ua_config = instance.getAvailableServerTypes().get("OpenDAQOPCUA").createDefaultConfig();
        ua_config.setPropertyValue("Port", port);
        instance.addServer("OpenDAQOPCUA", ua_config);
    }

    void testStreamClientSignalFromLeaf(const InstancePtr& client)
    {
        auto clientSignal = client.getSignalsRecursive()[0].template asPtr<IMirroredSignalConfig>();
        test_helpers::SignalAckListener clientAcks(clientSignal);

        using namespace std::chrono_literals;
        StreamReaderPtr reader = daq::StreamReader<double, uint64_t>(clientSignal, ReadTimeoutType::Any);

        ASSERT_TRUE(clientAcks.waitForSubscribeAck());

        {
            daq::SizeT count = 0;
            reader.read(nullptr, &count, 100);
            // TODO: needed becuase there are two descriptor changes,
            // due to reference domain "stuff" only being fully supported over Native
            // can be deleted once full support is added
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

    void testStreamGatewayAndClientSignals(const InstancePtr& client, const InstancePtr& gateway)
    {
        auto clientSignal = client.getSignalsRecursive()[0].template asPtr<IMirroredSignalConfig>();
        test_helpers::SignalAckListener clientAcks(clientSignal);

        auto gatewaySignal = gateway.getSignalsRecursive()[0].template asPtr<IMirroredSignalConfig>();
        test_helpers::SignalAckListener gatewayAcks(gatewaySignal);

        using namespace std::chrono_literals;
        StreamReaderPtr clientReader = daq::StreamReader<double, uint64_t>(clientSignal, ReadTimeoutType::Any);
        StreamReaderPtr gatewayReader = daq::StreamReader<double, uint64_t>(gatewaySignal, ReadTimeoutType::Any);

        ASSERT_TRUE(gatewayAcks.waitForSubscribeAck());
        ASSERT_TRUE(clientAcks.waitForSubscribeAck());

        {
            daq::SizeT count = 0;
            clientReader.read(nullptr, &count, 100);
            gatewayReader.read(nullptr, &count, 100);
            // TODO: needed becuase there are two descriptor changes,
            // due to reference domain "stuff" only being fully supported over Native
            // can be deleted once full support is added
            clientReader.read(nullptr, &count, 100);
            gatewayReader.read(nullptr, &count, 100);
        }

        double clientSamples[100];
        double gatewaySamples[100];
        for (int i = 0; i < 5; ++i)
        {
            daq::SizeT clientSamplesCount = 100;
            clientReader.read(clientSamples, &clientSamplesCount, 1000);
            EXPECT_GT(clientSamplesCount, 0u) << "iteration " << i;

            daq::SizeT gatewaySamplesCount = 100;
            gatewayReader.read(gatewaySamples, &gatewaySamplesCount, 1000);
            EXPECT_GT(gatewaySamplesCount, 0u) << "iteration " << i;
        }
    }

    void testStreamClientSignalViaGateway(const InstancePtr& client, const InstancePtr& gateway)
    {
        auto clientSignal = client.getSignalsRecursive()[0].template asPtr<IMirroredSignalConfig>();
        test_helpers::SignalAckListener clientAcks(clientSignal);

        auto gatewaySignal = gateway.getSignalsRecursive()[0].template asPtr<IMirroredSignalConfig>();
        test_helpers::SignalAckListener gatewayAcks(gatewaySignal);

        using namespace std::chrono_literals;
        StreamReaderPtr reader = daq::StreamReader<double, uint64_t>(clientSignal, ReadTimeoutType::Any);

        ASSERT_TRUE(gatewayAcks.waitForSubscribeAck());
        ASSERT_TRUE(clientAcks.waitForSubscribeAck());

        {
            daq::SizeT count = 0;
            reader.read(nullptr, &count, 100);
            // TODO: needed becuase there are two descriptor changes,
            // due to reference domain "stuff" only being fully supported over Native
            // can be deleted once full support is added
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

    void testSignalStreamingSources(const InstancePtr& client, const InstancePtr& gateway, bool minHops)
    {
        auto subdeviceStreamingType = std::get<1>(GetParam());
        auto gatewayStreamingType = std::get<2>(GetParam());

        auto clientSignals = client.getSignals(search::Recursive(search::Visible()));
        auto gatewaySignals = gateway.getSignals(search::Recursive(search::Visible()));
        ASSERT_EQ(clientSignals.getCount(), gatewaySignals.getCount());
        for (size_t index = 0; index < clientSignals.getCount(); ++index)
        {
            auto clientSignal = clientSignals[index].template asPtr<IMirroredSignalConfig>();
            auto gatewaySignal = gatewaySignals[index].template asPtr<IMirroredSignalConfig>();

            if (minHops)
            {
                ASSERT_EQ(clientSignal.getStreamingSources().getCount(), 2u) << clientSignal.getGlobalId();
                ASSERT_EQ(gatewaySignal.getStreamingSources().getCount(), 1u) << gatewaySignal.getGlobalId();
                ASSERT_TRUE(clientSignal.getActiveStreamingSource().assigned());
                if (gatewayStreamingType == subdeviceStreamingType)
                {
                    ASSERT_TRUE(clientSignal.getActiveStreamingSource() == gatewaySignal.getStreamingSources()[0])
                        << "client sig " << clientSignal.getGlobalId() << " streaming source " << clientSignal.getActiveStreamingSource()
                        << "gateway sig " << gatewaySignal.getGlobalId() << " streaming source " << gatewaySignal.getActiveStreamingSource();
                }
            }
            else
            {
                ASSERT_EQ(clientSignal.getStreamingSources().getCount(), 1u) << clientSignal.getGlobalId();
                ASSERT_EQ(gatewaySignal.getStreamingSources().getCount(), 1u) << gatewaySignal.getGlobalId();
                ASSERT_TRUE(clientSignal.getActiveStreamingSource().assigned());
                if (gatewayStreamingType == subdeviceStreamingType)
                {
                    ASSERT_NE(clientSignal.getActiveStreamingSource(), gatewaySignal.getStreamingSources()[0])
                        << "client sig " << clientSignal.getGlobalId() << " streaming source " << clientSignal.getActiveStreamingSource()
                        << "gateway sig " << gatewaySignal.getGlobalId() << " streaming source " << gatewaySignal.getActiveStreamingSource();
                }
            }
        }
    }

    void testInputPortStreamingSources(const InstancePtr& client, const InstancePtr& gateway, bool minHops)
    {
        auto subdeviceStreamingType = std::get<1>(GetParam());
        auto gatewayStreamingType = std::get<2>(GetParam());

        auto clientInputPorts = client.getItems(search::Recursive(search::InterfaceId(IInputPort::Id)));
        auto gatewayInputPorts = gateway.getItems(search::Recursive(search::InterfaceId(IInputPort::Id)));
        ASSERT_GT(clientInputPorts.getCount(), 0u);
        ASSERT_EQ(clientInputPorts.getCount(), gatewayInputPorts.getCount());
        for (size_t index = 0; index < clientInputPorts.getCount(); ++index)
        {
            auto clientInputPort = clientInputPorts[index].template asPtr<IMirroredInputPortConfig>();
            auto gatewayInputPort = gatewayInputPorts[index].template asPtr<IMirroredInputPortConfig>();

            if (minHops)
            {
                ASSERT_EQ(clientInputPort.getStreamingSources().getCount(), (gatewayStreamingType == StreamingProtocolType::NativeStreaming) ? 2u : 0u)
                    << clientInputPort.getGlobalId();
                ASSERT_EQ(gatewayInputPort.getStreamingSources().getCount(), (subdeviceStreamingType == StreamingProtocolType::NativeStreaming) ? 1u : 0u)
                    << gatewayInputPort.getGlobalId();
                if (gatewayStreamingType == StreamingProtocolType::NativeStreaming)
                {
                    ASSERT_TRUE(clientInputPort.getActiveStreamingSource().assigned());
                    if (subdeviceStreamingType == StreamingProtocolType::NativeStreaming)
                    {
                        ASSERT_TRUE(clientInputPort.getActiveStreamingSource() == gatewayInputPort.getStreamingSources()[0])
                            << "client input port " << clientInputPort.getGlobalId() << " streaming source "
                            << clientInputPort.getActiveStreamingSource();
                    }
                }
            }
            else
            {
                ASSERT_EQ(clientInputPort.getStreamingSources().getCount(), (gatewayStreamingType == StreamingProtocolType::NativeStreaming) ? 1u : 0u)
                    << clientInputPort.getGlobalId();
                ASSERT_EQ(gatewayInputPort.getStreamingSources().getCount(), (subdeviceStreamingType == StreamingProtocolType::NativeStreaming) ? 1u : 0u)
                    << gatewayInputPort.getGlobalId();
                if (gatewayStreamingType == StreamingProtocolType::NativeStreaming)
                {
                    ASSERT_TRUE(clientInputPort.getActiveStreamingSource().assigned());
                    if (subdeviceStreamingType == StreamingProtocolType::NativeStreaming)
                    {
                        ASSERT_NE(clientInputPort.getActiveStreamingSource(), gatewayInputPort.getStreamingSources()[0])
                            << "client input port " << clientInputPort.getGlobalId() << " streaming source "
                            << clientInputPort.getActiveStreamingSource();
                    }
                }
            }
        }
    }

    static bool inputPortSourcesAttached(const DevicePtr& device, size_t sourceCount)
    {
        for (const auto& port : device.getItems(search::Recursive(search::InterfaceId(IInputPort::Id))))
        {
            const auto mirrored = port.template asPtrOrNull<IMirroredInputPortConfig>();
            if (!mirrored.assigned() || mirrored.getStreamingSources().getCount() != sourceCount ||
                (!mirrored.getActiveStreamingSource().assigned() && sourceCount > 0))
                return false;
        }
        return true;
    }

    // The streaming sources of mirrored signals and input ports are attached asynchronously after connecting
    static bool waitForStreamingSources(const DevicePtr& device, size_t signalSourceCount, size_t inputPortSourceCount)
    {
        return test_helpers::waitFor([&]
        {
            return test_helpers::streamingSourcesAttached(device, signalSourceCount) &&
                   inputPortSourcesAttached(device, inputPortSourceCount);
        }, std::chrono::seconds(10));
    }

    InstancePtr CreateLeafDeviceInstance(uint16_t leafDeviceIndex)
    {
        auto logger = Logger();
        auto scheduler = Scheduler(logger);
        auto moduleManager = ModuleManager("[[none]]");
        auto typeManager = TypeManager();
        auto authenticationProvider = AuthenticationProvider();
        auto context = Context(scheduler, logger, typeManager, moduleManager, authenticationProvider, test_helpers::instanceOptions());
        auto instance = InstanceCustom(context, fmt::format("subdevice{}", leafDeviceIndex));

        addRefDeviceModule(instance);
        const auto refDevice = instance.addDevice("daqref://device0");

        addRefFBModule(instance);
        refDevice.addFunctionBlock("RefFBModuleStatistics");

        auto structureProtocolType = std::get<0>(GetParam());

        addLtServerModule(instance);
        addLtServer(instance, WEBSOCKET_STREAMING_PORT + leafDeviceIndex, WEBSOCKET_CONTROL_PORT + leafDeviceIndex);

        addNativeServerModule(instance);
        addNativeServer(instance, NATIVE_PORT + leafDeviceIndex);

        if (structureProtocolType == StructureProtocolType::OpcUa)
        {
            addOpcuaServerModule(instance);
            addOpcuaServer(instance, OPCUA_PORT + leafDeviceIndex);
        }

        return instance;
    }

    InstancePtr CreateGatewayInstance(bool withStreamingServers = true)
    {
        auto logger = Logger();
        auto scheduler = Scheduler(logger);
        auto moduleManager = ModuleManager("[[none]]");
        auto typeManager = TypeManager();
        auto authenticationProvider = AuthenticationProvider();
        auto context = Context(scheduler, logger, typeManager, moduleManager, authenticationProvider, test_helpers::instanceOptions());

        auto instance = InstanceCustom(context, "gateway");

        // Client modules
        addLtClientModule(instance);
        addNativeClientModule(instance);
        addOpcuaClientModule(instance);

        // Server modules
        addLtServerModule(instance);
        addNativeServerModule(instance);
        if (std::get<0>(GetParam()) == StructureProtocolType::OpcUa)
            addOpcuaServerModule(instance);

        ConnectLeafDeviceToGateway(instance, 1u);

        if (withStreamingServers)
            addLtServer(instance, WEBSOCKET_STREAMING_PORT, WEBSOCKET_CONTROL_PORT);
        // The client connects to a native gateway through its native server
        if (withStreamingServers || std::get<0>(GetParam()) == StructureProtocolType::Native)
            addNativeServer(instance, NATIVE_PORT);
        if (std::get<0>(GetParam()) == StructureProtocolType::OpcUa)
            addOpcuaServer(instance, OPCUA_PORT);

        return instance;
    }

    void ConnectLeafDeviceToGateway(const InstancePtr& gatewayInstance, uint16_t leafDeviceIndex)
    {
        auto subdeviceStreamingType = std::get<1>(GetParam());

        auto streamingProtocolIds = (subdeviceStreamingType == StreamingProtocolType::NativeStreaming)
                                        ? List<IString>("OpenDAQNativeStreaming"/*, "OpenDAQLTStreaming"*/)  // the second has no effect
                                        : List<IString>("OpenDAQLTStreaming"/*, "OpenDAQNativeStreaming"*/); // the second has no effect
        const auto config = createDeviceConfig(gatewayInstance, streamingProtocolIds, MIN_CONNECTIONS);
        const auto leafDevice = gatewayInstance.addDevice(createStructureDeviceConnectionString(leafDeviceIndex), config);
        ASSERT_TRUE(waitForStreamingSources(leafDevice, 1, (subdeviceStreamingType == StreamingProtocolType::NativeStreaming) ? 1 : 0))
            << "leaf device " << leafDeviceIndex;
    }

    InstancePtr addSecondLeafDevice(const InstancePtr& gatewayInstance, const InstancePtr& clientInstance, bool& success)
    {
        InstancePtr secondLeafDevice = nullptr;

        // dynamically added leaf device connections handled via core events
        if (std::get<0>(GetParam()) == StructureProtocolType::Native)
        {
            secondLeafDevice = CreateLeafDeviceInstance(2u);

            std::promise<void> leafDevAddedPromise;
            std::future<void> leafDevAddedFuture = leafDevAddedPromise.get_future();

            clientInstance.getContext().getOnCoreEvent() += [&](const ComponentPtr& /*comp*/, const CoreEventArgsPtr& args) {
                auto params = args.getParameters();
                if (static_cast<CoreEventId>(args.getEventId()) == CoreEventId::ComponentAdded)
                {
                    ComponentPtr component = params.get("Component");
                    if (component.getLocalId() == "subdevice2")
                        leafDevAddedPromise.set_value();
                }
            };

            ConnectLeafDeviceToGateway(gatewayInstance, 2u);
            success = leafDevAddedFuture.wait_for(std::chrono::seconds(5)) == std::future_status::ready;
        }
        else
        {
            success = true;
        }
        return secondLeafDevice;
    }

    InstancePtr CreateClientInstance(uint16_t heuristicValue, bool expectStreaming = true)
    {
        auto logger = Logger();
        auto scheduler = Scheduler(logger);
        auto moduleManager = ModuleManager("[[none]]");
        auto typeManager = TypeManager();
        auto authenticationProvider = AuthenticationProvider();
        auto context = Context(scheduler, logger, typeManager, moduleManager, authenticationProvider, test_helpers::instanceOptions());
        auto instance = InstanceCustom(context, "client");

        addLtClientModule(instance);
        addOpcuaClientModule(instance);
        addNativeClientModule(instance);

        auto gatewayStreamingType = std::get<2>(GetParam());

        auto streamingProtocolIds = (gatewayStreamingType == StreamingProtocolType::NativeStreaming)
                                        ? List<IString>("OpenDAQNativeStreaming"/*, "OpenDAQLTStreaming"*/)  // the second has no effect
                                        : List<IString>("OpenDAQLTStreaming"/*, "OpenDAQNativeStreaming"*/); // the second has no effect
        auto config = createDeviceConfig(instance, streamingProtocolIds, heuristicValue);
        auto gatewayDevice = instance.addDevice(createStructureDeviceConnectionString(0), config);
        const bool minHops = heuristicValue == MIN_HOPS;
        size_t expectedInputPortStreamingCnt = 0;
        if (gatewayStreamingType == StreamingProtocolType::NativeStreaming) // only native supports client-to-device streaming
        {
            if (minHops)
                expectedInputPortStreamingCnt = 2;
            else
                expectedInputPortStreamingCnt = 1;
        }

        if (expectStreaming)
            EXPECT_TRUE(waitForStreamingSources(gatewayDevice, minHops ? 2 : 1, expectedInputPortStreamingCnt)) << "gateway device";
        return instance;
    }
};

TEST_P(SubDevicesTest, RootStreamingToClient)
{
    SKIP_TEST_MAC_CI;
    auto firstLeafDevice = CreateLeafDeviceInstance(1u);

    auto gateway = CreateGatewayInstance();
    auto client = CreateClientInstance(MIN_CONNECTIONS);

    bool success{false};
    InstancePtr secondLeafDevice = addSecondLeafDevice(gateway, client, success);
    ASSERT_TRUE(success);

    auto gatewayStreamingType = std::get<2>(GetParam());
    ASSERT_TRUE(waitForStreamingSources(client, 1, (gatewayStreamingType == StreamingProtocolType::NativeStreaming) ? 1 : 0));
    testSignalStreamingSources(client, gateway, false);
    testInputPortStreamingSources(client, gateway, false);

#ifdef OPENDAQ_ENABLE_OPTIONAL_TESTS
#ifndef OPENDAQ_SKIP_UNSTABLE_TESTS
    testStreamClientSignalViaGateway(client, gateway);
#endif
#endif
}

TEST_P(SubDevicesTest, LeafStreamingToClient)
{
    SKIP_TEST_MAC_CI;
    auto firstLeafDevice = CreateLeafDeviceInstance(1u);
    InstancePtr secondLeafDevice;
    auto gateway = CreateGatewayInstance();
    auto client = CreateClientInstance(MIN_HOPS);

    bool success{false};
    secondLeafDevice = addSecondLeafDevice(gateway, client, success);
    ASSERT_TRUE(success);

    testSignalStreamingSources(client, gateway, true);
    testInputPortStreamingSources(client, gateway, true);

#ifdef OPENDAQ_ENABLE_OPTIONAL_TESTS
    testStreamClientSignalFromLeaf(client);
#endif
}

#ifdef OPENDAQ_ENABLE_OPTIONAL_TESTS
TEST_P(SubDevicesTest, LeafStreamingToGatewayAndClient)
{
    SKIP_TEST_MAC_CI;
    auto firstLeafDevice = CreateLeafDeviceInstance(1u);
    InstancePtr secondLeafDevice;
    auto gateway = CreateGatewayInstance();
    auto client = CreateClientInstance(MIN_HOPS);

    bool success{false};
    secondLeafDevice = addSecondLeafDevice(gateway, client, success);
    ASSERT_TRUE(success);

    testSignalStreamingSources(client, gateway, true);

    if (std::get<2>(GetParam()) == StreamingProtocolType::WebsocketStreaming)
    {
        GTEST_SKIP();
    }
    testStreamGatewayAndClientSignals(client, gateway);
}
#endif

static std::string format_as(StreamingProtocolType type)
{
    switch (type)
    {
        case StreamingProtocolType::WebsocketStreaming:
            return "WebSocketStreaming";
        case StreamingProtocolType::NativeStreaming:
            return "NativeStreaming";
    }
    return fmt::format("'{}'Streaming", static_cast<int>(type));
}

static std::string format_as(StructureProtocolType type)
{
    switch (type)
    {
        case StructureProtocolType::OpcUa:
            return "OpcUAStructure";
        case StructureProtocolType::Native:
            return "NativeStructure";
    }
    return fmt::format("'{}'Structure", static_cast<int>(type));
}

void PrintTo(const StructureProtocolType& protocol, std::ostream* os) {
    *os << format_as(protocol);
}

void PrintTo(const StreamingProtocolType& protocol, std::ostream* os) {
    *os << format_as(protocol);
}

INSTANTIATE_TEST_SUITE_P(
    SubDevicesTestGroup,
    SubDevicesTest,
    testing::Values(
        std::make_tuple(StructureProtocolType::OpcUa, StreamingProtocolType::NativeStreaming, StreamingProtocolType::NativeStreaming),
        std::make_tuple(StructureProtocolType::OpcUa, StreamingProtocolType::WebsocketStreaming, StreamingProtocolType::WebsocketStreaming),
        std::make_tuple(StructureProtocolType::OpcUa, StreamingProtocolType::NativeStreaming, StreamingProtocolType::WebsocketStreaming),
        std::make_tuple(StructureProtocolType::OpcUa, StreamingProtocolType::WebsocketStreaming, StreamingProtocolType::NativeStreaming),
        std::make_tuple(StructureProtocolType::Native, StreamingProtocolType::NativeStreaming, StreamingProtocolType::NativeStreaming),
        std::make_tuple(StructureProtocolType::Native,
                        StreamingProtocolType::WebsocketStreaming,
                        StreamingProtocolType::WebsocketStreaming),
        std::make_tuple(StructureProtocolType::Native, StreamingProtocolType::NativeStreaming, StreamingProtocolType::WebsocketStreaming),
        std::make_tuple(StructureProtocolType::Native, StreamingProtocolType::WebsocketStreaming, StreamingProtocolType::NativeStreaming)
    )
);


class SubDevicesReconnectionTest : public SubDevicesTest
{
};

TEST_P(SubDevicesReconnectionTest, LeafStreamingToClientAfterReconnect)
{
    SKIP_TEST_MAC_CI;
    auto firstLeafDevice = CreateLeafDeviceInstance(1u);
    auto gateway = CreateGatewayInstance();
    auto client = CreateClientInstance(MIN_HOPS);

    ASSERT_EQ(client.getDevices()[0].getConnectionStatusContainer().getStatus("ConfigurationStatus"), "Connected");

    testSignalStreamingSources(client, gateway, true);

    std::promise<StringPtr> reconnectionStatusPromise;
    std::future<StringPtr> reconnectionStatusFuture = reconnectionStatusPromise.get_future();
    client.getDevices()[0].getOnComponentCoreEvent() += [&](ComponentPtr& /*comp*/, CoreEventArgsPtr& args) {
        auto params = args.getParameters();
        if (static_cast<CoreEventId>(args.getEventId()) == CoreEventId::ConnectionStatusChanged &&
            args.getParameters().get("StatusName") == "ConfigurationStatus")
            reconnectionStatusPromise.set_value(args.getParameters().get("StatusValue").toString());
    };

    gateway.release();

    ASSERT_TRUE(reconnectionStatusFuture.wait_for(std::chrono::seconds(5)) == std::future_status::ready);
    ASSERT_EQ(reconnectionStatusFuture.get(), "Reconnecting");
    ASSERT_EQ(client.getDevices()[0].getConnectionStatusContainer().getStatus("ConfigurationStatus"), "Reconnecting");

    // reset future / promise
    reconnectionStatusPromise = std::promise<StringPtr>();
    reconnectionStatusFuture = reconnectionStatusPromise.get_future();

    // recreate gateway and auto-reconnect
    gateway = CreateGatewayInstance();
    ASSERT_TRUE(reconnectionStatusFuture.wait_for(std::chrono::seconds(5)) == std::future_status::ready);
    ASSERT_EQ(reconnectionStatusFuture.get(), "Connected");
    ASSERT_EQ(client.getDevices()[0].getConnectionStatusContainer().getStatus("ConfigurationStatus"), "Connected");

    // test streaming sources again
    testSignalStreamingSources(client, gateway, true);
}

INSTANTIATE_TEST_SUITE_P(SubDevicesReconnectionTestGroup,
                         SubDevicesReconnectionTest,
                         testing::Values(std::make_tuple(StructureProtocolType::Native,
                                                         StreamingProtocolType::NativeStreaming,
                                                         StreamingProtocolType::NativeStreaming)));

// The client adds a gateway over OPC UA, by default with the MinHops topology. The leaf device behind it advertises LT streaming.
// The leaf allows anonymous users only for LT streaming.
class SubDevicesStreamingTypeTest : public SubDevicesTest
{
public:
    const std::string LEAF_USERNAME = "user";
    const std::string LEAF_PASSWORD = "pass";

    InstancePtr leaf;
    InstancePtr gateway;
    InstancePtr client;
    MirroredDeviceConfigPtr gatewayDevice;
    MirroredDeviceConfigPtr leafDevice;
    MirroredSignalConfigPtr leafSignal;

    StringPtr opcuaConnectionString(uint16_t port)
    {
        return fmt::format("daq.opcua://{}:{}/", ADDRESS, port);
    }

    // With `nativeStreaming`, the leaf also advertises native streaming.
    void createLeaf(bool nativeStreaming)
    {
        const auto users = List<IUser>(User(LEAF_USERNAME, LEAF_PASSWORD));
        leaf = test_helpers::instanceBuilder()
                   .setModulePath("[[none]]")
                   .setDefaultRootDeviceLocalId("leaf")
                   .setAuthenticationProvider(StaticAuthenticationProvider(false, users))
                   .build();
        addRefDeviceModule(leaf);
        leaf.addDevice("daqref://device0");

        addLtServerModule(leaf);
        addLtServer(leaf, WEBSOCKET_STREAMING_PORT + 1, WEBSOCKET_CONTROL_PORT + 1);

        if (nativeStreaming)
        {
            addNativeServerModule(leaf);
            addNativeServer(leaf, NATIVE_PORT + 1);
        }

        addOpcuaServerModule(leaf);
        addOpcuaServer(leaf, OPCUA_PORT + 1);
    }

    // With `nativeStreaming`, the gateway advertises native streaming, and no streaming otherwise.
    void createGateway(bool nativeStreaming)
    {
        gateway = test_helpers::createInstance("[[none]]", "gateway");
        addOpcuaClientModule(gateway);
        addLtClientModule(gateway);
        addNativeClientModule(gateway);

        const auto leafConnectionString = opcuaConnectionString(OPCUA_PORT + 1);
        const auto config = test_helpers::createAddDeviceConfig(gateway, leafConnectionString, true);
        test_helpers::setDeviceCredentials(config, "OpenDAQOPCUAConfiguration", LEAF_USERNAME, LEAF_PASSWORD, true);
        gateway.addDevice(leafConnectionString, config);

        if (nativeStreaming)
        {
            addNativeServerModule(gateway);
            addNativeServer(gateway, NATIVE_PORT);
        }

        addOpcuaServerModule(gateway);
        addOpcuaServer(gateway, OPCUA_PORT);
    }

    void addGateway(const StringPtr& streamingType, StreamingTopology topology = StreamingTopology::MinHops, bool nestedFallback = true)
    {
        client = test_helpers::createInstance("[[none]]", "client");
        addOpcuaClientModule(client);
        addLtClientModule(client);
        addNativeClientModule(client);

        const auto connectionString = opcuaConnectionString(OPCUA_PORT);
        const auto config = client.createAddDeviceConfig(DeviceInfo(connectionString));
        config.getStreamingOptions().setStreamingType(streamingType);
        config.getStreamingOptions().setStreamingTopology(topology);
        config.getStreamingOptions().setNestedStreamingFallback(nestedFallback);
        gatewayDevice = client.addDevice("", config);
        leafDevice = gatewayDevice.getDevices()[0];

        leafSignal = leafDevice.getSignalsRecursive()[0];
        ASSERT_TRUE(test_helpers::waitFor([&] { return leafSignal.getActiveStreamingSource().assigned(); }, std::chrono::seconds(10)));
    }

    static void assertProtocol(const StreamingPtr& streaming, const std::string& prefix)
    {
        ASSERT_EQ(streaming.getConnectionString().toStdString().rfind(prefix + "://", 0), 0u) << streaming.getConnectionString();
    }
};

TEST_F(SubDevicesStreamingTypeTest, NestedDeviceFallsBackToAnotherType)
{
    SKIP_TEST_MAC_CI;
    createLeaf(false);
    createGateway(true);
    addGateway("OpenDAQNativeStreaming");

    const auto gatewaySources = gatewayDevice.getStreamingSources();
    ASSERT_EQ(gatewaySources.getCount(), 1u);
    assertProtocol(gatewaySources[0], "daq.ns");

    const auto leafSources = leafDevice.getStreamingSources();
    ASSERT_EQ(leafSources.getCount(), 1u);
    assertProtocol(leafSources[0], "daq.lt");
}

TEST_F(SubDevicesStreamingTypeTest, NestedDeviceWithoutFallbackStreamsThroughGateway)
{
    SKIP_TEST_MAC_CI;
    createLeaf(false);
    createGateway(true);
    addGateway("OpenDAQNativeStreaming", StreamingTopology::MinHops, false);

    const auto gatewaySources = gatewayDevice.getStreamingSources();
    ASSERT_EQ(gatewaySources.getCount(), 1u);
    ASSERT_EQ(leafDevice.getStreamingSources().getCount(), 0u);
    ASSERT_EQ(leafSignal.getActiveStreamingSource(), gatewaySources[0].getConnectionString());
}

TEST_F(SubDevicesStreamingTypeTest, AutoChoosesTheTypeOfEachDevice)
{
    SKIP_TEST_MAC_CI;
    createLeaf(false);
    createGateway(true);
    addGateway("Auto");

    const auto gatewaySources = gatewayDevice.getStreamingSources();
    ASSERT_EQ(gatewaySources.getCount(), 1u);
    assertProtocol(gatewaySources[0], "daq.ns");

    const auto leafSources = leafDevice.getStreamingSources();
    ASSERT_EQ(leafSources.getCount(), 1u);
    assertProtocol(leafSources[0], "daq.lt");
    ASSERT_EQ(leafSignal.getActiveStreamingSource(), leafSources[0].getConnectionString());
}

TEST_F(SubDevicesStreamingTypeTest, AutoTriesTheNextTypeBelowGatewayWithoutStreaming)
{
    SKIP_TEST_MAC_CI;
    createLeaf(true);
    createGateway(false);
    addGateway("Auto");

    ASSERT_EQ(gatewayDevice.getStreamingSources().getCount(), 0u);

    const auto leafSources = leafDevice.getStreamingSources();
    ASSERT_EQ(leafSources.getCount(), 1u);
    assertProtocol(leafSources[0], "daq.lt");
    ASSERT_EQ(leafSignal.getActiveStreamingSource(), leafSources[0].getConnectionString());
}

TEST_F(SubDevicesStreamingTypeTest, AutoFallsBackToNestedDevicesWithMinConnections)
{
    SKIP_TEST_MAC_CI;
    createLeaf(true);
    createGateway(false);
    addGateway("Auto", StreamingTopology::MinConnections);

    ASSERT_EQ(gatewayDevice.getStreamingSources().getCount(), 0u);

    const auto leafSources = leafDevice.getStreamingSources();
    ASSERT_EQ(leafSources.getCount(), 1u);
    assertProtocol(leafSources[0], "daq.lt");
    ASSERT_EQ(leafSignal.getActiveStreamingSource(), leafSources[0].getConnectionString());
}

class SubDevicesGatewayWithoutStreamingTest : public SubDevicesTest
{
};

TEST_P(SubDevicesGatewayWithoutStreamingTest, MinConnectionsFallsBackOnlyForGatewayWithNoAdvertisedStreaming)
{
    SKIP_TEST_MAC_CI;
    // A native gateway always advertises streaming, so its nested devices don't connect their own streaming
    const bool nativeStructure = std::get<0>(GetParam()) == StructureProtocolType::Native;
    auto firstLeafDevice = CreateLeafDeviceInstance(1u);
    auto gateway = CreateGatewayInstance(false);
    auto client = CreateClientInstance(MIN_CONNECTIONS, !nativeStructure);

    bool success{false};
    InstancePtr secondLeafDevice = addSecondLeafDevice(gateway, client, success);
    ASSERT_TRUE(success);

    const bool nativeStreaming = std::get<2>(GetParam()) == StreamingProtocolType::NativeStreaming;
    if (!nativeStructure)
        ASSERT_TRUE(waitForStreamingSources(client, 1, nativeStreaming ? 1 : 0));

    const MirroredDeviceConfigPtr clientGateway = client.getDevices()[0];
    ASSERT_EQ(clientGateway.getStreamingSources().getCount(), 0u);

    const auto clientLeaves = clientGateway.getDevices();
    ASSERT_EQ(clientLeaves.getCount(), nativeStructure ? 2u : 1u);
    for (const MirroredDeviceConfigPtr& clientLeaf : clientLeaves)
    {
        if (nativeStructure)
        {
            ASSERT_EQ(clientLeaf.getStreamingSources().getCount(), 0u) << clientLeaf.getGlobalId();
            continue;
        }

        ASSERT_EQ(clientLeaf.getStreamingSources().getCount(), 1u) << clientLeaf.getGlobalId();
        const auto leafStreaming = clientLeaf.getStreamingSources()[0].getConnectionString();
        for (const MirroredSignalConfigPtr& signal : clientLeaf.getSignals(search::Recursive(search::Visible())))
            ASSERT_EQ(signal.getActiveStreamingSource(), leafStreaming) << signal.getGlobalId();
    }
}

INSTANTIATE_TEST_SUITE_P(SubDevicesGatewayWithoutStreamingTestGroup,
                         SubDevicesGatewayWithoutStreamingTest,
                         testing::Values(std::make_tuple(StructureProtocolType::OpcUa,
                                                         StreamingProtocolType::NativeStreaming,
                                                         StreamingProtocolType::NativeStreaming),
                                         std::make_tuple(StructureProtocolType::Native,
                                                         StreamingProtocolType::WebsocketStreaming,
                                                         StreamingProtocolType::WebsocketStreaming)));
